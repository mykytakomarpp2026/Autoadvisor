#include "check.hpp"

void runCoreTests();
void runUiTests();

int main() {
    runCoreTests();
    runUiTests();
    std::cout << "Пройдено: " << testing::passed << ", провалено: " << testing::failed << "\n";
    if (testing::failed != 0) return 1;
    return 0;
}
