// Екран «Порівняння»: таблиця 2–4 авто, розбивка витрат, «ощадливий вибір».
#include <algorithm>

#include "app.hpp"

namespace aa {

using namespace theme;

float App::drawCompare(Painter& p, float x0, float cw) {
    Canvas& cv = p.cv;
    std::vector<const Car*> v;
    for (int id : compare_) {
        const Car* c = cat_.findShowcase(id);
        if (c) v.push_back(c);
    }
    if (v.size() < 2) {
        float gy = pageTitle(p, x0, cw, "ПОРІВНЯННЯ / ВАШ КОРОТКИЙ СПИСОК", "Додайте щонайменше два авто.",
                             "Відкрийте картку авто й натисніть «Додати до порівняння».");
        p.button({x0, gy + 10, 190, 42}, "Підібрати авто →", Btn::Primary, [this]() { goTo(Screen::Select); });
        return gy + 60;
    }

    const char* words[3] = {"Два", "Три", "Чотири"};
    float gy = pageTitle(p, x0, cw, "ПОРІВНЯННЯ / ВАШ КОРОТКИЙ СПИСОК", std::string(words[v.size() - 2]) + " авто. Один зважений вибір.",
                         "Не лише характеристики — а й те, яким буде життя з цим авто.");
    p.button({x0 + cw - 140, 40, 140, 42}, "+ Додати авто", Btn::Ghost, [this]() { goTo(Screen::Select); }, "Додати авто");
    gy += 4;

    auto total = [&](const Car& c) { return ownership(c, DEFAULT_KM, fuelC_).total(); };
    int best = 0;
    for (size_t i = 1; i < v.size(); ++i)
        if (total(*v[i]) < total(*v[(size_t)best])) best = (int)i;

    // таблиця
    float firstW = 240, colW = (cw - firstW) / (float)v.size(), hh = 68, rh = 46;
    long long budget = prefs_.budgetCents();
    struct Row { std::string label; std::vector<std::string> cells; };
    std::vector<Row> rows(6);
    rows[0].label = "Ціна покупки";
    rows[1].label = "Утримання на рік";
    rows[2].label = "Витрати пального";
    rows[3].label = "Двигун і коробка";
    rows[4].label = "Пробіг";
    rows[5].label = "Запас бюджету до " + moneyD(BUDGETS[prefs_.budget]);
    for (const Car* c : v) {
        rows[0].cells.push_back(money(c->price));
        rows[1].cells.push_back(money(total(*c)));
        rows[2].cells.push_back(l100Str(c->l100) + " л / 100 км");
        rows[3].cells.push_back(c->shortSpec() + " / " + c->gearbox);
        rows[4].cells.push_back(std::to_string(c->mileageK) + " тис. км");
        rows[5].cells.push_back(money(budget - c->price));
    }
    float tableH = hh + rh * (float)rows.size();
    p.card({x0, gy, cw, tableH}, white, line, 4);
    cv.fillRect({x0, gy, cw, hh}, maroon, 4);
    cv.text("Що порівнюємо", x0 + 16, gy + 24, sansB(13), white);
    for (size_t i = 0; i < v.size(); ++i) {
        float cx = x0 + firstW + colW * (float)i;
        if ((int)i == best) cv.fillRect({cx, gy, colW, hh}, red);
        cv.text(v[i]->name, cx + 16, gy + 14, serifB(15), white);
        cv.text(std::to_string(v[i]->year) + " · " + v[i]->city, cx + 16, gy + 40, sans(11), rgb(0xf1, 0xca, 0xca));
        int id = v[i]->id;
        p.hot({cx, gy, colW, hh}, [this, id]() { openCar(id); }, "open:" + std::to_string(id));
    }
    for (size_t r = 0; r < rows.size(); ++r) {
        float ry = gy + hh + rh * (float)r;
        if (r % 2 == 1) cv.fillRect({x0, ry, cw, rh}, stripe);
        cv.fillRect({x0, ry + rh - 1, cw, 1}, line);
        cv.text(rows[r].label, x0 + 16, ry + 13, sans(13), muted);
        for (size_t i = 0; i < v.size(); ++i) {
            float cx = x0 + firstW + colW * (float)i;
            Color ink = maroon;
            if ((int)i == best) {
                float ph = rh - 1;
                if (r + 1 == rows.size()) ph = rh;
                cv.fillRect({cx, ry, colW, ph}, pink);
                ink = red;
            }
            cv.text(rows[r].cells[i], cx + 16, ry + 13, sansB(13), ink);
        }
    }
    cv.text("Орієнтовні витрати. Перед купівлею перевірте технічний стан, історію та документи авто.", x0, gy + tableH + 12, sans(11.5f), muted);

    // нижні блоки
    float by = gy + tableH + 48, bh = 312, leftW = cw - SIDE - GAP;
    const Car& f = *v[0];
    const Car& w = *v[(size_t)best];
    Costs k = ownership(f, DEFAULT_KM, fuelC_);

    cv.fillRect({x0, by, leftW, bh}, maroon, 6);
    float lx = x0 + 28, lw = leftW / 2 - 50;
    float yy = by + 26;
    yy += p.para("Ціна покупки — лише початок.", lx, yy, lw, serifB(22), white, Align::Left, 28) + 6;
    cv.text(f.name + " · " + std::to_string(f.year) + " · 12 000 км / рік", lx, yy, sans(11.5f), onDark);
    yy += 30;
    cv.text(money(k.total()), lx, yy, serifB(44), white);
    yy += 62;
    cv.text("орієнтовно на рік", lx, yy, sans(12), onDark);
    cv.text("≈ " + money(divRound(k.total(), 12)) + " / місяць", lx, yy + 26, sansB(14), white);
    cv.text("Пальне: " + perLiter(fuelC_) + " / л", lx, yy + 52, sans(12), onDark);

    long long mx = std::max({k.fuel, k.insurance, k.service, k.tax, k.depreciation});
    if (mx <= 0) mx = 1;
    float rx = x0 + leftW / 2 + 10, rw = leftW / 2 - 38, ry = by + 30;
    const char* names[5] = {"Пальне", "Страхування", "Техобслуговування", "Податки та інші витрати", "Падіння вартості"};
    long long vals[5] = {k.fuel, k.insurance, k.service, k.tax, k.depreciation};
    for (int i = 0; i < 5; ++i) {
        cv.text(names[i], rx, ry, sans(12), white);
        cv.text(money(vals[i]), rx, ry, sansB(12), white, Align::Right, rw);
        cv.fillRect({rx, ry + 24, rw, 3}, onDarkLine);
        cv.fillRect({rx, ry + 24, rw * (float)vals[i] / (float)mx, 3}, white);
        ry += 44;
    }
    cv.text("Фактичні витрати залежать від стану автомобіля та вашого пробігу.", rx, by + bh - 30, sans(10.5f), onDark);

    // ощадливий вибір
    const Car* ref = &f;
    if (&w == &f) {
        for (const Car* c : v)
            if (total(*c) > total(*ref)) ref = c;
    }
    long long saving = total(*ref) - total(w);
    float sx = x0 + leftW + GAP;
    p.card({sx, by, SIDE, bh}, pink, pinkLine);
    p.eyebrow("ОЩАДЛИВИЙ ВИБІР", sx + 22, by + 24, red);
    cv.text(w.name, sx + 22, by + 48, serifB(24), maroon);
    p.para("Найменші річні витрати серед " + std::to_string(v.size()) + " збережених авто.", sx + 22, by + 90, SIDE - 44, sans(13), maroon);
    cv.fillRect({sx + 22, by + 140, SIDE - 44, 1}, pinkLine);
    cv.text(money(saving), sx + 22, by + 154, serifB(26), maroon);
    p.para("менше за " + ref->name + " на рік", sx + 22, by + 190, SIDE - 44, sans(11.5f), muted);
    p.para("Залишає " + money(budget - w.price) + " від бюджету на першу ТО.", sx + 22, by + 216, SIDE - 44, sans(11.5f), muted);
    int wid = w.id;
    p.button({sx + 22, by + bh - 62, SIDE - 44, 42}, "Переглянути " + w.name + " ↗", Btn::Primary, [this, wid]() { openCar(wid); }, "open-best");
    return by + bh;
}

}  // namespace aa
