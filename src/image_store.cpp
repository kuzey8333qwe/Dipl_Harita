#include "image_store.hpp"

#include <algorithm>
#include <utility>

namespace harita {

std::optional<ImageId> ImageStore::add(std::string bytes, std::string* error) {
    const auto fail = [&](const char* reason) -> std::optional<ImageId> {
        if (error != nullptr) *error = reason;
        return std::nullopt;
    };

    const auto info = inspect_image(bytes, error);
    if (!info) return std::nullopt;

    if (count() >= kMaxImages) return fail("Çok fazla resim var (en çok 200).");
    if (bytes.size() > kMaxTotalImageBytes - total_bytes_) return fail("Resimlerin toplam boyutu çok büyük (en çok 32 MB).");
    if (next_id_ > kMaxImageId) return fail("Resim numaraları tükendi.");

    const ImageId id = next_id_++;
    total_bytes_ += bytes.size();
    images_.emplace(id, StoredImage{std::move(bytes), *info});
    return id;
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

void ImageStore::keep_only(const std::vector<ImageId>& keep) {
    for (auto it = images_.begin(); it != images_.end();) {
        if (std::find(keep.begin(), keep.end(), it->first) == keep.end()) {
            total_bytes_ -= it->second.bytes.size();
            it = images_.erase(it);
        } else {
            ++it;
        }
    }
}

}  // namespace harita
