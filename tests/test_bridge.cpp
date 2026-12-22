#include <cstring>
#include <string>

#include "bridge.hpp"
#include "mini_test.hpp"
#include "serialize.hpp"

namespace {
// JavaScript'in yaptığı iki adım: ara belleğe baytları yaz, yüklemeyi iste. -1: ara bellek verilmedi.
int load(const std::string& text) {
    char* buffer = hr_buffer(static_cast<int>(text.size()));
    if (buffer == nullptr) return -1;
    std::memcpy(buffer, text.data(), text.size());
    return hr_load_buffer(static_cast<int>(text.size()));
}

const char* const kEmpty = "{\"shapes\":[],\"arrows\":[],\"images\":[],\"canUndo\":false,\"canRedo\":false}";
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
          "\"text\":\"\",\"fill\":null,\"stroke\":\"#333333\",\"image\":0}],"
          "\"arrows\":[],\"images\":[],\"canUndo\":true,\"canRedo\":false}");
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

// --- Kaydet / aç ---

TEST(bridge_save_then_load_roundtrip) {
    hr_reset();
    const int a = hr_add_shape(1, 10, 20.5, 160, 80);
    const int b = hr_add_shape(2, 300, 20, 120, 80);
    hr_set_text(a, "Ana \"fikir\"\nikinci satır ş");
    hr_set_fill(b, 0xbbf7d0);
    hr_add_arrow(a, b);
    const std::string saved = hr_save_json();
    const std::string drawn = state();

    hr_reset();
    CHECK_EQ(1, load(saved));
    CHECK(std::string(hr_save_json()) == saved);  // aynı dosya
    CHECK(contains(state(), "\"arrows\":[{\"id\":3"));
    CHECK(contains(state(), "\"fill\":\"#bbf7d0\""));
    CHECK(std::string(hr_last_error()).empty());
    // Çizim bilgisi aynı; tek fark geri al geçmişi (yüklemeyle sıfırlanır)
    CHECK(drawn.substr(0, drawn.find("\"canUndo\"")) == state().substr(0, state().find("\"canUndo\"")));
}

TEST(bridge_load_replaces_the_map_and_clears_history) {
    hr_reset();
    const std::string empty_file = hr_save_json();
    hr_add_shape(0, 0, 0, 10, 10);
    hr_add_shape(0, 50, 0, 10, 10);
    const std::string two = hr_save_json();

    hr_reset();
    hr_add_shape(0, 0, 0, 99, 99);  // geçmişi olan, yüklenecekten farklı bir harita
    CHECK_EQ(1, load(two));
    CHECK(contains(state(), "\"canUndo\":false,\"canRedo\":false"));
    CHECK_EQ(0, hr_undo());  // yüklemeden öncesine dönülmez
    CHECK(!contains(state(), "\"w\":99"));
    CHECK_EQ(3, hr_add_shape(0, 0, 0, 10, 10));  // sayaç dosyadan devam eder: kimlikler tekrar etmez

    CHECK_EQ(1, load(empty_file));
    CHECK(state() == kEmpty);
}

TEST(bridge_failed_load_changes_nothing) {
    hr_reset();
    const int id = hr_add_shape(0, 0, 0, 100, 100);
    hr_set_text(id, "kalmalı");
    const std::string before = state();

    CHECK_EQ(0, load("bu bir dosya değil"));
    CHECK(!std::string(hr_last_error()).empty());
    CHECK(state() == before);  // harita da geçmiş de aynı
    CHECK_EQ(1, hr_undo());    // geri al hâlâ çalışır
    CHECK_EQ(1, hr_redo());

    CHECK_EQ(0, load(std::string(hr_save_json()).replace(0, 1, "[")));  // bozulmuş geçerli dosya
    CHECK(state() == before);

    CHECK_EQ(1, load(hr_save_json()));  // sonra başarılı yükleme hata metnini siler
    CHECK(std::string(hr_last_error()).empty());
}

