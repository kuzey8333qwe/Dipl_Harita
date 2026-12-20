#include "document.hpp"

namespace harita {

std::optional<Id> Document::add_shape(ShapeKind kind, double x, double y, double w, double h) {
    if (!is_valid_geometry(x, y, w, h)) return std::nullopt;
    if (shape_count() >= kMaxShapes) return std::nullopt;

    Shape shape;
    shape.id = next_id_++;
    shape.kind = kind;
    shape.x = x;
    shape.y = y;
    shape.w = w;
    shape.h = h;
    shapes_.push_back(shape);
    return shape.id;
}

const Shape* Document::find(Id id) const {
    for (const Shape& shape : shapes_) {
        if (shape.id == id) return &shape;
    }
    return nullptr;
}

}  // namespace harita
