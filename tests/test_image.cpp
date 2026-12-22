// Resim başlığı denetimi (PNG/JPEG/WebP) ve resim deposu.
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "image.hpp"
#include "image_store.hpp"
#include "mini_test.hpp"

using namespace harita;

namespace {

std::string be32(std::uint32_t v) {
    std::string s;
    for (int shift = 24; shift >= 0; shift -= 8) s += static_cast<char>((v >> shift) & 0xFF);
    return s;
}
std::string le(std::uint32_t v, int bytes) {
    std::string s;
    for (int i = 0; i < bytes; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF);
    return s;
}

// Gerçek bir PNG değil (piksel verisi yok); yalnız başlığı geçerli: denetçi bunu görür.
std::string png(std::uint32_t w, std::uint32_t h) {
    std::string s("\x89PNG\r\n\x1A\n", 8);
    s += be32(13) + "IHDR" + be32(w) + be32(h) + std::string("\x08\x06\x00\x00\x00", 5);
    s += be32(0) + "IEND";
    return s;
}

// FF D8, bir APP0 parçası, SOF0, tarama.
std::string jpeg(std::uint32_t w, std::uint32_t h) {
    std::string s("\xFF\xD8", 2);
    s += std::string("\xFF\xE0", 2) + std::string("\x00\x10", 2) + "JFIF" + std::string("\0\x01\x01\0\0\x01\0\x01\0\0", 10);
    s += std::string("\xFF\xC0", 2) + std::string("\x00\x11", 2) + "\x08";
    s += static_cast<char>(h >> 8);
    s += static_cast<char>(h & 0xFF);
    s += static_cast<char>(w >> 8);
    s += static_cast<char>(w & 0xFF);
    s += std::string("\x03\x01\x22\x00\x02\x11\x01\x03\x11\x01", 10);
    s += std::string("\xFF\xDA\x00\x02\xFF\xD9", 6);
    return s;
}

std::string riff(const std::string& chunks) {
    return "RIFF" + le(static_cast<std::uint32_t>(4 + chunks.size()), 4) + "WEBP" + chunks;
}
std::string webp_lossy(std::uint32_t w, std::uint32_t h) {
    std::string payload = std::string("\x30\x01\x00", 3) + std::string("\x9D\x01\x2A", 3) + le(w, 2) + le(h, 2) + std::string(4, '\0');
    return riff("VP8 " + le(static_cast<std::uint32_t>(payload.size()), 4) + payload);
}
std::string webp_lossless(std::uint32_t w, std::uint32_t h) {
    std::string payload = "\x2F" + le((w - 1) | ((h - 1) << 14), 4) + std::string(4, '\0');
    return riff("VP8L" + le(static_cast<std::uint32_t>(payload.size()), 4) + payload);
}
std::string webp_extended(std::uint32_t w, std::uint32_t h) {
    std::string payload = std::string(4, '\0') + le(w - 1, 3) + le(h - 1, 3);
    return riff("VP8X" + le(static_cast<std::uint32_t>(payload.size()), 4) + payload);
}

std::string error_of(const std::string& bytes) {
    std::string error;
    CHECK(!inspect_image(bytes, &error).has_value());
    CHECK(!error.empty());
    return error;
}
bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

}  // namespace

TEST(inspect_reads_png_size) {
    const auto info = inspect_image(png(640, 480));
    CHECK(info.has_value());
    if (!info) return;
    CHECK(info->format == ImageFormat::Png);
    CHECK_EQ(640, info->width);
    CHECK_EQ(480, info->height);
}

TEST(inspect_reads_jpeg_size) {
    const auto info = inspect_image(jpeg(1920, 1080));
    CHECK(info.has_value());
    if (!info) return;
    CHECK(info->format == ImageFormat::Jpeg);
    CHECK_EQ(1920, info->width);
    CHECK_EQ(1080, info->height);
}

TEST(inspect_reads_all_three_webp_kinds) {
    for (const std::string& file : {webp_lossy(300, 200), webp_lossless(300, 200), webp_extended(300, 200)}) {
        const auto info = inspect_image(file);
        CHECK(info.has_value());
        if (!info) continue;
        CHECK(info->format == ImageFormat::WebP);
        CHECK_EQ(300, info->width);
        CHECK_EQ(200, info->height);
    }
}

