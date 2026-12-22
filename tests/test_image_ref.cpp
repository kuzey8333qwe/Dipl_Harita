// Şeklin resim numarası: bağlama, kaldırma, geri al, dosyadan gelen numaranın denetimi.
#include <vector>

#include "document.hpp"
#include "editor.hpp"
#include "mini_test.hpp"

using namespace harita;

TEST(shape_has_no_image_by_default) {
    Document doc;
    const Id id = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    CHECK_EQ(kNoImage, doc.find(id)->image);
}

TEST(set_image_binds_and_clears) {
    Document doc;
    const Id id = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    CHECK(doc.set_image(id, 7));
    CHECK_EQ(7, doc.find(id)->image);
    CHECK(doc.set_image(id, kNoImage));
    CHECK_EQ(kNoImage, doc.find(id)->image);
}

TEST(set_image_rejects_bad_input_and_changes_nothing) {
    Document doc;
    const Id id = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    CHECK(doc.set_image(id, 3));
    const Document before = doc;

    CHECK(!doc.set_image(id, -1));
    CHECK(!doc.set_image(id, kMaxImageId + 1));
    CHECK(!doc.set_image(999, 3));  // olmayan şekil
    CHECK(!doc.set_image(kNoId, 3));
    CHECK(doc == before);
    CHECK(doc.set_image(id, kMaxImageId));  // sınırın kendisi geçerli
}

TEST(image_is_part_of_shape_equality) {
    // Yoksa geri al "içerik aynı" sanıp resim değişikliğini atlardı.
    Shape a;
    Shape b;
    CHECK(a == b);
    b.image = 2;
    CHECK(a != b);
}

TEST(set_image_is_one_undo_step_and_returns_exactly) {
    Editor ed;
    const Id id = *ed.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    CHECK(ed.set_image(id, 5));
    CHECK_EQ(5, ed.doc().find(id)->image);
    CHECK(ed.undo());
    CHECK_EQ(kNoImage, ed.doc().find(id)->image);
    CHECK(ed.redo());
    CHECK_EQ(5, ed.doc().find(id)->image);

    const int undo_before = ed.undo_count();
    CHECK(!ed.set_image(id, -4));  // başarısız komut geri al noktası bırakmaz
    CHECK_EQ(undo_before, ed.undo_count());
}

TEST(removing_a_shape_with_an_image_and_undoing_restores_the_reference) {
    Editor ed;
    const Id id = *ed.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    ed.set_image(id, 9);
    CHECK(ed.remove_shape(id));
    CHECK(ed.doc().find(id) == nullptr);
    CHECK(ed.undo());
    CHECK_EQ(9, ed.doc().find(id)->image);
}

TEST(from_parts_checks_the_image_number) {
    const auto with_image = [](ImageId image) {
        Shape s;
        s.id = 1;
        s.image = image;
        return Document::from_parts({s}, {}, 2);
    };
    CHECK(with_image(kNoImage).has_value());
    CHECK(with_image(1).has_value());
    CHECK(with_image(kMaxImageId).has_value());
    CHECK(!with_image(-1).has_value());
    CHECK(!with_image(kMaxImageId + 1).has_value());

    std::string error;
    Shape bad;
    bad.id = 1;
    bad.image = -5;
    CHECK(!Document::from_parts({bad}, {}, 2, &error).has_value());
    CHECK(!error.empty());
}

TEST(document_lists_used_images_without_duplicates) {
    Document doc;
    const Id a = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    const Id b = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    const Id c = *doc.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    CHECK(doc.used_images().empty());
    doc.set_image(a, 4);
    doc.set_image(b, 4);  // aynı resim iki şekilde
    doc.set_image(c, 2);
    const auto used = doc.used_images();
    CHECK_EQ(2u, used.size());
    CHECK(used.count(2) == 1 && used.count(4) == 1);
    CHECK(used.count(kNoImage) == 0);
}

TEST(editor_keeps_images_alive_while_history_can_bring_them_back) {
    Editor ed;
    const Id id = *ed.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    ed.set_image(id, 7);
    CHECK(ed.remove_shape(id));
    CHECK(ed.doc().used_images().empty());  // belge artık kullanmıyor
    CHECK(ed.used_images().count(7) == 1);   // ama geri al geri getirebilir
    CHECK(ed.undo());
    CHECK_EQ(7, ed.doc().find(id)->image);
}

TEST(editor_drops_an_image_once_history_forgets_it) {
    Editor ed;
    const Id id = *ed.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    ed.set_image(id, 7);
    ed.remove_shape(id);
    const Id other = *ed.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    // Geçmiş 100 adımla sınırlı: 7'yi taşıyan anlık görüntüler dışarı itilene dek 7 yaşar
    for (int i = 0; i < Editor::kMaxHistory + 2; ++i) CHECK(ed.move_to(other, i + 1, 0));
    CHECK(ed.used_images().empty());
}

TEST(editor_counts_images_in_redo_and_running_gesture) {
    Editor ed;
    const Id id = *ed.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    ed.set_image(id, 3);
    CHECK(ed.undo());                               // resim geri alındı ama yinele geri getirir
    CHECK(ed.doc().used_images().empty());
    CHECK(ed.used_images().count(3) == 1);

    CHECK(ed.redo());
    CHECK(ed.begin_gesture());
    CHECK(ed.set_image(id, kNoImage));              // hareket sürerken: başlangıç anlık görüntüsü 3'ü taşıyor
    CHECK(ed.used_images().count(3) == 1);
    CHECK(ed.cancel_gesture());
}
