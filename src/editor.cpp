#include "editor.hpp"

#include <algorithm>

namespace harita {

// Komutu uygular; başarılıysa VE belge gerçekten değiştiyse geri al noktası bırakır.
// Hareket (gesture) sürerken nokta bırakılmaz: tek nokta hareketin başında saklanmıştır.
template <class Fn>
auto Editor::edit(Fn&& fn) -> decltype(fn(std::declval<Document&>())) {
    std::optional<Document> before;
    if (!gesture_active()) before = doc_;

    auto result = fn(doc_);

    if (before && result && doc_ != *before) push_undo(std::move(*before));
    return result;
}

void Editor::push_undo(Document before) {
    undo_.push_back(std::move(before));
    if (static_cast<int>(undo_.size()) > kMaxHistory) undo_.pop_front();  // en eskiyi unut
    redo_.clear();  // yeni bir iş yapılınca eski "yinele" dalı geçersizdir
}

// Belgeyi `target` ile değiştirir ama kimlik sayacını GERİ SARMAZ: geri alınan bir şeklin kimliği
// başka bir nesneye verilmesin (arayüzde hâlâ o kimliği tutan bir seçim olabilir).
void Editor::restore(Document target) {
    const Id keep = std::max(doc_.next_id(), target.next_id());
    doc_ = std::move(target);
    doc_.raise_next_id(keep);
}

std::optional<Id> Editor::add_shape(ShapeKind kind, double x, double y, double w, double h) {
    return edit([&](Document& d) { return d.add_shape(kind, x, y, w, h); });
}
bool Editor::remove_shape(Id id) {
    return edit([&](Document& d) { return d.remove_shape(id); });
}
bool Editor::move_to(Id id, double x, double y) {
    return edit([&](Document& d) { return d.move_to(id, x, y); });
}
bool Editor::resize(Id id, double w, double h) {
    return edit([&](Document& d) { return d.resize(id, w, h); });
}
bool Editor::set_text(Id id, const std::string& text) {
    return edit([&](Document& d) { return d.set_text(id, text); });
}
bool Editor::set_kind(Id id, ShapeKind kind) {
    return edit([&](Document& d) { return d.set_kind(id, kind); });
}
bool Editor::set_fill(Id id, std::optional<Color> fill) {
    return edit([&](Document& d) { return d.set_fill(id, fill); });
}
bool Editor::set_stroke(Id id, Color stroke) {
    return edit([&](Document& d) { return d.set_stroke(id, stroke); });
}
std::set<ImageId> Editor::used_images() const {
    std::set<ImageId> used = doc_.used_images();
    const auto add = [&used](const Document& d) {
        const std::set<ImageId> more = d.used_images();
        used.insert(more.begin(), more.end());
    };
    for (const Document& d : undo_) add(d);
    for (const Document& d : redo_) add(d);
    if (gesture_start_) add(*gesture_start_);
    return used;
}

bool Editor::set_image(Id id, ImageId image) {
    return edit([&](Document& d) { return d.set_image(id, image); });
}
std::optional<Id> Editor::add_arrow(Id from, Id to) {
    return edit([&](Document& d) { return d.add_arrow(from, to); });
}
bool Editor::remove_arrow(Id id) {
    return edit([&](Document& d) { return d.remove_arrow(id); });
}

bool Editor::begin_gesture() {
    if (gesture_active()) return false;
    gesture_start_ = doc_;
    return true;
}

bool Editor::end_gesture() {
    if (!gesture_active()) return false;
    Document start = std::move(*gesture_start_);
    gesture_start_.reset();
    if (doc_ != start) push_undo(std::move(start));
    return true;
}

bool Editor::cancel_gesture() {
    if (!gesture_active()) return false;
    Document start = std::move(*gesture_start_);
    gesture_start_.reset();
    restore(std::move(start));
    return true;
}

bool Editor::undo() {
    if (!can_undo()) return false;
    Document target = std::move(undo_.back());
    undo_.pop_back();
    redo_.push_back(doc_);
    restore(std::move(target));
    return true;
}

bool Editor::redo() {
    if (!can_redo()) return false;
    Document target = std::move(redo_.back());
    redo_.pop_back();
    undo_.push_back(doc_);
    restore(std::move(target));
    return true;
}

}  // namespace harita
