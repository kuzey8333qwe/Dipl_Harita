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
            // Bu şekle bağlı okları da sil: ucu boşta ok olmaz.
            for (auto a = arrows_.begin(); a != arrows_.end();) {
                a = (a->from == id || a->to == id) ? arrows_.erase(a) : a + 1;
            }
            return true;
        }
    }
    return false;
}

std::optional<Id> Document::add_arrow(Id from, Id to) {
    if (from == to) return std::nullopt;
    if (find(from) == nullptr || find(to) == nullptr) return std::nullopt;
    if (arrow_count() >= kMaxArrows) return std::nullopt;
    for (const Arrow& a : arrows_) {
        if (a.from == from && a.to == to) return std::nullopt;
    }

    Arrow arrow;
    arrow.id = next_id_++;
    arrow.from = from;
    arrow.to = to;
    arrows_.push_back(arrow);
    return arrow.id;
}

bool Document::remove_arrow(Id id) {
    for (auto it = arrows_.begin(); it != arrows_.end(); ++it) {
        if (it->id == id) {
            arrows_.erase(it);
            return true;
        }
    }
    return false;
}

const Arrow* Document::find_arrow(Id id) const {
    for (const Arrow& a : arrows_) {
        if (a.id == id) return &a;
    }
    return nullptr;
}

std::optional<Segment> Document::arrow_segment(Id arrow_id) const {
    const Arrow* arrow = find_arrow(arrow_id);
    if (arrow == nullptr) return std::nullopt;
    const Shape* from = find(arrow->from);
    const Shape* to = find(arrow->to);
    if (from == nullptr || to == nullptr) return std::nullopt;
    return connection_segment(*from, *to);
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
