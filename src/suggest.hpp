#pragma once

#include <string>
#include <vector>

#include "document.hpp"

namespace harita {

// Öneri motoru: kural tabanlı, çevrimdışı, belgeyi DEĞİŞTİRMEZ (yalnız okur). Yapay zekâ yok; her öneri
// aşağıdaki sabit eşiklerden biriyle açıklanabilir. Aynı belge her zaman aynı önerileri aynı sırayla verir.
enum class SuggestionKind {
    SpreadOut,      // iki şekil büyük ölçüde üst üste biniyor
    GroupBranches,  // bir şekilden çok fazla ok çıkıyor
    ShortenText,    // bir şeklin yazısı uzun
    ColorBranches,  // bütün şekiller aynı renkte
    AddPicture,     // yaprak şekillerde görsel yok
};

// Eşikler (değiştirince testler de düşer: bilinçli bir karar olsun).
constexpr int kMaxBranches = 7;                // bir şekilden çıkan ok sayısı bunu AŞARSA öner (7 ± 2 kuralı)
constexpr int kLongTextChars = 80;             // karakter sayısı bunu AŞARSA öner
constexpr int kLongTextLines = 4;              // satır sayısı bunu AŞARSA öner
constexpr double kOverlapRatio = 0.3;          // örtüşen alan, küçük şeklin alanının bu oranını AŞARSA öner
constexpr int kMinShapesForColor = 4;          // renk önerisi için en az şekil (ve en az bir ok)
constexpr int kMinLeavesForPicture = 3;        // görsel önerisi için en az yaprak (yazısı olan, resimsiz)
constexpr int kMaxSuggestions = 50;            // toplam öneri üst sınırı (arayüz boğulmasın)
constexpr int kMaxSpreadPairs = 10;            // en çok bu kadar çift üst üste binme bildirilir
constexpr std::size_t kMaxShapesPerSuggestion = 50;  // bir öneride en çok bu kadar şekil kimliği

struct Suggestion {
    SuggestionKind kind = SuggestionKind::SpreadOut;
    std::vector<Id> shapes;  // ilgili şekiller (arayüz bunları gösterir); boş olabilir (bütün harita)
    std::string text;        // kullanıcıya gösterilen Türkçe metin

    bool operator==(const Suggestion& o) const { return kind == o.kind && shapes == o.shapes && text == o.text; }
};

// Kararlı kısa ad ("spread", "group", "shorten", "color", "picture"): arayüz ve durum JSON'u bunu kullanır.
const char* suggestion_code(SuggestionKind kind);

// Önerileri ÖNEM sırasıyla verir: önce üst üste binme, sonra çok dal, uzun yazı, renk, görsel.
// Aynı kuralın önerileri şekil kimliğine göre artan sırada. En çok kMaxSuggestions öneri.
// Elipsler de sınır kutusuyla karşılaştırılır (basit ve açıklanabilir; köşeler boşken küçük sapma olur).
std::vector<Suggestion> suggest(const Document& doc);

}  // namespace harita
