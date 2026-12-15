#pragma once
// Реалізація Canvas на GDI+ (Windows). Єдине місце, де інтерфейс «знає» про Windows.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objidl.h>  // IStream — потрібен gdiplus.h

#include <algorithm>
using std::max;  // gdiplus.h очікує глобальні min/max (у проєкті визначено NOMINMAX)
using std::min;
#include <gdiplus.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../../ui/canvas.hpp"

namespace aa {

inline std::wstring widen(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

inline std::string narrow(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

// Кеш шрифтів і картинок живе між кадрами.
struct GdiResources {
    std::vector<std::wstring> assetDirs;  // теки з картинками (з кінцевим «\»), перевіряються по черзі
    std::map<std::string, std::unique_ptr<Gdiplus::Image>> images;
    std::map<std::pair<int, int>, std::unique_ptr<Gdiplus::Font>> fonts;
    // фото, вже зменшені до розміру на екрані (щоб не масштабувати їх щокадру)
    std::map<std::string, std::unique_ptr<Gdiplus::Bitmap>> scaled;

    Gdiplus::Font* font(FontSpec f) {
        std::pair<int, int> key((int)f.face, (int)(f.size * 10));
        std::map<std::pair<int, int>, std::unique_ptr<Gdiplus::Font>>::iterator it = fonts.find(key);
        if (it != fonts.end()) return it->second.get();
        Gdiplus::FontFamily preferred(L"Zodiak");
        const wchar_t* family = preferred.GetLastStatus() == Gdiplus::Ok ? L"Zodiak" : L"Georgia";
        int style = Gdiplus::FontStyleRegular;
        if (f.face == Face::SansBold) style = Gdiplus::FontStyleBold;
        
        if (f.face == Face::SerifBold) style = Gdiplus::FontStyleBold;
        std::unique_ptr<Gdiplus::Font> created(new Gdiplus::Font(family, f.size, style, Gdiplus::UnitPixel));
        Gdiplus::Font* raw = created.get();
        fonts[key] = std::move(created);
        return raw;
    }

    // nullptr, якщо файла нема в жодній теці (результат запам'ятовується, щоб не шукати щокадру)
    Gdiplus::Image* image(const std::string& name) {
        std::map<std::string, std::unique_ptr<Gdiplus::Image>>::iterator it = images.find(name);
        if (it != images.end()) return it->second.get();
        std::unique_ptr<Gdiplus::Image> found;
        for (const std::wstring& dir : assetDirs) {
            std::unique_ptr<Gdiplus::Image> img(Gdiplus::Image::FromFile((dir + widen(name)).c_str()));
            if (img && img->GetLastStatus() == Gdiplus::Ok) {
                found = std::move(img);
                break;
            }
        }
        Gdiplus::Image* raw = found.get();
        images[name] = std::move(found);
        return raw;
    }
};

class GdiCanvas : public Canvas {
public:
    GdiCanvas(Gdiplus::Graphics& g, GdiResources& res) : g_(g), res_(res) {
        g_.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g_.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        g_.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g_.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    }

    void fillRect(const Rect& r, Color c, float radius) override {
        Gdiplus::SolidBrush br(col(c));
        Gdiplus::RectF rf(r.x + ox_, r.y + oy_, r.w, r.h);
        if (radius > 0) {
            Gdiplus::GraphicsPath path;
            roundedPath(path, rf, radius);
            g_.FillPath(&br, &path);
        } else {
            g_.FillRectangle(&br, rf);
        }
    }

    void strokeRect(const Rect& r, Color c, float width, float radius) override {
        Gdiplus::Pen pen(col(c), width);
        Gdiplus::RectF rf(r.x + ox_ + 0.5f, r.y + oy_ + 0.5f, r.w - 1, r.h - 1);
        if (radius > 0) {
            Gdiplus::GraphicsPath path;
            roundedPath(path, rf, radius);
            g_.DrawPath(&pen, &path);
        } else {
            g_.DrawRectangle(&pen, rf);
        }
    }

    void fillCircle(float cx, float cy, float r, Color c) override {
        Gdiplus::SolidBrush br(col(c));
        g_.FillEllipse(&br, cx - r + ox_, cy - r + oy_, 2 * r, 2 * r);
    }

    void fillPoly(const std::vector<std::pair<float, float>>& pts, Color c) override {
        std::vector<Gdiplus::PointF> v;
        for (const std::pair<float, float>& p : pts) v.push_back(Gdiplus::PointF(p.first + ox_, p.second + oy_));
        Gdiplus::SolidBrush br(col(c));
        g_.FillPolygon(&br, v.data(), (INT)v.size());
    }

    void line(float x1, float y1, float x2, float y2, Color c, float width) override {
        Gdiplus::Pen pen(col(c), width);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        g_.DrawLine(&pen, x1 + ox_, y1 + oy_, x2 + ox_, y2 + oy_);
    }

    void text(const std::string& s, float x, float y, FontSpec f, Color c, Align a, float boxW) override {
        std::wstring w = widen(s);
        Gdiplus::StringFormat sf(Gdiplus::StringFormat::GenericTypographic());
        sf.SetFormatFlags(sf.GetFormatFlags() | Gdiplus::StringFormatFlagsNoWrap | Gdiplus::StringFormatFlagsNoClip);
        Gdiplus::StringAlignment al = Gdiplus::StringAlignmentNear;
        if (a == Align::Center) al = Gdiplus::StringAlignmentCenter;
        if (a == Align::Right) al = Gdiplus::StringAlignmentFar;
        sf.SetAlignment(al);
        float bw = boxW;
        if (bw <= 0) bw = 4000;
        Gdiplus::SolidBrush br(col(c));
        Gdiplus::RectF box(x + ox_, y + oy_, bw, f.size * 2);
        g_.DrawString(w.c_str(), (INT)w.size(), res_.font(f), box, &sf, &br);
    }

    float textWidth(const std::string& s, FontSpec f) override {
        std::wstring w = widen(s);
        Gdiplus::StringFormat sf(Gdiplus::StringFormat::GenericTypographic());
        sf.SetFormatFlags(sf.GetFormatFlags() | Gdiplus::StringFormatFlagsNoWrap | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
        Gdiplus::RectF layout(0, 0, 4000, f.size * 2), bounds;
        g_.MeasureString(w.c_str(), (INT)w.size(), res_.font(f), layout, &sf, &bounds);
        return bounds.Width;
    }

    bool image(const std::string& name, const Rect& r, Fit fit) override {
        Gdiplus::Image* img = res_.image(name);
        if (img == nullptr) return false;
        float iw = (float)img->GetWidth(), ih = (float)img->GetHeight();
        if (iw <= 0 || ih <= 0) return false;
        float sx = 0, sy = 0, sw = iw, sh = ih;
        Gdiplus::RectF dst(r.x + ox_, r.y + oy_, r.w, r.h);
        if (fit == Fit::Cover) {
            float s = max(r.w / iw, r.h / ih);
            sw = r.w / s;
            sh = r.h / s;
            sx = (iw - sw) / 2;
            sy = (ih - sh) / 2;
        } else {
            float s = min(r.w / iw, r.h / ih);
            dst = Gdiplus::RectF(dst.X + (r.w - iw * s) / 2, dst.Y + (r.h - ih * s) / 2, iw * s, ih * s);
        }
        if (!g_.IsVisible(dst)) return true;  // за межами вікна: не малюємо

        // кути прямокутника в пікселях екрана
        Gdiplus::PointF pts[2] = {Gdiplus::PointF(dst.X, dst.Y), Gdiplus::PointF(dst.X + dst.Width, dst.Y + dst.Height)};
        g_.TransformPoints(Gdiplus::CoordinateSpaceDevice, Gdiplus::CoordinateSpaceWorld, pts, 2);
        int pw = (int)(pts[1].X - pts[0].X + 0.5f), ph = (int)(pts[1].Y - pts[0].Y + 0.5f);
        if (pw <= 0 || ph <= 0) return true;

        std::string key = name + "|" + std::to_string(pw) + "x" + std::to_string(ph) + "|" + std::to_string((int)fit);
        if (res_.scaled.size() > 200) res_.scaled.clear();
        std::unique_ptr<Gdiplus::Bitmap>& bmp = res_.scaled[key];
        if (!bmp) {
            bmp.reset(new Gdiplus::Bitmap(pw, ph, PixelFormat32bppPARGB));
            Gdiplus::Graphics bg(bmp.get());
            bg.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            bg.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            bg.DrawImage(img, Gdiplus::RectF(0, 0, (float)pw, (float)ph), sx, sy, sw, sh, Gdiplus::UnitPixel);
        }
        Gdiplus::GraphicsState state = g_.Save();
        g_.ResetTransform();
        g_.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g_.DrawImage(bmp.get(), (INT)(pts[0].X + 0.5f), (INT)(pts[0].Y + 0.5f), pw, ph);
        g_.Restore(state);
        return true;
    }

    void clip(const Rect& r) override { g_.SetClip(Gdiplus::RectF(r.x + ox_, r.y + oy_, r.w, r.h), Gdiplus::CombineModeReplace); }
    void unclip() override { g_.ResetClip(); }
    void setOffset(float dx, float dy) override {
        ox_ = dx;
        oy_ = dy;
    }

private:
    Gdiplus::Graphics& g_;
    GdiResources& res_;
    float ox_ = 0, oy_ = 0;

    static Gdiplus::Color col(Color c) { return Gdiplus::Color(c.a, c.r, c.g, c.b); }

    static void roundedPath(Gdiplus::GraphicsPath& p, const Gdiplus::RectF& r, float radius) {
        float d = radius * 2;
        if (d > r.Width) d = r.Width;
        if (d > r.Height) d = r.Height;
        p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
        p.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
        p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
        p.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
        p.CloseFigure();
    }
};

}  // namespace aa