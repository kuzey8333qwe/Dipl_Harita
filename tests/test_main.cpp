#include "mini_test.hpp"

int main() {
    int before = 0;
    for (const auto& test : mini_test::registry()) {
        before = mini_test::failures();
        test.fn();
        std::cout << (mini_test::failures() == before ? "[OK]    " : "[HATA]  ") << test.name << "\n";
    }
    std::cout << "\n" << mini_test::registry().size() << " test, " << mini_test::failures()
              << " hata\n";
    return mini_test::failures() == 0 ? 0 : 1;
}
