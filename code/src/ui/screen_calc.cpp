// Екран «Калькулятор»: вартість двох авто за рік при заданому пробігу.
#include "app.hpp"

namespace aa {

using namespace theme;

float App::drawCalc(Painter& p, float x0, float cw) {
    Canvas& cv = p.cv;
    float gy = pageTitle(p, x0, cw, "КАЛЬКУЛЯТОР / ВАРТІСТЬ ЗА РІК", "Скільки авто коштуватиме за рік.",
                         "Оберіть два авто з довідника й річний пробіг — порахуємо всі статті витрат.");
    gy += 4;
    float formW = cw - SIDE - GAP, formH = 318;

    // форма
    p.card({x0, gy, formW, formH});
    cv.fillRect({x0 + 1, gy + 1, formW - 2, 70}, maroon, 5);
    cv.text("Порівняння витрат за рік", x0 + 22, gy + 16, serifB(20), white);
    cv.text("Довідник демонстраційний, а не ринковий.", x0 + 22, gy + 44, sans(12), onDark);

    std::vector<std::string> names;
    int ia = 0, ib = 0;
    for (size_t i = 0; i < cat_.cars.size(); ++i) {
        names.push_back(cat_.cars[i].name);
        if (cat_.cars[i].id == calcA_) ia = (int)i;
        if (cat_.cars[i].id == calcB_) ib = (int)i;
    }
    float colW = (formW - 44 - 16) / 2, lx = x0 + 22, rx = x0 + 22 + colW + 16, by = gy + 72 + 20;
    fieldLabel(p, "Авто 1", lx, by);
    dropdown(p, "a", {lx, by + 20, colW, 40}, names, ia, [this](int i) { calcA_ = cat_.cars[(size_t)i].id; runCalc(); });
    fieldLabel(p, "Авто 2", rx, by);
    dropdown(p, "b", {rx, by + 20, colW, 40}, names, ib, [this](int i) { calcB_ = cat_.cars[(size_t)i].id; runCalc(); });
    fieldLabel(p, "Річний пробіг, км", lx, by + 74);
    textField(p, Focus::Km, {lx, by + 94, formW - 44, 40}, kmText_, "field:km");
    p.button({lx, by + 154, 170, 44}, "Порахувати →", Btn::Primary, [this]() { runCalc(); }, "calc");

    // ціна пального
    float sx = x0 + formW + GAP;
    p.card({sx, gy, SIDE, formH}, pink, pinkLine);
    p.eyebrow("ПАЛЬНЕ", sx + 22, gy + 24, red);
    p.para("Ціна літра — одна для всіх авто", sx + 22, gy + 48, SIDE - 44, serifB(16), maroon);
    fieldLabel(p, "Ціна літра, $", sx + 22, gy + 110);
    textField(p, Focus::Fuel, {sx + 22, gy + 130, SIDE - 44 - 100, 40}, fuelText_, "field:fuel");
    p.button({sx + SIDE - 22 - 90, gy + 130, 90, 40}, "Зберегти", Btn::Primary, [this]() { saveFuel(); }, "fuel-save");
    p.para("Зараз: " + perLiter(fuelC_) + " / л, станом на " + fuelDate_ + ".", sx + 22, gy + 186, SIDE - 44, sans(12), muted);
    if (fuelError_) p.para("Ціна літра має бути додатним числом, наприклад 1,40.", sx + 22, gy + 230, SIDE - 44, sansB(12), red);

    float y = gy + formH + 28;

    // помилка введення
    if (!outcome_.error.empty()) {
        p.card({x0, y, cw, 48}, alertBg, alertLine, 6);
        cv.text(outcome_.error, x0 + 18, y + 14, sansB(13), red);
        return y + 48;
    }

    // результати: дешевше за рік — вгорі
    cv.text("Витрати за рік при пробігу " + groupDigits(outcome_.km) + " км", x0, y, serifB(24), maroon);
    cv.text("Дешевше за рік — вгорі. Ціна літра " + perLiter(fuelC_) + ".", x0, y + 36, sans(13.5f), muted);
    y += 72;

    for (size_t i = 0; i < outcome_.rows.size(); ++i) {
        const CalcRow& r = outcome_.rows[i];
        bool top = outcome_.tie || i == 0;
        float h = 190;
        Color ink = maroon, sub = muted, rule = line;
        if (top) {
            cv.fillRect({x0, y, cw, h}, maroon, 6);
            ink = white;
            sub = onDark;
            rule = onDarkLine;
        } else {
            p.card({x0, y, cw, h});
        }
        float lx2 = x0 + 28;
        if (outcome_.tie) p.pill(lx2, y + 22, "Однакова сума", pink, red);
        else if (i == 0) p.pill(lx2, y + 22, "Дешевше за рік", pink, red);
        cv.text(r.car->name, lx2, y + 52, serifB(20), ink);
        cv.text("Ціна покупки: " + money(r.car->price), lx2, y + 84, sans(12), sub);
        cv.text(money(r.k.total()), lx2, y + 108, serifB(38), ink);
        cv.text(" / рік", lx2 + cv.textWidth(money(r.k.total()), serifB(38)) + 4, y + 124, sans(13), sub);

        float tx = x0 + 340, tw = cw - 340 - 28, ty = y + 18;
        const char* nm[5] = {"Пальне", "Страхування", "Техобслуговування", "Податок", "Падіння вартості"};
        long long vl[5] = {r.k.fuel, r.k.insurance, r.k.service, r.k.tax, r.k.depreciation};
        for (int j = 0; j < 5; ++j) {
            cv.text(nm[j], tx, ty, sans(13), ink);
            cv.text(money(vl[j]), tx, ty, sansB(13), ink, Align::Right, tw);
            cv.fillRect({tx, ty + 24, tw, 1}, rule);
            ty += 27;
        }
        cv.text("Разом за рік", tx, ty + 2, sansB(14), ink);
        cv.text(money(r.k.total()), tx, ty + 2, sansB(14), ink, Align::Right, tw);
        y += h + 12;
    }

    // підсумок («дешеве авто не завжди дешеве» / однакові суми)
    if (!outcome_.noteBody.empty()) {
        float tw = cw - 56, h = 24 + 20;
        float hh = 0;
        if (!outcome_.noteHead.empty()) hh = 38;
        h += hh + p.paraH(outcome_.noteBody, sans(14), tw) + 6;
        p.card({x0, y, cw, h}, pink, pinkLine);
        p.eyebrow(outcome_.noteTitle, x0 + 28, y + 22, red);
        float ny = y + 44;
        if (hh > 0) cv.text(outcome_.noteHead, x0 + 28, ny, serifB(20), maroon);
        p.para(outcome_.noteBody, x0 + 28, ny + hh, tw, sans(14), maroon);
        y += h + 12;
    }

    // як ми рахуємо
    std::string tax = "Транспортний податок в Україні платять не всі (лише власники дорогих легковиків), тому в демо він дорівнює $0.";
    const std::string items[7] = {
        "Пальне = пробіг / 100 × витрата × ціна літра.",
        "Падіння вартості за рік = ціна покупки × відсоток / 100.",
        "За рік = пальне + страховка + ТО + податок + падіння вартості.",
        "Кожну статтю округлюємо до центів (рівно пів цента — вгору); підсумок — сума вже округлених статей.",
        "Усі суми в доларах. Ціна літра: " + perLiter(fuelC_) + ", станом на " + fuelDate_ + ".",
        tax,
        "Дані довідника демонстраційні, а не ринкові."};
    float hw = cw - 56, total = 56;
    for (const std::string& s : items) total += p.paraH("•  " + s, sans(13), hw) + 4;
    p.card({x0, y, cw, total});
    cv.text("Як ми рахуємо", x0 + 28, y + 18, serifB(16), maroon);
    float iy = y + 52;
    for (const std::string& s : items) iy += p.para("•  " + s, x0 + 28, iy, hw, sans(13), muted) + 4;
    return y + total;
}

}  // namespace aa