TEST(inspect_jpeg_skips_fill_bytes_and_other_segments) {
    // FF dolgu baytları ve COM parçası SOF'tan önce gelebilir.
    std::string s("\xFF\xD8\xFF\xFF\xFF\xFE", 6);       // dolgu + COM
    s += std::string("\x00\x05" "abc", 5);               // COM: uzunluk 5 = 2 + 3 bayt
    s += jpeg(50, 60).substr(2 + 18);                    // SOI ve APP0'ı at, SOF'tan devam et
    const auto info = inspect_image(s);
    CHECK(info.has_value());
    if (info) CHECK_EQ(50, info->width);
}

TEST(inspect_rejects_unsupported_formats) {
    CHECK(contains(error_of("<svg xmlns='http://www.w3.org/2000/svg'><script>alert(1)</script></svg>"), "Desteklenmeyen"));
    CHECK(contains(error_of("GIF89a" + std::string(30, '\0')), "Desteklenmeyen"));
    CHECK(contains(error_of("BM" + std::string(40, '\0')), "Desteklenmeyen"));            // BMP
    CHECK(contains(error_of("%PDF-1.7 " + std::string(30, 'x')), "Desteklenmeyen"));
    CHECK(contains(error_of("MZ" + std::string(60, '\0')), "Desteklenmeyen"));            // çalıştırılabilir
    CHECK(contains(error_of("düz yazı, resim değil"), "Desteklenmeyen"));
    CHECK(contains(error_of(""), "boş"));
}

TEST(inspect_ignores_the_claimed_name_only_bytes_count) {
    // Başı SVG ile başlayan "png": imzası PNG değilse PNG sayılmaz.
    CHECK(!inspect_image("<svg>" + png(10, 10)).has_value());
    // RIFF ama WAVE (ses): WebP değil
    std::string wave = "RIFF" + le(4, 4) + "WAVE";
    CHECK(!inspect_image(wave).has_value());
}

TEST(inspect_rejects_truncated_headers) {
    // Geçerli dosyaların her ön eki: ya geçerli çıkar ya da reddedilir, asla çökmez ve sınır aşmaz.
    for (const std::string& file : {png(64, 64), jpeg(64, 64), webp_lossy(64, 64), webp_lossless(64, 64), webp_extended(64, 64)}) {
        int accepted = 0;
        for (std::size_t length = 0; length < file.size(); ++length) {
            if (inspect_image(file.substr(0, length)).has_value()) ++accepted;
        }
        // PNG ve JPEG'de başlık okunduktan sonra kırpılmış dosya "başlığı geçerli" sayılabilir (bkz. başlık notu);
        // WebP'de RIFF boyutu tutmadığı için hiçbir kırpık kabul edilmez.
        if (file.substr(0, 4) == "RIFF") CHECK_EQ(0, accepted);
    }
    CHECK(!inspect_image(png(64, 64).substr(0, 20)).has_value());  // IHDR boyutunun ortasında
    CHECK(!inspect_image(jpeg(64, 64).substr(0, 28)).has_value());  // en baytları eksik
    CHECK(inspect_image(jpeg(64, 64).substr(0, 30)).has_value());   // boyut tam: başlık yeter (çözme tarayıcıda)
}

TEST(inspect_rejects_zero_and_oversized_dimensions) {
    CHECK(contains(error_of(png(0, 10)), "sıfır"));
    CHECK(contains(error_of(png(10, 0)), "sıfır"));
    CHECK(contains(error_of(jpeg(0, 10)), "sıfır"));
    CHECK(contains(error_of(png(10001, 10)), "çok büyük"));
    CHECK(contains(error_of(png(10, 10001)), "çok büyük"));
    CHECK(contains(error_of(png(4294967295u, 4294967295u)), "çok büyük"));  // 32 bit taşma denemesi
    CHECK(contains(error_of(png(6000, 6000)), "piksel"));                    // 36 MP > 25 MP
    CHECK(inspect_image(png(5000, 5000)).has_value());                       // tam 25 MP
    CHECK(!inspect_image(png(5001, 5000)).has_value());
    CHECK(inspect_image(png(10000, 2500)).has_value());                      // 25 MP, en uzun kenar sınırda
    CHECK(contains(error_of(webp_extended(16777216, 16777216)), "çok büyük"));  // 24 bit tavan
}

