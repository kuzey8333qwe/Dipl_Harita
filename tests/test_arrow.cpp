#include <cstdint>
#include <limits>

#include "document.hpp"
#include "mini_test.hpp"

using namespace harita;

namespace {
Id shape(Document& doc, double x = 0, double y = 0) {
    return *doc.add_shape(ShapeKind::Rectangle, x, y, 100, 50);
}
}  // namespace

TEST(new_document_has_no_arrows) {
    Document doc;
    CHECK_EQ(0, doc.arrow_count());
    CHECK(doc.arrows().empty());
}

TEST(add_arrow_connects_two_shapes) {
    Document doc;
    Id a = shape(doc);
    Id b = shape(doc, 300, 0);
    auto arrow = doc.add_arrow(a, b);
    CHECK(arrow.has_value());
    CHECK_EQ(1, doc.arrow_count());
    const Arrow* found = doc.find_arrow(*arrow);
    CHECK(found != nullptr);
    CHECK_EQ(a, found->from);
    CHECK_EQ(b, found->to);
}

TEST(shapes_and_arrows_share_one_id_counter) {
    Document doc;
    Id a = shape(doc);          // 1
    Id b = shape(doc);          // 2
    Id arrow = *doc.add_arrow(a, b);  // 3
    Id c = shape(doc);          // 4
    CHECK_EQ(3, arrow);
    CHECK_EQ(4, c);
    CHECK(doc.find(arrow) == nullptr);       // ok kimliği şekil değildir
    CHECK(doc.find_arrow(a) == nullptr);     // şekil kimliği ok değildir
}

TEST(add_arrow_rejects_unknown_shapes) {
    Document doc;
    Id a = shape(doc);
    CHECK(!doc.add_arrow(a, 999).has_value());
    CHECK(!doc.add_arrow(999, a).has_value());
    CHECK(!doc.add_arrow(kNoId, a).has_value());
    CHECK_EQ(0, doc.arrow_count());
}

TEST(add_arrow_rejects_self_loop) {
    Document doc;
    Id a = shape(doc);
    CHECK(!doc.add_arrow(a, a).has_value());
}

TEST(add_arrow_rejects_duplicate_but_allows_reverse) {
    Document doc;
    Id a = shape(doc);
    Id b = shape(doc);
    CHECK(doc.add_arrow(a, b).has_value());
    CHECK(!doc.add_arrow(a, b).has_value());  // aynı yön, aynı çift
    CHECK(doc.add_arrow(b, a).has_value());   // ters yön serbest
    CHECK_EQ(2, doc.arrow_count());
}

TEST(rejected_arrow_does_not_consume_an_id) {
    Document doc;
    Id a = shape(doc);
    Id b = shape(doc);
    doc.add_arrow(a, a);  // reddedilir
    CHECK_EQ(3, *doc.add_arrow(a, b));
}

TEST(remove_arrow_removes_only_the_arrow) {
    Document doc;
    Id a = shape(doc);
    Id b = shape(doc);
    Id arrow = *doc.add_arrow(a, b);
    CHECK(doc.remove_arrow(arrow));
    CHECK_EQ(0, doc.arrow_count());
    CHECK_EQ(2, doc.shape_count());
    CHECK(!doc.remove_arrow(arrow));  // ikinci kez: yok
    CHECK(!doc.remove_arrow(999));
}

TEST(removing_a_shape_removes_its_arrows) {
    Document doc;
    Id a = shape(doc);
    Id b = shape(doc);
    Id c = shape(doc);
    doc.add_arrow(a, b);
    doc.add_arrow(b, c);   // b'ye bağlı iki ok daha olacak
    doc.add_arrow(c, b);
    doc.add_arrow(a, c);   // b ile ilgisi yok, kalmalı
    CHECK_EQ(4, doc.arrow_count());

    CHECK(doc.remove_shape(b));
    CHECK_EQ(1, doc.arrow_count());
    CHECK_EQ(a, doc.arrows()[0].from);
    CHECK_EQ(c, doc.arrows()[0].to);
}

