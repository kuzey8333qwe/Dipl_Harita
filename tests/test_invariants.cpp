#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

#include "document.hpp"
#include "mini_test.hpp"

using namespace harita;

namespace {

// Tekrarlanabilir sözde rastgelelik (aynı tohum = aynı sonuç, hata çıkarsa yeniden üretilebilir).
class Rng {
public:
    explicit Rng(std::uint32_t seed) : state_(seed) {}
    std::uint32_t next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_;
    }
    int below(int n) { return static_cast<int>(next() % static_cast<std::uint32_t>(n)); }

private:
    std::uint32_t state_;
};

// Kasıtlı olarak bozuk değerler de üretir: NaN, sonsuz, sıfır, negatif, çok büyük.
double wild_number(Rng& rng) {
    switch (rng.below(8)) {
        case 0: return std::numeric_limits<double>::quiet_NaN();
        case 1: return std::numeric_limits<double>::infinity();
        case 2: return -std::numeric_limits<double>::infinity();
        case 3: return 0.0;
        case 4: return -1.0;
        case 5: return 1e9;
        default: return static_cast<double>(rng.below(2000)) - 500.0;
    }
}

// Her zaman doğru olması gereken kurallar.
bool belge_tutarli(const Document& doc) {
    Id previous = kNoId;
    for (const Shape& s : doc.shapes()) {
        if (!is_valid_geometry(s.x, s.y, s.w, s.h)) return false;
        if (!is_valid_text(s.text)) return false;
        if (s.id <= previous) return false;  // kimlikler benzersiz ve artan
        if (doc.find(s.id) != &s) return false;
        previous = s.id;
    }
    return doc.shape_count() <= kMaxShapes &&
           doc.shape_count() == static_cast<int>(doc.shapes().size());
}

}  // namespace

TEST(random_operations_never_break_the_document) {
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        Rng rng(seed);
        Document doc;
        for (int step = 0; step < 400; ++step) {
            Id target = static_cast<Id>(rng.below(60));  // çoğu zaman var olan bir kimlik
            switch (rng.below(6)) {
                case 0:
                    doc.add_shape(static_cast<ShapeKind>(rng.below(3)), wild_number(rng),
                                  wild_number(rng), wild_number(rng), wild_number(rng));
                    break;
                case 1: doc.remove_shape(target); break;
                case 2: doc.move_to(target, wild_number(rng), wild_number(rng)); break;
                case 3: doc.resize(target, wild_number(rng), wild_number(rng)); break;
                case 4:
                    doc.set_text(target, std::string(static_cast<std::size_t>(rng.below(12000)), 'x'));
                    break;
                default: doc.set_fill(target, Color{1, 2, 3}); break;
            }
            if (!belge_tutarli(doc)) {
                CHECK(false);  // hangi tohum ve adım olduğunu görmek için yazdır
                std::cerr << "  tohum=" << seed << " adim=" << step << "\n";
                return;
            }
        }
    }
}

TEST(document_copy_is_independent) {
    // Geri al (adım 2) belgenin kopyasını saklayacak; kopya asıl belgeyi etkilememeli.
    Document a;
    Id id = *a.add_shape(ShapeKind::Rectangle, 0, 0, 100, 50);
    a.set_text(id, "ilk");

    Document b = a;
    b.set_text(id, "kopyada değişti");
    b.add_shape(ShapeKind::Ellipse, 0, 0, 10, 10);

    CHECK(a.find(id)->text == "ilk");
    CHECK_EQ(1, a.shape_count());
    CHECK_EQ(2, b.shape_count());
}

TEST(copy_keeps_id_counter_so_ids_stay_unique) {
    Document a;
    Id first = *a.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    a.remove_shape(first);
    Document b = a;
    Id next = *b.add_shape(ShapeKind::Rectangle, 0, 0, 10, 10);
    CHECK_EQ(2, next);  // kopyada da silinen 1 yeniden verilmez
}

TEST(failed_operations_leave_every_field_unchanged) {
    Document doc;
    Id id = *doc.add_shape(ShapeKind::RoundedRectangle, 5, 6, 70, 30);
    doc.set_text(id, "sabit");
    doc.set_fill(id, Color{9, 8, 7});

    doc.move_to(id, std::numeric_limits<double>::quiet_NaN(), 0);
    doc.resize(id, -1, -1);
    doc.set_text(id, std::string(kMaxTextBytes + 1, 'z'));

    const Shape* s = doc.find(id);
    CHECK_EQ(5.0, s->x);
    CHECK_EQ(6.0, s->y);
    CHECK_EQ(70.0, s->w);
    CHECK_EQ(30.0, s->h);
    CHECK(s->text == "sabit");
    CHECK((*s->fill == Color{9, 8, 7}));
    CHECK_EQ(ShapeKind::RoundedRectangle, s->kind);
}
