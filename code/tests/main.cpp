#include "check.hpp"
#ifdef _WIN32
#include <windows.h>
#endif

void runCoreTests();
void runUiTests();

int main() {
    #ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    runCoreTests();
    runUiTests();
    std::cout << "Пройдено: " << testing::passed << ", провалено: " << testing::failed << "\n";
    if (testing::failed != 0) return 1;
    return 0;
}
