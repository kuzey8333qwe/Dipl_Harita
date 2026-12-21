#include "shape.hpp"

#include <cmath>

namespace harita {

namespace {
// NaN ile yapılan her karşılaştırma yanlış çıkar, bu yüzden `v >= low && v <= high` NaN'ı ve
// sonsuzu zaten eler. isfinite bilerek bırakıldı: kontrol ileride tersine yazılırsa
// (`!(v < low || v > high)`) NaN geçerdi; bu satır o hataya karşı ikinci kapı.
bool in_range(double v, double low, double high) {
    return std::isfinite(v) && v >= low && v <= high;
}
}  // namespace

bool is_valid_geometry(double x, double y, double w, double h) {
    return in_range(x, -kMaxCoord, kMaxCoord) && in_range(y, -kMaxCoord, kMaxCoord) &&
           in_range(w, kMinSize, kMaxSize) && in_range(h, kMinSize, kMaxSize);
}

bool is_valid_utf8(const std::string& text) {
    const auto at = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    const auto is_continuation = [](unsigned char c) { return (c & 0xC0) == 0x80; };

    std::size_t i = 0;
    while (i < text.size()) {
        const unsigned char c = at(i);
        std::size_t extra = 0;     // kaç devam baytı beklenir
        unsigned char low = 0x80;  // ilk devam baytının izinli aralığı (kısa yazımı ve vekilleri eler)
        unsigned char high = 0xBF;
        if (c < 0x80) {
            ++i;
            continue;
        } else if (c >= 0xC2 && c <= 0xDF) {
            extra = 1;
        } else if (c >= 0xE0 && c <= 0xEF) {
            extra = 2;
            if (c == 0xE0) low = 0xA0;   // U+0800 altı kısa yazım
            if (c == 0xED) high = 0x9F;  // U+D800-DFFF vekil yarıları
        } else if (c >= 0xF0 && c <= 0xF4) {
            extra = 3;
            if (c == 0xF0) low = 0x90;   // U+10000 altı kısa yazım
            if (c == 0xF4) high = 0x8F;  // U+10FFFF üstü
        } else {
            return false;  // 0x80-0xC1 (başta devam baytı, kısa yazım) ve 0xF5-0xFF
        }
        if (i + extra >= text.size()) return false;  // dizi yarım: son bayt metnin dışında kalır
        if (at(i + 1) < low || at(i + 1) > high) return false;
        for (std::size_t k = 2; k <= extra; ++k) {
            if (!is_continuation(at(i + k))) return false;
        }
        i += extra + 1;
    }
    return true;
}

bool is_valid_text(const std::string& text) {
    return text.size() <= kMaxTextBytes && text.find('\0') == std::string::npos && is_valid_utf8(text);
}

}  // namespace harita