TEST(bridge_load_buffer_rules) {
    hr_reset();
    hr_add_shape(0, 0, 0, 10, 10);
    const std::string before = state();

    CHECK(hr_buffer(-1) == nullptr);
    CHECK(hr_buffer(static_cast<int>(harita::kMaxFileBytes) + 1) == nullptr);
    CHECK(hr_buffer(0) != nullptr);                  // boş dosya: işaretçi var, yükleme reddeder
    CHECK_EQ(0, hr_load_buffer(0));
    CHECK_EQ(0, hr_load_buffer(5));                  // ara bellek boşaltılmıştı: ayrılandan uzun okuma yok
    CHECK_EQ(0, hr_load_buffer(-1));
    CHECK(hr_buffer(4) != nullptr);
    CHECK_EQ(0, hr_load_buffer(5));                  // ayrılandan fazlası istenemez
    CHECK(!std::string(hr_last_error()).empty());
    CHECK(state() == before);
}

TEST(bridge_load_rejects_embedded_nul) {
    hr_reset();
    std::string file = hr_save_json();
    file.insert(file.size() / 2, 1, '\0');
    CHECK_EQ(0, load(file));
    CHECK_EQ(0, load(std::string(hr_save_json()) + std::string(1, '\0')));  // sondaki NUL de fazlalık
}


// --- Resimler ---

namespace {
// Başlığı geçerli, piksel verisi olmayan küçük PNG (denetçi yalnız başlığa bakar)
std::string tiny_png(int w, int h, char marker = 0) {  // marker: aynı boyutta farklı içerik (farklı özet)
    const auto be32 = [](unsigned v) {
        std::string s;
        for (int shift = 24; shift >= 0; shift -= 8) s += static_cast<char>((v >> shift) & 0xFF);
        return s;
    };
    return std::string("\x89PNG\r\n\x1A\n", 8) + be32(13) + "IHDR" + be32(static_cast<unsigned>(w)) +
           be32(static_cast<unsigned>(h)) + std::string("\x08\x06\x00\x00\x00", 5) + be32(0) + "IEND" +
           (marker ? std::string(1, marker) : std::string());
}
int add_image(const std::string& bytes) {
    char* buffer = hr_buffer(static_cast<int>(bytes.size()));
    if (buffer == nullptr) return -1;
    std::memcpy(buffer, bytes.data(), bytes.size());
    return hr_add_image(static_cast<int>(bytes.size()));
}
}  // namespace

TEST(bridge_add_image_and_state) {
    hr_reset();
    const int image = add_image(tiny_png(200, 100));
    CHECK_EQ(1, image);
    CHECK(contains(state(), "\"images\":[{\"id\":1,\"w\":200,\"h\":100,\"mime\":\"image/png\",\"sha\":\""));
    CHECK(contains(state(), "\"canUndo\":false"));  // resim eklemek geri al noktası bırakmaz
    CHECK_EQ(static_cast<int>(tiny_png(200, 100).size()), hr_image_size(image));
    CHECK(hr_image_data(image) != nullptr);
    CHECK(std::memcmp(hr_image_data(image), tiny_png(200, 100).data(), tiny_png(200, 100).size()) == 0);
    CHECK_EQ(0, hr_image_size(99));
    CHECK(hr_image_data(99) == nullptr);
}

TEST(bridge_same_image_twice_gives_the_same_number) {
    hr_reset();
    CHECK_EQ(1, add_image(tiny_png(10, 10)));
    CHECK_EQ(1, add_image(tiny_png(10, 10)));
    CHECK_EQ(2, add_image(tiny_png(10, 11)));
}

TEST(bridge_rejects_bad_images_with_a_message) {
    hr_reset();
    CHECK_EQ(0, add_image("<svg onload=alert(1)>"));
    CHECK(std::string(hr_last_error()).find("Desteklenmeyen") != std::string::npos);
    CHECK_EQ(0, add_image(tiny_png(0, 5)));
    CHECK_EQ(0, add_image(""));
    CHECK_EQ(0, hr_add_image(5));  // ara bellek hazır değil (yük boşaltıldı)
    CHECK(!contains(state(), "\"images\":[{"));
}

