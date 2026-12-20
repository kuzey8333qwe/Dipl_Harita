#pragma once

#include <optional>
#include <string>
#include <vector>

#include "shape.hpp"

namespace harita {

// Haritanın tek sahibi. Gerçek saati, dosyayı, ekranı bilmez; hata fırlatmaz:
// başarısız işlem std::nullopt / false ile bildirilir ve belge değişmez.
class Document {
public:
    // Yeni şekil ekler ve kimliğini döner. Geometri geçersizse ya da şekil sınırı dolduysa
    // std::nullopt döner. Kimlikler 1'den başlar, artarak gider ve silinse bile yeniden kullanılmaz
    // (oklar ve geri al ileride kimliğe güvenecek).
    std::optional<Id> add_shape(ShapeKind kind, double x, double y, double w, double h);

    // Kimliği olan şekil; yoksa nullptr. Dönen işaretçi belge değişince geçersiz olabilir:
    // saklamayın, her seferinde yeniden sorun.
    const Shape* find(Id id) const;

    // Aşağıdaki değiştiriciler başarılıysa true döner. Kimlik yoksa ya da yeni değer geçersizse
    // false döner ve şekil olduğu gibi kalır (yarım değişiklik olmaz).
    bool remove_shape(Id id);
    bool move_to(Id id, double x, double y);       // sol üst köşeyi taşır
    bool resize(Id id, double w, double h);        // sol üst köşe sabit kalır
    bool set_text(Id id, const std::string& text);
    bool set_kind(Id id, ShapeKind kind);
    bool set_fill(Id id, std::optional<Color> fill);  // std::nullopt = içini boşalt
    bool set_stroke(Id id, Color stroke);

    // Çizim sırası: baştaki en altta, sondaki en üstte.
    const std::vector<Shape>& shapes() const { return shapes_; }

    int shape_count() const { return static_cast<int>(shapes_.size()); }

private:
    Shape* find_mutable(Id id);

    std::vector<Shape> shapes_;
    Id next_id_ = 1;
};

}  // namespace harita
