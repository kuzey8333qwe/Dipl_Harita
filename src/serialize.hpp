#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "document.hpp"

namespace harita {

// Dosya biçimi: sürümlü JSON. Sürüm 1:
//   { "format": "dipl-harita", "version": 1, "nextId": N,
//     "shapes": [ {id, kind, x, y, w, h, text, fill (null ya da "#rrggbb"), stroke} ... ],
//     "arrows": [ {id, from, to} ... ] }
// Görünüm (kaydırma/yakınlaştırma), seçim ve geri al geçmişi dosyaya YAZILMAZ.
constexpr int kFormatVersion = 1;

// Okunacak dosyanın üst sınırı (bayt). Sınırın üstü, ayrıştırmaya hiç başlamadan reddedilir.
constexpr std::size_t kMaxFileBytes = 32u * 1024u * 1024u;

// Belgeyi dosya metnine çevirir. Çıktı her zaman geçerli UTF-8/JSON'dur ve belirlidir:
// aynı belge aynı metni verir (dosya karşılaştırması ve sürüm denetimi için).
std::string to_json(const Document& doc);

// Dosya metnini belgeye çevirir. Metne GÜVENİLMEZ: dosya bozuk, kırpılmış, bilerek şişirilmiş ya da
// başka bir uygulamanın olabilir. Her kusurda (sözdizimi, sınır, tür, kimlik, ok bağı, UTF-8)
// std::nullopt döner ve `error` doluysa nedeni Türkçe yazılır; yarım belge asla dönmez.
// Çökme, sonsuz döngü ya da bellek patlaması olmaz: boyut, iç içelik ve düğüm sayısı sınırlıdır.
std::optional<Document> from_json(std::string_view text, std::string* error = nullptr);

// JSON metin değeri olarak yazar (tırnaklı, kaçışlı). Durum JSON'u (bridge) ile ortak kullanılır.
void append_json_string(std::string& out, const std::string& text);

}  // namespace harita
