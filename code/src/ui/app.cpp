#include "app.hpp"

#include <algorithm>
#include <cmath>
#include <chrono>

namespace aa {

using namespace theme;

App::App(Catalog cat) : cat_(std::move(cat)) {
    fuelC_ = cat_.fuelPrice;
    fuelDate_ = cat_.fuelDate;
    fuelText_ = cents2(fuelC_);
    calcA_ = cat_.cars[0].id;
    calcB_ = cat_.cars[1].id;
    if (cat_.find(4) && cat_.find(5)) {  // демо з ТЗ: Авто А проти Авто Б
        calcA_ = 4;
        calcB_ = 5;
    }
    for (const Car* c : cat_.showcase()) {  // стартовий короткий список — перші три авто з макета
        if (saved_.size() >= 3) break;
        saved_.insert(c->id);
        compare_.insert(c->id);
    }
    outcome_ = calculate(cat_, kmText_, calcA_, calcB_, fuelC_);
}

// ───────────────────────── стан між запусками ─────────────────────────
SavedState App::exportState() const {
    SavedState s;
    s.darkMode = theme::darkMode;
    s.kmText = kmText_;
    s.a = calcA_;
    s.b = calcB_;
    s.fuelCents = fuelC_;
    s.fuelDate = fuelDate_;
    s.saved = saved_;
    s.compare = compare_;
    s.hasLists = true;
    return s;
}

void App::importState(const SavedState& s) {
    theme::setDark(s.darkMode);
    long long km = 0;
    std::string e;
    if (validKm(trim(s.kmText), km, e)) kmText_ = trim(s.kmText);
    if (s.a != s.b && cat_.find(s.a) && cat_.find(s.b)) {
        calcA_ = s.a;
        calcB_ = s.b;
    }
    if (s.fuelCents > 0) {
        fuelC_ = s.fuelCents;
        if (!s.fuelDate.empty()) fuelDate_ = s.fuelDate;
        fuelText_ = cents2(fuelC_);
    }
    if (s.hasLists) {
        saved_.clear();
        compare_.clear();
        for (int id : s.saved)
            if (cat_.findShowcase(id)) saved_.insert(id);
        for (int id : s.compare)
            if (cat_.findShowcase(id) && compare_.size() < 4) compare_.insert(id);
    }
    outcome_ = calculate(cat_, kmText_, calcA_, calcB_, fuelC_);
}

// ───────────────────────── дії ─────────────────────────
void App::goTo(Screen s) {
    screen_ = s;
    scroll_ = 0;
    openDd_.clear();
    focus_ = Focus::None;
}

void App::openCar(int id) {
    if (!cat_.findShowcase(id)) return;
    carId_ = id;
    goTo(Screen::Car);
}

void App::toggleSaved(int id) {
    if (saved_.count(id)) saved_.erase(id);
    else saved_.insert(id);
    changed();
}

void App::toggleCompare(int id) {
    if (compare_.count(id)) {
        compare_.erase(id);
    } else if (compare_.size() < 4) {  // у порівнянні максимум 4 авто
        compare_.insert(id);
    } else {
        toast_ = "У порівнянні може бути щонайбільше 4 авто.";
    }
    changed();
}

void App::runCalc() {
    outcome_ = calculate(cat_, kmText_, calcA_, calcB_, fuelC_);
    if (outcome_.error.empty()) changed();  // запам'ятовуємо лише коректне введення
}

void App::saveFuel() {
    long long v = 0;
    if (parseScaled(trim(fuelText_), 2, v) && v > 0 && v <= 100000) {
        fuelC_ = v;
        fuelDate_ = todayStr();
        fuelText_ = cents2(v);
        fuelError_ = false;
        runCalc();
        changed();
    } else {
        fuelError_ = true;
    }
}

// ───────────────────────── події ─────────────────────────
static bool hit(const std::vector<Hot>& v, float x, float y, bool run) {
    for (size_t i = v.size(); i-- > 0;) {  // верхні (намальовані пізніше) мають пріоритет
        if (v[i].r.contains(x, y)) {
            if (run && v[i].fn) v[i].fn();
            return true;
        }
    }
    return false;
}

void App::click(float x, float y) {
    toast_.clear();
    if (y < HDR) {
        openDd_.clear();
        focus_ = Focus::None;
        hit(hdrHots_, x, y, true);
        return;
    }
    float cy = y - HDR + scroll_;
    if (!openDd_.empty()) {
        hit(ovHots_, x, cy, true);  // вибір пункту або клік повз список — список закривається
        openDd_.clear();
        return;
    }
    if (focus_ == Focus::Search && hit(ovHots_, x, cy, true)) return;  // клік по підказці пошуку
    focus_ = Focus::None;
    hit(hots_, x, cy, true);
}

bool App::clickable(float x, float y) const {
    if (y < HDR) return hit(hdrHots_, x, y, false);
    float cy = y - HDR + scroll_;
    if ((!openDd_.empty() || focus_ == Focus::Search) && hit(ovHots_, x, cy, false)) return true;
    return hit(hots_, x, cy, false);
}

void App::wheel(float notches) {
    float maxScroll = std::max(0.0f, contentH_ - (H_ - HDR));
    scroll_ = std::min(std::max(scroll_ - notches * 60.0f, 0.0f), maxScroll);
}

void App::chars(const std::string& utf8) {
    if (focus_ == Focus::None) return;
    std::string& t = fieldText();
    if (focus_ == Focus::Search) {
        for (char ch : utf8)
            if ((unsigned char)ch >= 32 && t.size() < 60) t += ch;
        return;
    }
    for (char ch : utf8) {
        bool ok = std::isdigit((unsigned char)ch) != 0;
        if (focus_ == Focus::Km && ch == ' ') ok = true;
        if (focus_ == Focus::Fuel && (ch == '.' || ch == ',')) ok = true;
        if (ok && t.size() < 12) t += ch;
    }
}

void App::key(Key k) {
    if (focus_ == Focus::None) return;
    std::string& t = fieldText();
    if (k == Key::Backspace) {
        while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80) t.pop_back();  // цілий символ UTF-8
        if (!t.empty()) t.pop_back();
    } else if (k == Key::Enter) {
        if (focus_ == Focus::Search) {
            std::vector<const Car*> r = searchCars(cat_, searchText_, 1);
            if (!r.empty()) openCar(r[0]->id);
        } else if (focus_ == Focus::Km) runCalc();
        else saveFuel();
    } else if (k == Key::Escape) {
        focus_ = Focus::None;
    }
}

