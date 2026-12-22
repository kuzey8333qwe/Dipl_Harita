#pragma once

#include <optional>
#include <set>
#include <string>
#include <vector>

#include "geometry.hpp"
#include "shape.hpp"

namespace harita {

constexpr int kMaxArrows = 20000;

// İki şekli bağlayan ok: `from` şeklinden `to` şekline. Koordinat tutmaz, şekil kimliğine bağlıdır;
// şekil taşınınca ok kendiliğinden gelir.
struct Arrow {
    Id id = kNoId;
    Id from = kNoId;
    Id to = kNoId;

    bool operator==(const Arrow& o) const { return id == o.id && from == o.from && to == o.to; }
    bool operator!=(const Arrow& o) const { return !(*this == o); }
};

// Bir noktaya tıklanınca bulunan nesne.
enum class HitKind { None, Shape, Arrow };

struct Hit {
    HitKind kind = HitKind::None;
    Id id = kNoId;
};

// Haritanın tek sahibi. Gerçek saati, dosyayı, ekranı bilmez; hata fırlatmaz:
// başarısız işlem std::nullopt / false ile bildirilir ve belge değişmez.
class Document {
public:
    // Yeni şekil ekler ve kimliğini döner. Geometri geçersizse ya da şekil sınırı dolduysa
    // std::nullopt döner. Kimlikler 1'den başlar, artarak gider ve silinse bile yeniden kullanılmaz
    // (oklar ve geri al kimliğe güveniyor). Şekiller ve oklar AYNI sayacı paylaşır: bir kimlik
    // yalnızca tek bir nesneye aittir, arayüz "bu kimlik şekil mi ok mu" diye karışmaz.
    std::optional<Id> add_shape(ShapeKind kind, double x, double y, double w, double h);

    // Kimliği olan şekil; yoksa nullptr. Dönen işaretçi belge değişince geçersiz olabilir:
    // saklamayın, her seferinde yeniden sorun.
    const Shape* find(Id id) const;

    // Aşağıdaki değiştiriciler başarılıysa true döner. Kimlik yoksa ya da yeni değer geçersizse
    // false döner ve şekil olduğu gibi kalır (yarım değişiklik olmaz).
    // remove_shape, şekle bağlı tüm okları da siler (ucu boşta kalan ok olmaz).
    bool remove_shape(Id id);
    bool move_to(Id id, double x, double y);       // sol üst köşeyi taşır
    bool resize(Id id, double w, double h);        // sol üst köşe sabit kalır
    bool set_text(Id id, const std::string& text);
    bool set_kind(Id id, ShapeKind kind);
    bool set_fill(Id id, std::optional<Color> fill);  // std::nullopt = içini boşalt
    bool set_stroke(Id id, Color stroke);
    // Şekle resim bağlar (kNoImage = resmi kaldır). Numaranın deponun içinde gerçekten var olup
    // olmadığına Document bakmaz (depoyu bilmez); o denetim Editor'ın üstündeki katmanda (köprü) yapılır.
    // Aralık dışı numara (negatif, kMaxImageId üstü) reddedilir.
    bool set_image(Id id, ImageId image);

    // Ok ekler. Reddedilir (std::nullopt): iki şekilden biri yoksa, from == to ise (kendine ok yok),
    // aynı yönde aynı çift için ok zaten varsa ya da ok sınırı doluysa. Ters yönde ok serbesttir.
    std::optional<Id> add_arrow(Id from, Id to);
    bool remove_arrow(Id id);
    const Arrow* find_arrow(Id id) const;

    // Okun şu anki çizim doğrusu (iki şeklin kenarları arasında). Ok ya da uç şekli yoksa ya da
    // iki merkez aynı noktadaysa std::nullopt. Şekil taşınınca sonuç kendiliğinden değişir.
    std::optional<Segment> arrow_segment(Id arrow_id) const;

    // Noktada ne var? Önce şekiller, EN ÜSTTEKİ kazanır (üst üste binenlerde çizimde üstte görünen).
    // Hiçbir şekle denk gelmezse oklara bakılır: noktaya `arrow_tolerance` kadar ya da daha yakın
    // olanlardan en yakını seçilir (eşitlikte sonra eklenen). Ok ince olduğu için tolerans gerekir;
    // arayüz ekran pikselini harita birimine çevirip verir (yakınlaştırınca da aynı his).
    // Negatif ya da NaN tolerans 0 sayılır. NaN içeren nokta hiçbir şeye denk gelmez.
    Hit hit_test(Point point, double arrow_tolerance) const;

    // Şekillerin kullandığı resim numaraları (kNoImage hariç, tekrarsız, artan sırada).
    std::set<ImageId> used_images() const;

    // Çizim sırası: baştaki en altta, sondaki en üstte.
    const std::vector<Shape>& shapes() const { return shapes_; }
    const std::vector<Arrow>& arrows() const { return arrows_; }

    int shape_count() const { return static_cast<int>(shapes_.size()); }
    int arrow_count() const { return static_cast<int>(arrows_.size()); }

    // İçerik eşitliği: şekiller ve oklar aynı mı? Kimlik sayacı BİLEREK karşılaştırılmaz
    // (geri al sonrası sayaç ileride kalır; içerik aynıysa belge aynıdır).
    bool operator==(const Document& o) const { return shapes_ == o.shapes_ && arrows_ == o.arrows_; }
    bool operator!=(const Document& o) const { return !(*this == o); }

    // Dosyadan okunan parçalardan belge kurar. Dosyaya GÜVENİLMEZ: Document'ın değişmezlerinin
    // hepsi burada yeniden denetlenir; biri bozuksa std::nullopt döner (yarım belge olmaz):
    // sınırlar, geometri, metin (UTF-8), tür aralığı, kimliklerin benzersizliği (şekil ve ok ortak
    // sayaçta), kimliklerin `next_id`'den küçük olması, okların var olan iki farklı şekli bağlaması
    // ve aynı yönde ikinci ok olmaması. Hata nedeni `error` doluysa oraya yazılır.
    static std::optional<Document> from_parts(std::vector<Shape> shapes, std::vector<Arrow> arrows,
                                              Id next_id, std::string* error = nullptr);

    // Kimlik sayacı: geri al/yinele, kimliklerin geri sarılmaması için kullanır.
    Id next_id() const { return next_id_; }
    void raise_next_id(Id id) {
        if (id > next_id_) next_id_ = id;
    }

private:
    Shape* find_mutable(Id id);

    std::vector<Shape> shapes_;
    std::vector<Arrow> arrows_;
    Id next_id_ = 1;
};

}  // namespace harita
