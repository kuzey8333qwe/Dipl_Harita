// Dosya biçimi: yazma, okuma, bozuk ve kötü niyetli dosyaya dayanıklılık.
#include <cstdint>
#include <string>

#include "editor.hpp"
#include "mini_test.hpp"
#include "serialize.hpp"

using namespace harita;

namespace {

const char* const kGood =
    R"({"format":"dipl-harita","version":1,"nextId":4,"shapes":[)"
    R"({"id":1,"kind":1,"x":10,"y":20,"w":160,"h":80,"text":"Ana","fill":"#fde68a","stroke":"#333333"},)"
    R"({"id":2,"kind":2,"x":300,"y":20,"w":160,"h":80,"text":"","fill":null,"stroke":"#333333"}],)"
    R"("arrows":[{"id":3,"from":1,"to":2}]})";

bool loads(const std::string& json) { return from_json(json).has_value(); }

std::string error_of(const std::string& json) {
    std::string error;
    CHECK(!from_json(json, &error).has_value());
    CHECK(!error.empty());
    return error;
}

// kGood'da `from` metnini `to` ile değiştirir; bulunamazsa testin kendisi bozuktur.
std::string variant(const std::string& from, const std::string& to) {
    std::string text = kGood;
    const std::size_t at = text.find(from);
    CHECK(at != std::string::npos);
    if (at != std::string::npos) text.replace(at, from.size(), to);
    return text;
}

bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// Sabit tohumlu küçük rastgele sayı üretici: test her çalışmada aynı.
struct Rng {
    std::uint64_t state;
    std::uint32_t next() {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return static_cast<std::uint32_t>(state >> 11);
    }
    std::uint32_t below(std::uint32_t n) { return next() % n; }
};

Editor busy_editor() {
    Editor ed;
    const Id a = *ed.add_shape(ShapeKind::Rectangle, 0.1, -1234.5678901234567, 160, 80);
    const Id b = *ed.add_shape(ShapeKind::Ellipse, 1.0 / 3.0, 1e-7, 123456789012.5, 80.25);
    const Id c = *ed.add_shape(ShapeKind::RoundedRectangle, 1e5, 20, 33.3, 44.4);
    const Id gone = *ed.add_shape(ShapeKind::Rectangle, 5, 5, 10, 10);  // silinecek: kimlikte boşluk kalsın
    ed.set_text(a, "Ana \"fikir\" \\ yol\nikinci satır\tsekme \x01 ş ğ İ 😀 <b>x</b>");
    ed.set_text(b, "");
    ed.set_fill(a, Color{0xFD, 0xE6, 0x8A});
    ed.set_stroke(c, Color{0, 0, 255});
    ed.add_arrow(a, b);
    ed.add_arrow(b, a);
    ed.add_arrow(a, c);
    ed.remove_shape(gone);
    return ed;
}

}  // namespace

TEST(serialize_roundtrip_is_exact) {
    const Editor ed = busy_editor();
    const std::string json = to_json(ed.doc());

    std::string error;
    const auto loaded = from_json(json, &error);
    CHECK(loaded.has_value());
    if (!loaded) return;
    CHECK(*loaded == ed.doc());  // şekiller, oklar, yazılar, renkler, ondalıklar bit bit aynı
    CHECK_EQ(ed.doc().next_id(), loaded->next_id());
    CHECK(to_json(*loaded) == json);  // belirli çıktı: ikinci kayıt birincinin aynısı
}

TEST(serialize_roundtrip_empty_document) {
    const Document empty;
    const auto loaded = from_json(to_json(empty));
    CHECK(loaded.has_value());
    CHECK(loaded && loaded->shape_count() == 0 && loaded->arrow_count() == 0);
}

TEST(serialize_next_id_survives_so_ids_are_never_reused) {
    Editor ed;
    const Id a = *ed.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    ed.remove_shape(a);  // sayaç 2'de kalır
    auto loaded = from_json(to_json(ed.doc()));
    CHECK(loaded.has_value());
    if (!loaded) return;
    CHECK_EQ(2, *loaded->add_shape(ShapeKind::Rectangle, 0, 0, 10, 10));
}

