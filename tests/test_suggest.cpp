// Öneri motoru: her kural, eşiğin iki yanı, sıra, üst sınırlar, belgeyi değiştirmeme.
#include <string>

#include "document.hpp"
#include "mini_test.hpp"
#include "suggest.hpp"

using namespace harita;

namespace {

Id shape_at(Document& doc, double x, double y, double w = 100, double h = 100) {
    return *doc.add_shape(ShapeKind::Rectangle, x, y, w, h);
}

int count_of(const std::vector<Suggestion>& list, SuggestionKind kind) {
    int count = 0;
    for (const Suggestion& s : list) {
        if (s.kind == kind) ++count;
    }
    return count;
}

const Suggestion* first_of(const std::vector<Suggestion>& list, SuggestionKind kind) {
    for (const Suggestion& s : list) {
        if (s.kind == kind) return &s;
    }
    return nullptr;
}

bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// Renkli şekillerden oluşan, hiçbir kuralı tetiklemeyen küçük zincir: a -> b -> c -> d (farklı renkler).
Document quiet_chain() {
    Document doc;
    const Id a = shape_at(doc, 0, 0);
    const Id b = shape_at(doc, 200, 0);
    const Id c = shape_at(doc, 400, 0);
    const Id d = shape_at(doc, 600, 0);
    doc.set_fill(a, Color{255, 0, 0});
    doc.set_fill(b, Color{0, 255, 0});
    doc.set_fill(c, Color{0, 0, 255});
    doc.set_text(a, "a");
    doc.set_text(b, "b");
    doc.set_text(c, "c");
    doc.add_arrow(a, b);
    doc.add_arrow(b, c);
    doc.add_arrow(c, d);
    return doc;
}

}  // namespace

TEST(suggest_empty_and_quiet_maps_give_nothing) {
    CHECK(suggest(Document{}).empty());
    CHECK(suggest(quiet_chain()).empty());
}

TEST(suggest_overlap_threshold_is_exact) {
    // a: 0..100 x 0..100 (alan 10000). b sağa kaydırılmış: örtüşen genişlik = 100 - dx.
    const auto pairs = [](double dx) {
        Document doc;
        const Id a = shape_at(doc, 0, 0);
        const Id b = shape_at(doc, dx, 0);
        (void)a;
        (void)b;
        return count_of(suggest(doc), SuggestionKind::SpreadOut);
    };
    CHECK_EQ(1, pairs(0));     // tam üst üste
    CHECK_EQ(1, pairs(50));    // %50
    CHECK_EQ(1, pairs(69));    // %31 > %30
    CHECK_EQ(0, pairs(70));    // tam %30: eşik AŞILMADI
    CHECK_EQ(0, pairs(99));
    CHECK_EQ(0, pairs(100));   // yalnız kenar değiyor
    CHECK_EQ(0, pairs(150));   // ayrı
}

TEST(suggest_overlap_reports_sorted_pair_regardless_of_drawing_order) {
    Document doc;
    const Id first = shape_at(doc, 330, 0);    // id 1, SAĞDA (taramada sonra gelir)
    const Id second = shape_at(doc, 300, 10);  // id 2, solda; ikisi üst üste
    const auto list = suggest(doc);
    CHECK_EQ(1, count_of(list, SuggestionKind::SpreadOut));
    const Suggestion* s = first_of(list, SuggestionKind::SpreadOut);
    CHECK(s != nullptr);
    if (!s) return;
    CHECK_EQ(2u, s->shapes.size());
    CHECK_EQ(first, s->shapes[0]);   // küçük kimlik önce, soldaki/sağdaki fark etmez
    CHECK_EQ(second, s->shapes[1]);
    CHECK(contains(s->text, "üst üste"));
}

TEST(suggest_overlap_small_shape_inside_big_one_counts) {
    Document doc;
    shape_at(doc, 0, 0, 400, 400);
    shape_at(doc, 100, 100, 20, 20);  // tamamen içinde: küçüğün %100'ü örtüşüyor
    CHECK_EQ(1, count_of(suggest(doc), SuggestionKind::SpreadOut));
}

TEST(suggest_overlap_needs_both_axes) {
    Document doc;
    shape_at(doc, 0, 0);
    shape_at(doc, 50, 500);  // x'te örtüşüyor, y'de çok uzak
    CHECK_EQ(0, count_of(suggest(doc), SuggestionKind::SpreadOut));
}

