#include "serialize.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <utility>
#include <vector>

namespace harita {

// ---------------------------------------------------------------------------------------------
// Yazma
// ---------------------------------------------------------------------------------------------

void append_json_string(std::string& out, const std::string& text) {
    out += '"';
    for (char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char escaped[8];
            std::snprintf(escaped, sizeof escaped, "\\u%04x", static_cast<unsigned char>(c));
            out += escaped;
        } else {
            out += c;
        }
    }
    out += '"';
}

namespace {

// En kısa ama aynen geri okunabilen yazım: 15, 16, 17 basamaktan ilki yeter. (0.1 -> "0.1", 17 basamak
// zorunlu kalmadıkça "0.10000000000000001" gibi çirkin çıktı yok.) Sayı biçimi C yerelinden gelir.
void append_number(std::string& out, double value) {
    char buffer[40];
    for (int precision = 15; precision <= 17; ++precision) {
        std::snprintf(buffer, sizeof buffer, "%.*g", precision, value);
        if (std::strtod(buffer, nullptr) == value) break;
    }
    out += buffer;
}

void append_color(std::string& out, const Color& color) {
    char hex[10];
    std::snprintf(hex, sizeof hex, "\"#%02x%02x%02x\"", color.r, color.g, color.b);
    out += hex;
}

}  // namespace

namespace {

const char* format_name(ImageFormat format) {
    switch (format) {
        case ImageFormat::Png: return "png";
        case ImageFormat::Jpeg: return "jpeg";
        case ImageFormat::WebP: return "webp";
    }
    return "png";  // erişilmez; derleyici uyarısı için
}

}  // namespace

std::string to_json(const Document& doc) { return to_json(doc, ImageStore{}); }

std::string to_json(const Document& doc, const ImageStore& images) {
    // Yazılacak resimler: belgenin kullandığı ve depoda gerçekten bulunanlar.
    std::vector<ImageId> written;
    for (const ImageId id : doc.used_images()) {
        if (images.find(id) != nullptr) written.push_back(id);
    }
    const auto sha_of = [&](ImageId id) -> const std::string* {
        const StoredImage* image = images.find(id);
        return image == nullptr ? nullptr : &image->sha256;
    };

    std::string out;
    out += "{\n  \"format\": \"dipl-harita\",\n  \"version\": " + std::to_string(kFormatVersion) +
           ",\n  \"nextId\": " + std::to_string(doc.next_id()) + ",\n  \"images\": [";
    const char* image_separator = "\n    ";
    for (const ImageId id : written) {
        const StoredImage& image = *images.find(id);
        out += image_separator;
        image_separator = ",\n    ";
        out += "{\"sha256\": \"" + image.sha256 + "\", \"format\": \"" + format_name(image.info.format) +
               "\", \"w\": " + std::to_string(image.info.width) + ", \"h\": " + std::to_string(image.info.height) + "}";
    }
    out += written.empty() ? "],\n  \"shapes\": [" : "\n  ],\n  \"shapes\": [";

    const char* separator = "\n    ";
    for (const Shape& s : doc.shapes()) {
        out += separator;
        separator = ",\n    ";
        out += "{\"id\": " + std::to_string(s.id) + ", \"kind\": " + std::to_string(static_cast<int>(s.kind));
        out += ", \"x\": ";
        append_number(out, s.x);
        out += ", \"y\": ";
        append_number(out, s.y);
        out += ", \"w\": ";
        append_number(out, s.w);
        out += ", \"h\": ";
        append_number(out, s.h);
        out += ", \"text\": ";
        append_json_string(out, s.text);
        out += ", \"fill\": ";
        if (s.fill) {
            append_color(out, *s.fill);
        } else {
            out += "null";
        }
        out += ", \"stroke\": ";
        append_color(out, s.stroke);
        if (s.image != kNoImage) {
            if (const std::string* sha = sha_of(s.image)) out += ", \"image\": \"" + *sha + "\"";
        }
        out += '}';
    }
    out += doc.shapes().empty() ? "],\n  \"arrows\": [" : "\n  ],\n  \"arrows\": [";

    separator = "\n    ";
    for (const Arrow& a : doc.arrows()) {
        out += separator;
        separator = ",\n    ";
        out += "{\"id\": " + std::to_string(a.id) + ", \"from\": " + std::to_string(a.from) +
               ", \"to\": " + std::to_string(a.to) + "}";
    }
    out += doc.arrows().empty() ? "]\n}\n" : "\n  ]\n}\n";
    return out;
}