TEST(serialize_format_is_stable) {
    // Biçim değişirse bu test düşer: bilerek değiştiriyorsan kFormatVersion'ı artır, eski dosyaları da oku.
    Editor ed;
    const Id a = *ed.add_shape(ShapeKind::RoundedRectangle, 10, 20.5, 160, 80);
    const Id b = *ed.add_shape(ShapeKind::Ellipse, 300, 20, 120, 80);
    ed.set_text(a, "Ana \"fikir\"");
    ed.set_fill(b, Color{0xBB, 0xF7, 0xD0});
    ed.add_arrow(a, b);
    CHECK(to_json(ed.doc()) ==
          "{\n"
          "  \"format\": \"dipl-harita\",\n"
          "  \"version\": 1,\n"
          "  \"nextId\": 4,\n"
          "  \"shapes\": [\n"
          "    {\"id\": 1, \"kind\": 1, \"x\": 10, \"y\": 20.5, \"w\": 160, \"h\": 80, "
          "\"text\": \"Ana \\\"fikir\\\"\", \"fill\": null, \"stroke\": \"#333333\"},\n"
          "    {\"id\": 2, \"kind\": 2, \"x\": 300, \"y\": 20, \"w\": 120, \"h\": 80, "
          "\"text\": \"\", \"fill\": \"#bbf7d0\", \"stroke\": \"#333333\"}\n"
          "  ],\n"
          "  \"arrows\": [\n"
          "    {\"id\": 3, \"from\": 1, \"to\": 2}\n"
          "  ]\n"
          "}\n");
}

TEST(from_json_accepts_a_good_file_and_harmless_variations) {
    const auto doc = from_json(kGood);
    CHECK(doc.has_value());
    CHECK(doc && doc->shape_count() == 2 && doc->arrow_count() == 1 && doc->next_id() == 4);
    CHECK(doc && doc->find(1)->text == "Ana");
    CHECK(doc && doc->find(1)->fill == std::optional<Color>(Color{0xFD, 0xE6, 0x8A}));
    CHECK(doc && !doc->find(2)->fill.has_value());

    CHECK(loads(std::string(" \n\t\r") + kGood + " \n\r\t "));           // boşluklar serbest
    CHECK(loads(variant("#fde68a", "#FDE68A")));                          // büyük harf renk
    CHECK(loads(variant("\"version\":1,", "\"version\":1,\"extra\":{\"a\":[1,2,{\"b\":null}]},")));  // bilinmeyen alan
    CHECK(loads(variant("\"text\":\"Ana\"", "\"text\":\"\\u00e7 \\ud83d\\ude00 \\/ \\n \\\" \\\\\"")));  // kaçışlar
    CHECK(loads(variant("\"x\":10,", "\"x\":1.0e1,")));                    // üslü gösterim
    CHECK(loads(variant("\"x\":10,", "\"x\":-0,")));
}

TEST(from_json_decodes_escapes_correctly) {
    const auto doc = from_json(variant("\"text\":\"Ana\"", "\"text\":\"\\u00e7\\ud83d\\ude00\\t\\/\""));
    CHECK(doc.has_value());
    if (doc) CHECK(doc->find(1)->text == "ç😀\t/");
}

TEST(from_json_rejects_non_files) {
    for (const char* text : {"", " ", "abc", "{", "}", "[]", "null", "true", "42", "\"x\"", "{}", "{\"a\":1}"}) {
        CHECK(!loads(text));
    }
    CHECK(!loads(std::string(kGood) + " x"));       // dosya sonunda fazlalık
    CHECK(!loads(std::string(kGood) + kGood));
    const std::string good = kGood;
    CHECK(!loads(good.substr(0, good.size() - 1))); // kırpılmış dosya
    CHECK(!loads(good.substr(0, good.size() / 2)));
}