TEST(bridge_set_image_fits_the_shape_in_one_undo_step) {
    hr_reset();
    const int shape = hr_add_shape(0, 10, 20, 160, 80);
    const int image = add_image(tiny_png(400, 100));  // oran 1:4
    CHECK_EQ(1, hr_set_image(shape, image, 1));
    CHECK(contains(state(), "\"w\":160,\"h\":40"));   // genişlik korundu, yükseklik orana göre
    CHECK(contains(state(), "\"image\":1"));

    CHECK_EQ(1, hr_undo());                            // tek adımda hem resim hem boyut geri gelir
    CHECK(contains(state(), "\"w\":160,\"h\":80"));
    CHECK(contains(state(), "\"image\":0"));
    CHECK_EQ(1, hr_redo());
    CHECK(contains(state(), "\"image\":1"));
}

TEST(bridge_set_image_without_fit_keeps_the_size) {
    hr_reset();
    const int shape = hr_add_shape(0, 0, 0, 160, 80);
    const int image = add_image(tiny_png(400, 100));
    CHECK_EQ(1, hr_set_image(shape, image, 0));
    CHECK(contains(state(), "\"w\":160,\"h\":80"));
    CHECK_EQ(1, hr_set_image(shape, 0, 1));            // kaldırmak boyutu değiştirmez
    CHECK(contains(state(), "\"image\":0"));
    CHECK(contains(state(), "\"w\":160,\"h\":80"));
}

TEST(bridge_set_image_fit_respects_size_limits) {
    hr_reset();
    const int shape = hr_add_shape(0, 0, 0, 160, 80);
    const int very_tall = add_image(tiny_png(1, 10000));  // oran 1:10000 → 160x1.6M olurdu
    CHECK_EQ(1, hr_set_image(shape, very_tall, 1));
    CHECK(contains(state(), "\"h\":100000"));             // yükseklik tavanda, genişlik oranla küçüldü
    const int very_wide = add_image(tiny_png(10000, 1));
    CHECK_EQ(1, hr_set_image(shape, very_wide, 1));
    CHECK(contains(state(), "\"h\":1"));
    CHECK(contains(state(), "\"w\":10000"));
}

TEST(bridge_set_image_rejects_unknown_image_or_shape) {
    hr_reset();
    const int shape = hr_add_shape(0, 0, 0, 160, 80);
    const std::string before = state();
    CHECK_EQ(0, hr_set_image(shape, 5, 1));       // depoda olmayan resim
    CHECK_EQ(0, hr_set_image(shape, -1, 0));
    const int image = add_image(tiny_png(10, 10));
    CHECK_EQ(0, hr_set_image(999, image, 1));     // olmayan şekil
    CHECK_EQ(0, hr_set_image(0, image, 1));
    CHECK(state().substr(0, state().find("\"images\"")) == before.substr(0, before.find("\"images\"")));
    CHECK(contains(state(), "\"canUndo\":true"));  // yalnız şeklin eklenmesi
    CHECK_EQ(1, hr_undo());
    CHECK_EQ(0, hr_undo());                        // başarısız denemeler geri al adımı bırakmadı
}

TEST(bridge_set_image_is_refused_during_a_gesture) {
    hr_reset();
    const int shape = hr_add_shape(0, 0, 0, 160, 80);
    const int image = add_image(tiny_png(10, 10));
    CHECK_EQ(1, hr_begin_gesture());
    CHECK_EQ(0, hr_set_image(shape, image, 1));
    CHECK_EQ(1, hr_cancel_gesture());
    CHECK_EQ(1, hr_set_image(shape, image, 1));
}

TEST(bridge_reset_clears_images) {
    hr_reset();
    add_image(tiny_png(10, 10));
    hr_reset();
    CHECK(state() == kEmpty);
    CHECK_EQ(1, add_image(tiny_png(20, 20)));  // numaralama yeniden 1'den
}

TEST(bridge_successful_load_drops_the_old_maps_images) {
    hr_reset();
    hr_add_shape(0, 0, 0, 10, 10);
    const std::string saved = hr_save_json();
    add_image(tiny_png(10, 10));
    CHECK_EQ(1, load(saved));
    CHECK(!contains(state(), "\"images\":[{"));
    // Başarısız yükleme ise resimlere dokunmaz
    add_image(tiny_png(10, 10));
    CHECK_EQ(0, load("bozuk"));
    CHECK(contains(state(), "\"images\":[{"));
}

