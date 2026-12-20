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

Shape* Document::find_mutable(Id id) {
    for (Shape& shape : shapes_) {
        if (shape.id == id) return &shape;
    }
    return nullptr;
}

bool Document::remove_shape(Id id) {
    for (auto it = shapes_.begin(); it != shapes_.end(); ++it) {
        if (it->id == id) {
            shapes_.erase(it);  // sıra korunur: kalanların çizim sırası değişmez
            return true;
        }
    }
    return false;
}

bool Document::move_to(Id id, double x, double y) {
    Shape* s = find_mutable(id);
    if (s == nullptr || !is_valid_geometry(x, y, s->w, s->h)) return false;
    s->x = x;
    s->y = y;
    return true;
}

bool Document::resize(Id id, double w, double h) {
    Shape* s = find_mutable(id);
    if (s == nullptr || !is_valid_geometry(s->x, s->y, w, h)) return false;
    s->w = w;
    s->h = h;
    return true;
}

bool Document::set_text(Id id, const std::string& text) {
    Shape* s = find_mutable(id);
    if (s == nullptr || !is_valid_text(text)) return false;
    s->text = text;
    return true;
}

bool Document::set_kind(Id id, ShapeKind kind) {
    Shape* s = find_mutable(id);
    if (s == nullptr) return false;
    s->kind = kind;
    return true;
}

bool Document::set_fill(Id id, std::optional<Color> fill) {
    Shape* s = find_mutable(id);
    if (s == nullptr) return false;
    s->fill = fill;
    return true;
}

bool Document::set_stroke(Id id, Color stroke) {
    Shape* s = find_mutable(id);
    if (s == nullptr) return false;
    s->stroke = stroke;
    return true;
}

}  // namespace harita
