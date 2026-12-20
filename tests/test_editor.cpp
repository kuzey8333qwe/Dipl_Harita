#include <cstdint>
#include <limits>

#include "editor.hpp"
#include "mini_test.hpp"

using namespace harita;

namespace {
Id shape(Editor& ed, double x = 0, double y = 0) {
    return *ed.add_shape(ShapeKind::Rectangle, x, y, 100, 50);
}

// Şekil yoksa null'a erişip testi çökertmek yerine, hiçbir değerle eşleşmeyen bir "boş" şekil döner:
// kontroller düşer, hata mesajı çıkar, diğer testler çalışmaya devam eder.
const Shape& at(const Editor& ed, Id id) {
    static const Shape missing = [] {
        Shape s;
        s.id = -1;
        s.x = s.y = -123456789.0;
        s.text = "<yok>";
        return s;
    }();
    const Shape* found = ed.doc().find(id);
    return found != nullptr ? *found : missing;
}
}  // namespace

// --- temel geri al / yinele ---

TEST(new_editor_has_nothing_to_undo_or_redo) {
    Editor ed;
    CHECK(!ed.can_undo());
    CHECK(!ed.can_redo());
    CHECK(!ed.undo());
    CHECK(!ed.redo());
}

TEST(undo_add_removes_and_redo_restores_with_same_id) {
    Editor ed;
    Id a = shape(ed, 10, 20);
    CHECK(ed.undo());
    CHECK_EQ(0, ed.doc().shape_count());
    CHECK(ed.redo());
    CHECK_EQ(1, ed.doc().shape_count());
    CHECK(ed.doc().find(a) != nullptr);
    CHECK_EQ(10.0, at(ed, a).x);
}

TEST(undo_restores_a_removed_shape_together_with_its_arrows) {
    Editor ed;
    Id a = shape(ed, 0, 0);
    Id b = shape(ed, 300, 0);
    Id c = shape(ed, 0, 200);
    Id ab = *ed.add_arrow(a, b);
    Id bc = *ed.add_arrow(b, c);
    CHECK(ed.remove_shape(b));
    CHECK_EQ(0, ed.doc().arrow_count());

    CHECK(ed.undo());
    CHECK_EQ(3, ed.doc().shape_count());
    CHECK_EQ(2, ed.doc().arrow_count());
    CHECK(ed.doc().find_arrow(ab) != nullptr);
    CHECK(ed.doc().find_arrow(bc) != nullptr);
    CHECK(ed.doc().arrow_segment(ab).has_value());
}

TEST(undo_steps_go_back_in_order_and_redo_forward) {
    Editor ed;
    Id a = shape(ed, 0, 0);
    ed.move_to(a, 50, 60);
    ed.set_text(a, "merhaba");
    const Document final_doc = ed.doc();

    CHECK(ed.undo());
    CHECK(at(ed, a).text.empty());
    CHECK_EQ(50.0, at(ed, a).x);
    CHECK(ed.undo());
    CHECK_EQ(0.0, at(ed, a).x);
    CHECK(ed.undo());
    CHECK_EQ(0, ed.doc().shape_count());
    CHECK(!ed.undo());

    CHECK(ed.redo());
    CHECK(ed.redo());
    CHECK(ed.redo());
    CHECK(!ed.redo());
    CHECK(ed.doc() == final_doc);
}

TEST(a_redone_step_can_be_undone_again) {
    Editor ed;
    Id a = shape(ed, 0, 0);
    ed.move_to(a, 50, 0);
    ed.undo();
    ed.redo();
    CHECK_EQ(2, ed.undo_count());   // redo, geri al noktasını yeniden açar
    CHECK(ed.undo());
    CHECK_EQ(0.0, at(ed, a).x);
    CHECK(ed.redo());
    CHECK_EQ(50.0, at(ed, a).x);
}

TEST(failed_commands_leave_no_undo_point) {
    Editor ed;
    Id a = shape(ed);
    Id b = shape(ed);
    ed.add_arrow(a, b);
    const int before = ed.undo_count();

    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK(!ed.move_to(a, nan, 0));
    CHECK(!ed.add_arrow(a, b).has_value());  // yinelenen ok
    CHECK(!ed.remove_shape(999));
    CHECK(!ed.resize(a, -5, 10));
    CHECK_EQ(before, ed.undo_count());
}

TEST(commands_that_change_nothing_leave_no_undo_point) {
    Editor ed;
    Id a = shape(ed);
    ed.set_text(a, "x");
    const int before = ed.undo_count();
    CHECK(ed.set_text(a, "x"));       // aynı metin: başarılı ama değişiklik yok
    CHECK(ed.move_to(a, 0, 0));       // zaten orada
    CHECK(ed.set_fill(a, std::nullopt));
    CHECK_EQ(before, ed.undo_count());
}

TEST(new_command_after_undo_clears_redo) {
    Editor ed;
    Id a = shape(ed);
    ed.move_to(a, 10, 10);
    ed.undo();
    CHECK(ed.can_redo());
    ed.move_to(a, 99, 99);
    CHECK(!ed.can_redo());
    CHECK(!ed.redo());
}

TEST(ids_are_not_reused_after_undo) {
    Editor ed;
    Id first = shape(ed);   // 1
    ed.undo();              // bu şekil artık yok
    Id second = shape(ed);
    CHECK(second != first);
    CHECK_EQ(2, second);
}

