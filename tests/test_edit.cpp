#include <limits>
#include <string>

#include "document.hpp"
#include "mini_test.hpp"

using namespace harita;

namespace {
Id add(Document& doc, ShapeKind kind = ShapeKind::Rectangle) {
    return *doc.add_shape(kind, 10, 20, 160, 80);
}
}  // namespace

// --- remove_shape ---

TEST(remove_shape_removes_it) {
    Document doc;
    Id a = add(doc);
    CHECK(doc.remove_shape(a));
    CHECK_EQ(0, doc.shape_count());
    CHECK(doc.find(a) == nullptr);
}

TEST(remove_unknown_shape_returns_false) {
    Document doc;
    add(doc);
    CHECK(!doc.remove_shape(999));
    CHECK(!doc.remove_shape(kNoId));
    CHECK_EQ(1, doc.shape_count());
}

TEST(remove_keeps_order_of_the_rest) {
    Document doc;
    Id a = add(doc);
    Id b = add(doc);
    Id c = add(doc);
    doc.remove_shape(b);
    CHECK_EQ(2, doc.shape_count());
    CHECK_EQ(a, doc.shapes()[0].id);
    CHECK_EQ(c, doc.shapes()[1].id);
}

TEST(removed_ids_are_never_reused) {
    Document doc;
    Id a = add(doc);
    doc.remove_shape(a);
    Id b = add(doc);
    CHECK(b != a);
    CHECK_EQ(2, b);
}

TEST(removing_twice_fails_the_second_time) {
    Document doc;
    Id a = add(doc);
    CHECK(doc.remove_shape(a));
    CHECK(!doc.remove_shape(a));
}

// --- move_to ---

TEST(move_to_changes_position_only) {
    Document doc;
    Id a = add(doc);
    CHECK(doc.move_to(a, -50, 300.5));
    const Shape* s = doc.find(a);
    CHECK_EQ(-50.0, s->x);
    CHECK_EQ(300.5, s->y);
    CHECK_EQ(160.0, s->w);
    CHECK_EQ(80.0, s->h);
}

TEST(move_to_rejects_bad_values_and_keeps_old_position) {
    Document doc;
    Id a = add(doc);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK(!doc.move_to(a, nan, 0));
    CHECK(!doc.move_to(a, 0, 5e6));
    CHECK(!doc.move_to(999, 0, 0));
    CHECK_EQ(10.0, doc.find(a)->x);
    CHECK_EQ(20.0, doc.find(a)->y);
}

// --- resize ---

TEST(resize_changes_size_and_keeps_corner) {
    Document doc;
    Id a = add(doc);
    CHECK(doc.resize(a, 300, 40));
    const Shape* s = doc.find(a);
    CHECK_EQ(300.0, s->w);
    CHECK_EQ(40.0, s->h);
    CHECK_EQ(10.0, s->x);
    CHECK_EQ(20.0, s->y);
}

TEST(resize_rejects_zero_negative_and_nan) {
    Document doc;
    Id a = add(doc);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK(!doc.resize(a, 0, 50));
    CHECK(!doc.resize(a, 50, -1));
    CHECK(!doc.resize(a, nan, 50));
    CHECK(!doc.resize(999, 50, 50));
    CHECK_EQ(160.0, doc.find(a)->w);
    CHECK_EQ(80.0, doc.find(a)->h);
}

// --- set_text ---

TEST(set_text_stores_utf8) {
    Document doc;
    Id a = add(doc);
    CHECK(doc.set_text(a, "Zihin haritası: şeker, ğ, İ"));
    CHECK(doc.find(a)->text == "Zihin haritası: şeker, ğ, İ");
}

TEST(set_text_rejects_too_long_and_keeps_old_text) {
    Document doc;
    Id a = add(doc);
    doc.set_text(a, "eski");
    CHECK(!doc.set_text(a, std::string(kMaxTextBytes + 1, 'x')));
    CHECK(doc.find(a)->text == "eski");
    CHECK(!doc.set_text(999, "x"));
}

TEST(set_text_allows_empty_to_clear) {
    Document doc;
    Id a = add(doc);
    doc.set_text(a, "dolu");
    CHECK(doc.set_text(a, ""));
    CHECK(doc.find(a)->text.empty());
}

// --- stil ---

TEST(set_fill_and_clear_fill) {
    Document doc;
    Id a = add(doc);
    CHECK(doc.set_fill(a, Color{255, 200, 0}));
    CHECK(doc.find(a)->fill.has_value());
    CHECK((*doc.find(a)->fill == Color{255, 200, 0}));
    CHECK(doc.set_fill(a, std::nullopt));
    CHECK(!doc.find(a)->fill.has_value());
}

TEST(set_stroke_and_kind) {
    Document doc;
    Id a = add(doc);
    CHECK(doc.set_stroke(a, Color{10, 20, 30}));
    CHECK((doc.find(a)->stroke == Color{10, 20, 30}));
    CHECK(doc.set_kind(a, ShapeKind::Ellipse));
    CHECK_EQ(ShapeKind::Ellipse, doc.find(a)->kind);
}

TEST(style_setters_reject_unknown_id) {
    Document doc;
    CHECK(!doc.set_fill(1, Color{1, 2, 3}));
    CHECK(!doc.set_stroke(1, Color{1, 2, 3}));
    CHECK(!doc.set_kind(1, ShapeKind::Ellipse));
}

TEST(changing_one_shape_does_not_touch_the_others) {
    Document doc;
    Id a = add(doc);
    Id b = add(doc);
    doc.move_to(a, 500, 500);
    doc.set_text(a, "yalnız a");
    doc.set_fill(a, Color{1, 1, 1});
    CHECK_EQ(10.0, doc.find(b)->x);
    CHECK(doc.find(b)->text.empty());
    CHECK(!doc.find(b)->fill.has_value());
}