TEST(inspect_rejects_bad_png_header) {
    std::string wrong_length = png(10, 10);
    wrong_length.replace(8, 4, be32(14));  // IHDR uzunluğu 13 olmalı
    CHECK(!inspect_image(wrong_length).has_value());

    std::string wrong_name = png(10, 10);
    wrong_name.replace(12, 4, "IDAT");
    CHECK(!inspect_image(wrong_name).has_value());

    std::string wrong_signature = png(10, 10);
    wrong_signature[4] = '\0';  // \r\n\x1A\n bozuk (metin kipi dönüşümü izi)
    CHECK(!inspect_image(wrong_signature).has_value());
}

TEST(inspect_rejects_bad_jpeg_structure) {
    CHECK(!inspect_image(std::string("\xFF\xD8\xFF", 3)).has_value());                       // yarım
    CHECK(!inspect_image(std::string("\xFF\xD8\x00\x00\x00", 5)).has_value());               // işaret FF değil
    CHECK(!inspect_image(std::string("\xFF\xD8\xFF\xDA\x00\x02", 6)).has_value());           // SOF gelmeden tarama
    CHECK(!inspect_image(std::string("\xFF\xD8\xFF\xD9", 4)).has_value());                   // SOF gelmeden bitiş
    CHECK(!inspect_image(std::string("\xFF\xD8\xFF\xE0\x00\x01" + std::string(10, '\0'))).has_value());  // uzunluk < 2
    CHECK(!inspect_image(std::string("\xFF\xD8\xFF\xE0\xFF\xFF", 6)).has_value());           // uzunluk dosyadan büyük

    // SOF ama 'uzunluk' çok küçük (sonraki baytlar başka parçaya ait olurdu)
    std::string short_sof = std::string("\xFF\xD8\xFF\xC0\x00\x04", 6) + std::string(10, '\x10');
    CHECK(!inspect_image(short_sof).has_value());
    // DHT (C4), JPG (C8) ve DAC (CC) boyut taşımaz: SOF sayılmamalı
    for (const char* marker : {"\xC4", "\xC8", "\xCC"}) {
        std::string s = std::string("\xFF\xD8\xFF", 3) + marker + std::string("\x00\x11\x08\x00\x40\x00\x40\x03", 8) + std::string(20, '\x01');
        CHECK(!inspect_image(s).has_value());
    }
}

TEST(inspect_rejects_bad_webp) {
    std::string wrong_riff_size = webp_lossy(10, 10);
    wrong_riff_size.replace(4, 4, le(5, 4));
    CHECK(!inspect_image(wrong_riff_size).has_value());
    CHECK(!inspect_image(webp_lossy(10, 10) + "x").has_value());          // sonda fazlalık

    std::string unknown_chunk = riff("ABCD" + le(4, 4) + std::string(4, '\0'));
    CHECK(!inspect_image(unknown_chunk).has_value());

    std::string bad_start_code = webp_lossy(10, 10);
    bad_start_code[23] = '\x00';  // 9D 01 2A kodunun ilk baytı
    CHECK(!inspect_image(bad_start_code).has_value());

    std::string bad_lossless_signature = webp_lossless(10, 10);
    bad_lossless_signature[20] = '\x00';
    CHECK(!inspect_image(bad_lossless_signature).has_value());

    // Parça boyutu dosyadan büyük
    std::string oversized_chunk = "RIFF" + le(4 + 8 + 4, 4) + "WEBP" + "VP8L" + le(1000, 4) + std::string(4, '\0');
    CHECK(!inspect_image(oversized_chunk).has_value());
}

TEST(inspect_rejects_oversized_file_before_looking_inside) {
    std::string big = png(10, 10) + std::string(kMaxImageBytes, '\0');
    CHECK(contains(error_of(big), "8 MB"));
}

