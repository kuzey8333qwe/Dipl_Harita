#include "bridge.hpp"

#include <cstdint>
#include <cstdio>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <algorithm>

#include "editor.hpp"
#include "image_store.hpp"
#include "serialize.hpp"
#include "suggest.hpp"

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

// Resim baytları belgeden ve geri al geçmişinden AYRI durur (şekil yalnız numara taşır).
harita::ImageStore& images() {
    static harita::ImageStore instance;
    return instance;
}

// Metin JSON dizgisine kaçışlanarak yazılır; yoksa içindeki " ya da \ çıktıyı bozar.
// Kaçış kuralı dosya yazıcısıyla ortaktır (serialize.cpp): iki yerde iki farklı kaçış olmasın.
void write_string(std::ostream& out, const std::string& text) {
    std::string escaped;
    harita::append_json_string(escaped, text);
    out << escaped;
}

// Dosyadan yükleme için ortak ara bellek: JavaScript baytları buraya yazar, çekirdek buradan okur.
std::vector<char>& load_buffer() {
    static std::vector<char> buffer;
    return buffer;
}

std::string& last_error() {
    static std::string message;
    return message;
}

void write_color(std::ostream& out, const harita::Color& color) {
    char hex[10];
    std::snprintf(hex, sizeof hex, "\"#%02x%02x%02x\"", color.r, color.g, color.b);
    out << hex;
}

// Dışarıdan gelen sayılar enum'a ya da renge çevrilmeden önce aralıkta mı diye bakılır.
bool valid_kind(int kind) { return kind >= 0 && kind <= 2; }
bool valid_rgb(int rgb) { return rgb >= 0 && rgb <= 0xFFFFFF; }

harita::Color color_from(int rgb) {
    return {static_cast<std::uint8_t>((rgb >> 16) & 0xFF),
            static_cast<std::uint8_t>((rgb >> 8) & 0xFF), static_cast<std::uint8_t>(rgb & 0xFF)};
}

// Genişliği korur, yüksekliği resmin en-boy oranına göre ayarlar. Sınırlara (1..100000) sığmazsa
// genişliği de ayarlar: çok uzun bir resim yüksekliğe, çok yatık bir resim alt sınıra göre oturur.
void fit_to_image(const harita::ImageInfo& info, double& w, double& h) {
    const double ratio = static_cast<double>(info.height) / static_cast<double>(info.width);
    h = w * ratio;
    if (h > harita::kMaxSize) {
        h = harita::kMaxSize;
        w = h / ratio;
    }
    if (h < harita::kMinSize) {
        h = harita::kMinSize;
        w = h / ratio;
    }
    w = std::clamp(w, harita::kMinSize, harita::kMaxSize);
}

}  // namespace

