// Екран «Головна»: hero-блок, особистий простір, збережені авто.
#include "app.hpp"

namespace aa {

using namespace theme;

void App::drawSavedCard(Painter& p, const Car& c, const Rect& r) {
    Canvas& cv = p.cv;
    p.card(r);
    Rect ph{r.x + 1, r.y + 1, r.w - 2, 189};
    p.photo(c.img, ph, c.name);
    p.pill(r.x + 10, r.y + 190 - 32, c.tag, pink, red);

    // серце «зберегти»
    Rect hb{r.right() - 42, r.y + 10, 32, 32};
    cv.fillRect(hb, white, 6);
    Color hc = rgb(0xc9, 0xb9, 0xb9);
    if (saved_.count(c.id)) hc = red;
    p.heart(hb.x + 16, hb.y + 15, 15, hc);
    int id = c.id;
    p.hot(hb, [this, id]() { toggleSaved(id); }, "heart:" + std::to_string(id));

    float bx = r.x + 16, by = r.y + 190 + 14, bw = r.w - 32;
    cv.text(c.name, bx, by, serifB(17), maroon);
    cv.text(money(c.price), bx, by + 1, sansB(17), maroon, Align::Right, bw);
    cv.text(std::to_string(c.year) + " · " + c.city, bx, by + 28, sans(12), muted);
    cv.text(c.shortSpec() + " · " + c.gearbox + " · " + std::to_string(c.mileageK) + " тис. км", bx, by + 52, sans(12), maroon);
    cv.fillRect({bx, by + 82, bw, 1}, line);
    cv.text("Утримання", bx, by + 92, sans(10.5f), muted);
    cv.text(money(ownership(c, DEFAULT_KM, fuelC_).total()) + " / рік", bx, by + 108, sansB(13), maroon);
    cv.text("Детальніше ↗", bx, by + 108, sansB(12), red, Align::Right, bw);
    p.hot({r.right() - 130, by + 100, 116, 28}, [this, id]() { openCar(id); }, "open:" + std::to_string(id));
}

float App::drawHome(Painter& p, float x0, float cw) {
    Canvas& cv = p.cv;
    drawSearch(p, {x0, 20, cw, 46});
    float y = 82, heroH = 440;

    // hero на всю ширину
    cv.fillRect({x0, y, cw, heroH}, maroon, 6);
    float px = x0 + 40;
    p.eyebrow("ВАШ ПРОСТІР ДЛЯ ВИБОРУ АВТО", px, y + 36, rgb(0xff, 0xd9, 0xd9));
    cv.text("Не просто авто.", px, y + 64, serifB(44), white);
    cv.text("Ваше авто.", px, y + 120, serifB(44), white);
    p.para("Зберігайте цікаве. Порівнюйте важливе. Обирайте своє.", px, y + 188, 420, sans(14), onDark);
    p.button({px, y + 248, 170, 44}, "Почати підбір →", Btn::Primary, [this]() { goTo(Screen::Select); });
    cv.text("~ 2 хвилини на підбір", px + 190, y + 261, sans(12), onDark);
    Rect art{x0 + cw * 0.56f, y + 16, cw * 0.44f - 40, 296};
    if (!cv.image("hero.png", art, Fit::Contain)) cv.text("AUTOADVISOR", art.x, art.y + 124, serifB(30), rgb(0xff, 0xd9, 0xd9), Align::Center, art.w);

    // три можливості програми (клікабельні)
    struct Tile {
        const char* num;
        const char* title;
        const char* text;
        Screen to;
        const char* label;
    };
    Tile tiles[3] = {{"01", "Підбір", "Бюджет, місто, кузов — і список авто з % збігу.", Screen::Select, "tile:select"},
                     {"02", "Порівняння", "2–4 авто поруч: ціна, пальне, утримання.", Screen::Compare, "tile:compare"},
                     {"03", "Калькулятор", "Скільки авто коштуватиме за рік — по статтях.", Screen::Calc, "tile:calc"}};
    float tw = (cw - 80 - 2 * GAP) / 3, ty = y + heroH - 24 - 96;
    for (int i = 0; i < 3; ++i) {
        Rect t{x0 + 40 + (tw + GAP) * (float)i, ty, tw, 96};
        cv.fillRect(t, rgb(255, 255, 255, 18), 6);
        cv.strokeRect(t, rgb(255, 255, 255, 45), 1, 6);
        cv.text(tiles[i].num, t.x + 16, t.y + 12, sansB(11), rgb(0xff, 0xd9, 0xd9));
        cv.text(tiles[i].title, t.x + 16, t.y + 30, sansB(15), white);
        p.para(tiles[i].text, t.x + 16, t.y + 56, tw - 32, sans(12), onDark);
        Screen to = tiles[i].to;
        p.hot(t, [this, to]() { goTo(to); }, tiles[i].label);
    }

    // збережені авто
    float y2 = y + heroH + 34;
    cv.text("Збережені авто", x0, y2, serifB(24), maroon);
    cv.text("Ваш короткий список. Усе цікаве — під рукою.", x0, y2 + 36, sans(13.5f), muted);
    std::string cmpLabel = "Порівняти " + std::to_string(compare_.size()) + " авто ↗";
    p.button({x0 + cw - 190, y2 + 4, 190, 42}, cmpLabel, Btn::Ghost, [this]() { goTo(Screen::Compare); }, "Порівняти");

    float y3 = y2 + 72, cardW = (cw - 2 * GAP) / 3, cardH = 346;
    int n = 0;
    for (const Car* c : cat_.showcase()) {
        if (!saved_.count(c->id)) continue;
        int col = n % 3, row = n / 3;
        drawSavedCard(p, *c, {x0 + (cardW + GAP) * (float)col, y3 + (cardH + GAP) * (float)row, cardW, cardH});
        ++n;
    }
    if (n == 0) {
        cv.text("Поки порожньо. Додайте авто з розділу «Підбір авто».", x0, y3 + 10, sans(14), muted);
        return y3 + 60;
    }
    int rows = (n + 2) / 3;
    return y3 + (cardH + GAP) * (float)rows - GAP;
}

}  // namespace aa