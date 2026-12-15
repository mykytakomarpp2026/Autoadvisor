#pragma once
// Стан і поведінка програми: екрани, навігація, кліки, клавіатура, прокрутка.
// Не залежить від ОС: малює через Canvas, події отримує від платформи (src/platform/...).
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "../core/calc.hpp"
#include "../core/store.hpp"
#include "canvas.hpp"
#include "painter.hpp"

namespace aa {

enum class Screen { Home, Select, Compare, Car, Calc };
enum class Focus { None, Km, Fuel, Search };
enum class Key { Backspace, Enter, Escape };

class App {
public:
    explicit App(Catalog cat);

    // ---- події від платформи ----
    void draw(Canvas& cv, float W, float H);   // малює кадр і оновлює список клікабельних зон
    void click(float x, float y);
    void wheel(float notches);                 // >0 — вгору
    void chars(const std::string& utf8);       // введений текст
    void key(Key k);
    bool clickable(float x, float y) const;    // чи треба показувати курсор-«руку»
    void setOnChange(std::function<void()> f) { onChange_ = std::move(f); }
    void setOnAccountClick(std::function<void()> f) { onAccountClick_ = std::move(f); }
    void setAccountLabel(const std::string& s) { accountLabel_ = s; }

    // ---- збереження між запусками ----
    SavedState exportState() const;
    void importState(const SavedState& s);

    // ---- для тестів ----
    bool clickLabel(const std::string& label);  // «клік» за назвою зони (після draw)
    bool hasLabel(const std::string& label) const;
    Screen screen() const { return screen_; }
    const CalcOutcome& outcome() const { return outcome_; }
    long long fuelCents() const { return fuelC_; }
    const std::string& fuelDate() const { return fuelDate_; }
    const std::set<int>& saved() const { return saved_; }
    const std::set<int>& compare() const { return compare_; }
    const std::string& kmText() const { return kmText_; }
    const std::string& searchText() const { return searchText_; }
    int calcA() const { return calcA_; }
    int calcB() const { return calcB_; }
    const Prefs& prefs() const { return prefs_; }
    float contentHeight() const { return contentH_; }
    float scroll() const { return scroll_; }

private:
    static constexpr float HDR = 80;    // висота фіксованої шапки
    static constexpr float SIDE = 300;  // ширина бічної картки
    static constexpr float GAP = 16;
    static constexpr float FOOT = 240;

    // навігація й дії
    void goTo(Screen s);
    void openCar(int id);
    void toggleSaved(int id);
    void toggleCompare(int id);
    void runCalc();
    void saveFuel();
    std::string& fieldText() {
        if (focus_ == Focus::Km) return kmText_;
        if (focus_ == Focus::Search) return searchText_;
        return fuelText_;
    }
    void changed() {
        if (onChange_) onChange_();
    }

    // спільні елементи
    void drawHeader(Painter& p, float W, float x0, float cw);
    float drawFooter(Painter& p, float W, float x0, float cw, float y);
    void dropdown(Painter& p, const std::string& id, const Rect& box, const std::vector<std::string>& opts, int cur,
                  std::function<void(int)> pick);
    void textField(Painter& p, Focus which, const Rect& box, const std::string& value, const std::string& label);
    void fieldLabel(Painter& p, const std::string& s, float x, float y);
    float sectionHead(Painter& p, float x0, float cw, float y, const std::string& title, const std::string& sub);

    // екрани (повертають нижню межу вмісту)
    float drawHome(Painter& p, float x0, float cw);
    float drawSelect(Painter& p, float x0, float cw);
    float drawCompare(Painter& p, float x0, float cw);
    float drawCar(Painter& p, float x0, float cw);
    float drawCalc(Painter& p, float x0, float cw);
    void drawSavedCard(Painter& p, const Car& c, const Rect& r);
    void drawResultCard(Painter& p, const Car& c, int match, const Rect& r);
    void drawSearch(Painter& p, const Rect& box);    // поле пошуку; підказки малюються в draw() поверх вмісту
    void drawSuggestions(Painter& op);
    float pageTitle(Painter& p, float x0, float cw, const std::string& crumbs, const std::string& title, const std::string& sub);

    Catalog cat_;
    Screen screen_ = Screen::Home;
    int carId_ = 0;
    Prefs prefs_;
    bool go_ = false;  // користувач натиснув «Підібрати авто»
    std::set<int> saved_, compare_;
    long long fuelC_ = 140;
    std::string fuelDate_;

    std::string kmText_ = "15000", fuelText_, searchText_;
    Rect searchBox_;
    bool searchDrawn_ = false;
    int calcA_ = 0, calcB_ = 0;
    bool fuelError_ = false;
    CalcOutcome outcome_;

    float W_ = 1280, H_ = 800, scroll_ = 0, contentH_ = 0;
    std::string openDd_, toast_;
    Focus focus_ = Focus::None;
    struct Overlay {
        std::string id;
        Rect box;
        std::vector<std::string> opts;
        int cur;
        std::function<void(int)> pick;
    };
    std::vector<Overlay> overlays_;
    std::vector<Hot> hdrHots_, hots_, ovHots_;
    std::function<void()> onChange_;
    std::function<void()> onAccountClick_;
    std::string accountLabel_;
};

}  // namespace aa