TEST(suggest_overlap_thin_wide_shapes_apart_vertically_do_not_count) {
    Document doc;
    shape_at(doc, 0, 0, 1000, 1);    // ince ve geniş, x'te tam örtüşüyor
    shape_at(doc, 0, 500, 1000, 1);  // ama y'de çok uzak
    CHECK_EQ(0, count_of(suggest(doc), SuggestionKind::SpreadOut));
    shape_at(doc, 0, 0, 1000, 1);    // üçüncüsü birincinin tam üstünde: şimdi biniyor
    CHECK_EQ(1, count_of(suggest(doc), SuggestionKind::SpreadOut));
}

TEST(suggest_overlap_reports_at_most_ten_pairs) {
    Document doc;
    for (int i = 0; i < 30; ++i) shape_at(doc, 0, 0);  // 30 şekil üst üste: 435 çift olurdu
    CHECK_EQ(kMaxSpreadPairs, count_of(suggest(doc), SuggestionKind::SpreadOut));
}

TEST(suggest_group_branches_threshold) {
    const auto groups = [](int children) {
        Document doc;
        const Id root = shape_at(doc, 0, 0);
        for (int i = 0; i < children; ++i) {
            const Id child = shape_at(doc, 200, 200.0 * i);
            doc.add_arrow(root, child);
        }
        return suggest(doc);
    };
    CHECK_EQ(0, count_of(groups(7), SuggestionKind::GroupBranches));  // 7 serbest
    const auto eight = groups(8);
    CHECK_EQ(1, count_of(eight, SuggestionKind::GroupBranches));
    const Suggestion* s = first_of(eight, SuggestionKind::GroupBranches);
    CHECK(s != nullptr && s->shapes.size() == 1 && s->shapes[0] == 1);
    CHECK(s != nullptr && contains(s->text, "8 ok"));
    CHECK(s != nullptr && contains(s->text, "7 dal"));
}

TEST(suggest_group_counts_outgoing_arrows_only) {
    Document doc;
    const Id hub = shape_at(doc, 0, 0);
    for (int i = 0; i < 9; ++i) {
        const Id other = shape_at(doc, 200, 200.0 * i);
        doc.add_arrow(other, hub);  // 9 ok GİRİYOR
    }
    CHECK_EQ(0, count_of(suggest(doc), SuggestionKind::GroupBranches));
}

TEST(suggest_long_text_thresholds_count_characters_not_bytes) {
    const auto shorten = [](const std::string& text) {
        Document doc;
        const Id id = shape_at(doc, 0, 0);
        doc.set_text(id, text);
        return suggest(doc);
    };
    CHECK_EQ(0, count_of(shorten(std::string(80, 'a')), SuggestionKind::ShortenText));
    CHECK_EQ(1, count_of(shorten(std::string(81, 'a')), SuggestionKind::ShortenText));

    std::string turkish_80;
    std::string turkish_81;
    for (int i = 0; i < 80; ++i) turkish_80 += "ş";  // 2 bayt, 1 karakter
    turkish_81 = turkish_80 + "ş";
    CHECK_EQ(0, count_of(shorten(turkish_80), SuggestionKind::ShortenText));  // 160 bayt ama 80 karakter
    CHECK_EQ(1, count_of(shorten(turkish_81), SuggestionKind::ShortenText));
    std::string emoji;
    for (int i = 0; i < 80; ++i) emoji += "😀";  // 4 bayt
    CHECK_EQ(0, count_of(shorten(emoji), SuggestionKind::ShortenText));

    const auto list = shorten(std::string(120, 'b'));
    CHECK(contains(first_of(list, SuggestionKind::ShortenText)->text, "120 karakter"));
}

TEST(suggest_long_text_line_threshold) {
    const auto shorten = [](const std::string& text) {
        Document doc;
        doc.set_text(shape_at(doc, 0, 0), text);
        return suggest(doc);
    };
    CHECK_EQ(0, count_of(shorten("a\nb\nc\nd"), SuggestionKind::ShortenText));       // 4 satır serbest
    const auto five = shorten("a\nb\nc\nd\ne");
    CHECK_EQ(1, count_of(five, SuggestionKind::ShortenText));
    CHECK(contains(first_of(five, SuggestionKind::ShortenText)->text, "5 satır"));
    // Hem uzun hem çok satırlı: tek öneri (karakter önceliklidir)
    CHECK_EQ(1, count_of(shorten(std::string(90, 'x') + "\na\nb\nc\nd\ne"), SuggestionKind::ShortenText));
}

