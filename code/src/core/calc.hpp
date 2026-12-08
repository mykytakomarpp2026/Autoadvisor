#pragma once
// Калькулятор «скільки авто коштуватиме за рік»: перевірка введення й розрахунок для двох авто.
#include "model.hpp"

namespace aa {

struct CalcRow {
    const Car* car = nullptr;
    Costs k;
};

struct CalcOutcome {
    std::string error;          // порожньо, якщо все гаразд
    long long km = 0;
    std::vector<CalcRow> rows;  // дешевше за рік — першим; при однакових сумах порядок вибору зберігається
    bool tie = false;
    std::string noteTitle, noteHead, noteBody;  // підсумок для користувача (може бути порожнім)
};

// Пробіг: ціле число >= 0, до 1 000 000. Пробіли між цифрами дозволені («15 000»).
inline bool validKm(const std::string& raw, long long& km, std::string& err) {
    std::string s;
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == ' ') continue;
        if ((unsigned char)raw[i] == 0xC2 && i + 1 < raw.size() && (unsigned char)raw[i + 1] == 0xA0) {  // нерозривний пробіл
            ++i;
            continue;
        }
        s += raw[i];
    }
    if (s.empty()) {
        err = "Вкажіть річний пробіг.";
        return false;
    }
    for (char ch : s) {
        if (!std::isdigit((unsigned char)ch)) {
            err = "Пробіг має бути цілим числом, не меншим за 0 (наприклад, 15000).";
            return false;
        }
    }
    if (s.size() > 7 || std::stoll(s) > 1000000) {
        err = "Пробіг завеликий: вкажіть до 1 000 000 км на рік.";
        return false;
    }
    km = std::stoll(s);
    return true;
}

inline CalcOutcome calculate(const Catalog& cat, const std::string& kmText, int a, int b, long long fuelCents) {
    CalcOutcome out;
    if (!validKm(trim(kmText), out.km, out.error)) return out;
    const Car* ca = cat.find(a);
    const Car* cb = cat.find(b);
    if (!ca || !cb) {
        out.error = "Оберіть два авто зі списку.";
        return out;
    }
    if (ca == cb) {
        out.error = "Оберіть два різні авто.";
        return out;
    }
    out.rows.push_back({ca, ownership(*ca, out.km, fuelCents)});
    out.rows.push_back({cb, ownership(*cb, out.km, fuelCents)});
    std::stable_sort(out.rows.begin(), out.rows.end(), [](const CalcRow& x, const CalcRow& y) { return x.k.total() < y.k.total(); });
    const CalcRow& t = out.rows[0];
    const CalcRow& o = out.rows[1];
    out.tie = t.k.total() == o.k.total();
    if (out.tie) {
        out.noteTitle = "ПІДСУМОК";
        out.noteBody = "Річні суми однакові — показуємо обидва авто.";
    } else if (t.car->price > o.car->price) {
        out.noteTitle = "ДЕШЕВЕ АВТО НЕ ЗАВЖДИ ДЕШЕВЕ";
        out.noteHead = "Ціна покупки — лише початок";
        out.noteBody = t.car->name + " дорожче при купівлі на " + money(t.car->price - o.car->price) + ", але дешевше за рік на " +
                       money(o.k.total() - t.k.total()) + " — тому воно вгорі.";
    }
    return out;
}

}  // namespace aa