// ---------------------------------------------------------------------------------------------
// Okuma: önce JSON ağacı (sınırlı), sonra ağaçtan belge (her alan denetlenir)
// ---------------------------------------------------------------------------------------------

namespace {

// Kötü niyetli dosya savunması. Geçerli bir harita bunların altında kalır: en dolu harita (10.000 şekil,
// 20.000 ok) ~180.000 düğümdür.
constexpr int kMaxDepth = 16;                  // iç içe dizi/nesne: biçim 3 seviye ister
constexpr int kMaxNodes = 250000;              // toplam değer sayısı: [1,1,1,...] bellek bombası
constexpr std::size_t kMaxMembers = 64;        // bir nesnedeki alan: tekrar denetimi karesel olmasın
constexpr std::size_t kMaxNumberChars = 64;

struct Value {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool boolean = false;
    double number = 0;
    std::string text;
    std::vector<Value> items;         // dizi elemanları ya da nesne değerleri
    std::vector<std::string> keys;    // yalnız nesne: items ile paralel
};

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}

    bool parse(Value& out, std::string& error) {
        error_ = &error;
        skip_space();
        if (!parse_value(out, 0)) return false;
        skip_space();
        if (pos_ != text_.size()) return fail("dosyanın sonunda fazladan içerik var");
        return true;
    }

