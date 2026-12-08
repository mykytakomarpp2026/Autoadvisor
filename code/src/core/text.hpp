#pragma once
// Числа й гроші. Усі суми — в центах (long long), без похибок double.
#include <cctype>
#include <cstdio>
#include <ctime>
#include <string>

namespace aa {

inline std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace((unsigned char)s[b])) ++b;
    while (e > b && std::isspace((unsigned char)s[e - 1])) --e;
    return s.substr(b, e - b);
}

// "1.40" / "1,4" -> 140 (scale=2). Лише невід'ємні десяткові числа, без e-нотації.
// Зайві знаки округлюємо за першою зайвою цифрою (>=5 — вгору).
inline bool parseScaled(const std::string& in, int scale, long long& out) {
    std::string s = in;
    for (char& ch : s)
        if (ch == ',') ch = '.';
    size_t i = 0, nd = 0;
    long long whole = 0;
    while (i < s.size() && std::isdigit((unsigned char)s[i])) {
        whole = whole * 10 + (s[i] - '0');
        if (whole > 100000000000LL) return false;
        ++i;
        ++nd;
    }
    if (nd == 0) return false;
    long long frac = 0;
    int fd = 0, extra = -1;
    if (i < s.size() && s[i] == '.') {
        ++i;
        size_t nf = 0;
        while (i < s.size() && std::isdigit((unsigned char)s[i])) {
            int d = s[i] - '0';
            if (fd < scale) {
                frac = frac * 10 + d;
                ++fd;
            } else if (extra < 0) {
                extra = d;
            }
            ++i;
            ++nf;
        }
        if (nf == 0) return false;
    }
    if (i != s.size()) return false;
    while (fd < scale) {
        frac *= 10;
        ++fd;
    }
    long long mult = 1;
    for (int k = 0; k < scale; ++k) mult *= 10;
    out = whole * mult + frac;
    if (extra >= 5) out += 1;
    return true;
}

// num/den з округленням до найближчого, рівно половина — вгору (num >= 0).
inline long long divRound(long long num, long long den) { return (2 * num + den) / (2 * den); }

inline std::string todayStr() {
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char b[16];
    std::strftime(b, sizeof b, "%Y-%m-%d", &tmv);
    return b;
}

inline std::string groupDigits(long long v) {
    std::string s = std::to_string(v), r;
    int n = (int)s.size();
    for (int i = 0; i < n; ++i) {
        r += s[i];
        int left = n - 1 - i;
        if (left > 0 && left % 3 == 0) r += "\xC2\xA0";  // нерозривний пробіл
    }
    return r;
}

// 780000 -> "$7 800"; 285005 -> "$2 850,05"
inline std::string money(long long cents) {
    bool neg = cents < 0;
    if (neg) cents = -cents;
    std::string s = "$" + groupDigits(cents / 100);
    long long r = cents % 100;
    if (r != 0) {
        char b[8];
        std::snprintf(b, sizeof b, ",%02d", (int)r);
        s += b;
    }
    if (neg) s = "\xE2\x88\x92" + s;  // «−»
    return s;
}
inline std::string moneyD(long long dollars) { return money(dollars * 100); }

// 140 -> "1,40" (завжди 2 знаки) ; "$1,40" для ціни літра
inline std::string cents2(long long c) {
    char b[32];
    std::snprintf(b, sizeof b, "%lld,%02d", c / 100, (int)(c % 100));
    return b;
}
inline std::string perLiter(long long c) { return "$" + cents2(c); }

// 520 -> "5,2"; 1000 -> "10"; 525 -> "5,25"
inline std::string l100Str(long long h) {
    long long w = h / 100, f = h % 100;
    std::string s = std::to_string(w);
    if (f == 0) return s;
    char b[8];
    if (f % 10 == 0) std::snprintf(b, sizeof b, ",%d", (int)(f / 10));
    else std::snprintf(b, sizeof b, ",%02d", (int)f);
    return s + b;
}

inline std::string pad2(size_t n) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%02d", (int)n);
    return buf;
}

}  // namespace aa
