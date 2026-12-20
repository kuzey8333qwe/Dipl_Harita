#pragma once
// Dış kütüphane gerektirmeyen çok küçük bir test düzeni.
// Kullanım: TEST(isim) { CHECK(koşul); CHECK_EQ(beklenen, gelen); }

#include <cmath>
#include <iostream>
#include <type_traits>
#include <vector>

namespace mini_test {

struct Case {
    const char* name;
    void (*fn)();
};

inline std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

// enum class değerleri doğrudan yazdırılamaz; sayıya çevirip yazdırıyoruz.
template <class T>
auto printable(const T& value) {
    if constexpr (std::is_enum_v<T>) {
        return static_cast<long long>(value);
    } else {
        return value;
    }
}

}  // namespace mini_test

#define TEST(name)                                                \
    static void name();                                           \
    static mini_test::Registrar registrar_##name(#name, name);    \
    static void name()

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "  BASARISIZ " << __FILE__ << ":" << __LINE__            \
                      << "  CHECK(" #cond ")\n";                                 \
            ++mini_test::failures();                                             \
        }                                                                        \
    } while (0)

// Ondalık sayılar için: |beklenen - gelen| <= eps. NaN gelirse başarısız sayılır.
#define CHECK_NEAR(expected, actual, eps)                                        \
    do {                                                                         \
        const double expected_ = (expected);                                     \
        const double actual_ = (actual);                                         \
        if (!(std::fabs(expected_ - actual_) <= (eps))) {                        \
            std::cerr << "  BASARISIZ " << __FILE__ << ":" << __LINE__           \
                      << "  beklenen~=" << expected_ << " gelen=" << actual_     \
                      << "\n";                                                   \
            ++mini_test::failures();                                             \
        }                                                                        \
    } while (0)

#define CHECK_EQ(expected, actual)                                              \
    do {                                                                         \
        const auto expected_ = (expected);                                       \
        const auto actual_ = (actual);                                           \
        if (!(expected_ == actual_)) {                                           \
            std::cerr << "  BASARISIZ " << __FILE__ << ":" << __LINE__           \
                      << "  beklenen=" << mini_test::printable(expected_)        \
                      << " gelen=" << mini_test::printable(actual_) << "\n";     \
            ++mini_test::failures();                                             \
        }                                                                        \
    } while (0)
