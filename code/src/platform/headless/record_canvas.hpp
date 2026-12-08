#pragma once
// «Записувальне» полотно для тестів і превʼю: нічого не малює, а лише запам'ятовує команди.
// Дає змогу перевіряти екрани без вікна й без ОС (текст на екрані, розташування, клікабельні зони).
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "../../ui/canvas.hpp"

namespace aa {

struct Op {
    enum Kind { Fill, Stroke, Line, Text, Image, Circle, Poly } kind = Fill;
    Rect r;           // для Line: (x1,y1)-(x2,y2) у x,y,w,h = x1,y1,x2,y2
    Color c;
    float radius = 0, width = 0;
    std::string text;  // текст або назва картинки
    FontSpec font;
    Align align = Align::Left;
    float boxW = 0;
    bool found = true;  // для Image: чи «існує» файл
    std::vector<std::pair<float, float>> pts;
    Rect clipRect;      // активне обрізання (у координатах екрана), w=0 — нема
};

class RecordCanvas : public Canvas {
public:
    std::vector<Op> ops;
    std::set<std::string> images;  // назви «існуючих» картинок
    // Вимір тексту: за замовчуванням — груба оцінка; превʼю підставляє точніший.
    std::function<float(const std::string&, FontSpec)> measure;

    void fillRect(const Rect& r, Color c, float radius = 0) override { add(Op::Fill, shifted(r), c, radius); }
    void strokeRect(const Rect& r, Color c, float width, float radius = 0) override {
        add(Op::Stroke, shifted(r), c, radius);
        ops.back().width = width;
    }
    void fillCircle(float cx, float cy, float rad, Color c) override {
        add(Op::Circle, {cx + ox_, cy + oy_, rad, 0}, c, 0);
    }
    void fillPoly(const std::vector<std::pair<float, float>>& pts, Color c) override {
        add(Op::Poly, {}, c, 0);
        for (const auto& p : pts) ops.back().pts.push_back({p.first + ox_, p.second + oy_});
    }
    void line(float x1, float y1, float x2, float y2, Color c, float width) override {
        add(Op::Line, {x1 + ox_, y1 + oy_, x2 + ox_, y2 + oy_}, c, 0);
        ops.back().width = width;
    }
    void text(const std::string& s, float x, float y, FontSpec f, Color c, Align a, float boxW) override {
        add(Op::Text, {x + ox_, y + oy_, boxW, 0}, c, 0);
        Op& o = ops.back();
        o.text = s;
        o.font = f;
        o.align = a;
        o.boxW = boxW;
    }
    float textWidth(const std::string& s, FontSpec f) override {
        if (measure) return measure(s, f);
        // груба оцінка: кількість символів UTF-8 × середня ширина
        float n = 0;
        for (unsigned char ch : s)
            if ((ch & 0xC0) != 0x80) n += 1;
        float k = 0.56f;
        if (f.face == Face::SansBold || f.face == Face::SerifBold) k = 0.6f;
        return n * f.size * k;
    }
    bool image(const std::string& name, const Rect& r, Fit) override {
        bool ok = images.count(name) > 0;
        add(Op::Image, shifted(r), Color(), 0);
        ops.back().text = name;
        ops.back().found = ok;
        return ok;
    }
    void clip(const Rect& r) override {
        clip_ = {r.x + ox_, r.y + oy_, r.w, r.h};
    }
    void unclip() override { clip_ = Rect(); }
    void setOffset(float dx, float dy) override {
        ox_ = dx;
        oy_ = dy;
    }

    // усі тексти кадру, розділені переведенням рядка — зручно для перевірок
    std::string allText() const {
        std::string r;
        for (const Op& o : ops)
            if (o.kind == Op::Text) r += o.text + "\n";
        return r;
    }
    bool hasText(const std::string& needle) const { return allText().find(needle) != std::string::npos; }

private:
    float ox_ = 0, oy_ = 0;
    Rect clip_;
    Rect shifted(const Rect& r) const { return {r.x + ox_, r.y + oy_, r.w, r.h}; }
    void add(Op::Kind k, const Rect& r, Color c, float radius) {
        Op o;
        o.kind = k;
        o.r = r;
        o.c = c;
        o.radius = radius;
        o.clipRect = clip_;
        ops.push_back(o);
    }
};

}  // namespace aa
