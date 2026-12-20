#include <limits>
#include <vector>

#include "document.hpp"
#include "mini_test.hpp"

using namespace harita;

namespace {
// Yan yana iki dikdörtgen ve aralarında ok: ok doğrusu (100, 25) → (300, 25).
struct Scene {
    Document doc;
    Id a = kNoId;
    Id b = kNoId;
    Id arrow = kNoId;
    Scene() {
        a = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
        b = *doc.add_shape(ShapeKind::Rectangle, 300, 0, 100, 50);
        arrow = *doc.add_arrow(a, b);
    }
};
}  // namespace

// --- şekiller ---

TEST(hit_on_empty_document_is_none) {
    Document doc;
    CHECK(doc.hit_test({10, 10}, 5).kind == HitKind::None);
}

TEST(hit_inside_shape_returns_shape) {
    Scene s;
    Hit h = s.doc.hit_test({50, 25}, 5);
    CHECK(h.kind == HitKind::Shape);
    CHECK_EQ(s.a, h.id);
    CHECK_EQ(s.b, s.doc.hit_test({350, 25}, 5).id);
}

TEST(hit_outside_everything_is_none) {
    Scene s;
    Hit h = s.doc.hit_test({200, 200}, 5);
    CHECK(h.kind == HitKind::None);
    CHECK_EQ(kNoId, h.id);
}

TEST(hit_picks_the_topmost_of_overlapping_shapes) {
    Document doc;
    Id below = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 100);
    Id above = *doc.add_shape(ShapeKind::Rectangle, 50, 50, 100, 100);
    CHECK_EQ(above, doc.hit_test({75, 75}, 5).id);  // ikisinin de içinde
    CHECK_EQ(below, doc.hit_test({10, 10}, 5).id);  // yalnız alttakinin içinde
    doc.remove_shape(above);
    CHECK_EQ(below, doc.hit_test({75, 75}, 5).id);
}

TEST(hit_respects_ellipse_shape) {
    Document doc;
    doc.add_shape(ShapeKind::Ellipse, 0, 0, 100, 50);
    CHECK(doc.hit_test({50, 25}, 5).kind == HitKind::Shape);
    CHECK(doc.hit_test({2, 2}, 0).kind == HitKind::None);  // kutunun köşesi elipsin dışında
}

// --- oklar ---

TEST(hit_on_the_arrow_line_returns_arrow) {
    Scene s;
    Hit h = s.doc.hit_test({200, 25}, 5);
    CHECK(h.kind == HitKind::Arrow);
    CHECK_EQ(s.arrow, h.id);
}

TEST(hit_arrow_tolerance_is_inclusive_and_respected) {
    Scene s;
    CHECK(s.doc.hit_test({200, 30}, 5).kind == HitKind::Arrow);   // tam sınırda
    CHECK(s.doc.hit_test({200, 31}, 5).kind == HitKind::None);    // biraz dışarıda
    CHECK(s.doc.hit_test({200, 31}, 6).kind == HitKind::Arrow);   // tolerans büyüyünce yakalanır
}

TEST(shape_wins_over_arrow_at_the_endpoint) {
    Scene s;
    // (100, 25) hem a'nın kenarında hem okun başında: şekil önce gelir
    Hit h = s.doc.hit_test({100, 25}, 10);
    CHECK(h.kind == HitKind::Shape);
    CHECK_EQ(s.a, h.id);
}

TEST(hit_picks_the_nearest_arrow) {
    Document doc;
    Id a = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    Id b = *doc.add_shape(ShapeKind::Rectangle, 300, 0, 100, 50);
    Id c = *doc.add_shape(ShapeKind::Rectangle, 0, 100, 100, 50);
    Id d = *doc.add_shape(ShapeKind::Rectangle, 300, 100, 100, 50);
    Id upper = *doc.add_arrow(a, b);  // y = 25
    Id lower = *doc.add_arrow(c, d);  // y = 125
    CHECK_EQ(upper, doc.hit_test({200, 70}, 100).id);  // 45 ve 55 uzaklıkta
    CHECK_EQ(lower, doc.hit_test({200, 90}, 100).id);  // 65 ve 35
}

TEST(hit_tie_goes_to_the_later_arrow) {
    Scene s;
    Id back = *s.doc.add_arrow(s.b, s.a);  // aynı doğru, ters yön, sonradan eklendi
    CHECK_EQ(back, s.doc.hit_test({200, 25}, 5).id);
}

TEST(negative_and_nan_tolerance_count_as_zero) {
    Scene s;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK(s.doc.hit_test({200, 25}, -10).kind == HitKind::Arrow);  // tam üstünde: 0 uzaklık
    CHECK(s.doc.hit_test({200, 26}, -10).kind == HitKind::None);
    CHECK(s.doc.hit_test({200, 25}, nan).kind == HitKind::Arrow);
    CHECK(s.doc.hit_test({200, 26}, nan).kind == HitKind::None);
}

TEST(nan_point_hits_nothing) {
    Scene s;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK(s.doc.hit_test({nan, 25}, 1000).kind == HitKind::None);
    CHECK(s.doc.hit_test({200, nan}, 1000).kind == HitKind::None);
}

TEST(arrow_hit_follows_moved_shape) {
    Scene s;
    CHECK(s.doc.hit_test({200, 25}, 5).kind == HitKind::Arrow);
    s.doc.move_to(s.b, 300, 200);  // ok artık eğik: eski doğru boşta kalır
    CHECK(s.doc.hit_test({200, 25}, 5).kind == HitKind::None);
    // yeni doğrunun ortası: (87.5, 50) ile (312.5, 200) arasında → (200, 125)
    CHECK(s.doc.hit_test({200, 125}, 5).kind == HitKind::Arrow);
}

TEST(removed_arrow_cannot_be_hit) {
    Scene s;
    s.doc.remove_arrow(s.arrow);
    CHECK(s.doc.hit_test({200, 25}, 5).kind == HitKind::None);
}

TEST(arrow_between_shapes_with_same_center_is_skipped_safely) {
    Document doc;
    Id a = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    Id b = *doc.add_shape(ShapeKind::Ellipse, 25, 12.5, 50, 25);  // aynı merkez
    doc.add_arrow(a, b);
    CHECK(doc.hit_test({500, 500}, 10).kind == HitKind::None);  // çökmez, yön yok
    CHECK(doc.hit_test({50, 25}, 10).kind == HitKind::Shape);
}

TEST(hit_test_works_at_the_arrow_limit) {
    Document doc;
    std::vector<Id> ids;
    for (int i = 0; i < 142; ++i) {
        ids.push_back(*doc.add_shape(ShapeKind::Rectangle, i * 150.0, 0, 100, 50));
    }
    for (std::size_t i = 0; i < ids.size() && doc.arrow_count() < kMaxArrows; ++i) {
        for (std::size_t j = 0; j < ids.size() && doc.arrow_count() < kMaxArrows; ++j) {
            if (i != j) doc.add_arrow(ids[i], ids[j]);
        }
    }
    CHECK_EQ(kMaxArrows, doc.arrow_count());
    CHECK(doc.hit_test({-5000, -5000}, 3).kind == HitKind::None);
    CHECK(doc.hit_test({50, 25}, 3).kind == HitKind::Shape);
}
