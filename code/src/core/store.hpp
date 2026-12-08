#pragma once
// Стан програми між запусками: простий текстовий файл key=value (без залежностей).
#include <set>
#include <sstream>
#include <string>

#include "text.hpp"

namespace aa {

struct SavedState {
    std::string kmText = "15000";
    int a = 0, b = 0;           // 0 — не задано
    long long fuelCents = 0;    // 0 — не задано (береться з довідника)
    std::string fuelDate;
    std::set<int> saved, compare;
    bool hasLists = false;      // чи були в файлі списки збережених/порівняння
};

inline std::string joinIds(const std::set<int>& s) {
    std::string r;
    for (int v : s) {
        if (!r.empty()) r += ",";
        r += std::to_string(v);
    }
    return r;
}

inline std::set<int> splitIds(const std::string& s) {
    std::set<int> r;
    std::stringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        long long v = 0;
        if (parseScaled(trim(tok), 0, v) && v > 0 && v < 1000000) r.insert((int)v);
    }
    return r;
}

inline std::string serializeState(const SavedState& s) {
    std::string r;
    r += "km=" + s.kmText + "\n";
    r += "a=" + std::to_string(s.a) + "\n";
    r += "b=" + std::to_string(s.b) + "\n";
    r += "fuel=" + std::to_string(s.fuelCents) + "\n";
    r += "fuel_date=" + s.fuelDate + "\n";
    r += "saved=" + joinIds(s.saved) + "\n";
    r += "compare=" + joinIds(s.compare) + "\n";
    return r;
}

// Терпимий до сміття розбір: невідомі/зіпсовані рядки ігноруються.
inline SavedState parseState(const std::string& text) {
    SavedState s;
    std::stringstream ss(text);
    std::string line;
    while (std::getline(ss, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        long long n = 0;
        if (k == "km") {
            if (v.size() <= 12) s.kmText = v;
        } else if (k == "a") {
            if (parseScaled(v, 0, n) && n > 0 && n < 1000000) s.a = (int)n;
        } else if (k == "b") {
            if (parseScaled(v, 0, n) && n > 0 && n < 1000000) s.b = (int)n;
        } else if (k == "fuel") {
            if (parseScaled(v, 0, n) && n > 0 && n <= 100000) s.fuelCents = n;
        } else if (k == "fuel_date") {
            if (v.size() <= 10) s.fuelDate = v;
        } else if (k == "saved") {
            s.saved = splitIds(v);
            s.hasLists = true;
        } else if (k == "compare") {
            s.compare = splitIds(v);
            s.hasLists = true;
        }
    }
    return s;
}

}  // namespace aa