TEST(removing_a_shape_without_arrows_keeps_other_arrows) {
    Document doc;
    Id a = shape(doc);
    Id b = shape(doc);
    Id lonely = shape(doc);
    doc.add_arrow(a, b);
    doc.remove_shape(lonely);
    CHECK_EQ(1, doc.arrow_count());
}

TEST(arrow_ids_are_never_reused) {
    Document doc;
    Id a = shape(doc);
    Id b = shape(doc);
    Id first = *doc.add_arrow(a, b);
    doc.remove_arrow(first);
    Id second = *doc.add_arrow(a, b);
    CHECK(second != first);
}

TEST(arrow_limit_is_enforced) {
    Document doc;
    // 142 şekil: 142 * 141 = 20.022 farklı yönlü çift, yani 20.000 sınırına ulaşılabilir
    std::vector<Id> ids;
    for (int i = 0; i < 142; ++i) ids.push_back(shape(doc));
    for (std::size_t i = 0; i < ids.size() && doc.arrow_count() < kMaxArrows; ++i) {
        for (std::size_t j = 0; j < ids.size() && doc.arrow_count() < kMaxArrows; ++j) {
            if (i != j) doc.add_arrow(ids[i], ids[j]);
        }
    }
    CHECK_EQ(kMaxArrows, doc.arrow_count());
    // sınır dolu: kalan çiftlerden biri de eklenemez
    bool any_added = false;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        for (std::size_t j = 0; j < ids.size(); ++j) {
            if (i != j && doc.add_arrow(ids[i], ids[j]).has_value()) any_added = true;
        }
    }
    CHECK(!any_added);
    CHECK_EQ(kMaxArrows, doc.arrow_count());
}

// --- rastgele tutarlılık (oklar dahil) ---

namespace {
class Rng {
public:
    explicit Rng(std::uint32_t seed) : state_(seed) {}
    int below(int n) {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return static_cast<int>(state_ % static_cast<std::uint32_t>(n));
    }

private:
    std::uint32_t state_;
};

bool belge_tutarli(const Document& doc) {
    Id previous = kNoId;
    for (const Shape& s : doc.shapes()) {
        if (s.id <= previous) return false;
        previous = s.id;
    }
    for (const Arrow& a : doc.arrows()) {
        if (a.from == a.to) return false;
        if (doc.find(a.from) == nullptr || doc.find(a.to) == nullptr) return false;  // boşta uç yok
        if (doc.find(a.id) != nullptr) return false;  // kimlik çakışması yok
    }
    // aynı yönde aynı çift iki kez olamaz
    for (std::size_t i = 0; i < doc.arrows().size(); ++i) {
        for (std::size_t j = i + 1; j < doc.arrows().size(); ++j) {
            const Arrow& x = doc.arrows()[i];
            const Arrow& y = doc.arrows()[j];
            if (x.id == y.id) return false;
            if (x.from == y.from && x.to == y.to) return false;
        }
    }
    return true;
}
}  // namespace

TEST(random_shape_and_arrow_operations_keep_arrows_attached) {
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        Rng rng(seed);
        Document doc;
        for (int step = 0; step < 300; ++step) {
            Id p = static_cast<Id>(rng.below(25));
            Id q = static_cast<Id>(rng.below(25));
            switch (rng.below(5)) {
                case 0: doc.add_shape(ShapeKind::Rectangle, rng.below(500), rng.below(500), 50, 30); break;
                case 1: doc.remove_shape(p); break;
                case 2:
                case 3: doc.add_arrow(p, q); break;
                default: doc.remove_arrow(p); break;
            }
            if (!belge_tutarli(doc)) {
                CHECK(false);
                std::cerr << "  tohum=" << seed << " adim=" << step << "\n";
                return;
            }
        }
    }
}
