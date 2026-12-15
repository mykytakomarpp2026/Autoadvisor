#pragma once
// Помічник малювання: картки, кнопки, абзаци з переносом, випадаючі списки, поля вводу.
// Заодно реєструє клікабельні зони (Hot) — так інтерфейс отримує кліки без окремої розмітки.
#include <functional>
#include <string>
#include <vector>

#include "canvas.hpp"
#include "theme.hpp"

namespace aa {

struct Hot {
    Rect r;
    std::function<void()> fn;
    std::string label;  // для тестів: клік «за назвою»
};

enum class Btn { Primary, Pink, Ghost, Dark };

class Painter {
public:
    inline static float mouseX=-1000, mouseY=-1000;
    Canvas& cv;
    std::vector<Hot>* hots;
    Painter(Canvas& c, std::vector<Hot>* h) : cv(c), hots(h) {}

    void hot(const Rect& r, std::function<void()> fn, const std::string& label = "") { hots->push_back({r, std::move(fn), label}); }

    static float lineH(const FontSpec& f) { return f.size * 1.4f; }

    // Розбиває текст на рядки за шириною w (по словах; '\n' — примусовий перенос).
    std::vector<std::string> wrap(const std::string& s, FontSpec f, float w) {
        std::vector<std::string> out;
        size_t pos = 0;
        while (pos <= s.size()) {
            size_t nl = s.find('\n', pos);
            if (nl == std::string::npos) nl = s.size();
            std::string para = s.substr(pos, nl - pos), cur;
            size_t i = 0;
            while (i <= para.size()) {
                size_t sp = para.find(' ', i);
                if (sp == std::string::npos) sp = para.size();
                std::string word = para.substr(i, sp - i);
                std::string trial = cur;
                if (!trial.empty()) trial += " ";
                trial += word;
                if (!cur.empty() && cv.textWidth(trial, f) > w) {
                    out.push_back(cur);
                    cur = word;
                } else {
                    cur = trial;
                }
                i = sp + 1;
            }
            out.push_back(cur);
            pos = nl + 1;
        }
        return out;
    }

    // Абзац із переносом; повертає висоту. lh = 0 — стандартний міжрядковий інтервал.
    float para(const std::string& s, float x, float y, float w, FontSpec f, Color c, Align a = Align::Left, float lh = 0) {
        if (lh <= 0) lh = lineH(f);
        std::vector<std::string> lines = wrap(s, f, w);
        float yy = y;
        for (const std::string& ln : lines) {
            cv.text(ln, x, yy, f, c, a, w);
            yy += lh;
        }
        return yy - y;
    }
    float paraH(const std::string& s, FontSpec f, float w, float lh = 0) {
        if (lh <= 0) lh = lineH(f);
        return (float)wrap(s, f, w).size() * lh;
    }

    float text(const std::string& s, float x, float y, FontSpec f, Color c, Align a = Align::Left, float boxW = 0) {
        cv.text(s, x, y, f, c, a, boxW);
        return lineH(f);
    }

    void card(const Rect& r, Color fill = theme::surface, Color border = theme::line, float radius = 5) {
        cv.fillRect({r.x, r.y + 3, r.w, r.h}, rgb(70, 20, 28, 9), radius);
        cv.fillRect(r, fill, radius);
        if (border.a > 0) cv.strokeRect(r, border, 1, radius);
    }

    void eyebrow(const std::string& s, float x, float y, Color c = theme::red) { cv.text(s, x, y, theme::sansB(10.5f), c); }

    void button(const Rect& r, const std::string& label, Btn kind, std::function<void()> fn, const std::string& hotLabel = "") {
        Color fill = theme::red, ink = theme::light;
        bool border = false;
        if (kind == Btn::Pink) {
            fill = theme::pink;
            ink = theme::red;
        } else if (kind == Btn::Ghost) {
            fill = theme::surface;
            ink = theme::ink;
            border = true;
        } else if (kind == Btn::Dark) {
            fill = theme::panel; ink = theme::ink;
        }
        bool hover = false; // universal overlay in App::draw handles scrolling and all hit zones
        if (hover) { cv.fillRect({r.x-3,r.y-3,r.w+6,r.h+6},rgb(230,40,65,65),8); fill=rgb(210,38,60); ink=rgb(255,255,255); }
        cv.fillRect(r, fill, 5);
        if(hover) cv.strokeRect(r,rgb(255,110,125),2,5);
        if (border) cv.strokeRect(r, theme::line, 1, 5);
        FontSpec f = theme::sansB(13);
        cv.text(label, r.x, r.y + (r.h - lineH(f)) / 2, f, ink, Align::Center, r.w);
        std::string hl = hotLabel;
        if (hl.empty()) hl = label;
        hot(r, std::move(fn), hl);
    }

    // Плашка з текстом (тег на фото, «96% збігу»); повертає ширину.
    float pill(float x, float y, const std::string& s, Color bg, Color ink, FontSpec f = theme::sansB(10.5f)) {
        float w = cv.textWidth(s, f) + 20, h = lineH(f) + 6;
        cv.fillRect({x, y, w, h}, bg, h / 2);
        cv.text(s, x + 10, y + 3, f, ink);
        return w;
    }

    // Плашка, притиснута правим краєм до xr.
    float pillRight(float xr, float y, const std::string& s, Color bg, Color ink, FontSpec f = theme::sansB(10.5f)) {
        float w = cv.textWidth(s, f) + 20;
        pill(xr - w, y, s, bg, ink, f);
        return w;
    }

    // Фото: картинка з файла або заглушка з підписом.
    void photo(const std::string& img, const Rect& r, const std::string& caption) {
        cv.fillRect(r, theme::placeholder);
        if (img.empty() || !cv.image(img, r, Fit::Cover)) {
            FontSpec f = theme::sansB(16);
            cv.text(caption, r.x, r.y + r.h / 2 - lineH(f) / 2, f, theme::muted, Align::Center, r.w);
        }
    }

    // Серце (дві дуги + трикутник) — без залежності від гліфів шрифту.
    void heart(float cx, float cy, float s, Color c) {
        cv.fillCircle(cx - 0.25f * s, cy - 0.12f * s, 0.29f * s, c);
        cv.fillCircle(cx + 0.25f * s, cy - 0.12f * s, 0.29f * s, c);
        cv.fillPoly({{cx - 0.52f * s, cy - 0.02f * s}, {cx + 0.52f * s, cy - 0.02f * s}, {cx, cy + 0.5f * s}}, c);
    }

    // Шеврон «⌄» (дві лінії) — без залежності від гліфів шрифту.
    void chevron(float cx, float cy, Color c) {
        cv.line(cx - 4, cy - 2, cx, cy + 2, c, 1.6f);
        cv.line(cx, cy + 2, cx + 4, cy - 2, c, 1.6f);
    }
};

}  // namespace aa
