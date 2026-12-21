#include <string>

#include "bridge.hpp"
#include "mini_test.hpp"

namespace {
std::string state() { return hr_state_json(); }
bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}
}  // namespace

TEST(bridge_empty_state) {
    hr_reset();
    CHECK(state() == "{\"shapes\":[]}");
}

TEST(bridge_add_shape_appears_in_state) {
    hr_reset();
    CHECK_EQ(1, hr_add_shape(1, 10, 20.5, 160, 80));
    CHECK(state() ==
          "{\"shapes\":[{\"id\":1,\"kind\":1,\"x\":10,\"y\":20.5,\"w\":160,\"h\":80,"
          "\"text\":\"\",\"fill\":null,\"stroke\":\"#333333\"}]}");
}

TEST(bridge_rejects_bad_kind_and_geometry) {
    hr_reset();
    CHECK_EQ(0, hr_add_shape(-1, 0, 0, 10, 10));
    CHECK_EQ(0, hr_add_shape(3, 0, 0, 10, 10));
    CHECK_EQ(0, hr_add_shape(0, 0, 0, 0, 10));
    CHECK(state() == "{\"shapes\":[]}");
}

TEST(bridge_escapes_text_for_json) {
    hr_reset();
    const int id = hr_add_shape(0, 0, 0, 10, 10);
    CHECK_EQ(1, hr_set_text(id, "a\"b\\c\nd ş <script>"));
    CHECK(contains(state(), "\"text\":\"a\\\"b\\\\c\\u000ad ş <script>\""));
    CHECK_EQ(0, hr_set_text(id, nullptr));
}

TEST(bridge_shape_at_returns_topmost_or_zero) {
    hr_reset();
    hr_add_shape(0, 0, 0, 100, 100);
    const int top = hr_add_shape(0, 50, 50, 100, 100);
    CHECK_EQ(top, hr_shape_at(75, 75));
    CHECK_EQ(1, hr_shape_at(10, 10));
    CHECK_EQ(0, hr_shape_at(500, 500));
}

TEST(bridge_drag_moves_and_cancel_restores) {
    hr_reset();
    const int id = hr_add_shape(0, 0, 0, 10, 10);
    CHECK_EQ(1, hr_begin_gesture());
    CHECK_EQ(1, hr_move_to(id, 30, 40));
    CHECK_EQ(1, hr_cancel_gesture());
    CHECK(contains(state(), "\"x\":0,\"y\":0"));

    hr_begin_gesture();
    hr_move_to(id, 30, 40);
    CHECK_EQ(1, hr_end_gesture());
    CHECK(contains(state(), "\"x\":30,\"y\":40"));
    CHECK_EQ(0, hr_end_gesture());
}