bool App::clickLabel(const std::string& label) {
    const std::vector<Hot>* lists[3] = {&ovHots_, &hdrHots_, &hots_};
    for (const std::vector<Hot>* l : lists) {
        for (size_t i = l->size(); i-- > 0;) {
            if ((*l)[i].label == label) {
                toast_.clear();
                if (l == &hots_) focus_ = Focus::None;
                if ((*l)[i].fn) (*l)[i].fn();
                if (l == &ovHots_) openDd_.clear();
                return true;
            }
        }
    }
    return false;
}

bool App::hasLabel(const std::string& label) const {
    for (const std::vector<Hot>* l : {&ovHots_, &hdrHots_, &hots_})
        for (const Hot& h : *l)
            if (h.label == label) return true;
    return false;
}

// ───────────────────────── кадр ─────────────────────────
void App::draw(Canvas& cv, float W, float H) {
    W_ = W;
    H_ = H;
    hots_.clear();
    hdrHots_.clear();
    ovHots_.clear();
    overlays_.clear();
    searchDrawn_ = false;

    float cw = std::min(std::max(W - 48, 760.0f), 1132.0f);
    float x0 = (W - cw) / 2;
    float maxScroll0 = std::max(0.0f, contentH_ - (H - HDR));
    scroll_ = std::min(std::max(scroll_, 0.0f), maxScroll0);

    cv.fillRect({0, 0, W, H}, bg);

    // прокручуваний вміст (під шапкою)
    cv.clip({0, HDR, W, H - HDR});
    cv.setOffset(0, HDR - scroll_);
    Painter p(cv, &hots_);
    float bottom = 0;
    switch (screen_) {
        case Screen::Home: bottom = drawHome(p, x0, cw); break;
        case Screen::Select: bottom = drawSelect(p, x0, cw); break;
        case Screen::Compare: bottom = drawCompare(p, x0, cw); break;
        case Screen::Car: bottom = drawCar(p, x0, cw); break;
        case Screen::Calc: bottom = drawCalc(p, x0, cw); break;
    }
    float footY = std::max(bottom + 40, (H - HDR) - FOOT);  // на високому вікні футер притиснутий донизу
    contentH_ = drawFooter(p, W, x0, cw, footY);

    // випадаючий список — поверх усього вмісту
    Painter op(cv, &ovHots_);
    for (const Overlay& o : overlays_) {
        // довгий список (напр. усі авто в калькуляторі) — у кілька колонок по 12 рядків, щоб вміщався на екрані
        float rowH = 34;
        size_t perCol = 12, cols = (o.opts.size() + perCol - 1) / perCol, rows = std::min(o.opts.size(), perCol);
        if (cols == 0) cols = 1;
        float colW = o.box.w;
        if (cols > 1) {
            colW = 180;
            for (const std::string& s : o.opts) colW = std::max(colW, cv.textWidth(s, sansB(13)) + 28);
            colW = std::min(colW, cw / (float)cols);
        }
        Rect list{o.box.x, o.box.bottom() + 2, colW * (float)cols, rowH * (float)rows + 2};
        list.x = std::max(x0, std::min(list.x, x0 + cw - list.w));
        cv.fillRect({list.x, list.y + 3, list.w, list.h}, rgb(0, 0, 0, 25), 6);  // легка тінь
        op.card(list, surface, line, 6);
        for (size_t i = 0; i < o.opts.size(); ++i) {
            Rect row{list.x + 1 + colW * (float)(i / perCol), list.y + 1 + rowH * (float)(i % perCol), colW - 2, rowH};
            if ((int)i == o.cur) cv.fillRect(row, pink, 4);
            FontSpec rf = sans(13);
            Color rc = ink;
            if ((int)i == o.cur) {
                rf = sansB(13);
                rc = red;
            }
            cv.text(o.opts[i], row.x + 12, row.y + (rowH - Painter::lineH(rf)) / 2, rf, rc);
            std::function<void(int)> pick = o.pick;
            int idx = (int)i;
            op.hot(row, [pick, idx]() { pick(idx); }, "opt:" + o.id + ":" + std::to_string(i));
        }
    }
    if (openDd_.empty()) drawSuggestions(op);
    cv.setOffset(0, 0);
    cv.unclip();

    // фіксована шапка
    Painter hp(cv, &hdrHots_);
    drawHeader(hp, W, x0, cw);

    // Universal hover: same hit order and coordinate space as click().
    const float mx=Painter::mouseX, my=Painter::mouseY;
    const Hot* hovered=nullptr;
    auto findHot=[&](const std::vector<Hot>& list,float y) {
        for(auto it=list.rbegin();it!=list.rend();++it) if(it->r.contains(mx,y)) { hovered=&*it; break; }
    };
    bool header=my>=0 && my<HDR;
    if(header) findHot(hdrHots_,my);
    else if(my>=HDR && my<H) {
        if(!openDd_.empty() || focus_==Focus::Search) findHot(ovHots_,my-HDR+scroll_);
        if(!hovered && openDd_.empty()) findHot(hots_,my-HDR+scroll_);
    }
    if(hovered) {
        Rect r=hovered->r;
        if(!header) { r.y+=HDR-scroll_; cv.clip({0,HDR,W,H-HDR}); }
        float t=std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count();
        float pulse=0.5f+0.5f*std::sin(t*5.0f);
        for(int i=4;i>=1;--i) cv.strokeRect({r.x-i,r.y-i,r.w+2*i,r.h+2*i},rgb(240,35,65,int((5-i)*12+pulse*15)),1,7);
        cv.strokeRect(r,rgb(255,85,110,190+int(pulse*65)),1.5f,5);
        if(!header) cv.unclip();
    }
    if (!toast_.empty()) {
        float tw = cv.textWidth(toast_, sansB(13)) + 40;
        Rect t{(W - tw) / 2, H - 70, tw, 40};
        cv.fillRect(t, panel, 6);
        cv.text(toast_, t.x, t.y + 11, sansB(13), ink, Align::Center, t.w);
    }
}