TEST(suggest_single_color_rule) {
    const auto build = [](int shapes, bool with_arrow, int differing_at) {
        Document doc;
        std::vector<Id> ids;
        for (int i = 0; i < shapes; ++i) ids.push_back(shape_at(doc, 200.0 * i, 0));
        if (with_arrow && shapes >= 2) doc.add_arrow(ids[0], ids[1]);
        if (differing_at >= 0) doc.set_fill(ids[static_cast<std::size_t>(differing_at)], Color{9, 9, 9});
        return count_of(suggest(doc), SuggestionKind::ColorBranches);
    };
    CHECK_EQ(1, build(4, true, -1));   // hepsi içi boş
    CHECK_EQ(0, build(3, true, -1));   // az şekil
    CHECK_EQ(0, build(4, false, -1));  // ok yok
    CHECK_EQ(0, build(4, true, 0));    // biri farklı (ilk)
    CHECK_EQ(0, build(4, true, 3));    // biri farklı (son)

    Document same;  // hepsi aynı dolgu
    std::vector<Id> ids;
    for (int i = 0; i < 4; ++i) {
        ids.push_back(shape_at(same, 200.0 * i, 0));
        same.set_fill(ids.back(), Color{1, 2, 3});
    }
    same.add_arrow(ids[0], ids[1]);
    // Liste adlandırılır: first_of listenin içine işaretçi döner, geçici liste satır sonunda yok olurdu.
    const auto list = suggest(same);
    CHECK_EQ(1, count_of(list, SuggestionKind::ColorBranches));
    const Suggestion* s = first_of(list, SuggestionKind::ColorBranches);
    CHECK(s != nullptr && s->shapes.empty());  // bütün harita: tek tek şekil gösterilmez
}

TEST(suggest_pictureless_leaves_rule) {
    // kök -> 3 yaprak (yazılı, resimsiz); renkler farklı ki renk kuralı karışmasın
    const auto build = [](int leaves, bool with_image, bool with_text) {
        Document doc;
        const Id root = shape_at(doc, 0, 0);
        doc.set_fill(root, Color{255, 0, 0});
        for (int i = 0; i < leaves; ++i) {
            const Id leaf = shape_at(doc, 200, 200.0 * i);
            doc.set_fill(leaf, Color{0, static_cast<std::uint8_t>(10 + i), 0});
            if (with_text) doc.set_text(leaf, "yaprak");
            if (with_image && i == 0) doc.set_image(leaf, 1);
            doc.add_arrow(root, leaf);
        }
        return suggest(doc);
    };
    CHECK_EQ(1, count_of(build(3, false, true), SuggestionKind::AddPicture));
    CHECK_EQ(0, count_of(build(2, false, true), SuggestionKind::AddPicture));  // az yaprak
    CHECK_EQ(0, count_of(build(3, true, true), SuggestionKind::AddPicture));   // biri resimli: 2 yaprak kaldı
    CHECK_EQ(1, count_of(build(4, true, true), SuggestionKind::AddPicture));   // 3 resimsiz kaldı
    CHECK_EQ(0, count_of(build(3, false, false), SuggestionKind::AddPicture)); // yazısız yaprak sayılmaz

    const auto list = build(4, false, true);
    const Suggestion* s = first_of(list, SuggestionKind::AddPicture);
    CHECK(s != nullptr);
    if (!s) return;
    CHECK_EQ(4u, s->shapes.size());
    CHECK(s->shapes[0] < s->shapes[1] && s->shapes[1] < s->shapes[2] && s->shapes[2] < s->shapes[3]);
    CHECK(contains(s->text, "4 yaprak"));
}

TEST(suggest_leaf_must_receive_an_arrow_and_send_none) {
    Document doc;
    const Id root = shape_at(doc, 0, 0);
    const Id middle = shape_at(doc, 200, 0);
    doc.add_arrow(root, middle);
    for (int i = 0; i < 3; ++i) {
        const Id lone = shape_at(doc, 400, 200.0 * i);  // hiç oku yok: yaprak değil, yalnız şekil
        doc.set_text(lone, "yalnız");
        doc.set_fill(lone, Color{static_cast<std::uint8_t>(i), 1, 1});
    }
    doc.set_fill(root, Color{200, 0, 0});
    doc.set_text(middle, "orta");  // ok alıyor ama çıkış yok: bu tek yaprak, eşik 3
    CHECK_EQ(0, count_of(suggest(doc), SuggestionKind::AddPicture));
}

TEST(suggest_chain_middles_are_not_leaves) {
    // a -> b -> c -> d -> e, hepsi yazılı, farklı renkli: yalnız e yaprak (tek), eşik 3
    Document doc;
    std::vector<Id> ids;
    for (int i = 0; i < 5; ++i) {
        ids.push_back(shape_at(doc, 200.0 * i, 0));
        doc.set_text(ids.back(), "z");
        doc.set_fill(ids.back(), Color{static_cast<std::uint8_t>(40 * i), 9, 9});
    }
    for (int i = 0; i < 4; ++i) doc.add_arrow(ids[static_cast<std::size_t>(i)], ids[static_cast<std::size_t>(i) + 1]);
    CHECK_EQ(0, count_of(suggest(doc), SuggestionKind::AddPicture));
}