TEST(bridge_add_image_shape_is_one_undo_step) {
    hr_reset();
    const int image = add_image(tiny_png(300, 150));
    const int shape = hr_add_image_shape(1, image, 50, 60, 200);
    CHECK_EQ(1, shape);
    CHECK(contains(state(), "\"x\":50,\"y\":60,\"w\":200,\"h\":100"));
    CHECK(contains(state(), "\"image\":1"));
    CHECK_EQ(1, hr_undo());                       // şekil ve bağlantı birlikte gider
    CHECK(contains(state(), "\"shapes\":[]"));
    CHECK_EQ(0, hr_undo());
    CHECK_EQ(1, hr_redo());
    CHECK(contains(state(), "\"image\":1"));
}

TEST(bridge_add_image_shape_rejects_bad_input_and_leaves_no_trace) {
    hr_reset();
    const int image = add_image(tiny_png(10, 10));
    CHECK_EQ(0, hr_add_image_shape(1, 99, 0, 0, 200));      // olmayan resim
    CHECK_EQ(0, hr_add_image_shape(7, image, 0, 0, 200));   // geçersiz tür
    CHECK_EQ(0, hr_add_image_shape(1, image, 0, 0, 0));     // genişlik sıfır
    CHECK_EQ(0, hr_add_image_shape(1, image, 0, 0, -5));
    CHECK_EQ(0, hr_add_image_shape(1, image, 2e6, 0, 200)); // konum sınır dışı
    CHECK(contains(state(), "\"shapes\":[]"));
    CHECK(contains(state(), "\"canUndo\":false"));          // yarım kalan hareket geri al noktası bırakmadı
    CHECK_EQ(1, hr_begin_gesture());                        // ve hareket açık kalmadı: yenisi başlayabiliyor
    CHECK_EQ(1, hr_cancel_gesture());
}

TEST(bridge_prune_removes_unused_images_but_keeps_undoable_ones) {
    hr_reset();
    const int used = add_image(tiny_png(10, 10));
    const int orphan = add_image(tiny_png(20, 20));   // hiçbir şekle bağlanmadı
    const int shape = hr_add_shape(0, 0, 0, 160, 80);
    CHECK_EQ(1, hr_set_image(shape, used, 0));
    CHECK_EQ(1, hr_prune_images());                    // yalnız yetim gider
    CHECK_EQ(0, hr_image_size(orphan));
    CHECK(hr_image_size(used) > 0);

    CHECK_EQ(1, hr_remove(shape));                     // şekil silindi ama geri al duruyor
    CHECK_EQ(0, hr_prune_images());
    CHECK(hr_image_size(used) > 0);
    CHECK_EQ(1, hr_undo());
    CHECK(contains(state(), "\"image\":1"));            // resim yerinde
    CHECK(contains(state(), "\"images\":[{\"id\":1,"));
}

TEST(bridge_prune_does_not_touch_the_document_or_history) {
    hr_reset();
    const int image = add_image(tiny_png(10, 10));
    const int shape = hr_add_shape(0, 0, 0, 160, 80);
    hr_set_image(shape, image, 1);
    const std::string before = state();
    CHECK_EQ(0, hr_prune_images());
    CHECK(state() == before);
    CHECK_EQ(0, hr_prune_images());                    // ikinci çağrı da zararsız
    hr_reset();
    CHECK_EQ(0, hr_prune_images());                    // boş harita
}

TEST(bridge_save_and_open_round_trip_images_by_hash) {
    hr_reset();
    const std::string png = tiny_png(200, 100);
    const int image = add_image(png);
    const int shape = hr_add_image_shape(1, image, 10, 20, 200);
    CHECK(shape > 0);
    const std::string saved = hr_save_json();
    CHECK(contains(saved, "\"version\": 2"));
    CHECK(contains(saved, "\"images\": [\n    {\"sha256\": \""));
    CHECK(contains(saved, "\"image\": \""));

    hr_reset();  // boş sayfa: resim yok
    char* buffer = hr_buffer(static_cast<int>(saved.size()));
    std::memcpy(buffer, saved.data(), saved.size());
    CHECK_EQ(1, hr_load_buffer(static_cast<int>(saved.size())));

    // Harita açıldı, resim eksik ama şekil ona bağlı
    CHECK(contains(state(), "\"image\":1"));
    CHECK(contains(state(), "\"missing\":true"));
    CHECK_EQ(0, hr_image_size(1));

    // Resim dosyası sonradan verilir: özet eşleşir, aynı numaraya oturur
    CHECK_EQ(1, add_image(png));
    CHECK(contains(state(), "\"missing\":false"));
    CHECK_EQ(static_cast<int>(png.size()), hr_image_size(1));
    CHECK_EQ(saved, std::string(hr_save_json()));  // yeniden kayıt aynı metin
}