TEST(from_json_checks_format_and_version) {
    CHECK(!loads(variant("\"format\":\"dipl-harita\",", "")));
    CHECK(!loads(variant("dipl-harita", "baska-uygulama")));
    CHECK(!loads(variant("\"format\":\"dipl-harita\"", "\"format\":1")));

    CHECK(!loads(variant("\"version\":1,", "")));
    CHECK(!loads(variant("\"version\":1", "\"version\":0")));
    CHECK(!loads(variant("\"version\":1", "\"version\":-1")));
    CHECK(!loads(variant("\"version\":1", "\"version\":1.5")));
    CHECK(!loads(variant("\"version\":1", "\"version\":\"1\"")));
    CHECK(!loads(variant("\"version\":1", "\"version\":null")));

    // Daha yeni sürüm: yanlış okumak yerine açıkça söyler.
    CHECK(contains(error_of(variant("\"version\":1", "\"version\":2")), "daha yeni"));
    CHECK(contains(error_of(variant("\"version\":1", "\"version\":99999999999")), "daha yeni"));
}

TEST(from_json_requires_every_field) {
    CHECK(!loads(variant("\"nextId\":4,", "")));
    CHECK(!loads(variant("\"shapes\":[", "\"zzz\":[")));
    CHECK(!loads(variant("\"arrows\":[", "\"zzz\":[")));
    for (const char* field : {"\"id\":1,", "\"kind\":1,", "\"x\":10,", "\"y\":20,", "\"w\":160,"}) {
        CHECK(!loads(variant(field, "")));
    }
    CHECK(!loads(variant(",\"h\":80,\"text\":\"Ana\"", ",\"text\":\"Ana\"")));
    CHECK(!loads(variant("\"text\":\"Ana\",", "")));
    CHECK(!loads(variant("\"fill\":\"#fde68a\",", "")));
    CHECK(!loads(variant(",\"stroke\":\"#333333\"},{\"id\":2", "},{\"id\":2")));
    CHECK(!loads(variant("\"from\":1,", "")));
    CHECK(!loads(variant("\"to\":2}", "}")));
}

TEST(from_json_rejects_wrong_types) {
    CHECK(!loads(variant("\"shapes\":[", "\"shapes\":{\"a\":[")));
    CHECK(!loads(variant("\"shapes\":[{\"id\":1", "\"shapes\":[5,{\"id\":1")));
    CHECK(!loads(variant("\"id\":1,\"kind\"", "\"id\":\"1\",\"kind\"")));
    CHECK(!loads(variant("\"id\":1,\"kind\"", "\"id\":1.5,\"kind\"")));
    CHECK(!loads(variant("\"id\":1,\"kind\"", "\"id\":true,\"kind\"")));
    CHECK(!loads(variant("\"kind\":1,", "\"kind\":3,")));
    CHECK(!loads(variant("\"kind\":1,", "\"kind\":-1,")));
    CHECK(!loads(variant("\"kind\":1,", "\"kind\":1.5,")));
    CHECK(!loads(variant("\"x\":10,", "\"x\":\"10\",")));
    CHECK(!loads(variant("\"x\":10,", "\"x\":null,")));
    CHECK(!loads(variant("\"text\":\"Ana\"", "\"text\":null")));
    CHECK(!loads(variant("\"text\":\"Ana\"", "\"text\":5")));
    CHECK(!loads(variant("\"text\":\"Ana\"", "\"text\":[\"Ana\"]")));
    CHECK(!loads(variant("\"stroke\":\"#333333\"},{\"id\":2", "\"stroke\":null},{\"id\":2")));  // çizgi boş olamaz
}

TEST(from_json_rejects_bad_colors) {
    for (const char* color : {"red", "#fff", "#fde68", "#fde68a0", "fde68a", "#gggggg", "#fde68a ", "rgb(1,2,3)", "", "#"}) {
        CHECK(!loads(variant("\"#fde68a\"", std::string("\"") + color + "\"")));
    }
    CHECK(!loads(variant("\"#fde68a\"", "16245898")));
}

TEST(from_json_rejects_bad_numbers) {
    // JSON dilbilgisi dışı sayılar ve sonsuza taşanlar
    for (const char* number : {"01", "+1", ".5", "1.", "1e", "1e+", "--1", "0x10", "NaN", "Infinity", "-Infinity", "1,5", "١٠"}) {
        CHECK(!loads(variant("\"x\":10,", std::string("\"x\":") + number + ",")));
    }
    CHECK(!loads(variant("\"x\":10,", "\"x\":1e999,")));
    CHECK(!loads(variant("\"x\":10,", "\"x\":-1e999,")));
    CHECK(!loads(variant("\"x\":10,", "\"x\":" + std::string(65, '1') + ",")));  // dev sayı
    CHECK(!loads(variant("\"x\":10,", "\"x\":0." + std::string(70, '0') + "1,")));
}

