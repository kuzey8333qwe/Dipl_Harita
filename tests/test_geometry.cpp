#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

#include "document.hpp"
#include "geometry.hpp"
#include "mini_test.hpp"

using namespace harita;

namespace {
constexpr double kEps = 1e-9;

Shape make(ShapeKind kind, double x, double y, double w, double h) {
    Shape s;
    s.kind = kind;
    s.x = x;
    s.y = y;
    s.w = w;
    s.h = h;
    return s;
}
}  // namespace

// --- center_of ---

TEST(center_of_is_middle_of_the_box) {
    Shape s = make(ShapeKind::Rectangle, 10, 20, 100, 50);
    Point c = center_of(s);
    CHECK_NEAR(60.0, c.x, kEps);
    CHECK_NEAR(45.0, c.y, kEps);
}

// --- edge_point: dikdörtgen ---

TEST(rect_edge_point_horizontal_and_vertical) {
    Shape s = make(ShapeKind::Rectangle, 0, 0, 100, 50);  // merkez (50, 25)
    Point right = edge_point(s, {1000, 25});
    CHECK_NEAR(100.0, right.x, kEps);
    CHECK_NEAR(25.0, right.y, kEps);

    Point up = edge_point(s, {50, -1000});
    CHECK_NEAR(50.0, up.x, kEps);
    CHECK_NEAR(0.0, up.y, kEps);

    Point left = edge_point(s, {-500, 25});
    CHECK_NEAR(0.0, left.x, kEps);

    Point down = edge_point(s, {50, 500});
    CHECK_NEAR(50.0, down.x, kEps);
    CHECK_NEAR(50.0, down.y, kEps);
}

TEST(rect_edge_point_diagonal_hits_the_corner) {
    Shape s = make(ShapeKind::Rectangle, 0, 0, 100, 50);
    // merkezden (100, 50) yönü tam köşeye giden yöndür (yarı boyutlar 50 ve 25, oran 2:1)
    Point p = edge_point(s, {150, 75});
    CHECK_NEAR(100.0, p.x, kEps);
    CHECK_NEAR(50.0, p.y, kEps);
}

TEST(rect_edge_point_picks_the_nearer_side) {
    Shape s = make(ShapeKind::Rectangle, 0, 0, 100, 50);
    // dik yönde çok, yatay yönde az gidiyor: üst kenara çarpmalı
    Point p = edge_point(s, {60, -500});
    CHECK_NEAR(0.0, p.y, kEps);
    CHECK(p.x > 50.0 && p.x < 52.0);
}

TEST(edge_point_extends_the_ray_when_target_is_inside) {
    Shape s = make(ShapeKind::Rectangle, 0, 0, 100, 50);
    Point p = edge_point(s, {51, 25});  // merkeze çok yakın bir nokta
    CHECK_NEAR(100.0, p.x, kEps);
    CHECK_NEAR(25.0, p.y, kEps);
}

TEST(edge_point_at_exact_center_returns_center) {
    Shape s = make(ShapeKind::Rectangle, 0, 0, 100, 50);
    Point p = edge_point(s, {50, 25});
    CHECK_NEAR(50.0, p.x, kEps);
    CHECK_NEAR(25.0, p.y, kEps);
}

TEST(edge_point_works_with_negative_coordinates) {
    Shape s = make(ShapeKind::Rectangle, -200, -100, 100, 50);  // merkez (-150, -75)
    Point p = edge_point(s, {0, -75});
    CHECK_NEAR(-100.0, p.x, kEps);
    CHECK_NEAR(-75.0, p.y, kEps);
}

TEST(rounded_rectangle_is_treated_as_rectangle) {
    Shape s = make(ShapeKind::RoundedRectangle, 0, 0, 100, 50);
    Point p = edge_point(s, {1000, 25});
    CHECK_NEAR(100.0, p.x, kEps);
}

// --- edge_point: elips ---

