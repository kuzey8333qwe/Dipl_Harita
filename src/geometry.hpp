#pragma once

#include <optional>

#include "shape.hpp"

namespace harita {

struct Point {
    double x = 0;
    double y = 0;
};

struct Segment {
    Point a;
    Point b;
};

// Şeklin merkezi.
Point center_of(const Shape& shape);

// Şeklin merkezinden `toward` noktasına doğru çıkan ışının, şeklin kenarını kestiği nokta.
// `toward` şeklin içinde olsa bile sonuç kenardadır (ışın uzatılır). `toward` tam merkezdeyse
// yön belli değildir: merkezin kendisi döner.
// Yuvarlak köşeli dikdörtgen, köşe yarıçapı küçük olduğu için dikdörtgen sayılır.
Point edge_point(const Shape& shape, Point toward);

// Nokta şeklin içinde ya da kenarında mı? (NaN içeren nokta hiçbir şeklin içinde değildir.)
bool contains(const Shape& shape, Point point);

// Noktanın doğru parçasına en kısa uzaklığı.
double distance_to_segment(Point point, const Segment& segment);

// İki şekli bağlayan okun çizileceği doğru parçası: `from` kenarından `to` kenarına.
// İki merkez aynı noktadaysa yön yoktur, std::nullopt döner.
// Şekiller üst üste biniyorsa doğru parça çok kısa ya da ters çıkabilir (öneri motoru: "aralarını aç").
std::optional<Segment> connection_segment(const Shape& from, const Shape& to);

}  // namespace harita
