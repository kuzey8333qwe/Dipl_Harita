#include "image.hpp"

#include <cstdint>

namespace harita {
namespace {

// Sınır denetimli bayt okuyucu: her okuma önce "yeterince bayt var mı" diye bakar.
// Bozuk dosyada sınır dışına okumak yerine `ok_` düşer ve sonuç 0 olur.
class Reader {
public:
    explicit Reader(std::string_view data) : data_(data) {}

    bool ok() const { return ok_; }
    std::size_t pos() const { return pos_; }
    std::size_t size() const { return data_.size(); }
    std::size_t remaining() const { return data_.size() - pos_; }

    void seek(std::size_t pos) {
        if (pos > data_.size()) {
            ok_ = false;
            return;
        }
        pos_ = pos;
    }
    void skip(std::size_t n) {
        if (n > remaining()) {
            ok_ = false;
            return;
        }
        pos_ += n;
    }

    std::uint32_t u8() { return read(1, false); }
    std::uint32_t be16() { return read(2, true); }
    std::uint32_t be32() { return read(4, true); }
    std::uint32_t le16() { return read(2, false); }
    std::uint32_t le24() { return read(3, false); }
    std::uint32_t le32() { return read(4, false); }

    bool tag(const char* expected) {  // 4 harflik etiket (RIFF, WEBP, IHDR ...)
        for (int i = 0; i < 4; ++i) {
            if (u8() != static_cast<unsigned char>(expected[i])) ok_ = false;
        }
        return ok_;
    }

private:
    std::uint32_t read(int n, bool big_endian) {
        if (!ok_ || static_cast<std::size_t>(n) > remaining()) {
            ok_ = false;
            return 0;
        }
        std::uint32_t value = 0;
        for (int i = 0; i < n; ++i) {
            const std::uint32_t byte = static_cast<unsigned char>(data_[pos_ + static_cast<std::size_t>(i)]);
            value |= big_endian ? byte << (8 * (n - 1 - i)) : byte << (8 * i);
        }
        pos_ += static_cast<std::size_t>(n);
        return value;
    }

    std::string_view data_;
    std::size_t pos_ = 0;
    bool ok_ = true;
};

struct Dimensions {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    bool found = false;
};

// --- PNG: 8 bayt imza, sonra ilk parça IHDR (uzunluk 13): en, boy ---
Dimensions png_dimensions(std::string_view bytes) {
    Reader r(bytes);
    static const unsigned char signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    for (unsigned char expected : signature) {
        if (r.u8() != expected) return {};
    }
    if (r.be32() != 13) return {};  // IHDR'nin uzunluğu her zaman 13
    if (!r.tag("IHDR")) return {};
    Dimensions d;
    d.width = r.be32();
    d.height = r.be32();
    d.found = r.ok();
    return d;
}

// --- JPEG: FF D8, sonra parçalar (FF işaret, 2 bayt uzunluk). SOF parçası boyutu taşır. ---
Dimensions jpeg_dimensions(std::string_view bytes) {
    Reader r(bytes);
    if (r.u8() != 0xFF || r.u8() != 0xD8) return {};

    while (r.ok() && r.remaining() > 0) {
        // İşaret: bir ya da birkaç FF (dolgu), sonra işaret baytı.
        if (r.u8() != 0xFF) return {};
        std::uint32_t marker = r.u8();
        while (r.ok() && marker == 0xFF) marker = r.u8();  // dolgu baytları
        if (!r.ok()) return {};

        if (marker == 0x00 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD8)) continue;  // uzunluksuz
        if (marker == 0xD9 || marker == 0xDA) return {};  // bitiş ya da tarama: boyut parçası gelmedi

        const std::uint32_t length = r.be16();  // uzunluk kendi 2 baytını da sayar
        if (!r.ok() || length < 2) return {};

        const bool is_sof = marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC;
        if (is_sof) {
            if (length < 8) return {};  // hassasiyet(1) + boy(2) + en(2) + bileşen sayısı(1)
            r.u8();                      // örnek hassasiyeti
            Dimensions d;
            d.height = r.be16();
            d.width = r.be16();
            d.found = r.ok();
            return d;
        }
        r.skip(length - 2);
    }
    return {};
}

// --- WebP: RIFF <boyut> WEBP, sonra ilk parça VP8 (kayıplı), VP8L (kayıpsız) ya da VP8X (genişletilmiş) ---
Dimensions webp_dimensions(std::string_view bytes) {
    Reader r(bytes);
    if (!r.tag("RIFF")) return {};
    const std::uint32_t riff_size = r.le32();
    if (static_cast<std::size_t>(riff_size) + 8 != bytes.size()) return {};  // dosya uzunluğu tutarlı olmalı
    if (!r.tag("WEBP")) return {};

    const std::uint32_t chunk_type = r.le32();
    const std::uint32_t chunk_size = r.le32();
    if (!r.ok() || chunk_size > r.remaining()) return {};

    const auto fourcc = [](const char* s) {
        return static_cast<std::uint32_t>(static_cast<unsigned char>(s[0])) |
               (static_cast<std::uint32_t>(static_cast<unsigned char>(s[1])) << 8) |
               (static_cast<std::uint32_t>(static_cast<unsigned char>(s[2])) << 16) |
               (static_cast<std::uint32_t>(static_cast<unsigned char>(s[3])) << 24);
    };

    Dimensions d;
    if (chunk_type == fourcc("VP8 ")) {
        if (chunk_size < 10) return {};
        r.skip(3);  // kare etiketi
        if (r.u8() != 0x9D || r.u8() != 0x01 || r.u8() != 0x2A) return {};  // başlangıç kodu
        d.width = r.le16() & 0x3FFF;   // üst 2 bit ölçek bilgisi
        d.height = r.le16() & 0x3FFF;
    } else if (chunk_type == fourcc("VP8L")) {
        if (chunk_size < 5) return {};
        if (r.u8() != 0x2F) return {};  // kayıpsız imza
        const std::uint32_t bits = r.le32();
        d.width = (bits & 0x3FFF) + 1;          // 14 bit, 1 eksik saklanır
        d.height = ((bits >> 14) & 0x3FFF) + 1;
    } else if (chunk_type == fourcc("VP8X")) {
        if (chunk_size < 10) return {};
        r.skip(4);  // bayraklar + ayrılmış
        d.width = r.le24() + 1;   // 24 bit, 1 eksik saklanır
        d.height = r.le24() + 1;
    } else {
        return {};
    }
    d.found = r.ok();
    return d;
}

}  // namespace

