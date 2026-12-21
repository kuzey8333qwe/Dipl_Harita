#include "bridge.hpp"

#include <cstdio>
#include <locale>
#include <sstream>
#include <string>

#include "editor.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define HR_EXPORT EMSCRIPTEN_KEEPALIVE  // derleyici bu işlevi silmesin, JS görebilsin
#else
#define HR_EXPORT
#endif

namespace {

harita::Editor& editor() {
    static harita::Editor instance;
    return instance;
}

// Metin JSON dizgisine kaçışlanarak yazılır; yoksa içindeki " ya da \ çıktıyı bozar.
void write_string(std::ostream& out, const std::string& text) {
    out << '"';
    for (char c : text) {
        if (c == '"' || c == '\\') {
            out << '\\' << c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char escaped[8];
            std::snprintf(escaped, sizeof escaped, "\\u%04x", static_cast<unsigned char>(c));
            out << escaped;
        } else {
            out << c;
        }
    }
    out << '"';
}

void write_color(std::ostream& out, const harita::Color& color) {
    char hex[10];
    std::snprintf(hex, sizeof hex, "\"#%02x%02x%02x\"", color.r, color.g, color.b);
    out << hex;
}

}  // namespace

extern "C" {

HR_EXPORT void hr_reset() { editor() = harita::Editor{}; }

HR_EXPORT int hr_add_shape(int kind, double x, double y, double w, double h) {
    if (kind < 0 || kind > 2) return 0;  // geçersiz sayıyı enum'a çevirme
    const auto id = editor().add_shape(static_cast<harita::ShapeKind>(kind), x, y, w, h);
    return id ? *id : harita::kNoId;
}

HR_EXPORT int hr_set_text(int id, const char* utf8) {
    return utf8 != nullptr && editor().set_text(id, utf8);
}

HR_EXPORT int hr_move_to(int id, double x, double y) { return editor().move_to(id, x, y); }

HR_EXPORT int hr_shape_at(double x, double y) {
    const harita::Hit hit = editor().doc().hit_test({x, y}, 0);
    return hit.kind == harita::HitKind::Shape ? hit.id : harita::kNoId;
}

HR_EXPORT int hr_begin_gesture() { return editor().begin_gesture(); }
HR_EXPORT int hr_end_gesture() { return editor().end_gesture(); }
HR_EXPORT int hr_cancel_gesture() { return editor().cancel_gesture(); }

HR_EXPORT const char* hr_state_json() {
    static std::string json;  // dönen işaretçi yaşasın diye işlevin dışında da kalıcı
    std::ostringstream out;
    out.imbue(std::locale::classic());  // ondalık ayıracı her dilde nokta olsun
    out.precision(17);

    out << "{\"shapes\":[";
    const char* separator = "";
    for (const harita::Shape& shape : editor().doc().shapes()) {
        out << separator << "{\"id\":" << shape.id << ",\"kind\":" << static_cast<int>(shape.kind)
            << ",\"x\":" << shape.x << ",\"y\":" << shape.y << ",\"w\":" << shape.w
            << ",\"h\":" << shape.h << ",\"text\":";
        write_string(out, shape.text);
        out << ",\"fill\":";
        if (shape.fill) {
            write_color(out, *shape.fill);
        } else {
            out << "null";
        }
        out << ",\"stroke\":";
        write_color(out, shape.stroke);
        out << '}';
        separator = ",";
    }
    out << "]}";

    json = out.str();
    return json.c_str();
}
}