TEST(inspect_survives_random_corruption) {
    // Deterministik bozma: hiçbir değişiklik çökertmemeli. Kabul edilen sonuç sınırların içinde olmalı.
    std::uint64_t state = 0x9E3779B97F4A7C15ull;
    const auto next = [&] {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return static_cast<std::uint32_t>(state >> 11);
    };
    const std::vector<std::string> bases = {png(64, 48), jpeg(64, 48), webp_lossy(64, 48), webp_lossless(64, 48), webp_extended(64, 48)};
    for (int round = 0; round < 20000; ++round) {
        std::string file = bases[next() % bases.size()];
        const int edits = 1 + static_cast<int>(next() % 4);
        for (int e = 0; e < edits && !file.empty(); ++e) {
            const std::size_t at = next() % file.size();
            switch (next() % 4) {
                case 0: file[at] = static_cast<char>(next() & 0xFF); break;
                case 1: file.erase(at, 1 + next() % 6); break;
                case 2: file.insert(at, 1, static_cast<char>(next() & 0xFF)); break;
                default: file.resize(at); break;
            }
        }
        const auto info = inspect_image(file);
        if (!info) continue;
        CHECK(info->width >= 1 && info->width <= kMaxImageSide);
        CHECK(info->height >= 1 && info->height <= kMaxImageSide);
        CHECK(static_cast<long long>(info->width) * info->height <= kMaxImagePixels);
    }
}

TEST(image_extension_and_mime) {
    CHECK(std::string(image_extension(ImageFormat::Png)) == "png");
    CHECK(std::string(image_extension(ImageFormat::Jpeg)) == "jpg");
    CHECK(std::string(image_extension(ImageFormat::WebP)) == "webp");
    CHECK(std::string(image_mime(ImageFormat::Png)) == "image/png");
    CHECK(std::string(image_mime(ImageFormat::Jpeg)) == "image/jpeg");
    CHECK(std::string(image_mime(ImageFormat::WebP)) == "image/webp");
}

// --- Depo ---

TEST(store_adds_finds_and_numbers_from_one) {
    ImageStore store;
    const auto a = store.add(png(10, 20));
    const auto b = store.add(jpeg(30, 40));
    CHECK(a.has_value() && b.has_value());
    if (!a || !b) return;
    CHECK_EQ(1, *a);
    CHECK_EQ(2, *b);
    CHECK_EQ(2, store.count());
    CHECK_EQ(20, store.find(*a)->info.height);
    CHECK(store.find(*b)->info.format == ImageFormat::Jpeg);
    CHECK(store.find(99) == nullptr);
    CHECK(store.find(kNoImage) == nullptr);
    CHECK_EQ(store.find(*a)->bytes.size() + store.find(*b)->bytes.size(), store.total_bytes());
}

TEST(store_rejects_bad_images_and_stays_unchanged) {
    ImageStore store;
    store.add(png(10, 10));
    std::string error;
    CHECK(!store.add("<svg/>", &error).has_value());
    CHECK(!error.empty());
    CHECK(!store.add(png(0, 5)).has_value());
    CHECK_EQ(1, store.count());
    CHECK_EQ(2, *store.add(png(11, 11)));  // reddedilenler numara harcamadı
}

TEST(store_never_reuses_numbers) {
    ImageStore store;
    const ImageId a = *store.add(png(10, 10));
    CHECK(store.erase(a));
    CHECK(!store.erase(a));
    CHECK(!store.contains(a));
    CHECK_EQ(2, *store.add(png(10, 10)));  // silinen 1 yeniden verilmez
}

TEST(store_enforces_count_and_total_limits) {
    ImageStore store;
    // Her resim farklı olmalı (aynı içerik tek kopya sayılır): genişlik değişir
    for (int i = 0; i < kMaxImages; ++i) CHECK(store.add(png(static_cast<std::uint32_t>(i + 1), 1)).has_value());
    std::string error;
    CHECK(!store.add(png(500, 1), &error).has_value());
    CHECK(contains(error, "Çok fazla"));
    CHECK_EQ(kMaxImages, store.count());
    CHECK(store.add(png(1, 1)).has_value());  // dolu depoda bile mevcut içerik yine döner (yeni yer gerekmez)

    // Toplam bayt sınırı: 5 MB'lık resimler (başlığı geçerli, ardı dolgu)
    ImageStore big;
    int accepted = 0;
    for (int i = 0; i < 8; ++i) {
        const std::string five_mb = png(static_cast<std::uint32_t>(10 + i), 10) + std::string(5u * 1024 * 1024, '\0');
        std::string why;
        if (big.add(five_mb, &why).has_value()) ++accepted;
        else CHECK(contains(why, "toplam"));
    }
    CHECK_EQ(6, accepted);  // 6 x 5 MB = 30 MB sığar, 7.si 32 MB'ı aşar
    CHECK(big.total_bytes() <= kMaxTotalImageBytes);
}

