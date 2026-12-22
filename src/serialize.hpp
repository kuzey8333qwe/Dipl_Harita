#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "document.hpp"
#include "image_store.hpp"

namespace harita {

// Dosya biçimi: sürümlü JSON. Sürüm 2:
//   { "format": "dipl-harita", "version": 2, "nextId": N,
//     "images": [ {sha256, format ("png"|"jpeg"|"webp"), w, h} ... ],
//     "shapes": [ {id, kind, x, y, w, h, text, fill (null ya da "#rrggbb"), stroke,
//                  image (isteğe bağlı: "images" içindeki bir sha256)} ... ],
//     "arrows": [ {id, from, to} ... ] }
// Resim BAYTLARI bu dosyada YOKTUR: her resim yanında `resim-<sha256>.<uzantı>` adlı ayrı bir dosyadır
// ve haritada özetiyle (SHA-256) anılır. Dosyayı açarken yanındaki resim dosyaları özetle eşlenir; elde
// olmayan resim "eksik" kalır (harita yine açılır, şekil resme bağlı kalır, gri yer tutucu çizilir).
// Sürüm 1 (resimsiz) dosyaları okunmaya devam eder.
// Görünüm (kaydırma/yakınlaştırma), seçim ve geri al geçmişi dosyaya YAZILMAZ.
constexpr int kFormatVersion = 2;

// Okunacak dosyanın üst sınırı (bayt). Sınırın üstü, ayrıştırmaya hiç başlamadan reddedilir.
constexpr std::size_t kMaxFileBytes = 32u * 1024u * 1024u;

// Belgeyi dosya metnine çevirir. Çıktı her zaman geçerli UTF-8/JSON'dur ve belirlidir:
// aynı belge aynı metni verir (dosya karşılaştırması ve sürüm denetimi için).
// `images`: şekillerin resim numaralarını özete çevirmek için. YALNIZ belgenin kullandığı resimler
// yazılır (artan numara sırasıyla); depoda olmayan numara yazılmaz (şekil resimsiz kaydedilir).
std::string to_json(const Document& doc, const ImageStore& images);
// Resimsiz kısa yol (resim taşımayan belgeler ve testler için): boş depo ile aynı.
std::string to_json(const Document& doc);

// Okunan harita: belge + resim deposu. Dosyanın andığı her resim depoda "eksik" (missing) kayıt olarak
// durur; baytlar sonradan ImageStore::add ile (özet eşleşince) yerine oturur. Şekillerin resim numaraları
// bu depoya göredir.
struct LoadedMap {
    Document doc;
    ImageStore images;
};

// Dosya metnini haritaya çevirir. Metne GÜVENİLMEZ: dosya bozuk, kırpılmış, bilerek şişirilmiş ya da
// başka bir uygulamanın olabilir. Her kusurda (sözdizimi, sınır, tür, kimlik, ok bağı, UTF-8, resim
// anılışı) std::nullopt döner ve `error` doluysa nedeni Türkçe yazılır; yarım belge asla dönmez.
// Çökme, sonsuz döngü ya da bellek patlaması olmaz: boyut, iç içelik ve düğüm sayısı sınırlıdır.
std::optional<LoadedMap> load_map(std::string_view text, std::string* error = nullptr);

// Yalnız belge (resim deposu atılır; şekillerin resim numaraları yine de korunur). Resim isteyen
// load_map kullanır.
std::optional<Document> from_json(std::string_view text, std::string* error = nullptr);

// JSON metin değeri olarak yazar (tırnaklı, kaçışlı). Durum JSON'u (bridge) ile ortak kullanılır.
void append_json_string(std::string& out, const std::string& text);

}  // namespace harita