TEST(ellipse_edge_point_on_axes) {
    Shape s = make(ShapeKind::Ellipse, 0, 0, 100, 50);
    Point right = edge_point(s, {1000, 25});
    CHECK_NEAR(100.0, right.x, kEps);
    CHECK_NEAR(25.0, right.y, kEps);
    Point up = edge_point(s, {50, -1000});
    CHECK_NEAR(50.0, up.x, kEps);
    CHECK_NEAR(0.0, up.y, kEps);
}

TEST(ellipse_edge_point_diagonal_is_inside_the_corner) {
    Shape s = make(ShapeKind::Ellipse, 0, 0, 100, 50);
    Point p = edge_point(s, {150, 75});  // dikdörtgende köşe olurdu
    CHECK(p.x < 100.0 && p.y < 50.0);    // elipste köşeye varmadan kenara çarpar
    // kenarda mı? (x/a)^2 + (y/b)^2 = 1
    double u = (p.x - 50) / 50;
    double v = (p.y - 25) / 25;
    CHECK_NEAR(1.0, u * u + v * v, 1e-9);
}

// --- edge_point: rastgele özellik testi ---

namespace {
class Rng {
public:
    explicit Rng(std::uint32_t seed) : state_(seed) {}
    double unit() {  // [0, 1)
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return (state_ % 1000000) / 1000000.0;
    }
    double range(double lo, double hi) { return lo + (hi - lo) * unit(); }

private:
    std::uint32_t state_;
};
}  // namespace

TEST(edge_point_always_lies_on_the_boundary_and_on_the_ray) {
    Rng rng(7);
    for (int i = 0; i < 2000; ++i) {
        ShapeKind kind = (i % 2 == 0) ? ShapeKind::Rectangle : ShapeKind::Ellipse;
        Shape s = make(kind, rng.range(-500, 500), rng.range(-500, 500), rng.range(5, 400),
                       rng.range(5, 400));
        Point toward{rng.range(-1000, 1000), rng.range(-1000, 1000)};
        Point c = center_of(s);
        if (toward.x == c.x && toward.y == c.y) continue;

        Point p = edge_point(s, toward);
        const double a = s.w / 2, b = s.h / 2;

        // 1) Kenarda: elipste (x/a)^2+(y/b)^2 = 1, dikdörtgende max(|x|/a, |y|/b) = 1
        const double u = (p.x - c.x) / a, v = (p.y - c.y) / b;
        if (kind == ShapeKind::Ellipse) {
            CHECK_NEAR(1.0, u * u + v * v, 1e-9);
        } else {
            CHECK_NEAR(1.0, std::max(std::fabs(u), std::fabs(v)), 1e-9);
        }

        // 2) Işının üzerinde ve aynı yönde: çapraz çarpım ~ 0, nokta çarpım > 0
        const double dx = toward.x - c.x, dy = toward.y - c.y;
        const double px = p.x - c.x, py = p.y - c.y;
        const double cross = dx * py - dy * px;
        const double scale = std::hypot(dx, dy) * std::hypot(px, py);
        CHECK_NEAR(0.0, cross / scale, 1e-9);
        CHECK(dx * px + dy * py > 0);
    }
}

// --- contains ---

TEST(rect_contains_inside_edge_and_outside) {
    Shape s = make(ShapeKind::Rectangle, 0, 0, 100, 50);
    CHECK(contains(s, {50, 25}));
    CHECK(contains(s, {0, 0}));      // köşe dahil
    CHECK(contains(s, {100, 50}));   // karşı köşe dahil
    CHECK(!contains(s, {100.01, 25}));
    CHECK(!contains(s, {50, -0.01}));
}

TEST(ellipse_contains_excludes_the_bounding_box_corner) {
    Shape s = make(ShapeKind::Ellipse, 0, 0, 100, 50);
    CHECK(contains(s, {50, 25}));
    CHECK(contains(s, {100, 25}));   // kenar dahil
    CHECK(contains(s, {50, 0}));
    CHECK(!contains(s, {0, 0}));     // kutunun köşesi elipsin dışında
    CHECK(!contains(s, {100, 50}));
}