// ───────────────────────── спільні елементи ─────────────────────────
void App::drawHeader(Painter& p, float W, float x0, float cw) {
    Canvas& cv = p.cv;
    cv.fillRect({0, 0, W, HDR - 2}, surface);
    cv.fillRect({0, HDR - 1, W, 1}, line);

    // логотип + назва
    Rect logo{x0, 14, 52, 50};
    if (!cv.image("logo.png", logo, Fit::Contain)) {
        cv.fillRect({x0, 16, 46, 46}, panel, 6);
        cv.text("A", x0, 22, serifB(26), light, Align::Center, 46);
    }
    cv.text("AUTOADVISOR", x0 + 62, 20, sansB(16), ink);
    cv.text("/ розумний вибір", x0 + 62, 42, sans(11), muted);
    p.hot({x0, 12, 200, 54}, [this]() { goTo(Screen::Home); }, "brand");

    // вкладки по центру
    const char* names[4] = {"Головна", "Підбір авто", "Порівняння", "Калькулятор"};
    Screen scr[4] = {Screen::Home, Screen::Select, Screen::Compare, Screen::Calc};
    float tw[4], total = 0;
    for (int i = 0; i < 4; ++i) {
        tw[i] = cv.textWidth(names[i], sans(13)) + 44;
        total += tw[i] + 6;
    }
    total -= 6;
    float accountReserve = 48 + cv.textWidth(accountLabel_.empty() ? "Увійти" : accountLabel_, sansB(12)) + 46;
    float tx = x0 + cw - total - accountReserve;  // залишаємо місце для кнопки акаунта
    for (int i = 0; i < 4; ++i) {
        Rect t{tx, 20, tw[i], 42};
        bool on = screen_ == scr[i];
        if (screen_ == Screen::Car && scr[i] == Screen::Select) on = true;  // картка авто належить до «Підбору»
        if (on) {
            cv.fillRect(t, pink, 5);
        }
        FontSpec tf = sans(13);
        Color tc = ink;
        if (on) {
            tf = sansB(13);
            tc = red;
        }
        cv.text(names[i], t.x, t.y + 12, tf, tc, Align::Center, t.w);
        Screen target = scr[i];
        p.hot(t, [this, target]() { goTo(target); }, names[i]);
        tx += tw[i] + 6;
    }
    // Обліковий запис: дія передається платформному шару, сама авторизація не залежить від UI.
    const std::string accountText = accountLabel_.empty() ? "Увійти" : accountLabel_;
    float aw = cv.textWidth(accountText, sansB(12)) + 28;
    Rect account{x0 + cw - aw, 20, aw, 42};
    cv.fillRect(account, red, 5);
    cv.text(accountText, account.x, account.y + 13, sansB(12), light, Align::Center, account.w);
    Rect themeBox{account.x-46,20,40,42};
    p.button(themeBox, theme::darkMode ? "☀" : "☾", Btn::Ghost, [this]() { theme::setDark(!theme::darkMode); changed(); }, "theme");
    p.hot(account, [this]() { if (onAccountClick_) onAccountClick_(); }, "account");
}

