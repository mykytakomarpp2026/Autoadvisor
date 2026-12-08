#pragma once
// Абстрактне «полотно». Весь інтерфейс малює лише через нього, тому він не залежить від ОС:
//  - Windows: GdiCanvas (GDI+)         — src/platform/win32
//  - тести/превʼю: RecordCanvas        — src/platform/headless
// Координати — логічні пікселі (масштаб екрана накладає конкретна реалізація).
#include <string>
#include <utility>
#include <vector>

namespace aa {

struct Color {
    unsigned char r = 0, g = 0, b = 0, a = 255;
};
inline Color rgb(int r, int g, int b, int a = 255) { return {(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

enum class Face { Sans, SansBold, Serif, SerifBold };
struct FontSpec {
    Face face = Face::Sans;
    float size = 14;
};
enum class Align { Left, Center, Right };
enum class Fit { Cover, Contain };

class Canvas {
public:
    virtual ~Canvas() {}
    virtual void fillRect(const Rect& r, Color c, float radius = 0) = 0;
    virtual void strokeRect(const Rect& r, Color c, float width, float radius = 0) = 0;
    virtual void fillCircle(float cx, float cy, float r, Color c) = 0;
    virtual void fillPoly(const std::vector<std::pair<float, float>>& pts, Color c) = 0;
    virtual void line(float x1, float y1, float x2, float y2, Color c, float width) = 0;
    // (x, y) — верх-ліво рядка. Для Center/Right текст вирівнюється в межах boxW від x.
    virtual void text(const std::string& utf8, float x, float y, FontSpec f, Color c, Align a = Align::Left, float boxW = 0) = 0;
    virtual float textWidth(const std::string& utf8, FontSpec f) = 0;
    // Малює картинку з теки assets/img; повертає false, якщо файла нема (тоді інтерфейс малює заглушку).
    virtual bool image(const std::string& name, const Rect& r, Fit fit) = 0;
    // clip() діє в координатах ДО setOffset(); викликати до нього. unclip() знімає обрізання.
    virtual void clip(const Rect& r) = 0;
    virtual void unclip() = 0;
    virtual void setOffset(float dx, float dy) = 0;  // зсув усіх наступних малювань (для прокрутки)
};

}  // namespace aa