private:
    bool fail(const std::string& reason) {
        if (error_->empty()) {  // ilk hata kalır
            int line = 1;
            for (std::size_t i = 0; i < pos_ && i < text_.size(); ++i) line += text_[i] == '\n';
            *error_ = "Dosya okunamadı (satır " + std::to_string(line) + "): " + reason + ".";
        }
        return false;
    }

    bool at_end() const { return pos_ >= text_.size(); }
    char peek() const { return text_[pos_]; }

    void skip_space() {
        while (!at_end() && (peek() == ' ' || peek() == '\t' || peek() == '\n' || peek() == '\r')) ++pos_;
    }

    bool consume_literal(std::string_view word) {
        if (text_.substr(pos_, word.size()) != word) return false;
        pos_ += word.size();
        return true;
    }

    bool parse_value(Value& out, int depth) {
        if (depth > kMaxDepth) return fail("iç içelik çok derin");
        if (++nodes_ > kMaxNodes) return fail("dosya çok karmaşık");
        if (at_end()) return fail("beklenmedik son");

        switch (peek()) {
            case '{': return parse_object(out, depth);
            case '[': return parse_array(out, depth);
            case '"':
                out.type = Value::Type::String;
                return parse_string(out.text);
            case 't':
                out.type = Value::Type::Bool;
                out.boolean = true;
                return consume_literal("true") || fail("geçersiz değer");
            case 'f':
                out.type = Value::Type::Bool;
                return consume_literal("false") || fail("geçersiz değer");
            case 'n': return consume_literal("null") || fail("geçersiz değer");
            default: return parse_number(out);
        }
    }

    bool parse_array(Value& out, int depth) {
        out.type = Value::Type::Array;
        ++pos_;  // '['
        skip_space();
        if (!at_end() && peek() == ']') {
            ++pos_;
            return true;
        }
        for (;;) {
            out.items.emplace_back();
            skip_space();
            if (!parse_value(out.items.back(), depth + 1)) return false;
            skip_space();
            if (at_end()) return fail("dizi kapanmadan dosya bitti");
            if (peek() == ',') {
                ++pos_;
                continue;
            }
            if (peek() == ']') {
                ++pos_;
                return true;
            }
            return fail("dizide ',' ya da ']' bekleniyordu");
        }
    }

    bool parse_object(Value& out, int depth) {
        out.type = Value::Type::Object;
        ++pos_;  // '{'
        skip_space();
        if (!at_end() && peek() == '}') {
            ++pos_;
            return true;
        }
        for (;;) {
            skip_space();
            if (at_end() || peek() != '"') return fail("alan adı (tırnaklı metin) bekleniyordu");
            std::string key;
            if (!parse_string(key)) return false;
            if (out.keys.size() >= kMaxMembers) return fail("bir nesnede çok fazla alan var");
            for (const std::string& existing : out.keys) {
                if (existing == key) return fail("aynı alan iki kez yazılmış");
            }
            skip_space();
            if (at_end() || peek() != ':') return fail("alan adından sonra ':' bekleniyordu");
            ++pos_;
            skip_space();
            out.keys.push_back(std::move(key));
            out.items.emplace_back();
            if (!parse_value(out.items.back(), depth + 1)) return false;
            skip_space();
            if (at_end()) return fail("nesne kapanmadan dosya bitti");
            if (peek() == ',') {
                ++pos_;
                continue;
            }
            if (peek() == '}') {
                ++pos_;
                return true;
            }
            return fail("nesnede ',' ya da '}' bekleniyordu");
        }
    }

    bool parse_hex4(unsigned& value) {
        if (pos_ + 4 > text_.size()) return fail("\\u kaçışı yarım");
        value = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = text_[pos_ + i];
            unsigned digit;
            if (c >= '0' && c <= '9') digit = static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') digit = static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') digit = static_cast<unsigned>(c - 'A' + 10);
            else return fail("\\u kaçışında onaltılık rakam bekleniyordu");
            value = value * 16 + digit;
        }
        pos_ += 4;
        return true;
    }

    static void append_utf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    bool parse_escape(std::string& out) {
        if (at_end()) return fail("metin kapanmadan dosya bitti");
        const char c = text_[pos_++];
        switch (c) {
            case '"': out += '"'; return true;
            case '\\': out += '\\'; return true;
            case '/': out += '/'; return true;
            case 'b': out += '\b'; return true;
            case 'f': out += '\f'; return true;
            case 'n': out += '\n'; return true;
            case 'r': out += '\r'; return true;
            case 't': out += '\t'; return true;
            case 'u': {
                unsigned cp = 0;
                if (!parse_hex4(cp)) return false;
                if (cp >= 0xD800 && cp <= 0xDBFF) {  // üst yarım: hemen ardından alt yarım gelmeli
                    unsigned low = 0;
                    if (!consume_literal("\\u") || !parse_hex4(low) || low < 0xDC00 || low > 0xDFFF) {
                        return fail("\\u vekil çifti eksik ya da bozuk");
                    }
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    return fail("\\u yalnız başına alt vekil yarısı");
                }
                if (cp == 0) return fail("metinde NUL karakteri olamaz");
                append_utf8(out, cp);
                return true;
            }
            default: return fail("bilinmeyen kaçış dizisi");
        }
    }

    bool parse_string(std::string& out) {
        ++pos_;  // '"'
        for (;;) {
            if (at_end()) return fail("metin kapanmadan dosya bitti");
            const char c = text_[pos_++];
            if (c == '"') break;
            if (static_cast<unsigned char>(c) < 0x20) return fail("metnin içinde denetim karakteri var");
            if (c == '\\') {
                if (!parse_escape(out)) return false;
            } else {
                out += c;
            }
        }
        // Kaçışlardan gelen bayt dizileri zaten geçerli; ham baytlar ise dosyadan geldiği gibi: denetle.
        if (!is_valid_utf8(out)) return fail("metin geçerli UTF-8 değil");
        return true;
    }

    bool parse_number(Value& out) {
        const std::size_t start = pos_;
        if (!at_end() && peek() == '-') ++pos_;
        if (at_end()) return fail("sayı yarım");
        if (peek() == '0') {
            ++pos_;
        } else if (peek() >= '1' && peek() <= '9') {
            while (!at_end() && peek() >= '0' && peek() <= '9') ++pos_;
        } else {
            pos_ = start;
            return fail("geçersiz değer");
        }
        if (!at_end() && peek() == '.') {
            ++pos_;
            if (at_end() || peek() < '0' || peek() > '9') return fail("ondalık kısım yarım");
            while (!at_end() && peek() >= '0' && peek() <= '9') ++pos_;
        }
        if (!at_end() && (peek() == 'e' || peek() == 'E')) {
            ++pos_;
            if (!at_end() && (peek() == '+' || peek() == '-')) ++pos_;
            if (at_end() || peek() < '0' || peek() > '9') return fail("üslü kısım yarım");
            while (!at_end() && peek() >= '0' && peek() <= '9') ++pos_;
        }
        if (pos_ - start > kMaxNumberChars) return fail("sayı çok uzun");

        const std::string token(text_.substr(start, pos_ - start));
        out.type = Value::Type::Number;
        out.number = std::strtod(token.c_str(), nullptr);
        if (!std::isfinite(out.number)) return fail("sayı çok büyük");
        return true;
    }

    std::string_view text_;
    std::size_t pos_ = 0;
    int nodes_ = 0;
    std::string* error_ = nullptr;
};

