#include <string>

#include "bridge.hpp"
#include "mini_test.hpp"

namespace {
const char* const kEmpty = "{\"shapes\":[],\"arrows\":[],\"canUndo\":false,\"canRedo\":false}";
std::string state() { return hr_state_json(); }
bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}
}  // namespace

TEST(bridge_empty_state) {
    hr_reset();
    CHECK(state() == kEmpty);
}

TEST(bridge_add_shape_appears_in_state) {
    hr_reset();
    CHECK_EQ(1, hr_add_shape(1, 10, 20.5, 160, 80));
    CHECK(state() ==
          "{\"shapes\":[{\"id\":1,\"kind\":1,\"x\":10,\"y\":20.5,\"w\":160,\"h\":80,"
          "\"text\":\"\",\"fill\":null,\"stroke\":\"#333333\"}],"
          "\"arrows\":[],\"canUndo\":true,\"canRedo\":false}");
}

TEST(bridge_rejects_bad_kind_and_geometry) {
    hr_reset();
    CHECK_EQ(0, hr_add_shape(-1, 0, 0, 10, 10));
    CHECK_EQ(0, hr_add_shape(3, 0, 0, 10, 10));
    CHECK_EQ(0, hr_add_shape(0, 0, 0, 0, 10));
    CHECK(state() == kEmpty);
}

TEST(bridge_arrow_appears_with_line_from_edge_to_edge) {
    hr_reset();
    const int a = hr_add_shape(0, 0, 0, 100, 100);
    const int b = hr_add_shape(0, 300, 0, 100, 100);
    const int arrow = hr_add_arrow(a, b);
    CHECK_EQ(3, arrow);
    CHECK(contains(state(), "\"arrows\":[{\"id\":3,\"from\":1,\"to\":2,\"line\":[100,50,300,50]}]"));
    CHECK_EQ(0, hr_add_arrow(a, b));  // aynı yönde ikinci ok yok
    CHECK_EQ(0, hr_add_arrow(a, a));
    CHECK_EQ(0, hr_add_arrow(a, 99));
}

TEST(bridge_arrow_line_is_null_when_centers_coincide) {
    hr_reset();
    const int a = hr_add_shape(0, 0, 0, 100, 100);
    const int b = hr_add_shape(0, 0, 0, 100, 100);
    hr_add_arrow(a, b);
    CHECK(contains(state(), "\"line\":null"));
}

TEST(bridge_hit_finds_shapes_before_arrows) {
    hr_reset();
    const int a = hr_add_shape(0, 0, 0, 100, 100);
    const int b = hr_add_shape(0, 300, 0, 100, 100);
    const int arrow = hr_add_arrow(a, b);
    CHECK_EQ(arrow, hr_hit(200, 55, 8));
    CHECK_EQ(0, hr_hit(200, 70, 8));
    CHECK_EQ(a, hr_hit(100, 50, 8));  // okun ucu şeklin kenarında: şekil kazanır
    CHECK_EQ(0, hr_shape_at(200, 50));
}

TEST(bridge_remove_handles_shapes_and_arrows) {
    hr_reset();
    const int a = hr_add_shape(0, 0, 0, 100, 100);
    const int b = hr_add_shape(0, 300, 0, 100, 100);
    const int arrow = hr_add_arrow(a, b);
    CHECK_EQ(1, hr_remove(arrow));
    CHECK(contains(state(), "\"arrows\":[]"));
    hr_add_arrow(a, b);
    CHECK_EQ(1, hr_remove(a));  // bağlı ok da gider
    CHECK(contains(state(), "\"arrows\":[]"));
    CHECK_EQ(0, hr_remove(a));
    CHECK_EQ(0, hr_remove(0));
}

TEST(bridge_colors_and_kind) {
    hr_reset();
    const int id = hr_add_shape(0, 0, 0, 100, 100);
    CHECK_EQ(1, hr_set_fill(id, 0xfde68a));
    CHECK_EQ(1, hr_set_stroke(id, 0x0000ff));
    CHECK_EQ(1, hr_set_kind(id, 2));
    CHECK(contains(state(), "\"fill\":\"#fde68a\",\"stroke\":\"#0000ff\""));
    CHECK(contains(state(), "\"kind\":2"));

    CHECK_EQ(1, hr_set_fill(id, -1));
    CHECK(contains(state(), "\"fill\":null"));

    const std::string before = state();
    CHECK_EQ(0, hr_set_fill(id, -2));
    CHECK_EQ(0, hr_set_fill(id, 0x1000000));
    CHECK_EQ(0, hr_set_stroke(id, -1));
    CHECK_EQ(0, hr_set_stroke(id, 0x1000000));
    CHECK_EQ(0, hr_set_kind(id, 3));
    CHECK_EQ(0, hr_set_kind(id, -1));
    CHECK_EQ(0, hr_set_fill(99, 0));
    CHECK(state() == before);
}

TEST(bridge_resize) {
    hr_reset();
    const int id = hr_add_shape(0, 0, 0, 100, 100);
    CHECK_EQ(1, hr_resize(id, 200, 120));
    CHECK(contains(state(), "\"w\":200,\"h\":120"));
    CHECK_EQ(0, hr_resize(id, 0, 120));
}

TEST(bridge_undo_redo) {
    hr_reset();
    CHECK_EQ(0, hr_undo());
    hr_add_shape(0, 0, 0, 100, 100);
    CHECK_EQ(1, hr_undo());
    CHECK(contains(state(), "\"shapes\":[]"));
    CHECK(contains(state(), "\"canUndo\":false,\"canRedo\":true"));
    CHECK_EQ(1, hr_redo());
    CHECK(contains(state(), "\"id\":1"));
    CHECK_EQ(0, hr_redo());
}

TEST(bridge_text_and_resize_in_one_gesture_undo_together) {
    hr_reset();
    const int id = hr_add_shape(0, 0, 0, 100, 100);
    hr_begin_gesture();
    hr_set_text(id, "uzun yazi");
    hr_resize(id, 240, 100);
    hr_end_gesture();
    CHECK_EQ(1, hr_undo());
    CHECK(contains(state(), "\"w\":100,\"h\":100,\"text\":\"\""));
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