TEST(store_dedups_identical_content) {
    ImageStore store;
    const std::string file = png(10, 10);
    const ImageId first = *store.add(file);
    const ImageId again = *store.add(file);
    CHECK_EQ(first, again);
    CHECK_EQ(1, store.count());
    CHECK_EQ(file.size(), store.total_bytes());
    CHECK_EQ(first + 1, *store.add(png(10, 11)));  // farklı içerik yeni numara

    // Özetle bulma
    const std::string& digest = store.find(first)->sha256;
    CHECK_EQ(64u, digest.size());
    CHECK_EQ(first, store.find_by_hash(digest));
    CHECK_EQ(kNoImage, store.find_by_hash(std::string(64, '0')));
    CHECK_EQ(kNoImage, store.find_by_hash(""));
}

TEST(store_keep_only_drops_the_rest_and_frees_space) {
    ImageStore store;
    const ImageId a = *store.add(png(10, 10));
    const ImageId b = *store.add(png(20, 20));
    const ImageId c = *store.add(png(30, 30));
    store.keep_only({b});
    CHECK(!store.contains(a) && store.contains(b) && !store.contains(c));
    CHECK_EQ(1, store.count());
    CHECK_EQ(store.find(b)->bytes.size(), store.total_bytes());
    store.keep_only({});
    CHECK_EQ(0, store.count());
    CHECK_EQ(0u, store.total_bytes());
}

// --- Eksik (dosyası elde olmayan) resim kayıtları ---

TEST(store_add_missing_validates_and_dedups) {
    ImageStore store;
    const std::string sha(64, 'a');
    std::string error;
    const auto id = store.add_missing(sha, ImageFormat::Png, 200, 100, &error);
    CHECK(id.has_value());
    if (!id) return;
    CHECK(store.find(*id)->missing);
    CHECK_EQ(200, store.find(*id)->info.width);
    CHECK_EQ(0u, store.total_bytes());  // baytı yok: toplam bayt artmaz
    CHECK_EQ(*id, *store.add_missing(sha, ImageFormat::Png, 1, 1));  // aynı özet: aynı numara

    CHECK(!store.add_missing("zz", ImageFormat::Png, 1, 1, &error).has_value());
    CHECK(!error.empty());
    CHECK(!store.add_missing(std::string(64, 'A'), ImageFormat::Png, 1, 1).has_value());  // büyük harf
    CHECK(!store.add_missing(std::string(63, 'a'), ImageFormat::Png, 1, 1).has_value());
    CHECK(!store.add_missing(std::string(64, 'b'), ImageFormat::Png, 0, 1).has_value());
    CHECK(!store.add_missing(std::string(64, 'b'), ImageFormat::Png, kMaxImageSide + 1, 1).has_value());
    CHECK(!store.add_missing(std::string(64, 'b'), ImageFormat::Png, 6000, 6000).has_value());  // piksel sınırı
    CHECK_EQ(1, store.count());
}

TEST(store_missing_entries_count_toward_the_image_limit) {
    ImageStore store;
    for (int i = 0; i < kMaxImages; ++i) {
        char sha[65];
        std::snprintf(sha, sizeof sha, "%064x", i);
        CHECK(store.add_missing(sha, ImageFormat::Png, 1, 1).has_value());
    }
    std::string error;
    CHECK(!store.add_missing(std::string(64, 'f'), ImageFormat::Png, 1, 1, &error).has_value());
    CHECK(!error.empty());
}

TEST(store_fill_missing_only_accepts_the_referenced_content) {
    ImageStore store;
    // Gerçek içeriğin özetini bulmak için ayrı bir depoda ekle
    ImageStore other;
    const std::string bytes = png(10, 20);
    const ImageId probe = *other.add(bytes);
    const std::string sha = other.find(probe)->sha256;

    const ImageId id = *store.add_missing(sha, ImageFormat::Png, 10, 20);
    std::string error;
    CHECK(!store.fill_missing(png(10, 21), &error));  // başka içerik
    CHECK(!error.empty());
    CHECK(store.find(id)->missing);
    CHECK(!store.fill_missing("not an image", &error));
    CHECK(store.find(id)->missing);

    CHECK(store.fill_missing(bytes));
    CHECK(!store.find(id)->missing);
    CHECK_EQ(bytes.size(), store.total_bytes());
    CHECK(!store.fill_missing(bytes, &error));  // zaten yerinde
    CHECK_EQ(bytes.size(), store.total_bytes());
}