std::optional<ImageInfo> inspect_image(std::string_view bytes, std::string* error) {
    const auto fail = [&](const char* reason) -> std::optional<ImageInfo> {
        if (error != nullptr) *error = reason;
        return std::nullopt;
    };

    if (bytes.empty()) return fail("Resim dosyası boş.");
    if (bytes.size() > kMaxImageBytes) return fail("Resim çok büyük (en çok 8 MB).");

    ImageInfo info;
    Dimensions d;
    if (bytes.size() >= 8 && bytes.substr(0, 4) == std::string_view("\x89PNG", 4)) {
        info.format = ImageFormat::Png;
        d = png_dimensions(bytes);
    } else if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xFF &&
               static_cast<unsigned char>(bytes[1]) == 0xD8) {
        info.format = ImageFormat::Jpeg;
        d = jpeg_dimensions(bytes);
    } else if (bytes.size() >= 12 && bytes.substr(0, 4) == "RIFF" && bytes.substr(8, 4) == "WEBP") {
        info.format = ImageFormat::WebP;
        d = webp_dimensions(bytes);
    } else {
        return fail("Desteklenmeyen resim türü (yalnız PNG, JPEG ve WebP).");
    }

    if (!d.found) return fail("Resim başlığı bozuk ya da yarım.");
    if (d.width == 0 || d.height == 0) return fail("Resmin boyutu sıfır.");
    if (d.width > static_cast<std::uint32_t>(kMaxImageSide) || d.height > static_cast<std::uint32_t>(kMaxImageSide)) {
        return fail("Resmin boyutu çok büyük (en çok 10000 piksel).");
    }
    if (static_cast<long long>(d.width) * static_cast<long long>(d.height) > kMaxImagePixels) {
        return fail("Resmin piksel sayısı çok fazla (en çok 25 megapiksel).");
    }

    info.width = static_cast<int>(d.width);
    info.height = static_cast<int>(d.height);
    return info;
}

const char* image_extension(ImageFormat format) {
    switch (format) {
        case ImageFormat::Png: return "png";
        case ImageFormat::Jpeg: return "jpg";
        case ImageFormat::WebP: return "webp";
    }
    return "bin";
}

const char* image_mime(ImageFormat format) {
    switch (format) {
        case ImageFormat::Png: return "image/png";
        case ImageFormat::Jpeg: return "image/jpeg";
        case ImageFormat::WebP: return "image/webp";
    }
    return "application/octet-stream";
}

}  // namespace harita