float App::drawFooter(Painter& p, float W, float x0, float cw, float y) {
    Canvas& cv = p.cv;
    Color dark = panel, soft = muted, divider = line;
    cv.fillRect({0, y, W, FOOT}, dark);

    // бренд
    cv.text("AutoAdvisor", x0, y + 30, serifB(20), ink);
    cv.text("Менше пошуку. Більше впевненості.", x0, y + 62, sans(12.5f), soft);

    // білі кнопки-«пігулки» переходу між розділами
    const char* names[4] = {"Головна", "Підбір авто", "Порівняння", "Калькулятор"};
    Screen to[4] = {Screen::Home, Screen::Select, Screen::Compare, Screen::Calc};
    float widths[4], total = 0;
    for (int i = 0; i < 4; ++i) {
        widths[i] = cv.textWidth(names[i], sans(13)) + 36;
        total += widths[i] + 10;
    }
    float bx = x0 + cw - total + 10;
    for (int i = 0; i < 4; ++i) {
        Rect b{bx, y + 34, widths[i], 38};
        cv.fillRect(b, surface, 19);
        cv.text(names[i], b.x, b.y + 10, sans(13), ink, Align::Center, b.w);
        Screen target = to[i];
        p.hot(b, [this, target]() { goTo(target); }, std::string("foot:") + names[i]);
        bx += widths[i] + 10;
    }

    cv.fillRect({x0, y + 100, cw, 1}, divider);

    // три короткі колонки
    const char* heads[3] = {"Підбір", "Витрати за рік", "Про проєкт"};
    const char* texts[3] = {"Бюджет · Місто · Кузов", "Пальне · Страховка · ТО · Податок", "Навчальний проєкт на C++"};
    for (int i = 0; i < 3; ++i) {
        float cx = x0 + cw / 3 * (float)i;
        cv.text(heads[i], cx, y + 122, sansB(14), ink);
        cv.text(texts[i], cx, y + 150, sans(12.5f), soft);
    }

    cv.fillRect({x0, y + 188, cw, 1}, divider);
    cv.text("© 2026 AutoAdvisor", x0, y + 204, sans(12), soft);
    cv.text("Демонстраційні дані · Не реальні оголошення", x0, y + 204, sans(12), soft, Align::Right, cw);
    return y + FOOT;
}