TEST(suggest_orders_rules_by_importance) {
    Document doc;
    // renk: hepsi içi boş (4+ şekil + ok); görsel: 3 yaprak; dal: 8 çocuk; uzun yazı; üst üste
    const Id root = shape_at(doc, 0, 0);
    std::vector<Id> kids;
    for (int i = 0; i < 8; ++i) {
        kids.push_back(shape_at(doc, 300, 300.0 * i));
        doc.set_text(kids.back(), "k");
        doc.add_arrow(root, kids.back());
    }
    doc.set_text(root, std::string(100, 'u'));
    shape_at(doc, 20, 20);  // root'a biniyor
    const auto list = suggest(doc);
    std::vector<SuggestionKind> kinds;
    for (const Suggestion& s : list) {
        if (kinds.empty() || kinds.back() != s.kind) kinds.push_back(s.kind);
    }
    const std::vector<SuggestionKind> expected = {SuggestionKind::SpreadOut, SuggestionKind::GroupBranches,
                                                  SuggestionKind::ShortenText, SuggestionKind::ColorBranches,
                                                  SuggestionKind::AddPicture};
    CHECK(kinds == expected);
}

TEST(suggest_caps_total_and_per_suggestion_sizes) {
    Document doc;
    const Id root = shape_at(doc, 0, 0);
    for (int i = 0; i < 80; ++i) {  // 80 yaprak: görsel önerisi 80 kimlik taşıyabilirdi
        const Id leaf = shape_at(doc, 200, 200.0 * i);
        doc.set_text(leaf, "y");
        doc.set_fill(leaf, Color{static_cast<std::uint8_t>(i), 5, 5});
        doc.add_arrow(root, leaf);
    }
    const auto list = suggest(doc);
    const Suggestion* picture = first_of(list, SuggestionKind::AddPicture);
    CHECK(picture != nullptr);
    CHECK(picture != nullptr && picture->shapes.size() == kMaxShapesPerSuggestion);

    // çok sayıda uzun yazı: toplam sınırı
    Document wordy;
    for (int i = 0; i < 100; ++i) wordy.set_text(shape_at(wordy, 200.0 * i, 0), std::string(100, 'w'));
    const auto many = suggest(wordy);
    CHECK_EQ(kMaxSuggestions, static_cast<int>(many.size()));
}

TEST(suggest_does_not_change_the_document_and_is_deterministic) {
    Document doc;
    const Id root = shape_at(doc, 0, 0);
    for (int i = 0; i < 9; ++i) doc.add_arrow(root, shape_at(doc, 50, 50.0 * i));  // hem üst üste hem çok dal
    const Document before = doc;
    const Id next = doc.next_id();
    const auto first = suggest(doc);
    const auto second = suggest(doc);
    CHECK(doc == before);
    CHECK_EQ(next, doc.next_id());
    CHECK(first == second);
    CHECK(!first.empty());
}

TEST(suggest_survives_the_largest_maps) {
    Document grid;  // 10.000 şekil, hiçbiri üst üste binmiyor: tarama hızlı biter, öneri yok
    for (int i = 0; i < 10000; ++i) shape_at(grid, 150.0 * (i % 100), 150.0 * (i / 100));
    CHECK_EQ(0, count_of(suggest(grid), SuggestionKind::SpreadOut));

    Document stacked;  // 10.000 şekil üst üste: erken çıkış, en çok kMaxSpreadPairs çift
    for (int i = 0; i < 10000; ++i) shape_at(stacked, 0, 0);
    CHECK_EQ(kMaxSpreadPairs, count_of(suggest(stacked), SuggestionKind::SpreadOut));

    Document column;  // aynı sütunda dikey dizili, x hep örtüşür: en kötü durum tarama (karesel), yine biter
    for (int i = 0; i < 10000; ++i) shape_at(column, 0, 150.0 * i);
    CHECK_EQ(0, count_of(suggest(column), SuggestionKind::SpreadOut));
}

TEST(suggestion_codes_are_stable) {
    CHECK(std::string(suggestion_code(SuggestionKind::SpreadOut)) == "spread");
    CHECK(std::string(suggestion_code(SuggestionKind::GroupBranches)) == "group");
    CHECK(std::string(suggestion_code(SuggestionKind::ShortenText)) == "shorten");
    CHECK(std::string(suggestion_code(SuggestionKind::ColorBranches)) == "color");
    CHECK(std::string(suggestion_code(SuggestionKind::AddPicture)) == "picture");
}
