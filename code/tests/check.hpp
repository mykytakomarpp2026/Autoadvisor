#pragma once
// Мінімальний тестовий каркас без залежностей.
#include <iostream>
#include <string>

namespace testing {
inline int passed = 0, failed = 0;
inline void report(bool ok, const char* expr, const char* file, int line, const std::string& note) {
    if (ok) {
        ++passed;
        return;
    }
    ++failed;
    std::cerr << "FAIL " << file << ":" << line << "  " << expr;
    if (!note.empty()) std::cerr << "   [" << note << "]";
    std::cerr << "\n";
}
}  // namespace testing

#define CHECK(cond) testing::report((cond), #cond, __FILE__, __LINE__, "")
#define CHECK_MSG(cond, note) testing::report((cond), #cond, __FILE__, __LINE__, (note))
#define CHECK_EQ(a, b) testing::report((a) == (b), #a " == " #b, __FILE__, __LINE__, std::string("отримано: ") + toStr(a))

template <class T>
inline std::string toStr(const T& v) {
    return std::to_string(v);
}
inline std::string toStr(const std::string& v) { return v; }
inline std::string toStr(const char* v) { return v; }