TEST(from_json_rejects_values_outside_limits) {
    CHECK(!loads(variant("\"w\":160,\"h\":80,\"text\":\"Ana\"", "\"w\":0,\"h\":80,\"text\":\"Ana\"")));
    CHECK(!loads(variant("\"w\":160,\"h\":80,\"text\":\"Ana\"", "\"w\":160,\"h\":-5,\"text\":\"Ana\"")));
    CHECK(!loads(variant("\"w\":160,\"h\":80,\"text\":\"Ana\"", "\"w\":1e9,\"h\":80,\"text\":\"Ana\"")));
    CHECK(!loads(variant("\"x\":10,", "\"x\":2000000,")));
    CHECK(!loads(variant("\"y\":20,\"w\":160,\"h\":80,\"text\":\"Ana\"", "\"y\":-2000000,\"w\":160,\"h\":80,\"text\":\"Ana\"")));
    CHECK(loads(variant("\"x\":10,", "\"x\":1000000,")));   // sınırın kendisi geçerli
    CHECK(!loads(variant("\"text\":\"Ana\"", "\"text\":\"" + std::string(kMaxTextBytes + 1, 'a') + "\"")));
    CHECK(loads(variant("\"text\":\"Ana\"", "\"text\":\"" + std::string(kMaxTextBytes, 'a') + "\"")));
}

TEST(from_json_rejects_bad_ids_and_counter) {
    CHECK(!loads(variant("\"id\":1,\"kind\":1", "\"id\":2,\"kind\":1")));       // iki şekil de 2
    CHECK(!loads(variant("\"id\":1,\"kind\":1", "\"id\":0,\"kind\":1")));
    CHECK(!loads(variant("\"id\":1,\"kind\":1", "\"id\":-3,\"kind\":1")));
    CHECK(!loads(variant("\"id\":1,\"kind\":1", "\"id\":2147483648,\"kind\":1")));
    CHECK(!loads(variant("\"id\":3,", "\"id\":1,")));                           // ok ile şekil aynı kimlik
    CHECK(!loads(variant("\"nextId\":4", "\"nextId\":3")));                     // sayaç, kimliklerin gerisinde
    CHECK(!loads(variant("\"nextId\":4", "\"nextId\":0")));
    CHECK(!loads(variant("\"nextId\":4", "\"nextId\":-1")));
    CHECK(!loads(variant("\"nextId\":4", "\"nextId\":1000000001")));
    CHECK(!loads(variant("\"nextId\":4", "\"nextId\":2.5")));
    CHECK(loads(variant("\"nextId\":4", "\"nextId\":1000000000")));
}

TEST(from_json_rejects_bad_arrows) {
    CHECK(!loads(variant("\"from\":1,\"to\":2", "\"from\":1,\"to\":1")));       // kendine
    CHECK(!loads(variant("\"from\":1,\"to\":2", "\"from\":1,\"to\":9")));       // olmayan şekil
    CHECK(!loads(variant("\"from\":1,\"to\":2", "\"from\":9,\"to\":2")));
    CHECK(!loads(variant("\"from\":1,\"to\":2", "\"from\":3,\"to\":2")));       // ok, oka bağlanamaz
    // İkinci ok için sayaç da yükseltilir (yoksa ok "kimlik sayaçtan büyük" diye ayrı bir nedenle düşerdi).
    const auto with_second_arrow = [](const std::string& arrow) {
        std::string text = variant("\"from\":1,\"to\":2}", "\"from\":1,\"to\":2}," + arrow);
        text.replace(text.find("\"nextId\":4"), 10, "\"nextId\":10");
        return text;
    };
    CHECK(!loads(with_second_arrow("{\"id\":9,\"from\":1,\"to\":2}")));          // aynı yönde ikinci ok
    CHECK(loads(with_second_arrow("{\"id\":9,\"from\":2,\"to\":1}")));           // ters yön serbest
    CHECK(!loads(with_second_arrow("{\"id\":3,\"from\":2,\"to\":1}")));          // ok kimliği tekrar
    CHECK(!loads(variant("\"arrows\":[{\"id\":3,\"from\":1,\"to\":2}]", "\"arrows\":[7]")));
}

