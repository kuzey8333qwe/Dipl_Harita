// Dosyadan gelen parçaların denetimi (Document::from_parts) ve UTF-8 doğrulaması.
#include <string>
#include <vector>

#include "document.hpp"
#include "editor.hpp"
#include "mini_test.hpp"

using namespace harita;

namespace {
Shape shape(Id id, double x = 0) {
    Shape s;
    s.id = id;
    s.x = x;
    return s;
}
Arrow arrow(Id id, Id from, Id to) {
    Arrow a;
    a.id = id;
    a.from = from;
    a.to = to;
    return a;
}
}  // namespace

// --- UTF-8 ---

TEST(utf8_accepts_valid_text) {
    CHECK(is_valid_utf8(""));
    CHECK(is_valid_utf8("abc"));
    CHECK(is_valid_utf8("Zihin haritası: şeker ğ İ"));
    CHECK(is_valid_utf8("\xE2\x82\xAC"));          // € (3 bayt)
    CHECK(is_valid_utf8("\xF0\x9F\x98\x80"));      // 😀 (4 bayt)
    CHECK(is_valid_utf8("\xF4\x8F\xBF\xBF"));      // U+10FFFF: en büyük geçerli
    CHECK(is_valid_utf8("\xED\x9F\xBF"));          // U+D7FF: vekillerden hemen önce
    CHECK(is_valid_utf8("\xEE\x80\x80"));          // U+E000: vekillerden hemen sonra
}

TEST(utf8_rejects_broken_sequences) {
    CHECK(!is_valid_utf8("\x80"));                 // başta devam baytı
    CHECK(!is_valid_utf8("\xBF"));
    CHECK(!is_valid_utf8("\xC3"));                 // yarım 2 baytlık
    CHECK(!is_valid_utf8("\xE2\x82"));             // yarım 3 baytlık
    CHECK(!is_valid_utf8("\xF0\x9F\x98"));         // yarım 4 baytlık
    CHECK(!is_valid_utf8("\xC3\x28"));             // devam baytı yerine '('
    CHECK(!is_valid_utf8("\xE2\x28\xA1"));
    CHECK(!is_valid_utf8("a\xFFz"));               // 0xFF hiçbir zaman geçerli değil
    CHECK(!is_valid_utf8("\xF8\x88\x80\x80\x80")); // 5 baytlık eski biçim
}

TEST(utf8_rejects_overlong_surrogate_and_too_big) {
    CHECK(!is_valid_utf8("\xC0\x80"));             // NUL'ın kısa yazımı (güvenlik süzgeçlerini atlatır)
    CHECK(!is_valid_utf8("\xC1\xBF"));
    CHECK(!is_valid_utf8("\xE0\x80\x80"));         // 3 baytla yazılmış NUL
    CHECK(!is_valid_utf8("\xE0\x9F\xBF"));         // U+07FF 3 baytla (kısa)
    CHECK(!is_valid_utf8("\xF0\x80\x80\x80"));
    CHECK(!is_valid_utf8("\xF0\x8F\xBF\xBF"));     // U+FFFF 4 baytla (kısa)
    CHECK(!is_valid_utf8("\xED\xA0\x80"));         // U+D800: vekil yarısı
    CHECK(!is_valid_utf8("\xED\xBF\xBF"));         // U+DFFF
    CHECK(!is_valid_utf8("\xF4\x90\x80\x80"));     // U+110000: sınırın bir üstü
    CHECK(!is_valid_utf8("\xF5\x80\x80\x80"));
}

TEST(text_rejects_nul_and_bad_utf8_through_document) {
    Document doc;
    const Id id = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    CHECK(doc.set_text(id, "ğ"));
    CHECK(!doc.set_text(id, std::string("a\0b", 3)));  // NUL
    CHECK(!doc.set_text(id, "\xC3"));
    CHECK(!doc.set_text(id, "\xED\xA0\x80"));
    CHECK(doc.find(id)->text == "ğ");  // reddedilen metin belgeyi değiştirmedi
}

// --- from_parts ---

TEST(from_parts_builds_a_valid_document) {
    std::string error;
    auto doc = Document::from_parts({shape(1), shape(2, 300)}, {arrow(3, 1, 2)}, 4, &error);
    CHECK(doc.has_value());
    CHECK_EQ(2, doc->shape_count());
    CHECK_EQ(1, doc->arrow_count());
    CHECK_EQ(4, doc->next_id());
    CHECK(doc->arrow_segment(3).has_value());
    // Yeni kimlik sayaçtan devam eder: yüklenen kimliklerle çakışmaz.
    Document loaded = *doc;
    CHECK_EQ(4, *loaded.add_shape(ShapeKind::Ellipse, 0, 0, 10, 10));
}

