#pragma once
// Модель даних і формули. Без залежностей від інтерфейсу чи ОС.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "json.hpp"
#include "text.hpp"

namespace aa {

struct Costs {
    long long fuel = 0, insurance = 0, service = 0, tax = 0, depreciation = 0;
    long long total() const { return fuel + insurance + service + tax + depreciation; }  // сума ВЖЕ округлених статей
};

struct Car {
    int id = 0;
    std::string name;
    long long price = 0;                            // центи
    long long l100 = 0;                             // сотих л/100 км (5,2 -> 520)
    long long insurance = 0, service = 0, tax = 0;  // центи / рік
    long long deprPct = 0;                          // сотих відсотка (10 % -> 1000)
    // поля для екранів з макета (лише для showcase-авто)
    bool showcase = false;
    int year = 0, mileageK = 0, hp = 0, fit = 0;
    std::string city, engine, fuel, fuelCap, gearbox, body, tag, badge, tagline, why, img;
    std::string wiki;  // назва статті англ. Вікіпедії — джерело фото, якщо файла img ще нема
    std::vector<int> scen;
    std::string shortSpec() const { return engine + " " + fuel; }
};

struct Catalog {
    std::vector<Car> cars;
    long long fuelPrice = 140;  // центи за літр (значення за замовчуванням з довідника)
    std::string fuelDate;