TEST(from_json_rejects_broken_strings) {
    for (const char* text : {
             "a\nb",                      // ham satır sonu
             "a\tb",                      // ham sekme
             "a\x01z",                    // ham denetim karakteri
             "\xFF",                      // geçersiz UTF-8
             "\xC3",                      // yarım dizi
             "\xC0\x80",                  // NUL'ın kısa yazımı
             "\xED\xA0\x80",              // ham vekil yarısı
             "\xF4\x90\x80\x80",          // U+10FFFF üstü
             "\\ud800",                   // yalnız üst vekil
             "\\udc00",                   // yalnız alt vekil
             "\\ud83d\\u0041",            // üst vekil + vekil olmayan
             "\\ud83dx",
             "\\u0000",                   // NUL
             "\\u12",                     // yarım \u
             "\\u12g4",
             "\\x41",                     // bilinmeyen kaçış
             "\\",                        // sonda tek ters bölü
         }) {
        CHECK(!loads(variant("\"text\":\"Ana\"", std::string("\"text\":\"") + text + "\"")));
    }
    CHECK(!loads(variant("\"text\":\"Ana\"", "\"text\":\"kapanmayan")));
}

// Bilinmeyen alanlar yok sayılır ama okuyucu onları da sıkı okur: bozuk bayt, NUL ya da taşan sayı
// her yerde reddedilir. (Şekil metninde aynı hatayı belge denetimi de yakalar; burada okuyucunun kendi
// korumaları ayrı ayrı sınanır.) Böylece bir koruma kalkarsa test düşer.
TEST(from_json_is_strict_even_in_ignored_fields) {
    const auto extra = [](const std::string& value) {
        return variant("\"version\":1,", "\"version\":1,\"extra\":" + value + ",");
    };
    CHECK(loads(extra("\"düzgün ş 😀\"")));
    CHECK(!loads(extra("\"\xFF\"")));              // ham geçersiz UTF-8
    CHECK(!loads(extra("\"\xC3\"")));
    CHECK(!loads(extra("\"\\u0000\"")));           // NUL kaçışı
    CHECK(!loads(extra("\"\\udc00\"")));           // yalnız alt vekil
    CHECK(!loads(extra("1e999")));                 // sonsuza taşan sayı

    // Hata nedeni de doğru söylenir (koruma başka bir katmana düşmüş olmasın)
    CHECK(contains(error_of(extra("\"\\udc00\"")), "vekil"));
    CHECK(contains(error_of(extra("\"\\u0000\"")), "NUL"));
    CHECK(contains(error_of(extra("1e999")), "büyük"));
    CHECK(contains(error_of(extra("\"\xFF\"")), "UTF-8"));
}

TEST(from_json_rejects_duplicate_keys_and_floods_of_keys) {
    CHECK(!loads(variant("\"version\":1,", "\"version\":1,\"version\":1,")));
    CHECK(!loads(variant("\"id\":1,\"kind\":1", "\"id\":1,\"id\":1,\"kind\":1")));
    std::string many = "\"extra\":{";
    for (int i = 0; i < 70; ++i) many += (i ? ",\"k" : "\"k") + std::to_string(i) + "\":1";
    many += "},";
    CHECK(!loads(variant("\"version\":1,", "\"version\":1," + many)));
}

TEST(from_json_survives_hostile_nesting) {
    // Biçimin ihtiyacı 3 seviye; sınır 16 iç içe dizi. 16 geçer, 17 reddedilir, hiçbiri çökmez.
    const auto nested = [](int levels) {
        return variant("\"version\":1,", "\"version\":1,\"x\":" + std::string(static_cast<std::size_t>(levels), '[') +
                                             std::string(static_cast<std::size_t>(levels), ']') + ",");
    };
    CHECK(loads(nested(10)));
    CHECK(loads(nested(16)));
    CHECK(!loads(nested(17)));
    CHECK(!loads(nested(1000)));
    // Kapanmayan ve çok derin: özyineleme sınırı olmasa yığın taşardı
    CHECK(!loads(std::string(200000, '[')));
    CHECK(!loads(std::string(200000, '{')));
    CHECK(!loads("{\"a\":" + std::string(200000, '[')));
}

