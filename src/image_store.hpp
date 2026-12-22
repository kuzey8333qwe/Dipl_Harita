#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "image.hpp"
#include "shape.hpp"

namespace harita {

struct StoredImage {
    std::string bytes;   // dosyanın aynen kendisi (PNG/JPEG/WebP)
    ImageInfo info;
    std::string sha256;  // bytes'ın özeti (64 küçük harfli onaltılık); dosya adı ve kayıttaki anılış bununla
    // Harita dosyası bu resmi anıyor ama resim dosyası yanında yoktu: baytlar boş, bilgi dosyadan gelir.
    // Şekil resme bağlı kalır (kayıtta anılış kaybolmaz); resim dosyası sonradan bulunup eklenirse
    // (aynı özet) yerine oturur. Çizimde "resim dosyası yok" yer tutucusu görünür.
    bool missing = false;
};

// Resimlerin yeri: belgeden AYRI. Belge ve geri al geçmişi yalnız ImageId numarası taşır; baytlar
// burada bir kez durur. Numaralar 1'den başlar, artar ve silinse bile yeniden kullanılmaz
// (geri al, silinmiş bir şekle bağlı numarayı geri getirebilir; numara başka resme kaymasın).
//
// Hata fırlatmaz: reddedilen resim std::nullopt döner ve depo değişmez.
class ImageStore {
public:
    // Baytları denetler (inspect_image) ve sınırlara bakar: adet, toplam bayt. Başarılıysa numarasını döner.
    // AYNI içerik (aynı özet) ikinci kez eklenirse yeni kopya açılmaz, mevcut numara döner: aynı resmi
    // on şekle koymak on kopya değil bir kopya tutar (ve kayıtta tek dosya olur).
    std::optional<ImageId> add(std::string bytes, std::string* error = nullptr);

    // Resmi anan ama dosyası elde olmayan bir kayıt açar (haritayı resimsiz açarken). Özet 64 küçük harfli
    // onaltılık, boyutlar sınırların içinde olmalı. Aynı özet zaten varsa onun numarası döner.
    std::optional<ImageId> add_missing(const std::string& sha256, ImageFormat format, int width, int height,
                                       std::string* error = nullptr);

    // Baytları, özeti tutan EKSİK bir kayda yerleştirir. Doğru resim, ama anılmayan (ya da zaten dolu) bir
    // dosyaysa false döner ve depo değişmez; `error` nedeni yazar. Bozuk resim de false.
    bool fill_missing(std::string bytes, std::string* error = nullptr);

    const StoredImage* find(ImageId id) const;
    // Özetle arar (kayıt dosyasından okurken resim dosyasını anılışına bağlamak için). Yoksa kNoImage.
    ImageId find_by_hash(const std::string& sha256) const;
    bool contains(ImageId id) const { return find(id) != nullptr; }

    // Resmi siler (yer açar); numarası bir daha verilmez. Yoksa false.
    bool erase(ImageId id);

    // Verilen numaralar DIŞINDAKİ tüm resimleri siler; silinen sayısını döner.
    int keep_only(const std::set<ImageId>& keep);

    int count() const { return static_cast<int>(images_.size()); }
    std::size_t total_bytes() const { return total_bytes_; }
    const std::map<ImageId, StoredImage>& all() const { return images_; }

private:
    std::map<ImageId, StoredImage> images_;  // numaraya göre sıralı: çıktı belirli olur
    std::size_t total_bytes_ = 0;
    ImageId next_id_ = 1;
};

}  // namespace harita