TEST(bridge_open_with_a_wrong_image_file_keeps_the_placeholder) {
    hr_reset();
    const int image = add_image(tiny_png(200, 100, 'A'));
    hr_add_image_shape(1, image, 0, 0, 100);
    const std::string saved = hr_save_json();
    hr_reset();
    char* buffer = hr_buffer(static_cast<int>(saved.size()));
    std::memcpy(buffer, saved.data(), saved.size());
    CHECK_EQ(1, hr_load_buffer(static_cast<int>(saved.size())));

    const int stranger = add_image(tiny_png(200, 100, 'B'));  // aynı boyutta ama başka içerik
    CHECK(stranger != 1);
    CHECK(contains(state(), "\"missing\":true"));  // asıl resim hâlâ eksik
    CHECK_EQ(1, hr_prune_images());                 // anılmayan yabancı resim atılır
    CHECK_EQ(0, hr_image_size(stranger));
    CHECK(contains(state(), "\"image\":1"));
}

TEST(bridge_failed_open_keeps_images_of_the_current_map) {
    hr_reset();
    const int image = add_image(tiny_png(200, 100));
    hr_add_image_shape(1, image, 0, 0, 100);
    const std::string before = state();
    const std::string bad = "{\"format\":\"dipl-harita\",\"version\":2}";
    char* buffer = hr_buffer(static_cast<int>(bad.size()));
    std::memcpy(buffer, bad.data(), bad.size());
    CHECK_EQ(0, hr_load_buffer(static_cast<int>(bad.size())));
    CHECK(state() == before);
    CHECK(hr_image_size(image) > 0);
}

// --- Öneriler ---

TEST(bridge_suggestions_empty_map_gives_empty_list) {
    hr_reset();
    CHECK(std::string(hr_suggestions_json()) == "{\"suggestions\":[]}");
}

TEST(bridge_suggestions_json_shape_and_does_not_touch_the_document) {
    hr_reset();
    hr_add_shape(0, 0, 0, 100, 100);
    hr_add_shape(0, 20, 20, 100, 100);  // üst üste
    const std::string before = state();
    CHECK(std::string(hr_suggestions_json()) ==
          "{\"suggestions\":[{\"kind\":\"spread\",\"shapes\":[1,2],"
          "\"text\":\"İki şekil üst üste biniyor. Aralarını aç.\"}]}");
    CHECK(state() == before);  // belge ve geri al durumu aynı
    hr_undo();                 // geri al, öneri çağrısını değil son şekli geri alır
    CHECK(std::string(hr_suggestions_json()) == "{\"suggestions\":[]}");
}

TEST(bridge_suggestions_follow_edits_and_undo) {
    hr_reset();
    hr_add_shape(0, 0, 0, 100, 100);
    const int second = hr_add_shape(0, 20, 20, 100, 100);
    CHECK(contains(hr_suggestions_json(), "\"spread\""));
    hr_move_to(second, 500, 500);  // ayrılınca öneri kalkar
    CHECK(std::string(hr_suggestions_json()) == "{\"suggestions\":[]}");
    hr_undo();
    CHECK(contains(hr_suggestions_json(), "\"spread\""));
}

TEST(bridge_suggestions_escape_text_and_keep_valid_utf8) {
    hr_reset();
    hr_add_shape(0, 0, 0, 100, 100);
    hr_add_shape(0, 10, 10, 100, 100);
    const std::string json = hr_suggestions_json();
    CHECK(contains(json, "üst üste"));  // Türkçe karakterler bozulmadan
    CHECK(json.find('\n') == std::string::npos);
}
