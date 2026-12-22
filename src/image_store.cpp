#include "image_store.hpp"

#include <algorithm>
#include <utility>

#include "sha256.hpp"

namespace harita {

std::optional<ImageId> ImageStore::add(std::string bytes, std::string* error) {
    const auto fail = [&](const char* reason) -> std::optional<ImageId> {
        if (error != nullptr) *error = reason;
        return std::nullopt;
    };

    const auto info = inspect_image(bytes, error);
    if (!info) return std::nullopt;

    std::string digest = sha256_hex(bytes);
    if (const ImageId existing = find_by_hash(digest); existing != kNoImage) {
        StoredImage& found = images_.at(existing);
        if (!found.missing) return existing;  // aynı içerik
        // Haritanın anıp da bulamadığı resim şimdi geldi: yerine otursun.
        if (bytes.size() > kMaxTotalImageBytes - total_bytes_) return fail("Resimlerin toplam boyutu çok büyük (en çok 32 MB).");
        total_bytes_ += bytes.size();
        found.bytes = std::move(bytes);
        found.info = *info;
        found.missing = false;
        return existing;
    }

    if (count() >= kMaxImages) return fail("Çok fazla resim var (en çok 200).");
    if (bytes.size() > kMaxTotalImageBytes - total_bytes_) return fail("Resimlerin toplam boyutu çok büyük (en çok 32 MB).");
    if (next_id_ > kMaxImageId) return fail("Resim numaraları tükendi.");

    const ImageId id = next_id_++;
    total_bytes_ += bytes.size();
    images_.emplace(id, StoredImage{std::move(bytes), *info, std::move(digest)});
    return id;
}

std::optional<ImageId> ImageStore::add_missing(const std::string& sha256, ImageFormat format, int width, int height,
                                                   std::string* error) {
    const auto fail = [&](const char* reason) -> std::optional<ImageId> {
        if (error != nullptr) *error = reason;
        return std::nullopt;
    };
    const bool hex = sha256.size() == 64 && std::all_of(sha256.begin(), sha256.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    });
    if (!hex) return fail("Resim özeti geçersiz (64 küçük harfli onaltılık karakter olmalı).");
    if (width < 1 || height < 1 || width > kMaxImageSide || height > kMaxImageSide ||
        static_cast<long long>(width) * height > kMaxImagePixels) {
        return fail("Anılan resmin boyutu geçersiz.");
    }
    if (const ImageId existing = find_by_hash(sha256); existing != kNoImage) return existing;
    if (count() >= kMaxImages) return fail("Çok fazla resim var (en çok 200).");
    if (next_id_ > kMaxImageId) return fail("Resim numaraları tükendi.");

    const ImageId id = next_id_++;
    StoredImage image;
    image.info = {format, width, height};
    image.sha256 = sha256;
    image.missing = true;
    images_.emplace(id, std::move(image));
    return id;
}

bool ImageStore::fill_missing(std::string bytes, std::string* error) {
    const auto info = inspect_image(bytes, error);
    if (!info) return false;
    const std::string digest = sha256_hex(bytes);
    const ImageId id = find_by_hash(digest);
    if (id == kNoImage || !images_.at(id).missing) {
        if (error != nullptr) *error = "Bu resim haritada anılmıyor ya da zaten yerinde.";
        return false;
    }
    if (bytes.size() > kMaxTotalImageBytes - total_bytes_) {
        if (error != nullptr) *error = "Resimlerin toplam boyutu çok büyük (en çok 32 MB).";
        return false;
    }
    StoredImage& found = images_.at(id);
    total_bytes_ += bytes.size();
    found.bytes = std::move(bytes);
    found.info = *info;
    found.missing = false;
    return true;
}

ImageId ImageStore::find_by_hash(const std::string& sha256) const {
    for (const auto& [id, image] : images_) {
        if (image.sha256 == sha256) return id;
    }
    return kNoImage;
}

const StoredImage* ImageStore::find(ImageId id) const {
    const auto it = images_.find(id);
    return it == images_.end() ? nullptr : &it->second;
}

bool ImageStore::erase(ImageId id) {
    const auto it = images_.find(id);
    if (it == images_.end()) return false;
    total_bytes_ -= it->second.bytes.size();
    images_.erase(it);
    return true;
}

int ImageStore::keep_only(const std::set<ImageId>& keep) {
    int removed = 0;
    for (auto it = images_.begin(); it != images_.end();) {
        if (keep.count(it->first) == 0) {
            total_bytes_ -= it->second.bytes.size();
            it = images_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

}  // namespace harita