TEST(from_parts_accepts_empty_document_and_gaps_in_ids) {
    CHECK(Document::from_parts({}, {}, 1).has_value());
    CHECK(Document::from_parts({shape(7)}, {}, 100).has_value());  // silinmiş kimlikler boşluk bırakır
}

TEST(from_parts_rejects_bad_counter) {
    CHECK(!Document::from_parts({}, {}, 0).has_value());
    CHECK(!Document::from_parts({}, {}, -5).has_value());
    CHECK(!Document::from_parts({}, {}, kMaxId + 1).has_value());
    CHECK(Document::from_parts({}, {}, kMaxId).has_value());
    CHECK(!Document::from_parts({shape(5)}, {}, 5).has_value());  // kimlik sayaca eşit ya da büyük
    CHECK(!Document::from_parts({shape(6)}, {}, 5).has_value());
}

TEST(from_parts_rejects_bad_or_duplicate_ids) {
    CHECK(!Document::from_parts({shape(0)}, {}, 10).has_value());
    CHECK(!Document::from_parts({shape(-1)}, {}, 10).has_value());
    CHECK(!Document::from_parts({shape(1), shape(1, 200)}, {}, 10).has_value());
    // Şekil ile ok aynı kimliği paylaşamaz
    CHECK(!Document::from_parts({shape(1), shape(2, 300)}, {arrow(2, 1, 2)}, 10).has_value());
    CHECK(!Document::from_parts({shape(1), shape(2, 300)}, {arrow(3, 1, 2), arrow(3, 2, 1)}, 10).has_value());
}

TEST(from_parts_rejects_bad_shapes) {
    Shape bad_kind = shape(1);
    bad_kind.kind = static_cast<ShapeKind>(7);
    CHECK(!Document::from_parts({bad_kind}, {}, 5).has_value());

    Shape too_small = shape(1);
    too_small.w = 0;
    CHECK(!Document::from_parts({too_small}, {}, 5).has_value());

    Shape off_map = shape(1);
    off_map.x = kMaxCoord * 2;
    CHECK(!Document::from_parts({off_map}, {}, 5).has_value());

    Shape bad_text = shape(1);
    bad_text.text = "\xFF";
    CHECK(!Document::from_parts({bad_text}, {}, 5).has_value());
}

TEST(from_parts_rejects_bad_arrows) {
    const std::vector<Shape> two = {shape(1), shape(2, 300)};
    CHECK(!Document::from_parts(two, {arrow(3, 1, 1)}, 10).has_value());                 // kendine
    CHECK(!Document::from_parts(two, {arrow(3, 1, 9)}, 10).has_value());                 // olmayan uç
    CHECK(!Document::from_parts(two, {arrow(3, 9, 1)}, 10).has_value());
    CHECK(!Document::from_parts(two, {arrow(3, 1, 2), arrow(4, 1, 2)}, 10).has_value()); // aynı yönde iki
    CHECK(Document::from_parts(two, {arrow(3, 1, 2), arrow(4, 2, 1)}, 10).has_value());  // ters yön serbest
    CHECK(!Document::from_parts(two, {arrow(0, 1, 2)}, 10).has_value());
}

TEST(from_parts_enforces_count_limits) {
    std::vector<Shape> many;
    for (int i = 1; i <= kMaxShapes; ++i) many.push_back(shape(i));
    CHECK(Document::from_parts(many, {}, kMaxShapes + 1).has_value());
    many.push_back(shape(kMaxShapes + 1));
    CHECK(!Document::from_parts(many, {}, kMaxShapes + 2).has_value());
}

TEST(from_parts_reports_a_reason) {
    std::string error;
    CHECK(!Document::from_parts({shape(1), shape(1)}, {}, 5, &error).has_value());
    CHECK(!error.empty());
}

TEST(editor_starts_from_a_loaded_document_with_empty_history) {
    auto doc = Document::from_parts({shape(1)}, {}, 2);
    Editor ed(*doc);
    CHECK_EQ(1, ed.doc().shape_count());
    CHECK(!ed.can_undo());
    CHECK(ed.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10).has_value());
    CHECK(ed.undo());
    CHECK_EQ(1, ed.doc().shape_count());
    CHECK(!ed.can_undo());  // yüklenmeden öncesine dönülmez
}
