#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "image.hpp"
#include "shape.hpp"

namespace harita {

struct StoredImage {
    std::string bytes;  // dosyanın aynen kendisi (PNG/JPEG/WebP)
    ImageInfo info;
};

// Resimlerin yeri: belgeden AYRI. Belge ve geri al geçmişi yalnız ImageId numarası taşır; baytlar
// burada bir kez durur. Numaralar 1'den başlar, artar ve silinse bile yeniden kullanılmaz
// (geri al, silinmiş bir şekle bağlı numarayı geri getirebilir; numara başka resme kaymasın).
//
// Hata fırlatmaz: reddedilen resim std::nullopt döner ve depo değişmez.
class ImageStore {
public:
    // Baytları denetler (inspect_image) ve sınırlara bakar: adet, toplam bayt. Başarılıysa numarasını döner.
    std::optional<ImageId> add(std::string bytes, std::string* error = nullptr);

    const StoredImage* find(ImageId id) const;
    bool contains(ImageId id) const { return find(id) != nullptr; }

    // Resmi siler (yer açar); numarası bir daha verilmez. Yoksa false.
    bool erase(ImageId id);

    // Verilen numaralar DIŞINDAKİ tüm resimleri siler (kaydederken kullanılmayanları atmak için).
    void keep_only(const std::vector<ImageId>& keep);

    int count() const { return static_cast<int>(images_.size()); }
    std::size_t total_bytes() const { return total_bytes_; }
    const std::map<ImageId, StoredImage>& all() const { return images_; }

private:
    std::map<ImageId, StoredImage> images_;  // numaraya göre sıralı: çıktı belirli olur
    std::size_t total_bytes_ = 0;
    ImageId next_id_ = 1;
};

}  // namespace harita