// --- Ağaçtan belge ---

const Value* member(const Value& object, const char* key) {
    for (std::size_t i = 0; i < object.keys.size(); ++i) {
        if (object.keys[i] == key) return &object.items[i];
    }
    return nullptr;
}

struct Reader {
    std::string& error;

    bool fail(const std::string& reason) {
        if (error.empty()) error = "Dosya geçersiz: " + reason + ".";
        return false;
    }

    // Tam sayı alanı: sayı, tam sayı ve [low, high] içinde olmalı (1.5, 1e20, "7" kabul edilmez).
    bool read_int(const Value& object, const char* key, long long low, long long high, int& out,
                  const std::string& where) {
        const Value* v = member(object, key);
        if (v == nullptr) return fail(where + ": '" + key + "' alanı eksik");
        if (v->type != Value::Type::Number || v->number != std::floor(v->number) ||
            v->number < static_cast<double>(low) || v->number > static_cast<double>(high)) {
            return fail(where + ": '" + key + "' geçerli bir tam sayı değil");
        }
        out = static_cast<int>(v->number);
        return true;
    }

    bool read_number(const Value& object, const char* key, double& out, const std::string& where) {
        const Value* v = member(object, key);
        if (v == nullptr) return fail(where + ": '" + key + "' alanı eksik");
        if (v->type != Value::Type::Number) return fail(where + ": '" + key + "' sayı olmalı");
        out = v->number;
        return true;
    }

