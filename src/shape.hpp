#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace harita {

// Her şeklin kimliği. 0 "kimlik yok" demektir; gerçek kimlikler 1'den başlar.
using Id = int;
constexpr Id kNoId = 0;

// Sınırlar: dışarıdan gelen (dosya, arayüz) değerler bunları aşamaz.
constexpr int kMaxShapes = 10000;
constexpr std::size_t kMaxTextBytes = 10000;
constexpr double kMaxCoord = 1e6;     // x ve y için en büyük mutlak değer
constexpr double kMinSize = 1.0;      // genişlik ve yükseklik alt sınırı
constexpr double kMaxSize = 100000.0; // genişlik ve yükseklik üst sınırı

// Resmin numarası (ImageStore verir). Şekil resmin KENDİSİNİ değil yalnız bu numarayı taşır: geri al
// her işlemde belgenin tam kopyasını saklar, resim baytları kopyalansaydı 100 adım yüzlerce MB olurdu.
// 0 "resim yok" demektir; gerçek numaralar 1'den başlar.
using ImageId = int;
constexpr ImageId kNoImage = 0;
constexpr ImageId kMaxImageId = 1000000;  // dosyadan gelen numara bunu aşamaz (sonsuz sayaç olmasın)

enum class ShapeKind { Rectangle, RoundedRectangle, Ellipse };

struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;

    bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const Color& o) const { return !(*this == o); }
};

struct Shape {
    Id id = kNoId;
    ShapeKind kind = ShapeKind::Rectangle;
    double x = 0;  // sol üst köşe
    double y = 0;
    double w = 160;
    double h = 80;
    std::string text;           // UTF-8
    std::optional<Color> fill;  // std::nullopt = içi boş
    Color stroke{0x33, 0x33, 0x33};
    ImageId image = kNoImage;  // şeklin içinde gösterilen resim; kNoImage = yok

    bool operator==(const Shape& o) const {
        return id == o.id && kind == o.kind && x == o.x && y == o.y && w == o.w && h == o.h &&
               text == o.text && fill == o.fill && stroke == o.stroke && image == o.image;
    }
    bool operator!=(const Shape& o) const { return !(*this == o); }
};

// Konum ve boyut sonlu bir sayı mı ve sınırların içinde mi? (NaN ve sonsuz reddedilir.)
bool is_valid_geometry(double x, double y, double w, double h);

// Kimlik üst sınırı: dosyadan gelen sayaç buna kadar kabul edilir (int taşmasın, sayaç sonsuza gitmesin).
constexpr Id kMaxId = 1000000000;

// Katı UTF-8: kısa yazılmış (overlong) diziler, vekil (surrogate) yarıları, U+10FFFF üstü ve
// yarım diziler geçersizdir. Tarayıcı ve JSON'un beklediği tek geçerli biçim budur.
bool is_valid_utf8(const std::string& text);

// Metin en fazla kMaxTextBytes bayt, geçerli UTF-8 ve NUL (U+0000) içermiyor mu?
// NUL yasak: C metni olarak kesilir ve JSON'a \u0000 yazılıp geri okunurken sorun çıkarır.
bool is_valid_text(const std::string& text);

}  // namespace harita