TEST(from_json_survives_node_bombs_and_huge_files) {
    // Küçük gibi görünen ama milyonlarca düğüme açılan dizi
    std::string bomb = "[";
    for (int i = 0; i < 300000; ++i) bomb += "1,";
    bomb += "1]";
    CHECK(!loads(variant("\"version\":1,", "\"version\":1,\"x\":" + bomb + ",")));

    // Sınırın bir üstü: ayrıştırmaya hiç başlamadan reddedilir
    CHECK(contains(error_of(std::string(kMaxFileBytes + 1, ' ')), "çok büyük"));
}

TEST(from_json_enforces_shape_and_arrow_counts) {
    const auto many_shapes = [](int count) {
        std::string json = R"({"format":"dipl-harita","version":1,"nextId":)" + std::to_string(count + 1) + R"(,"shapes":[)";
        for (int i = 1; i <= count; ++i) {
            if (i > 1) json += ',';
            json += R"({"id":)" + std::to_string(i) + R"(,"kind":0,"x":0,"y":0,"w":10,"h":10,"text":"","fill":null,"stroke":"#000000"})";
        }
        return json + R"(],"arrows":[]})";
    };
    CHECK(loads(many_shapes(kMaxShapes)));
    CHECK(!loads(many_shapes(kMaxShapes + 1)));
}

TEST(from_json_error_names_the_line) {
    const std::string message = error_of("{\n  \"format\": \"dipl-harita\",\n  \"version\": 1,\n  oops\n}");
    CHECK(contains(message, "satır 4"));
}

TEST(from_json_error_messages_say_which_shape) {
    CHECK(contains(error_of(variant("\"kind\":2,", "\"kind\":9,")), "Şekil 2"));
    CHECK(contains(error_of(variant("\"from\":1,", "")), "Ok 1"));
}

TEST(from_json_works_without_an_error_pointer) {
    CHECK(!from_json("{").has_value());
    CHECK(from_json(kGood).has_value());
}

// Rastgele bozma: geçerli bir dosyayı bayt bayt kemir; hiçbir değişiklik çökertmemeli.
// Bozuk dosya yine geçerli çıkarsa (bazı baytlar zararsız), sonuç belge kendi içinde tutarlı olmalı.
TEST(from_json_survives_random_corruption) {
    const std::string base = to_json(busy_editor().doc());
    Rng rng{0x9E3779B97F4A7C15ull};
    int accepted = 0;
    for (int round = 0; round < 6000; ++round) {
        std::string text = base;
        const int edits = 1 + static_cast<int>(rng.below(4));
        for (int e = 0; e < edits && !text.empty(); ++e) {
            const std::size_t at = rng.below(static_cast<std::uint32_t>(text.size()));
            switch (rng.below(5)) {
                case 0: text[at] = static_cast<char>(rng.below(256)); break;          // bir bayt değiştir
                case 1: text.erase(at, 1 + rng.below(8)); break;                       // sil
                case 2: text.insert(at, 1, static_cast<char>(rng.below(256))); break;  // ekle
                case 3: text.resize(at); break;                                        // kırp
                default: text[at] = "{}[]\",:-.e0\\u"[rng.below(14)]; break;           // yapı karakterleri
            }
        }
        const auto doc = from_json(text);
        if (!doc) continue;
        ++accepted;
        // Kabul edilen belge geçerli olmalı: yeniden yazılıp okunabilir ve aynı kalır.
        const auto again = from_json(to_json(*doc));
        CHECK(again.has_value());
        if (again) CHECK(*again == *doc);
        for (const Shape& s : doc->shapes()) CHECK(is_valid_text(s.text));
    }
    CHECK(accepted >= 0);  // yalnız sayacı kullanır; yüksek ya da düşük olması hata değil
}
