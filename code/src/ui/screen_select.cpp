// Екран «Підбір авто»: форма вподобань і список рекомендацій.
#include <algorithm>

#include "app.hpp"

namespace aa {

using namespace theme;

void App::drawResultCard(Painter& p, const Car& c, int match, const Rect& r) {
    Canvas& cv = p.cv;
    p.card(r);
    Rect ph{r.x + 1, r.y + 1, r.w - 2, 189};
    p.photo(c.img, ph, c.name);
    p.pillRight(r.right() - 12, r.y + 190 - 32, std::to_string(match) + "% збігу", white, red, sansB(12));
    float bx = r.x + 16, by = r.y + 190 + 14;
    cv.text(c.name, bx, by, serifB(17), maroon);
    cv.text(std::to_string(c.year) + " · " + money(c.price), bx, by + 28, sans(12), muted);
    p.para(c.tagline, bx, by + 52, r.w - 32, sans(12), maroon);
    cv.text("Переглянути авто ↗", bx, by + 88, sansB(12), red);
    int id = c.id;
    p.hot({bx, by + 82, 150, 28}, [this, id]() { openCar(id); }, "open:" + std::to_string(id));
}

float App::drawSelect(Painter& p, float x0, float cw) {
    Canvas& cv = p.cv;
    float gy = pageTitle(p, x0, cw, "ПІДБІР АВТО / ВАШІ ПОТРЕБИ", "Почнімо з того, що важливо вам.",
                         "Кілька деталей — і ваш наступний автомобіль стане ближчим.");
    drawSearch(p, {x0, gy + 4, cw, 46});
    gy += 66;
    float formW = cw, formH = 412;

    // форма
    p.card({x0, gy, formW, formH});
    cv.fillRect({x0 + 1, gy + 1, formW - 2, 70}, maroon, 5);
    cv.text("Ваш ідеальний автомобіль", x0 + 22, gy + 16, serifB(20), white);
    cv.text("Уточніть бюджет і звичні маршрути.", x0 + 22, gy + 44, sans(12), onDark);

    std::vector<std::string> budgetOpts, fuelOpts, powerOpts;
    for (int v : BUDGETS) budgetOpts.push_back(moneyD(v));
    for (int v : FUELS) fuelOpts.push_back("До " + std::to_string(v) + " л / 100 км");
    for (int v : POWERS) powerOpts.push_back("Від " + std::to_string(v) + " к. с.");

    float colW = (formW - 44 - 32) / 3, lx = x0 + 22, mx = lx + colW + 16, rx = mx + colW + 16, by = gy + 72 + 20;
    auto field = [&](float x, float y, const std::string& label, const std::string& id, const std::vector<std::string>& opts, int cur,
                     std::function<void(int)> pick) {
        fieldLabel(p, label, x, y);
        dropdown(p, id, {x, y + 20, colW, 40}, opts, cur, pick);
    };
    field(lx, by, "Бюджет до", "budget", budgetOpts, prefs_.budget, [this](int i) { prefs_.budget = i; });
    field(mx, by, "Місто", "city", CITIES, prefs_.city, [this](int i) { prefs_.city = i; });
    field(rx, by, "Тип кузова", "body", BODIES, prefs_.body, [this](int i) { prefs_.body = i; });
    field(lx, by + 74, "Коробка передач", "gear", GEARS, prefs_.gear, [this](int i) { prefs_.gear = i; });
    field(mx, by + 74, "Витрати пального", "fuel", fuelOpts, prefs_.fuel, [this](int i) { prefs_.fuel = i; });
    field(rx, by + 74, "Потужність", "power", powerOpts, prefs_.power, [this](int i) { prefs_.power = i; });

    // сценарій використання
    float sy = by + 148;
    fieldLabel(p, "Для чого потрібне авто?", lx, sy);
    float segW = (formW - 44 - 16) / 3;
    for (size_t i = 0; i < SCENS.size(); ++i) {
        Rect r{lx + (segW + 8) * (float)i, sy + 20, segW, 40};
        bool on = prefs_.scen == (int)i;
        Color fill = rgb(0xf1, 0xed, 0xed), ink = muted;
        if (on) {
            fill = pink;
            ink = red;
        }
        cv.fillRect(r, fill, 4);
        cv.text(SCENS[i], r.x, r.y + 11, sansB(13), ink, Align::Center, r.w);
        int idx = (int)i;
        p.hot(r, [this, idx]() { prefs_.scen = idx; }, "scen:" + std::to_string(i));
    }

    // нижня смуга: «дивимося далі за ціну покупки» + кнопка
    float fy = sy + 84;
    cv.fillRect({lx, fy, formW - 44, 1}, line);
    p.para("Дивимося далі за ціну покупки.", lx, fy + 16, formW - 320, serifB(16), maroon);
    p.para("Враховуємо паливо, обслуговування та орієнтовну вартість володіння. Параметри можна змінити будь-коли.", lx, fy + 44, formW - 320, sans(12), muted);
    p.button({x0 + formW - 22 - 220, fy + 18, 220, 46}, "Підібрати авто →", Btn::Primary, [this]() { go_ = true; }, "Підібрати");

    // результати
    float y2 = gy + formH + 34;
    std::string sub;
    if (go_) {
        cv.text("Ваші рекомендації", x0, y2, serifB(24), maroon);
        sub = "Підібрано за вашими параметрами: бюджет до " + moneyD(BUDGETS[prefs_.budget]) + ", місто — " + CITIES[prefs_.city] + ".";
    } else {
        cv.text("Що ви отримаєте", x0, y2, serifB(24), maroon);
        sub = "Приклад рекомендацій для міста з бюджетом до " + moneyD(BUDGETS[prefs_.budget]) + ".";
        cv.text("ПРИКЛАД РЕЗУЛЬТАТУ", x0, y2 + 8, sansB(10.5f), red, Align::Right, cw);
    }
    cv.text(sub, x0, y2 + 36, sans(13.5f), muted);

    std::vector<const Car*> list = cat_.showcase();
    std::stable_sort(list.begin(), list.end(), [&](const Car* a, const Car* b) { return score(*a, prefs_) > score(*b, prefs_); });
    if (list.size() > 9) list.resize(9);  // найкращі 9 збігів; решта — через пошук
    float y3 = y2 + 72, cardW = (cw - 2 * GAP) / 3, cardH = 318;
    for (size_t i = 0; i < list.size(); ++i) {
        int col = (int)(i % 3), row = (int)(i / 3);
        drawResultCard(p, *list[i], score(*list[i], prefs_), {x0 + (cardW + GAP) * (float)col, y3 + (cardH + GAP) * (float)row, cardW, cardH});
    }
    int rows = (int)((list.size() + 2) / 3);
    return y3 + (cardH + GAP) * (float)rows - GAP;
}

}  // namespace aa