// --- hareket (sürükleme) ---

TEST(a_gesture_is_one_undo_step) {
    Editor ed;
    Id a = shape(ed, 0, 0);
    const int before = ed.undo_count();

    CHECK(ed.begin_gesture());
    for (int i = 1; i <= 50; ++i) ed.move_to(a, i * 3.0, i * 2.0);
    CHECK(ed.end_gesture());

    CHECK_EQ(before + 1, ed.undo_count());
    CHECK_EQ(150.0, at(ed, a).x);
    CHECK(ed.undo());
    CHECK_EQ(0.0, at(ed, a).x);   // tek geri al ile başa döndü
    CHECK_EQ(0.0, at(ed, a).y);
}

TEST(a_gesture_without_changes_leaves_no_undo_point) {
    Editor ed;
    shape(ed);
    const int before = ed.undo_count();
    ed.begin_gesture();
    ed.end_gesture();
    CHECK_EQ(before, ed.undo_count());
}

TEST(cancel_gesture_restores_the_document) {
    Editor ed;
    Id a = shape(ed, 5, 5);
    const int before = ed.undo_count();
    ed.begin_gesture();
    ed.move_to(a, 500, 500);
    CHECK(ed.cancel_gesture());
    CHECK_EQ(5.0, at(ed, a).x);
    CHECK_EQ(before, ed.undo_count());
    CHECK(!ed.gesture_active());
}

TEST(cancelled_gesture_does_not_give_its_ids_away) {
    Editor ed;
    ed.begin_gesture();
    Id temp = shape(ed);        // hareket sırasında eklendi: kimlik 1
    ed.cancel_gesture();
    CHECK(ed.doc().find(temp) == nullptr);
    CHECK(shape(ed) != temp);   // 1 yeniden kullanılmaz
}

TEST(undo_and_redo_are_refused_during_a_gesture) {
    Editor ed;
    Id a = shape(ed);
    ed.move_to(a, 10, 10);
    ed.begin_gesture();
    CHECK(!ed.can_undo());
    CHECK(!ed.undo());
    CHECK(!ed.redo());
    ed.end_gesture();
    CHECK(ed.can_undo());
}

TEST(gesture_state_errors_are_reported) {
    Editor ed;
    CHECK(!ed.end_gesture());
    CHECK(!ed.cancel_gesture());
    CHECK(ed.begin_gesture());
    CHECK(!ed.begin_gesture());   // iç içe hareket yok
    CHECK(ed.end_gesture());
}

// --- geçmiş sınırı ---

TEST(history_is_limited_and_oldest_steps_are_forgotten) {
    Editor ed;
    Id a = shape(ed);  // 1 nokta
    for (int i = 1; i <= 150; ++i) ed.move_to(a, i, 0);  // +150 nokta
    CHECK_EQ(Editor::kMaxHistory, ed.undo_count());

    int steps = 0;
    while (ed.undo()) ++steps;
    CHECK_EQ(Editor::kMaxHistory, steps);
    // 151 değişiklikten 100'ü geri alınabilir: en eski 51'i unutuldu; şekil hâlâ vardır ve
    // x şu an 51. değişiklikten önceki değerdir (x = 50)
    CHECK_EQ(1, ed.doc().shape_count());
    CHECK_EQ(50.0, at(ed, a).x);
}

// --- rastgele: hepsini geri al = boş belge, hepsini yinele = son belge ---

namespace {
class Rng {
public:
    explicit Rng(std::uint32_t seed) : state_(seed) {}
    int below(int n) {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return static_cast<int>(state_ % static_cast<std::uint32_t>(n));
    }

private:
    std::uint32_t state_;
};

bool oklar_bagli(const Document& doc) {
    for (const Arrow& a : doc.arrows()) {
        if (doc.find(a.from) == nullptr || doc.find(a.to) == nullptr) return false;
    }
    return true;
}
}  // namespace

TEST(random_commands_undo_all_gives_empty_and_redo_all_gives_final) {
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        Rng rng(seed);
        Editor ed;
        for (int step = 0; step < 80; ++step) {
            Id p = static_cast<Id>(rng.below(20));
            Id q = static_cast<Id>(rng.below(20));
            switch (rng.below(6)) {
                case 0: ed.add_shape(ShapeKind::Ellipse, rng.below(400), rng.below(400), 60, 40); break;
                case 1: ed.remove_shape(p); break;
                case 2: ed.add_arrow(p, q); break;
                case 3: ed.remove_arrow(p); break;
                case 4: ed.move_to(p, rng.below(400), rng.below(400)); break;
                default: ed.set_text(p, "t" + std::to_string(rng.below(5))); break;
            }
            if (!oklar_bagli(ed.doc())) {
                CHECK(false);
                std::cerr << "  tohum=" << seed << " adim=" << step << "\n";
                return;
            }
        }
        const Document final_doc = ed.doc();

        while (ed.undo()) {
            CHECK(oklar_bagli(ed.doc()));
        }
        CHECK(ed.doc() == Document());   // en başa dönüldü: boş belge

        while (ed.redo()) {
            CHECK(oklar_bagli(ed.doc()));
        }
        CHECK(ed.doc() == final_doc);    // en sona dönüldü: aynı belge

        // Yinelemeden sonra yine geri alınabilmeli (redo, geri al noktalarını geri kurar)
        while (ed.undo()) {
        }
        CHECK(ed.doc() == Document());
    }
}