    // "#rrggbb" (büyük küçük harf serbest). Başka yazım (#fff, renk adı, rgb()) kabul edilmez.
    static bool parse_color(const std::string& text, Color& out) {
        if (text.size() != 7 || text[0] != '#') return false;
        unsigned parts[3] = {};
        for (int i = 0; i < 6; ++i) {
            const char c = text[static_cast<std::size_t>(1 + i)];
            unsigned digit;
            if (c >= '0' && c <= '9') digit = static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') digit = static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') digit = static_cast<unsigned>(c - 'A' + 10);
            else return false;
            parts[i / 2] = parts[i / 2] * 16 + digit;
        }
        out = {static_cast<std::uint8_t>(parts[0]), static_cast<std::uint8_t>(parts[1]),
               static_cast<std::uint8_t>(parts[2])};
        return true;
    }

    bool read_color(const Value& object, const char* key, bool allow_null, std::optional<Color>& out,
                    const std::string& where) {
        const Value* v = member(object, key);
        if (v == nullptr) return fail(where + ": '" + key + "' alanı eksik");
        if (v->type == Value::Type::Null && allow_null) {
            out = std::nullopt;
            return true;
        }
        Color color;
        if (v->type != Value::Type::String || !parse_color(v->text, color)) {
            return fail(where + ": '" + key + "' \"#rrggbb\" biçiminde bir renk olmalı");
        }
        out = color;
        return true;
    }

    // Resim özeti -> depodaki numara (yalnız sürüm 2'de dolu; sürüm 1'de "image" alanı yok sayılır).
    using ImageIds = std::map<std::string, ImageId>;

    // Sürüm 2'nin "images" dizisini depoya "eksik" kayıtlar olarak açar; özet -> numara tablosunu doldurur.
    bool read_images(const Value& list, ImageStore& store, ImageIds& ids) {
        if (list.type != Value::Type::Array) return fail("'images' bir dizi olmalı");
        if (static_cast<int>(list.items.size()) > kMaxImages) return fail("çok fazla resim var");
        for (std::size_t i = 0; i < list.items.size(); ++i) {
            const Value& entry = list.items[i];
            const std::string where = "Resim " + std::to_string(i + 1);
            if (entry.type != Value::Type::Object) return fail(where + " bir nesne olmalı");

            const Value* sha = member(entry, "sha256");
            if (sha == nullptr || sha->type != Value::Type::String) return fail(where + ": 'sha256' metin olmalı");
            const Value* format_value = member(entry, "format");
            if (format_value == nullptr || format_value->type != Value::Type::String) {
                return fail(where + ": 'format' metin olmalı");
            }
            ImageFormat format;
            if (format_value->text == "png") format = ImageFormat::Png;
            else if (format_value->text == "jpeg") format = ImageFormat::Jpeg;
            else if (format_value->text == "webp") format = ImageFormat::WebP;
            else return fail(where + ": 'format' png, jpeg ya da webp olmalı");

            int width = 0;
            int height = 0;
            if (!read_int(entry, "w", 1, kMaxImageSide, width, where) ||
                !read_int(entry, "h", 1, kMaxImageSide, height, where)) {
                return false;
            }
            if (ids.count(sha->text) != 0) return fail(where + ": aynı resim iki kez anılmış");

            std::string reason;
            const auto id = store.add_missing(sha->text, format, width, height, &reason);
            if (!id) return fail(where + ": " + reason);
            ids.emplace(sha->text, *id);
        }
        return true;
    }

    bool read_shape(const Value& v, Shape& s, const std::string& where, const ImageIds* ids) {
        if (v.type != Value::Type::Object) return fail(where + " bir nesne olmalı");
        int kind = 0;
        if (!read_int(v, "id", 1, kMaxId, s.id, where) || !read_int(v, "kind", 0, 2, kind, where) ||
            !read_number(v, "x", s.x, where) || !read_number(v, "y", s.y, where) ||
            !read_number(v, "w", s.w, where) || !read_number(v, "h", s.h, where)) {
            return false;
        }
        s.kind = static_cast<ShapeKind>(kind);

        const Value* text = member(v, "text");
        if (text == nullptr || text->type != Value::Type::String) return fail(where + ": 'text' metin olmalı");
        s.text = text->text;

        std::optional<Color> stroke;
        if (!read_color(v, "fill", true, s.fill, where) || !read_color(v, "stroke", false, stroke, where)) {
            return false;
        }
        s.stroke = *stroke;

        const Value* image = member(v, "image");
        if (ids != nullptr && image != nullptr && image->type != Value::Type::Null) {
            if (image->type != Value::Type::String) return fail(where + ": 'image' bir resim özeti (metin) olmalı");
            const auto found = ids->find(image->text);
            if (found == ids->end()) return fail(where + ": 'image' 'images' listesinde olmayan bir resmi anıyor");
            s.image = found->second;
        }
        return true;
    }

    bool read_arrow(const Value& v, Arrow& a, const std::string& where) {
        if (v.type != Value::Type::Object) return fail(where + " bir nesne olmalı");
        return read_int(v, "id", 1, kMaxId, a.id, where) && read_int(v, "from", 1, kMaxId, a.from, where) &&
               read_int(v, "to", 1, kMaxId, a.to, where);
    }
};

}  // namespace

