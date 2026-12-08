// Екран «Характеристики авто».
#include "app.hpp"

namespace aa {

using namespace theme;

float App::drawCar(Painter& p, float x0, float cw) {
    Canvas& cv = p.cv;
    const Car* cp = cat_.findShowcase(carId_);
    if (!cp) {
        cv.text("Авто не знайдено.", x0, 30, serifB(24), maroon);
        p.button({x0, 80, 190, 42}, "До підбору →", Btn::Primary, [this]() { goTo(Screen::Select); });
        return 140;
    }
    const Car& c = *cp;
    long long budget = prefs_.budgetCents(), diff = budget - c.price;
    int m = score(c, prefs_);

    // верхній рядок
    cv.text("← До рекомендацій", x0, 22, sansB(12), red);
    p.hot({x0, 16, 150, 26}, [this]() { go_ = true; goTo(Screen::Select); }, "back");
    cv.text("ПІДБІР АВТО / " + c.name, x0, 24, sansB(10.5f), red, Align::Right, cw);
    cv.text(c.name, x0, 52, serifB(34), maroon);
    cv.text(std::to_string(c.year) + " · " + c.city + " · " + std::to_string(c.mileageK) + " тис. км", x0, 100, sans(14), muted);
    cv.fillRect({x0, 126, cw, 2}, maroon);

    float gy = 148, photoW = cw - SIDE - GAP, photoH = 372;
    Rect ph{x0, gy, photoW, photoH};
    p.photo(c.img, ph, c.name);
    p.pill(x0 + 12, gy + 12, c.badge, white, maroon);
    cv.text(c.shortSpec(), x0 + 4, gy + photoH + 14, sansB(13), maroon);
    cv.text(c.gearbox, x0, gy + photoH + 14, sansB(13), maroon, Align::Center, photoW);
    cv.text(l100Str(c.l100) + " л / 100 км", x0, gy + photoH + 14, sansB(13), maroon, Align::Right, photoW - 4);

    // картка вартості
    float bx = x0 + photoW + GAP;
    p.card({bx, gy, SIDE, photoH});
    p.pill(bx + 22, gy + 22, std::to_string(m) + "% збігу", pink, red, sansB(12));
    cv.text("Вартість автомобіля", bx + 22, gy + 62, sans(12), muted);
    cv.text(money(c.price), bx + 22, gy + 82, serifB(38), maroon);
    std::string note = "На " + money(diff) + " нижче вашого бюджету";
    if (diff < 0) note = "На " + money(-diff) + " вище вашого бюджету";
    cv.text(note, bx + 22, gy + 138, sans(12), muted);
    cv.fillRect({bx + 22, gy + 168, SIDE - 44, 1}, line);
    p.para(c.tagline, bx + 22, gy + 180, SIDE - 44, sansB(14), maroon);
    int id = c.id;
    std::string saveLbl = "Зберегти авто";
    if (saved_.count(id)) saveLbl = "Збережено";
    std::string cmpLbl = "Додати до порівняння";
    if (compare_.count(id)) cmpLbl = "Прибрати з порівняння";
    p.button({bx + 22, gy + photoH - 122, SIDE - 44, 44}, saveLbl, Btn::Primary, [this, id]() { toggleSaved(id); }, "save");
    p.button({bx + 22, gy + photoH - 70, SIDE - 44, 44}, cmpLbl, Btn::Ghost, [this, id]() { toggleCompare(id); }, "compare");

    // характеристики
    float y2 = gy + photoH + 56;
    cv.text("Технічні характеристики", x0, y2, serifB(24), maroon);
    cv.text("Основне про автомобіль — в одному місці.", x0, y2 + 36, sans(13.5f), muted);
    std::string eng = c.engine;
    for (char& ch : eng)
        if (ch == '.') ch = ',';
    struct KV { std::string k, v; };
    KV left[4] = {{"Рік випуску", std::to_string(c.year)}, {"Пальне", c.fuelCap}, {"Пробіг", std::to_string(c.mileageK) + " тис. км"}, {"Тип кузова", c.body}};
    KV right[4] = {{"Двигун", eng + " л"}, {"Коробка передач", c.gearbox}, {"Витрати пального", l100Str(c.l100) + " л / 100 км"}, {"Місто", c.city}};
    float colW = (cw - GAP) / 2, sy = y2 + 74, rh = 46;
    for (int i = 0; i < 4; ++i) {
        for (int s = 0; s < 2; ++s) {
            const KV* kvp = &left[i];
            if (s == 1) kvp = &right[i];
            const KV& kv = *kvp;
            float cx = x0 + (colW + GAP) * (float)s, ry = sy + rh * (float)i;
            cv.fillRect({cx, ry, colW, rh}, white);
            cv.fillRect({cx, ry + rh - 1, colW, 1}, line);
            cv.text(kv.k, cx + 16, ry + 13, sans(13), muted);
            cv.text(kv.v, cx, ry + 13, sansB(13), maroon, Align::Right, colW - 16);
        }
    }
    cv.text("Демонстраційна комплектація. Характеристики конкретного авто уточнюйте перед купівлею.", x0, sy + rh * 4 + 12, sans(11.5f), muted);

    // «Чому підходить саме вам» + утримання
    float by = sy + rh * 4 + 48, bh = 200, leftW = cw - SIDE - GAP;
    cv.fillRect({x0, by, leftW, bh}, maroon, 6);
    cv.text("Чому підходить саме вам", x0 + 28, by + 24, serifB(22), white);
    cv.text(std::to_string(m) + "% відповідності вашим потребам", x0 + 28, by + 60, sans(12), onDark);
    float cwid = (leftW - 56 - 40) / 3;
    std::string scen = SCENS[(size_t)prefs_.scen];
    std::string t3 = "Ціна нижча за ваш ліміт у " + moneyD(BUDGETS[prefs_.budget]) + ".";
    if (diff < 0) t3 = "Ціна вища за ваш ліміт у " + moneyD(BUDGETS[prefs_.budget]) + ".";
    std::string hd[3] = {scen, "Економічність", "У межах бюджету"};
    std::string tx[3] = {c.why, "Витрати пального — " + l100Str(c.l100) + " л / 100 км.", t3};
    for (int i = 0; i < 3; ++i) {
        float cx = x0 + 28 + (cwid + 20) * (float)i;
        cv.text("0" + std::to_string(i + 1), cx, by + 100, sans(11), onDark);
        cv.text(hd[i], cx, by + 120, sansB(14), white);
        p.para(tx[i], cx, by + 146, cwid, sans(12), onDark);
    }
    float sx = x0 + leftW + GAP;
    p.card({sx, by, SIDE, bh}, pink, pinkLine);
    p.eyebrow("УТРИМАННЯ АВТО", sx + 22, by + 24, red);
    cv.text(money(ownership(c, DEFAULT_KM, fuelC_).total()) + " / рік", sx + 22, by + 50, serifB(26), maroon);
    cv.text("Орієнтовна вартість володіння", sx + 22, by + 90, sans(12), muted);
    p.para("Перед купівлею перевірте технічний стан, історію та документи авто.", sx + 22, by + 118, SIDE - 44, sans(12), maroon);
    return by + bh;
}

}  // namespace aa
