#include <limits>

#include "document.hpp"
#include "mini_test.hpp"

using namespace harita;

TEST(new_document_is_empty) {
    Document doc;
    CHECK_EQ(0, doc.shape_count());
    CHECK(doc.shapes().empty());
}

TEST(add_shape_returns_id_starting_at_one) {
    Document doc;
    auto id = doc.add_shape(ShapeKind::Rectangle, 10, 20, 160, 80);
    CHECK(id.has_value());
    CHECK_EQ(1, *id);
    CHECK_EQ(1, doc.shape_count());
}

TEST(ids_increase_and_are_unique) {
    Document doc;
    auto a = doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    auto b = doc.add_shape(ShapeKind::Ellipse, 0, 0, 100, 50);
    auto c = doc.add_shape(ShapeKind::RoundedRectangle, 0, 0, 100, 50);
    CHECK_EQ(1, *a);
    CHECK_EQ(2, *b);
    CHECK_EQ(3, *c);
}

TEST(added_shape_keeps_given_values) {
    Document doc;
    auto id = doc.add_shape(ShapeKind::Ellipse, -30.5, 44.25, 120, 60);
    const Shape* s = doc.find(*id);
    CHECK(s != nullptr);
    CHECK_EQ(ShapeKind::Ellipse, s->kind);
    CHECK_EQ(-30.5, s->x);
    CHECK_EQ(44.25, s->y);
    CHECK_EQ(120.0, s->w);
    CHECK_EQ(60.0, s->h);
    CHECK(s->text.empty());
    CHECK(!s->fill.has_value());
}

TEST(find_returns_null_for_unknown_id) {
    Document doc;
    doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    CHECK(doc.find(999) == nullptr);
    CHECK(doc.find(kNoId) == nullptr);
    CHECK(doc.find(-1) == nullptr);
}

TEST(add_shape_rejects_invalid_geometry_and_changes_nothing) {
    Document doc;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK(!doc.add_shape(ShapeKind::Rectangle, nan, 0, 100, 50).has_value());
    CHECK(!doc.add_shape(ShapeKind::Rectangle, 0, 0, 0, 50).has_value());
    CHECK(!doc.add_shape(ShapeKind::Rectangle, 2e6, 0, 100, 50).has_value());
    CHECK_EQ(0, doc.shape_count());
}

TEST(rejected_add_does_not_consume_an_id) {
    Document doc;
    doc.add_shape(ShapeKind::Rectangle, 0, 0, 0, 0);  // geçersiz
    auto id = doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    CHECK_EQ(1, *id);
}

TEST(shapes_keep_creation_order) {
    Document doc;
    doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    doc.add_shape(ShapeKind::Ellipse, 0, 0, 100, 50);
    CHECK_EQ(1, doc.shapes()[0].id);
    CHECK_EQ(2, doc.shapes()[1].id);
}

TEST(shape_limit_is_enforced) {
    Document doc;
    for (int i = 0; i < kMaxShapes; ++i) {
        CHECK(doc.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10).has_value());
    }
    CHECK_EQ(kMaxShapes, doc.shape_count());
    CHECK(!doc.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10).has_value());
    CHECK_EQ(kMaxShapes, doc.shape_count());
}