std::optional<Document> from_json(std::string_view text, std::string* error) {
    auto map = load_map(text, error);
    if (!map) return std::nullopt;
    return std::move(map->doc);
}

std::optional<LoadedMap> load_map(std::string_view text, std::string* error) {
    std::string message;
    const auto fail = [&]() -> std::optional<LoadedMap> {
        if (error != nullptr) *error = message;
        return std::nullopt;
    };

    if (text.size() > kMaxFileBytes) {
        message = "Dosya çok büyük (en çok " + std::to_string(kMaxFileBytes / (1024 * 1024)) + " MB).";
        return fail();
    }

    Value root;
    if (!Parser(text).parse(root, message)) return fail();

    Reader reader{message};
    if (root.type != Value::Type::Object) {
        reader.fail("en üstte bir nesne bekleniyordu");
        return fail();
    }
    const Value* format = member(root, "format");
    if (format == nullptr || format->type != Value::Type::String || format->text != "dipl-harita") {
        reader.fail("bu bir Dipl_Harita dosyası değil ('format' alanı yok ya da farklı)");
        return fail();
    }

    const Value* version = member(root, "version");
    if (version == nullptr || version->type != Value::Type::Number || version->number != std::floor(version->number) ||
        version->number < 1) {
        reader.fail("'version' alanı geçerli bir sürüm numarası değil");
        return fail();
    }
    if (version->number > kFormatVersion) {
        message = "Bu dosya daha yeni bir sürümle kaydedilmiş (sürüm " +
                  std::to_string(static_cast<long long>(std::min(version->number, 1e9))) +
                  "); bu uygulama sürüm " + std::to_string(kFormatVersion) + "'e kadar okur.";
        return fail();
    }

    int next_id = 0;
    if (!reader.read_int(root, "nextId", 1, kMaxId, next_id, "Dosya")) return fail();

    const Value* shapes_value = member(root, "shapes");
    const Value* arrows_value = member(root, "arrows");
    if (shapes_value == nullptr || shapes_value->type != Value::Type::Array) {
        reader.fail("'shapes' bir dizi olmalı");
        return fail();
    }
    if (arrows_value == nullptr || arrows_value->type != Value::Type::Array) {
        reader.fail("'arrows' bir dizi olmalı");
        return fail();
    }
    // Sayıları ayrıştırmadan önce: dev bir diziyi şekil nesnesine çevirmek için belleği boşuna harcama.
    if (static_cast<int>(shapes_value->items.size()) > kMaxShapes ||
        static_cast<int>(arrows_value->items.size()) > kMaxArrows) {
        reader.fail("çok fazla şekil ya da ok var");
        return fail();
    }

    // Sürüm 2: resim listesi önce (şekiller özetle anar). Sürüm 1'de resim yoktur.
    ImageStore store;
    Reader::ImageIds image_ids;
    const bool has_images = version->number >= 2;
    if (has_images) {
        const Value* images_value = member(root, "images");
        if (images_value == nullptr) {
            reader.fail("'images' alanı eksik");
            return fail();
        }
        if (!reader.read_images(*images_value, store, image_ids)) return fail();
    }

    std::vector<Shape> shapes(shapes_value->items.size());
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        if (!reader.read_shape(shapes_value->items[i], shapes[i], "Şekil " + std::to_string(i + 1),
                               has_images ? &image_ids : nullptr)) {
            return fail();
        }
    }
    std::vector<Arrow> arrows(arrows_value->items.size());
    for (std::size_t i = 0; i < arrows.size(); ++i) {
        if (!reader.read_arrow(arrows_value->items[i], arrows[i], "Ok " + std::to_string(i + 1))) return fail();
    }

    auto doc = Document::from_parts(std::move(shapes), std::move(arrows), next_id, &message);
    if (!doc) {
        message = "Dosya geçersiz: " + message;
        return fail();
    }
    return LoadedMap{std::move(*doc), std::move(store)};
}

}  // namespace harita
