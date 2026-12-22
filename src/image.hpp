#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "shape.hpp"

namespace harita {

// Resim sınırları. Dışarıdan (dosya seçici, sürükle-bırak, kayıt dosyası) gelen resim bunları aşamaz.
constexpr std::size_t kMaxImageBytes = 8u * 1024 * 1024;           // tek resim: 8 MB
constexpr std::size_t kMaxTotalImageBytes = 32u * 1024 * 1024;      // depodaki hepsi: 32 MB
constexpr int kMaxImages = 200;
constexpr int kMaxImageSide = 10000;                                // en ya da boy, piksel
constexpr long long kMaxImagePixels = 25LL * 1000 * 1000;           // en x boy: ~25 megapiksel (RGBA ~100 MB)

// Yalnız bu üç biçim kabul edilir. SVG yok (içinde betik taşıyabilir), GIF yok (kapsam dışı).
enum class ImageFormat { Png, Jpeg, WebP };

struct ImageInfo {
    ImageFormat format = ImageFormat::Png;
    int width = 0;
    int height = 0;
};

// Baytların başlığına bakıp biçimi ve piksel boyutunu okur. Dosya adına ya da bildirilen türe
// GÜVENMEZ: yalnız baytlar konuşur. Bilinmeyen biçim, bozuk/kırpık başlık, sıfır ya da sınır üstü
// boyut için std::nullopt döner ve `error` doluysa nedeni yazar. Hiçbir koşulda sınır dışı okumaz.
//
// Bu bir ÇÖZÜCÜ DEĞİL: piksel verisinin sağlam olduğunu söylemez, yalnız "başlığı doğru PNG/JPEG/WebP
// ve boyutu makul" der. Çözme işini tarayıcı yapar (bozuk piksel verisi orada güvenle başarısız olur).
std::optional<ImageInfo> inspect_image(std::string_view bytes, std::string* error = nullptr);

// Dosya uzantısı olarak kullanılacak ad: "png", "jpg", "webp".
const char* image_extension(ImageFormat format);
// MIME türü: "image/png", "image/jpeg", "image/webp".
const char* image_mime(ImageFormat format);

}  // namespace harita