extern "C" {

HR_EXPORT void hr_reset() {
    editor() = harita::Editor{};
    images() = harita::ImageStore{};
}

HR_EXPORT int hr_add_shape(int kind, double x, double y, double w, double h) {
    if (!valid_kind(kind)) return 0;  // geçersiz sayıyı enum'a çevirme
    const auto id = editor().add_shape(static_cast<harita::ShapeKind>(kind), x, y, w, h);
    return id ? *id : harita::kNoId;
}

HR_EXPORT int hr_add_arrow(int from, int to) {
    const auto id = editor().add_arrow(from, to);
    return id ? *id : harita::kNoId;
}

HR_EXPORT int hr_remove(int id) { return editor().remove_shape(id) || editor().remove_arrow(id); }

HR_EXPORT int hr_set_text(int id, const char* utf8) {
    return utf8 != nullptr && editor().set_text(id, utf8);
}

HR_EXPORT int hr_set_kind(int id, int kind) {
    return valid_kind(kind) && editor().set_kind(id, static_cast<harita::ShapeKind>(kind));
}

HR_EXPORT int hr_set_fill(int id, int rgb) {
    if (rgb == -1) return editor().set_fill(id, std::nullopt);
    return valid_rgb(rgb) && editor().set_fill(id, color_from(rgb));
}

HR_EXPORT int hr_set_stroke(int id, int rgb) {
    return valid_rgb(rgb) && editor().set_stroke(id, color_from(rgb));
}

// Resim ekleme iki adımdır (hr_buffer ile aynı ara bellek, bkz. bridge.hpp):
//   p = hr_buffer(n); JS n baytı p'ye yazar; id = hr_add_image(n)
// Başarılıysa resmin numarası, değilse 0 (neden hr_last_error'da). Aynı içerik tekrar eklenirse
// eski numara döner. Resim eklemek belgeyi ve geri al geçmişini DEĞİŞTİRMEZ.
HR_EXPORT int hr_add_image(int length) {
    std::vector<char>& buffer = load_buffer();
    const auto release = [&] { std::vector<char>().swap(buffer); };

    if (length < 0 || static_cast<std::size_t>(length) + 1 > buffer.size()) {
        last_error() = "Resim okunamadı: ara bellek hazır değil.";
        release();
        return 0;
    }
    std::string error;
    const auto id = images().add(std::string(buffer.data(), static_cast<std::size_t>(length)), &error);
    release();
    if (!id) {
        last_error() = error;
        return 0;
    }
    last_error().clear();
    return *id;
}

// Şekle resim bağlar (image = 0: resmi kaldır). Resim depoda yoksa reddedilir. fit = 1 ise şekil resmin
// en-boy oranına getirilir (genişlik korunur, yükseklik oranla; sınırlara sığmazsa genişlik de ayarlanır).
// Bağlama ve boyut TEK geri al adımıdır.
HR_EXPORT int hr_set_image(int id, int image, int fit) {
    if (image != harita::kNoImage && !images().contains(image)) return 0;
    const harita::Shape* shape = editor().doc().find(id);
    if (shape == nullptr) return 0;

    const double old_w = shape->w;  // işaretçiyi sonradan kullanma: belge değişince geçersiz olabilir
    const double old_h = shape->h;
    double w = old_w;
    double h = old_h;
    if (fit != 0 && image != harita::kNoImage) fit_to_image(images().find(image)->info, w, h);

    if (!editor().begin_gesture()) return 0;  // başka bir hareket sürerken bağlanmaz
    const bool ok = editor().set_image(id, image) && (w == old_w && h == old_h ? true : editor().resize(id, w, h));
    if (!ok) {
        editor().cancel_gesture();
        return 0;
    }
    editor().end_gesture();
    return 1;
}

// Resmi olan yeni şekil: şekil ekleme + resim bağlama + boyutu orana getirme TEK geri al adımı.
// Genişlik `w` istenir, yükseklik resmin oranından gelir. Başarısızsa 0 ve harita değişmez.
HR_EXPORT int hr_add_image_shape(int kind, int image, double x, double y, double w) {
    if (!valid_kind(kind) || !images().contains(image)) return 0;
    double width = w;
    double height = w;
    if (!(w > 0)) return 0;  // NaN ve sıfır/negatif
    fit_to_image(images().find(image)->info, width, height);

    if (!editor().begin_gesture()) return 0;
    const auto id = editor().add_shape(static_cast<harita::ShapeKind>(kind), x, y, width, height);
    if (!id || !editor().set_image(*id, image)) {
        editor().cancel_gesture();
        return 0;
    }
    editor().end_gesture();
    return *id;
}

// Hiçbir şekil ve geri al/yinele adımı kullanmayan resimleri depodan atar (yer açar); atılan sayıyı döner.
// Şekli silmek resmi düşürmez, çünkü geri al şekli geri getirebilir: ancak geçmişten de çıkınca atılır.
// ÇAĞIRMA ZAMANI: yalnız resim yükleme turunun BAŞINDA; eklenen ama henüz şekle bağlanmamış resim
// "kullanılmıyor" görünür ve atılırdı.
HR_EXPORT int hr_prune_images() { return images().keep_only(editor().used_images()); }

HR_EXPORT int hr_image_size(int image) {
    const harita::StoredImage* found = images().find(image);
    return found == nullptr ? 0 : static_cast<int>(found->bytes.size());
}
// Dönen işaretçi resim silinene ya da depo değişene kadar geçerli; JS hemen kopyalamalı (bellek büyürse
// HEAPU8 görünümü de yenilenir, bkz. karar 25).
HR_EXPORT const char* hr_image_data(int image) {
    const harita::StoredImage* found = images().find(image);
    return found == nullptr ? nullptr : found->bytes.data();
}

HR_EXPORT int hr_move_to(int id, double x, double y) { return editor().move_to(id, x, y); }
HR_EXPORT int hr_resize(int id, double w, double h) { return editor().resize(id, w, h); }

HR_EXPORT int hr_shape_at(double x, double y) {
    const harita::Hit hit = editor().doc().hit_test({x, y}, 0);
    return hit.kind == harita::HitKind::Shape ? hit.id : harita::kNoId;
}

HR_EXPORT int hr_hit(double x, double y, double arrow_tolerance) {
    return editor().doc().hit_test({x, y}, arrow_tolerance).id;  // hiçbir şey yoksa kNoId
}

HR_EXPORT int hr_begin_gesture() { return editor().begin_gesture(); }
HR_EXPORT int hr_end_gesture() { return editor().end_gesture(); }
HR_EXPORT int hr_cancel_gesture() { return editor().cancel_gesture(); }

HR_EXPORT int hr_undo() { return editor().undo(); }
HR_EXPORT int hr_redo() { return editor().redo(); }

HR_EXPORT const char* hr_save_json() {
    static std::string json;  // dönen işaretçi yaşasın diye kalıcı
    json = harita::to_json(editor().doc(), images());
    return json.c_str();
}

HR_EXPORT char* hr_buffer(int size) {
    if (size < 0 || static_cast<std::size_t>(size) > harita::kMaxFileBytes) return nullptr;
    load_buffer().assign(static_cast<std::size_t>(size) + 1, '\0');  // +1: boş dosyada da geçerli işaretçi
    return load_buffer().data();
}

HR_EXPORT int hr_load_buffer(int length) {
    std::vector<char>& buffer = load_buffer();
    const auto release = [&] { std::vector<char>().swap(buffer); };  // büyük ara belleği tutma

    if (length < 0 || static_cast<std::size_t>(length) + 1 > buffer.size()) {
        last_error() = "Dosya okunamadı: ara bellek hazır değil.";
        release();
        return 0;
    }
    std::string error;
    auto map = harita::load_map(std::string_view(buffer.data(), static_cast<std::size_t>(length)), &error);
    release();
    if (!map) {
        last_error() = error;  // harita değişmedi: eski belge, geçmiş ve resimler olduğu gibi
        return 0;
    }
    // Dosyanın andığı resimler "eksik" olarak gelir; baytlar sonra hr_add_image ile (özet eşleşince) yerine oturur.
    // Eski haritanın resimleri atılır: numaralar yeni depoya göredir.
    editor() = harita::Editor(std::move(map->doc));
    images() = std::move(map->images);
    last_error().clear();
    return 1;
}

HR_EXPORT const char* hr_last_error() { return last_error().c_str(); }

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
        out << ",\"image\":" << shape.image << '}';
        separator = ",";
    }

    // Okun çizileceği doğruyu çekirdek hesaplar; yön yoksa (merkezler çakışık) "line" null olur.
    out << "],\"arrows\":[";
    separator = "";
    for (const harita::Arrow& arrow : editor().doc().arrows()) {
        out << separator << "{\"id\":" << arrow.id << ",\"from\":" << arrow.from
            << ",\"to\":" << arrow.to << ",\"line\":";
        if (const auto line = editor().doc().arrow_segment(arrow.id)) {
            out << '[' << line->a.x << ',' << line->a.y << ',' << line->b.x << ',' << line->b.y
                << ']';
        } else {
            out << "null";
        }
        out << '}';
        separator = ",";
    }
    // Depodaki resimler: baytlar JSON'a girmez (hr_image_data ile alınır), yalnız bilgi.
    out << "],\"images\":[";
    separator = "";
    for (const auto& [id, image] : images().all()) {
        out << separator << "{\"id\":" << id << ",\"w\":" << image.info.width << ",\"h\":" << image.info.height
            << ",\"mime\":\"" << harita::image_mime(image.info.format) << "\",\"sha\":\"" << image.sha256
            << "\",\"missing\":" << (image.missing ? "true" : "false") << "}";
        separator = ",";
    }
    out << "],\"canUndo\":" << (editor().can_undo() ? "true" : "false")
        << ",\"canRedo\":" << (editor().can_redo() ? "true" : "false") << '}';

    json = out.str();
    return json.c_str();
}

// Öneriler ayrı işlevde: durum JSON'u her çizimde okunur, öneri taraması (en kötü durumda karesel) ise
// yalnız arayüz isteyince (panel açıkken, düzenleme duraklayınca) çalışsın. Belgeyi değiştirmez.
HR_EXPORT const char* hr_suggestions_json() {
    static std::string json;
    std::string out = "{\"suggestions\":[";
    const char* separator = "";
    for (const harita::Suggestion& suggestion : harita::suggest(editor().doc())) {
        out += separator;
        out += "{\"kind\":\"";
        out += harita::suggestion_code(suggestion.kind);
        out += "\",\"shapes\":[";
        const char* id_separator = "";
        for (const harita::Id id : suggestion.shapes) {
            out += id_separator;
            out += std::to_string(id);
            id_separator = ",";
        }
        out += "],\"text\":";
        harita::append_json_string(out, suggestion.text);
        out += '}';
        separator = ",";
    }
    out += "]}";
    json = std::move(out);
    return json.c_str();
}
}