    const Car* find(int id) const {
        for (const Car& c : cars)
            if (c.id == id) return &c;
        return nullptr;
    }
    const Car* findShowcase(int id) const {
        const Car* c = find(id);
        if (c && c->showcase) return c;
        return nullptr;
    }
    std::vector<const Car*> showcase() const {
        std::vector<const Car*> v;
        for (const Car& c : cars)
            if (c.showcase) v.push_back(&c);
        return v;
    }
};

inline bool safeImg(const std::string& n) {
    if (n.empty() || n.size() > 64 || n[0] == '.') return false;
    for (char ch : n)
        if (!std::isalnum((unsigned char)ch) && ch != '.' && ch != '_' && ch != '-') return false;
    return true;
}

// Завантаження довідника. Невалідні/від'ємні значення відхиляються з поясненням.
inline bool loadCatalog(const std::string& text, Catalog& out, std::string& err) {
    Json root;
    JsonParser p(text);
    if (!p.parseValue(root)) {
        err = "JSON: " + p.err;
        return false;
    }
    p.ws();
    if (p.i != text.size()) {
        err = "JSON: зайві символи після кінця документа";
        return false;
    }
    if (root.t != Json::Obj) {
        err = "корінь має бути об'єктом";
        return false;
    }
    Catalog c;
    const Json* st = root.get("settings");
    if (!st || st->t != Json::Obj) {
        err = "немає об'єкта settings";
        return false;
    }
    const Json* fp = st->get("fuel_price");
    if (!fp || fp->t != Json::Num || !parseScaled(fp->s, 2, c.fuelPrice) || c.fuelPrice <= 0) {
        err = "settings.fuel_price має бути додатним числом";
        return false;
    }
    const Json* fd = st->get("fuel_price_date");
    if (!fd || fd->t != Json::Str || fd->s.empty()) {
        err = "settings.fuel_price_date має бути рядком (дата)";
        return false;
    }
    c.fuelDate = fd->s;
    const Json* arr = root.get("cars");
    if (!arr || arr->t != Json::Arr || arr->a.size() < 2) {
        err = "cars має бути масивом щонайменше з двох авто";
        return false;
    }
    std::set<int> ids;
    for (size_t n = 0; n < arr->a.size(); ++n) {
        const Json& cj = arr->a[n];
        std::string who = "авто №" + std::to_string(n + 1);
        if (cj.t != Json::Obj) {
            err = who + ": має бути об'єктом";
            return false;
        }
        Car car;
        long long idv = 0;
        const Json* jid = cj.get("id");
        if (!jid || jid->t != Json::Num || !parseScaled(jid->s, 0, idv) || idv <= 0 || idv > 999999 || !ids.insert((int)idv).second) {
            err = who + ": id має бути унікальним додатним цілим";
            return false;
        }
        car.id = (int)idv;
        const Json* jn = cj.get("name");
        if (!jn || jn->t != Json::Str || jn->s.empty()) {
            err = who + ": немає name";
            return false;
        }
        car.name = jn->s;
        who = "«" + car.name + "»";
        struct F { const char* key; int scale; long long* dst; };
        F fields[] = {{"price", 2, &car.price}, {"l100", 2, &car.l100}, {"insurance", 2, &car.insurance},
                      {"service", 2, &car.service}, {"tax", 2, &car.tax}, {"depr_pct", 2, &car.deprPct}};
        for (const F& f : fields) {
            const Json* jv = cj.get(f.key);
            if (!jv || jv->t != Json::Num) {
                err = who + ": немає числового поля " + f.key;
                return false;
            }
            if (!parseScaled(jv->s, f.scale, *f.dst)) {
                err = who + ": поле " + f.key + " має бути невід'ємним десятковим числом (було «" + jv->s + "»)";
                return false;
            }
        }
        if (car.deprPct > 10000) {
            err = who + ": depr_pct не може бути більшим за 100";
            return false;
        }
        const Json* sc = cj.get("showcase");
        if (sc && sc->t == Json::Bool && sc->s == "true") car.showcase = true;
        auto str = [&](const char* k, std::string& d) {
            const Json* v = cj.get(k);
            if (v && v->t == Json::Str) d = v->s;
        };
        auto num = [&](const char* k, int& d) {
            const Json* v = cj.get(k);
            long long x = 0;
            if (v && v->t == Json::Num && parseScaled(v->s, 0, x) && x <= 1000000) d = (int)x;
        };
        num("year", car.year);
        num("mileage_k", car.mileageK);
        num("hp", car.hp);
        num("fit", car.fit);
        str("city", car.city);
        str("engine", car.engine);
        str("fuel", car.fuel);
        str("fuel_cap", car.fuelCap);
        str("gearbox", car.gearbox);
        str("body", car.body);
        str("tag", car.tag);
        str("badge", car.badge);
        str("tagline", car.tagline);
        str("why", car.why);
        str("wiki", car.wiki);
        const Json* im = cj.get("img");
        if (im && im->t == Json::Str && safeImg(im->s)) car.img = im->s;
        const Json* scn = cj.get("scen");
        if (scn && scn->t == Json::Arr) {
            for (const Json& x : scn->a) {
                long long v = 0;
                if (x.t == Json::Num && parseScaled(x.s, 0, v) && v >= 0 && v < 3) car.scen.push_back((int)v);
            }
        }
        c.cars.push_back(car);
    }
    out = c;
    return true;
}

// ───────────────────────── формули ─────────────────────────
constexpr long long DEFAULT_KM = 12000;  // для екранів з макета («12 000 км / рік»)

// пальне = пробіг / 100 × витрата × ціна літра
// падіння вартості = ціна покупки × відсоток / 100
// кожна стаття округлена до центів; підсумок = сума округлених статей
inline Costs ownership(const Car& c, long long km, long long fuelPriceCents) {
    Costs k;
    k.fuel = divRound(km * c.l100 * fuelPriceCents, 10000);
    k.insurance = c.insurance;
    k.service = c.service;
    k.tax = c.tax;
    k.depreciation = divRound(c.price * c.deprPct, 10000);
    return k;
}

// ───────────────────────── підбір авто ─────────────────────────
inline const std::vector<int> BUDGETS{5000, 6000, 8000, 10000, 15000};  // $
inline const std::vector<std::string> CITIES{"Київ", "Львів", "Одеса", "Харків", "Дніпро"};
inline const std::vector<std::string> BODIES{"Хетчбек", "Седан", "Універсал", "Кросовер"};
inline const std::vector<std::string> GEARS{"Механіка", "Автомат"};
inline const std::vector<std::string> SCENS{"Місто", "Траса", "Сім'я"};
inline const std::vector<int> FUELS{5, 6, 7, 8};  // л/100 км
inline const std::vector<int> POWERS{70, 90, 110, 130};

struct Prefs {
    int budget = 2, city = 0, body = 0, gear = 0, scen = 0, fuel = 2, power = 1;
    long long budgetCents() const { return BUDGETS[budget] * 100LL; }
};

// Демо-оцінка відповідності: від базового % віднімаємо штрафи за розбіжності.
inline int score(const Car& c, const Prefs& p) {
    int s = c.fit;
    if (c.price > p.budgetCents()) s -= 25;
    if (c.city != CITIES[p.city]) s -= 5;
    if (c.body != BODIES[p.body]) s -= 15;
    if (c.gearbox != GEARS[p.gear]) s -= 10;
    if (std::find(c.scen.begin(), c.scen.end(), p.scen) == c.scen.end()) s -= 5;
    if (c.l100 > FUELS[p.fuel] * 100LL) s -= 10;
    if (c.hp < POWERS[p.power]) s -= 8;
    return std::max(s, 0);
}

// ───────────────────────── пошук ─────────────────────────
// Ключ пошуку: нижній регістр (латиниця, кирилиця), без діакритики (Š→s, é→e), дефіс = пробіл.
inline std::string searchKey(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char b = (unsigned char)s[i];
        unsigned cp = b;
        size_t n = 1;
        if (b >= 0xF0) n = 4, cp = b & 7;
        else if (b >= 0xE0) n = 3, cp = b & 15;
        else if (b >= 0xC0) n = 2, cp = b & 31;
        for (size_t k = 1; k < n && i + k < s.size(); ++k) cp = (cp << 6) | ((unsigned char)s[i + k] & 63);
        i += n;
        if (cp >= 'A' && cp <= 'Z') cp += 32;
        else if (cp == '-' || cp == '_' || cp == '/') cp = ' ';
        else if ((cp >= 0xC0 && cp <= 0xC5) || (cp >= 0xE0 && cp <= 0xE5)) cp = 'a';
        else if ((cp >= 0xC8 && cp <= 0xCB) || (cp >= 0xE8 && cp <= 0xEB)) cp = 'e';
        else if ((cp >= 0xCC && cp <= 0xCF) || (cp >= 0xEC && cp <= 0xEF)) cp = 'i';
        else if ((cp >= 0xD2 && cp <= 0xD6) || (cp >= 0xF2 && cp <= 0xF6)) cp = 'o';
        else if ((cp >= 0xD9 && cp <= 0xDC) || (cp >= 0xF9 && cp <= 0xFC)) cp = 'u';
        else if (cp == 0x160 || cp == 0x161) cp = 's';
        else if (cp == 0x10C || cp == 0x10D) cp = 'c';
        else if (cp == 0x17D || cp == 0x17E) cp = 'z';
        else if (cp >= 0x410 && cp <= 0x42F) cp += 0x20;
        else if (cp >= 0x400 && cp <= 0x40F) cp += 0x50;
        else if (cp == 0x490) cp = 0x491;
        if (cp < 0x80) out += (char)cp;
        else if (cp < 0x800) out += (char)(0xC0 | (cp >> 6)), out += (char)(0x80 | (cp & 63));
        else out += (char)(0xE0 | (cp >> 12)), out += (char)(0x80 | ((cp >> 6) & 63)), out += (char)(0x80 | (cp & 63));
    }
    return out;
}

