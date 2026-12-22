#include "suggest.hpp"

#include <algorithm>
#include <map>
#include <numeric>

namespace harita {

namespace {

// Karakter sayısı (UTF-8 devam baytları sayılmaz). Metin zaten geçerli UTF-8'dir (Document denetler).
int count_characters(const std::string& text) {
    int count = 0;
    for (const char c : text) {
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++count;
    }
    return count;
}

int count_lines(const std::string& text) {
    return 1 + static_cast<int>(std::count(text.begin(), text.end(), '\n'));
}

// İki kutunun örtüşen alanı (örtüşme yoksa 0).
double overlap_area(const Shape& a, const Shape& b) {
    const double width = std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x);
    const double height = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y);
    return width > 0 && height > 0 ? width * height : 0;
}

void add(std::vector<Suggestion>& out, SuggestionKind kind, std::vector<Id> shapes, std::string text) {
    if (static_cast<int>(out.size()) >= kMaxSuggestions) return;
    if (shapes.size() > kMaxShapesPerSuggestion) shapes.resize(kMaxShapesPerSuggestion);
    out.push_back({kind, std::move(shapes), std::move(text)});
}

// 1) Üst üste binenler. Sol kenara göre sıralı tarama: bir şekli yalnız sağ kenarı bitmeden başlayanlarla
// karşılaştırır (hepsini hepsiyle değil). En çok kMaxSpreadPairs çift bildirilir; bulununca erken çıkılır.
void find_overlaps(const Document& doc, std::vector<Suggestion>& out) {
    const std::vector<Shape>& shapes = doc.shapes();
    std::vector<std::size_t> order(shapes.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return shapes[a].x != shapes[b].x ? shapes[a].x < shapes[b].x : shapes[a].id < shapes[b].id;
    });

    struct Pair {
        Id first;
        Id second;
    };
    std::vector<Pair> pairs;
    for (std::size_t i = 0; i < order.size() && static_cast<int>(pairs.size()) < kMaxSpreadPairs; ++i) {
        const Shape& a = shapes[order[i]];
        for (std::size_t j = i + 1; j < order.size() && shapes[order[j]].x < a.x + a.w; ++j) {
            const Shape& b = shapes[order[j]];
            const double smaller = std::min(a.w * a.h, b.w * b.h);
            if (overlap_area(a, b) > kOverlapRatio * smaller) {
                pairs.push_back({std::min(a.id, b.id), std::max(a.id, b.id)});
                if (static_cast<int>(pairs.size()) >= kMaxSpreadPairs) break;
            }
        }
    }
    std::sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) {
        return a.first != b.first ? a.first < b.first : a.second < b.second;
    });
    for (const Pair& pair : pairs) {
        add(out, SuggestionKind::SpreadOut, {pair.first, pair.second}, "İki şekil üst üste biniyor. Aralarını aç.");
    }
}

// 2) Çok dallı şekiller (çıkan ok sayısı kMaxBranches'i aşan).
void find_wide_branches(const Document& doc, std::vector<Suggestion>& out) {
    std::map<Id, int> outgoing;  // artan kimlik sırası için sıralı
    for (const Arrow& arrow : doc.arrows()) ++outgoing[arrow.from];
    for (const auto& [id, count] : outgoing) {
        if (count > kMaxBranches) {
            add(out, SuggestionKind::GroupBranches, {id},
                "Bu şekilden " + std::to_string(count) + " ok çıkıyor. Bunları gruplayıp en fazla " +
                    std::to_string(kMaxBranches) + " dal bırakmayı dene.");
        }
    }
}

// 3) Uzun yazılar (karakter ya da satır eşiği aşılırsa; karakter önceliklidir).
void find_long_texts(const Document& doc, std::vector<Suggestion>& out) {
    std::vector<const Shape*> sorted;
    for (const Shape& shape : doc.shapes()) sorted.push_back(&shape);
    std::sort(sorted.begin(), sorted.end(), [](const Shape* a, const Shape* b) { return a->id < b->id; });
    for (const Shape* shape : sorted) {
        const int characters = count_characters(shape->text);
        const int lines = count_lines(shape->text);
        if (characters > kLongTextChars) {
            add(out, SuggestionKind::ShortenText, {shape->id},
                "Bu şeklin yazısı uzun (" + std::to_string(characters) + " karakter). Kısaltmayı ya da ikiye bölmeyi dene.");
        } else if (lines > kLongTextLines) {
            add(out, SuggestionKind::ShortenText, {shape->id},
                "Bu şeklin yazısı uzun (" + std::to_string(lines) + " satır). Kısaltmayı ya da ikiye bölmeyi dene.");
        }
    }
}

// 4) Hepsi aynı renkte (hepsi içi boş da sayılır) ve en az bir ok var: dallar renkle ayrılabilir.
void find_single_color(const Document& doc, std::vector<Suggestion>& out) {
    if (doc.shape_count() < kMinShapesForColor || doc.arrow_count() < 1) return;
    const std::optional<Color> first = doc.shapes().front().fill;
    for (const Shape& shape : doc.shapes()) {
        if (shape.fill != first) return;
    }
    add(out, SuggestionKind::ColorBranches, {}, "Bütün şekiller aynı renkte. Dalları farklı renklerle ayırmak ister misin?");
}

// 5) Yapraklar: en az bir ok alıp hiç ok çıkarmayan, yazısı olan ve resmi olmayan şekiller.
void find_pictureless_leaves(const Document& doc, std::vector<Suggestion>& out) {
    std::map<Id, bool> has_outgoing;
    std::map<Id, bool> has_incoming;
    for (const Arrow& arrow : doc.arrows()) {
        has_outgoing[arrow.from] = true;
        has_incoming[arrow.to] = true;
    }
    std::vector<Id> leaves;
    for (const Shape& shape : doc.shapes()) {
        if (has_incoming.count(shape.id) != 0 && has_outgoing.count(shape.id) == 0 && !shape.text.empty() &&
            shape.image == kNoImage) {
            leaves.push_back(shape.id);
        }
    }
    if (static_cast<int>(leaves.size()) < kMinLeavesForPicture) return;
    std::sort(leaves.begin(), leaves.end());
    const std::string count = std::to_string(leaves.size());
    add(out, SuggestionKind::AddPicture, std::move(leaves),
        count + " yaprak şekilde görsel yok. Bir resim ekleyerek öne çıkarmak ister misin?");
}

}  // namespace

const char* suggestion_code(SuggestionKind kind) {
    switch (kind) {
        case SuggestionKind::SpreadOut: return "spread";
        case SuggestionKind::GroupBranches: return "group";
        case SuggestionKind::ShortenText: return "shorten";
        case SuggestionKind::ColorBranches: return "color";
        case SuggestionKind::AddPicture: return "picture";
    }
    return "spread";  // erişilmez
}

std::vector<Suggestion> suggest(const Document& doc) {
    std::vector<Suggestion> out;
    find_overlaps(doc, out);
    find_wide_branches(doc, out);
    find_long_texts(doc, out);
    find_single_color(doc, out);
    find_pictureless_leaves(doc, out);
    return out;
}

}  // namespace harita
