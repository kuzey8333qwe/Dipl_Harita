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

bool is_valid_text(const std::string& text) { return text.size() <= kMaxTextBytes; }

}  // namespace harita