// Пошук за маркою/моделлю (і роком): кожне слово запиту має входити в назву.
// «cx5» знаходить «Mazda CX-5». Спершу — назви, що починаються із запиту. Лише авто зі сторінкою (showcase).
inline std::vector<const Car*> searchCars(const Catalog& cat, const std::string& query, size_t limit) {
    std::vector<std::string> words;
    std::string q = searchKey(query), w;
    for (char ch : q + " ") {
        if (ch == ' ') {
            if (!w.empty()) words.push_back(w);
            w.clear();
        } else {
            w += ch;
        }
    }
    std::vector<const Car*> first, rest;
    if (words.empty()) return first;
    for (const Car* c : cat.showcase()) {
        std::string name = searchKey(c->name), packed;
        for (char ch : name)
            if (ch != ' ') packed += ch;
        std::string hay = name + " " + packed + " " + std::to_string(c->year);
        bool ok = true;
        for (const std::string& x : words)
            if (hay.find(x) == std::string::npos) ok = false;
        if (!ok) continue;
        if (name.compare(0, words[0].size(), words[0]) == 0) first.push_back(c);
        else rest.push_back(c);
    }
    first.insert(first.end(), rest.begin(), rest.end());
    if (first.size() > limit) first.resize(limit);
    return first;
}

}  // namespace aa
