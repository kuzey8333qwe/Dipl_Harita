#pragma once

#include <deque>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "document.hpp"

namespace harita {

// Belge + geri al/yinele. Arayüz değişikliklerini Document'a değil Editor'a yapar; her başarılı
// ve gerçekten bir şeyi değiştiren komut bir geri al noktası bırakır.
//
// Yöntem: komuttan önce belgenin tam kopyası saklanır (anlık görüntü). Komut deseninden daha az
// kod ve ters işlem yazma hatası yok; bedeli bellek, bu yüzden geçmiş kMaxHistory ile sınırlı.
class Editor {
public:
    static constexpr int kMaxHistory = 100;

    Editor() = default;
    // Yüklenen bir belgeyle başlar; geçmiş boştur (yüklemeden önceki hâle geri dönülmez).
    explicit Editor(Document doc) : doc_(std::move(doc)) {}

    const Document& doc() const { return doc_; }

    // --- Komutlar: Document ile aynı anlam ve dönüş değerleri ---
    std::optional<Id> add_shape(ShapeKind kind, double x, double y, double w, double h);
    bool remove_shape(Id id);
    bool move_to(Id id, double x, double y);
    bool resize(Id id, double w, double h);
    bool set_text(Id id, const std::string& text);
    bool set_kind(Id id, ShapeKind kind);
    bool set_fill(Id id, std::optional<Color> fill);
    bool set_stroke(Id id, Color stroke);
    bool set_image(Id id, ImageId image);
    std::optional<Id> add_arrow(Id from, Id to);
    bool remove_arrow(Id id);

    // --- Hareket (sürükleme): fare basılınca begin, bırakılınca end ---
    // Arada kaç komut olursa olsun TEK geri al noktası oluşur (sürüklemede yüzlerce move_to gelir,
    // kullanıcı bir kez geri alınca başa dönmeli). Hareket sürerken geri al/yinele reddedilir.
    bool begin_gesture();   // zaten bir hareket sürüyorsa false
    bool end_gesture();     // hareket yoksa false; hiçbir şey değişmediyse geri al noktası bırakmaz
    bool cancel_gesture();  // hareketi iptal eder (Esc): belge başa döner, geri al noktası bırakmaz
    bool gesture_active() const { return gesture_start_.has_value(); }

    // --- Geri al / yinele ---
    bool undo();  // yapılacak bir şey yoksa ya da hareket sürüyorsa false
    bool redo();
    bool can_undo() const { return !undo_.empty() && !gesture_active(); }
    bool can_redo() const { return !redo_.empty() && !gesture_active(); }
    int undo_count() const { return static_cast<int>(undo_.size()); }
    int redo_count() const { return static_cast<int>(redo_.size()); }

    // Şu an belgenin VE geri al/yinele geçmişinin (sürmekteki hareketin başlangıcı dahil) kullandığı
    // resim numaraları. Bir şekli silmek resmi hemen düşürmez: geri al şekli geri getirebilir, resim
    // de yerinde olmalı. Depo temizliği bu kümenin DIŞINDAKİLERİ atar.
    std::set<ImageId> used_images() const;

private:
    template <class Fn>
    auto edit(Fn&& fn) -> decltype(fn(std::declval<Document&>()));
    void push_undo(Document before);
    void restore(Document target);

    Document doc_;
    std::deque<Document> undo_;
    std::deque<Document> redo_;
    std::optional<Document> gesture_start_;
};

}  // namespace harita