void App::fieldLabel(Painter& p, const std::string& s, float x, float y) { p.cv.text(s, x, y, sans(11.5f), muted); }

// Випадаючий список: у кадрі малюється лише «коробка», сам список — в оверлеї поверх вмісту.
void App::dropdown(Painter& p, const std::string& id, const Rect& box, const std::vector<std::string>& opts, int cur,
                   std::function<void(int)> pick) {
    Canvas& cv = p.cv;
    bool open = openDd_ == id;
    cv.fillRect(box, surface, 12);
    Color bc = line;
    if (open) bc = red;
    cv.strokeRect(box, bc, 1, 12);
    std::string label;
    if (cur >= 0 && cur < (int)opts.size()) label = opts[(size_t)cur];
    cv.text(label, box.x + 12, box.y + (box.h - Painter::lineH(sansB(13))) / 2, sansB(13), ink);
    p.chevron(box.right() - 18, box.y + box.h / 2, muted);
    p.hot(box, [this, id]() {
        if (openDd_ == id) openDd_.clear();
        else openDd_ = id;
        focus_ = Focus::None;
    }, "dd:" + id);
    if (open) overlays_.push_back({id, box, opts, cur, pick});
}

void App::textField(Painter& p, Focus which, const Rect& box, const std::string& value, const std::string& label) {
    Canvas& cv = p.cv;
    bool f = focus_ == which;
    cv.fillRect(box, surface, 12);
    Color bc = line;
    float bw = 1.0f;
    if (f) {
        bc = red;
        bw = 1.6f;
    }
    cv.strokeRect(box, bc, bw, 12);
    float ty = box.y + (box.h - Painter::lineH(sansB(13))) / 2;
    cv.text(value, box.x + 12, ty, sansB(13), ink);
    if (f) {
        float cx = box.x + 12 + cv.textWidth(value, sansB(13)) + 1;
        cv.fillRect({cx, ty + 1, 1.5f, Painter::lineH(sansB(13)) - 2}, red);
    }
    p.hot(box, [this, which]() { focus_ = which; }, label);
}

// Заголовок розділу (серифний h2 + підпис); повертає y початку вмісту під ним.
float App::sectionHead(Painter& p, float x0, float cw, float y, const std::string& title, const std::string& sub) {
    (void)cw;
    p.cv.text(title, x0, y, serifB(24), ink);
    p.cv.text(sub, x0, y + 36, sans(13.5f), muted);
    return y + 72;
}

