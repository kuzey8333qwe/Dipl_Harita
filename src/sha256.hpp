#pragma once

#include <string>
#include <string_view>

namespace harita {

// SHA-256 (FIPS 180-4) özeti, 64 karakterlik küçük harfli onaltılık metin olarak.
// Kullanım yeri: resim dosyasının adı ve kayıt dosyasındaki anılışı içeriğinin özetidir
// ("resim-<özet>.png"); böylece iki farklı haritanın resimleri karışmaz ve değiştirilmiş
// bir resim dosyası özet tutmadığı için fark edilir. Güvenlik amacı: DOSYANIN DEĞİŞİP
// DEĞİŞMEDİĞİNİ anlamak (kimlik doğrulama ya da parola için kullanılmaz).
std::string sha256_hex(std::string_view data);

}  // namespace harita
