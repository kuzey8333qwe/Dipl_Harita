// SHA-256: FIPS 180-4 standart test vektörleri ve blok sınırları.
// Sınır değerleri (55-65, 119-129 bayt) .NET'in SHA256 sınıfından alındı: dolgu hatası tam bu uzunluklarda çıkar.
#include <string>

#include "mini_test.hpp"
#include "sha256.hpp"

using namespace harita;

namespace {
// Sınır testlerinin girdisi: i. bayt = (i * 7 + 3) % 256
std::string pattern(std::size_t n) {
    std::string s;
    for (std::size_t i = 0; i < n; ++i) s += static_cast<char>((i * 7 + 3) % 256);
    return s;
}
}  // namespace

TEST(sha256_standard_vectors) {
    CHECK(sha256_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256_hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");  // 56 bayt: iki blok
    CHECK(sha256_hex("abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu") ==
          "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1");  // 112 bayt
}

TEST(sha256_million_a) {
    // Çok blok: durum bloklar arası doğru taşınıyor mu
    CHECK(sha256_hex(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST(sha256_padding_boundaries) {
    // 55 bayt: uzunluk tek bloğa sığar; 56: sığmaz (ikinci blok); 63/64/65: blok sınırı
    CHECK(sha256_hex(pattern(55)) == "e7313d333c272e639f790978283f9eb392e843d0f29b7016828bb1daa4aac70b");
    CHECK(sha256_hex(pattern(56)) == "4324d65f3c103567f5589c710bc08f8523f929a9272e3af36fc968e52abc6c27");
    CHECK(sha256_hex(pattern(57)) == "35df609437dcfea3279283ab79fd554e2bf78f8f7ae2de532d8ee300b09e8f73");
    CHECK(sha256_hex(pattern(63)) == "81c80242132f230c3bd41b3e63bbcff16107339549214a99614ff26664625055");
    CHECK(sha256_hex(pattern(64)) == "39e3d7b6b5d075d37d053ad89b24b41bef4f3c29760c84447cab3f3be1882241");
    CHECK(sha256_hex(pattern(65)) == "aacca6ff74fdbb296d165a45cecfa04e5127bc008770fbbdd48006f2d2fae95e");
    CHECK(sha256_hex(pattern(119)) == "9ce7368e4daf32341631b492e80359dc9f594b48453cd0dd5bf0b19279cc177e");
    CHECK(sha256_hex(pattern(120)) == "7836b787757e95e58b3ca5aec90b1b004e8deba1e50e9675af9cabf1a13a04b5");
    CHECK(sha256_hex(pattern(121)) == "1189a98a00c71bc1848ea8bdc9700b442bee0be7c3f45172303f1ab0b6f1617e");
    CHECK(sha256_hex(pattern(127)) == "a8d23e75d936f303d248888d9b165ee543f4cbafcad3c9dd2a79bd84faa11d07");
    CHECK(sha256_hex(pattern(128)) == "d2742f1f4ac6bb7ca2b239ee18402ba8b3f9f8e652d2a72973c2b9ba11c08cf6");
    CHECK(sha256_hex(pattern(129)) == "307f8fc2c1622b92762e818d39a185d4d667ad49a4b07ceae1f4afa008a93ec4");
    CHECK(sha256_hex(pattern(1000)) == "1e9bc38cbf860b9ec31918b065f9b52476c549a782e0e7990bed8ce3868d2371");
}

TEST(sha256_handles_bytes_above_127_and_nul) {
    // İşaretli char'a dönüşüp bozulmamalı; NUL baytı metni kesmemeli
    const std::string a("\x00\xFF\x80\x7F", 4);
    const std::string b("\x00\xFF\x80\x7E", 4);
    CHECK(sha256_hex(a).size() == 64);
    CHECK(sha256_hex(a) != sha256_hex(b));
    CHECK(sha256_hex(std::string("a\0b", 3)) != sha256_hex("a"));
}

TEST(sha256_output_is_lowercase_hex_and_stable) {
    const std::string h = sha256_hex("Dipl_Harita");
    CHECK_EQ(64u, h.size());
    for (char c : h) CHECK((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
    CHECK(h == sha256_hex("Dipl_Harita"));
}