TEST(contains_is_false_for_nan_point) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    Shape r = make(ShapeKind::Rectangle, 0, 0, 100, 50);
    Shape e = make(ShapeKind::Ellipse, 0, 0, 100, 50);
    CHECK(!contains(r, {nan, 10}));
    CHECK(!contains(r, {10, nan}));
    CHECK(!contains(e, {nan, 10}));
    CHECK(!contains(e, {10, nan}));
}

// --- distance_to_segment ---

TEST(distance_to_segment_perpendicular) {
    Segment seg{{0, 0}, {10, 0}};
    CHECK_NEAR(3.0, distance_to_segment({5, 3}, seg), kEps);
    CHECK_NEAR(0.0, distance_to_segment({5, 0}, seg), kEps);
}

TEST(distance_to_segment_beyond_the_ends_uses_the_endpoint) {
    Segment seg{{0, 0}, {10, 0}};
    CHECK_NEAR(5.0, distance_to_segment({-5, 0}, seg), kEps);
    CHECK_NEAR(5.0, distance_to_segment({15, 0}, seg), kEps);
    CHECK_NEAR(5.0, distance_to_segment({13, 4}, seg), kEps);  // 3-4-5 üçgeni
}

TEST(distance_to_degenerate_segment_is_distance_to_the_point) {
    Segment seg{{2, 2}, {2, 2}};
    CHECK_NEAR(5.0, distance_to_segment({5, 6}, seg), kEps);
}

// --- connection_segment / arrow_segment ---

TEST(connection_segment_between_side_by_side_shapes) {
    Shape a = make(ShapeKind::Rectangle, 0, 0, 100, 50);
    Shape b = make(ShapeKind::Rectangle, 300, 0, 100, 50);
    auto seg = connection_segment(a, b);
    CHECK(seg.has_value());
    CHECK_NEAR(100.0, seg->a.x, kEps);
    CHECK_NEAR(25.0, seg->a.y, kEps);
    CHECK_NEAR(300.0, seg->b.x, kEps);
    CHECK_NEAR(25.0, seg->b.y, kEps);
}

TEST(connection_segment_is_symmetric_when_reversed) {
    Shape a = make(ShapeKind::Rectangle, 0, 0, 100, 50);
    Shape b = make(ShapeKind::Ellipse, 300, 120, 80, 80);
    auto ab = connection_segment(a, b);
    auto ba = connection_segment(b, a);
    CHECK(ab.has_value() && ba.has_value());
    CHECK_NEAR(ab->a.x, ba->b.x, kEps);
    CHECK_NEAR(ab->a.y, ba->b.y, kEps);
    CHECK_NEAR(ab->b.x, ba->a.x, kEps);
    CHECK_NEAR(ab->b.y, ba->a.y, kEps);
}

TEST(connection_segment_has_no_direction_when_centers_coincide) {
    Shape a = make(ShapeKind::Rectangle, 0, 0, 100, 50);
    Shape b = make(ShapeKind::Ellipse, 25, 12.5, 50, 25);  // aynı merkez (50, 25)
    CHECK(!connection_segment(a, b).has_value());
}

TEST(arrow_follows_a_moved_shape) {
    Document doc;
    Id a = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    Id b = *doc.add_shape(ShapeKind::Rectangle, 300, 0, 100, 50);
    Id arrow = *doc.add_arrow(a, b);

    doc.move_to(b, 300, 200);  // b'nin merkezi (350, 225), a'nın (50, 25)
    auto seg = doc.arrow_segment(arrow);
    CHECK(seg.has_value());
    // Yön (300, 200): a'nın yarı boyutları (50, 25) → önce üst/alt kenara çarpar (t = 0.125)
    CHECK_NEAR(87.5, seg->a.x, kEps);
    CHECK_NEAR(50.0, seg->a.y, kEps);
    CHECK_NEAR(312.5, seg->b.x, kEps);
    CHECK_NEAR(200.0, seg->b.y, kEps);
}

TEST(arrow_segment_is_nullopt_for_unknown_arrow) {
    Document doc;
    CHECK(!doc.arrow_segment(1).has_value());
    CHECK(!doc.arrow_segment(kNoId).has_value());
}
