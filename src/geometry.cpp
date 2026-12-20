#include "geometry.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace harita {

Point center_of(const Shape& shape) {
    return {shape.x + shape.w / 2, shape.y + shape.h / 2};
}

Point edge_point(const Shape& shape, Point toward) {
    const Point c = center_of(shape);
    const double dx = toward.x - c.x;
    const double dy = toward.y - c.y;
    if (dx == 0 && dy == 0) return c;

    const double a = shape.w / 2;  // yarı genişlik
    const double b = shape.h / 2;  // yarı yükseklik

    // Işın: c + t * (dx, dy). Kenara çarptığı t'yi buluyoruz.
    double t;
    if (shape.kind == ShapeKind::Ellipse) {
        // Elips denklemi: (x/a)^2 + (y/b)^2 = 1  →  t^2 * ((dx/a)^2 + (dy/b)^2) = 1
        const double u = dx / a;
        const double v = dy / b;
        t = 1.0 / std::sqrt(u * u + v * v);
    } else {
        // Dikdörtgen: ışın yatay kenara (|x| = a) ve dikey kenara (|y| = b) ayrı ayrı çarpar,
        // önce çarptığı kenar geçerlidir (iki t'nin küçüğü). dx ya da dy sıfırsa o yöndeki t
        // sonsuz sayılır. IEEE kayan noktada `a / 0.0` zaten +inf verir (koruma kaldırılınca
        // testler düşmedi); yine de açık yazıldı, çünkü -ffast-math ile bu davranış garanti değil
        // ve WebAssembly derleme ayarları ileride değişebilir.
        const double inf = std::numeric_limits<double>::infinity();
        const double tx = (dx != 0) ? a / std::fabs(dx) : inf;
        const double ty = (dy != 0) ? b / std::fabs(dy) : inf;
        t = std::min(tx, ty);
    }
    return {c.x + dx * t, c.y + dy * t};
}

bool contains(const Shape& shape, Point point) {
    if (shape.kind == ShapeKind::Ellipse) {
        const Point c = center_of(shape);
        const double u = (point.x - c.x) / (shape.w / 2);
        const double v = (point.y - c.y) / (shape.h / 2);
        return u * u + v * v <= 1.0;
    }
    return point.x >= shape.x && point.x <= shape.x + shape.w && point.y >= shape.y &&
           point.y <= shape.y + shape.h;
}

double distance_to_segment(Point point, const Segment& segment) {
    const double dx = segment.b.x - segment.a.x;
    const double dy = segment.b.y - segment.a.y;
    const double len2 = dx * dx + dy * dy;
    if (len2 == 0) return std::hypot(point.x - segment.a.x, point.y - segment.a.y);

    // Noktanın doğru üzerindeki izdüşümü; parçanın dışına taşarsa uca sıkıştırılır.
    double t = ((point.x - segment.a.x) * dx + (point.y - segment.a.y) * dy) / len2;
    t = std::max(0.0, std::min(1.0, t));
    return std::hypot(point.x - (segment.a.x + t * dx), point.y - (segment.a.y + t * dy));
}

std::optional<Segment> connection_segment(const Shape& from, const Shape& to) {
    const Point from_center = center_of(from);
    const Point to_center = center_of(to);
    if (from_center.x == to_center.x && from_center.y == to_center.y) return std::nullopt;
    return Segment{edge_point(from, to_center), edge_point(to, from_center)};
}

}  // namespace harita
