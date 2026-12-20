#include <cmath>
#include <limits>
#include <string>

#include "mini_test.hpp"
#include "shape.hpp"

using namespace harita;

TEST(shape_defaults) {
    Shape s;
    CHECK_EQ(kNoId, s.id);
    CHECK_EQ(ShapeKind::Rectangle, s.kind);
    CHECK_EQ(160.0, s.w);
    CHECK_EQ(80.0, s.h);
    CHECK(s.text.empty());
    CHECK(!s.fill.has_value());  // varsayılan: içi boş
}

TEST(color_equality) {
    CHECK((Color{1, 2, 3} == Color{1, 2, 3}));
    CHECK((Color{1, 2, 3} != Color{1, 2, 4}));
}

TEST(geometry_accepts_normal_values) {
    CHECK(is_valid_geometry(0, 0, 160, 80));
    CHECK(is_valid_geometry(-250.5, 300.25, 10, 10));
}

TEST(geometry_accepts_boundaries) {
    CHECK(is_valid_geometry(kMaxCoord, -kMaxCoord, kMinSize, kMaxSize));
}

TEST(geometry_rejects_out_of_range_position) {
    CHECK(!is_valid_geometry(kMaxCoord + 1, 0, 100, 100));
    CHECK(!is_valid_geometry(0, -kMaxCoord - 1, 100, 100));
}

TEST(geometry_rejects_bad_sizes) {
    CHECK(!is_valid_geometry(0, 0, 0, 100));
    CHECK(!is_valid_geometry(0, 0, 100, 0));
    CHECK(!is_valid_geometry(0, 0, -5, 100));
    CHECK(!is_valid_geometry(0, 0, kMinSize - 0.5, 100));
    CHECK(!is_valid_geometry(0, 0, kMaxSize + 1, 100));
}

TEST(geometry_rejects_nan_and_infinity) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    CHECK(!is_valid_geometry(nan, 0, 100, 100));
    CHECK(!is_valid_geometry(0, nan, 100, 100));
    CHECK(!is_valid_geometry(0, 0, nan, 100));
    CHECK(!is_valid_geometry(0, 0, 100, nan));
    CHECK(!is_valid_geometry(inf, 0, 100, 100));
    CHECK(!is_valid_geometry(0, -inf, 100, 100));
    CHECK(!is_valid_geometry(0, 0, inf, 100));
}

TEST(text_limit_is_in_bytes) {
    CHECK(is_valid_text(""));
    CHECK(is_valid_text(std::string(kMaxTextBytes, 'a')));
    CHECK(!is_valid_text(std::string(kMaxTextBytes + 1, 'a')));
    // "ş" UTF-8'de 2 bayttır: sınır karakter sayısıyla değil bayt sayısıyla ölçülür
    std::string two_byte;
    for (std::size_t i = 0; i < kMaxTextBytes / 2 + 1; ++i) two_byte += "\xC5\x9F";
    CHECK(!is_valid_text(two_byte));
}