// Поле пошуку за маркою й моделлю.
void App::drawSearch(Painter& p, const Rect& box) {
    Canvas& cv = p.cv;
    bool f = focus_ == Focus::Search;
    cv.fillRect(box, surface, 12);
    Color bc = line;
    if (f) bc = red;
    cv.strokeRect(box, bc, f ? 1.6f : 1.0f, 12);
    // лупа (коло + ручка) — без залежності від гліфів шрифту
    float cx = box.x + 22, cy = box.y + box.h / 2 - 2;
    cv.fillCircle(cx, cy, 7, muted);
    cv.fillCircle(cx, cy, 5, surface);
    cv.line(cx + 5, cy + 5, cx + 10, cy + 10, muted, 2);
    float tx = box.x + 44, ty = box.y + (box.h - Painter::lineH(sansB(13))) / 2;
    if (searchText_.empty() && !f) {
        cv.text("Пошук авто: марка або модель, напр. Toyota Corolla", tx, ty, sans(13), muted);
    } else {
        cv.text(searchText_, tx, ty, sansB(13), ink);
        if (f) cv.fillRect({tx + cv.textWidth(searchText_, sansB(13)) + 1, ty + 1, 1.5f, Painter::lineH(sansB(13)) - 2}, red);
    }
    p.hot(box, [this]() { focus_ = Focus::Search; openDd_.clear(); }, "search");
    searchBox_ = box;
    searchDrawn_ = true;
}

// Підказки під полем пошуку: фото, назва, рік і ціна; клік — сторінка авто.
void App::drawSuggestions(Painter& op) {
    if (!searchDrawn_ || focus_ != Focus::Search || trim(searchText_).empty()) return;
    Canvas& cv = op.cv;
    std::vector<const Car*> res = searchCars(cat_, searchText_, 6);
    float rowH = 64;
    Rect list{searchBox_.x, searchBox_.bottom() + 2, searchBox_.w, rowH * (float)std::max<size_t>(res.size(), 1) + 2};
    cv.fillRect({list.x, list.y + 3, list.w, list.h}, rgb(0, 0, 0, 25), 6);
    op.card(list, surface, line, 6);
    if (res.empty()) {
        cv.text("Нічого не знайдено. Спробуйте марку або модель латиницею.", list.x + 16, list.y + 22, sans(13), muted);
        return;
    }
    for (size_t i = 0; i < res.size(); ++i) {
        const Car& c = *res[i];
        Rect row{list.x + 1, list.y + 1 + rowH * (float)i, list.w - 2, rowH};
        if (i > 0) cv.fillRect({row.x + 12, row.y, row.w - 24, 1}, line);
        Rect th{row.x + 10, row.y + 8, 84, rowH - 16};
        cv.fillRect(th, placeholder, 3);
        if (!c.img.empty()) cv.image(c.img, th, Fit::Cover);
        cv.text(c.name, th.right() + 14, row.y + 12, sansB(14), ink);
        cv.text(std::to_string(c.year) + " · " + c.body + " · " + c.shortSpec(), th.right() + 14, row.y + 35, sans(12), muted);
        cv.text(money(c.price), row.x, row.y + 13, sansB(14), ink, Align::Right, row.w - 16);
        cv.text("Відкрити ↗", row.x, row.y + 36, sansB(12), red, Align::Right, row.w - 16);
        int id = c.id;
        op.hot(row, [this, id]() { openCar(id); }, "sug:" + std::to_string(id));
    }
}

// Хлібні крихти + великий заголовок + підпис + бордова лінія; повертає y під лінією.
float App::pageTitle(Painter& p, float x0, float cw, const std::string& crumbs, const std::string& title, const std::string& sub) {
    Canvas& cv = p.cv;
    p.eyebrow(crumbs, x0, 22);
    cv.text(title, x0, 40, serifB(34), ink);
    cv.text(sub, x0, 88, sans(14), muted);
    cv.fillRect({x0, 114, cw, 2}, ink);
    return 136;
}

}  // namespace aa