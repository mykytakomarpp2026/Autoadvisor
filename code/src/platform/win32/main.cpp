// AutoAdvisor для Windows: нативне вікно (Win32 + GDI+). Без браузера, без сервера, без HTML.
#include <windows.h>
#include <windowsx.h>
#include <wininet.h>

#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../../core/catalog_embedded.hpp"
#include "../../ui/app.hpp"
#include "gdi_canvas.hpp"
#include "auth.hpp"

using namespace aa;

namespace {

App* g_app = nullptr;
GdiResources g_res;
float g_scale = 1.0f;
int g_mx = -1, g_my = -1;
std::wstring g_statePath;
std::wstring g_authDir;
std::string g_accountEmail;
const UINT WM_PHOTO_READY = WM_APP + 1;
const UINT WM_PHOTO_DONE = WM_APP + 2;
bool photosLoading=false, actionLoading=false;
std::function<void()> pendingAction;
void queueAction(HWND hwnd, std::function<void()> action) {
 if(actionLoading) return;
 actionLoading=true; pendingAction=std::move(action);
 SetTimer(hwnd, 94, 16, nullptr); InvalidateRect(hwnd,nullptr,FALSE); UpdateWindow(hwnd);
}
const UINT_PTR SCROLL_TIMER = 1;
float g_pending = 0;  // скільки прокрутки ще залишилось «догнати»
ULONGLONG g_lastTick = 0;

// ── Кадри в пам'яті: виводяться на екран через GDI (BitBlt), це набагато швидше за GDI+ ──
struct Surface {
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ prev = nullptr;
    void* bits = nullptr;
    int w = 0, h = 0;

    void destroy() {
        if (dc) {
            SelectObject(dc, prev);
            DeleteObject(bmp);
            DeleteDC(dc);
        }
        dc = nullptr;
        bits = nullptr;
        w = h = 0;
    }
    bool ensure(HDC ref, int nw, int nh) {
        if (dc && w == nw && h == nh) return true;
        destroy();
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = nw;
        bi.bmiHeader.biHeight = -nh;  // рядки зверху вниз
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bmp = CreateDIBSection(ref, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (bmp == nullptr) return false;
        dc = CreateCompatibleDC(ref);
        prev = SelectObject(dc, bmp);
        w = nw;
        h = nh;
        return true;
    }
};

// ── Плавне переключення екранів: новий екран проявляється поверх старого ──
const UINT_PTR FADE_TIMER = 2;
const ULONGLONG FADE_MS = 180;
Surface g_frame, g_old, g_mix;
ULONGLONG g_fadeStart = 0;
bool g_fading = false;
Screen g_shown = Screen::Home;
bool g_hasShown = false;

// ── Фото авто з Вікіпедії (REST API page/summary — безкоштовно, без ключа) ──
// Качаються у фоні лише ті картинки, яких ще нема в assets\img; далі працюють з диска й без інтернету.
bool httpGet(HINTERNET net, const std::wstring& url, std::string& out) {
    out.clear();
    HINTERNET h = InternetOpenUrlW(net, url.c_str(), nullptr, 0, INTERNET_FLAG_NO_COOKIES | INTERNET_FLAG_NO_UI | INTERNET_FLAG_RELOAD, 0);
    if (h == nullptr) return false;
    DWORD status = 0, len = sizeof status;
    HttpQueryInfoW(h, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &status, &len, nullptr);
    char buf[16384];
    DWORD got = 0;
    while (InternetReadFile(h, buf, sizeof buf, &got) && got > 0 && out.size() < (8u << 20)) out.append(buf, got);
    InternetCloseHandle(h);
    return status == 200 && !out.empty();
}

std::wstring wikiSummaryUrl(const std::string& title) {
    static const char* hex = "0123456789ABCDEF";
    std::string enc;
    for (unsigned char ch : title) {
        if (ch == ' ') enc += '_';
        else if (std::isalnum(ch) || ch == '_' || ch == '-' || ch == '.' || ch == '(' || ch == ')') enc += (char)ch;
        else enc += '%', enc += hex[ch >> 4], enc += hex[ch & 15];
    }
    return widen("https://en.wikipedia.org/api/rest_v1/page/summary/" + enc);
}

void fetchPhotos(HWND hwnd, std::vector<std::pair<std::string, std::string>> jobs, std::wstring dir) {  // (файл, стаття)
    HINTERNET net = InternetOpenW(L"AutoAdvisor/1.0 (Windows desktop app; car photos from Wikipedia)", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
    if (net == nullptr) { PostMessageW(hwnd, WM_PHOTO_DONE, 0, 0); return; }
    for (const std::pair<std::string, std::string>& j : jobs) {
        std::string body, img;
        if (!httpGet(net, wikiSummaryUrl(j.second), body)) continue;
        Json root;
        JsonParser jp(body);
        if (!jp.parseValue(root) || root.t != Json::Obj) continue;
        const Json* th = root.get("thumbnail");
        const Json* src = th ? th->get("source") : nullptr;
        if (src == nullptr || src->t != Json::Str) continue;
        // мініатюра «…/330px-Файл.jpg» → стандартна ширина 960 px; не вийшло — беремо як є
        std::string url = src->s, big = url;
        size_t px = big.rfind("px-");
        size_t sl = px == std::string::npos ? std::string::npos : big.rfind('/', px);
        if (sl != std::string::npos) big.replace(sl + 1, px - sl - 1, "960");
        if (!httpGet(net, widen(big), img) && !httpGet(net, widen(url), img)) continue;
        std::wstring path = dir + widen(j.first);
        {
            std::ofstream f((path + L".part").c_str(), std::ios::binary | std::ios::trunc);
            f.write(img.data(), (std::streamsize)img.size());
            if (!f) continue;
        }
        if (MoveFileExW((path + L".part").c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) PostMessageW(hwnd, WM_PHOTO_READY, 0, 0);
    }
    InternetCloseHandle(net);
    PostMessageW(hwnd, WM_PHOTO_DONE, 0, 0);
}

bool readFile(const std::wstring& path, std::string& out) {
    std::ifstream f(path.c_str(), std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

std::wstring dirOf(const std::wstring& p) {
    size_t s = p.find_last_of(L"\\/");
    if (s == std::wstring::npos) return L"";
    return p.substr(0, s + 1);
}

void saveState() {
    if (g_app == nullptr || g_statePath.empty()) return;
    std::ofstream f(g_statePath.c_str(), std::ios::binary | std::ios::trunc);
    if (f) f << serializeState(g_app->exportState());
}

void paint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w > 0 && h > 0 && g_app != nullptr) {
        // екран змінився: запам'ятовуємо попередній кадр і запускаємо перехід
        if (g_hasShown && g_app->screen() != g_shown && g_frame.dc && g_frame.w == w && g_frame.h == h && g_old.ensure(hdc, w, h)) {
            BitBlt(g_old.dc, 0, 0, w, h, g_frame.dc, 0, 0, SRCCOPY);
            g_fading = true;
            g_fadeStart = GetTickCount64();
            g_pending = 0;
            SetTimer(hwnd, FADE_TIMER, 10, nullptr);
        }
        if (g_frame.ensure(hdc, w, h)) {
            {
                Gdiplus::Bitmap target(w, h, w * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(g_frame.bits));
                Gdiplus::Graphics g(&target);
                g.ScaleTransform(g_scale, g_scale);
                GdiCanvas cv(g, g_res);
                g_app->draw(cv, (float)w / g_scale, (float)h / g_scale);
            }
            g_shown = g_app->screen();
            g_hasShown = true;

            HDC out = g_frame.dc;
            if (g_fading) {
                ULONGLONG t = GetTickCount64() - g_fadeStart;
                if (t < FADE_MS && g_old.w == w && g_old.h == h && g_mix.ensure(hdc, w, h)) {
                    BitBlt(g_mix.dc, 0, 0, w, h, g_old.dc, 0, 0, SRCCOPY);
                    BLENDFUNCTION bf = {AC_SRC_OVER, 0, (BYTE)(255 * t / FADE_MS), 0};
                    AlphaBlend(g_mix.dc, 0, 0, w, h, g_frame.dc, 0, 0, w, h, bf);
                    out = g_mix.dc;
                } else {
                    g_fading = false;
                    KillTimer(hwnd, FADE_TIMER);
                }
            }
            BitBlt(hdc, 0, 0, w, h, out, 0, 0, SRCCOPY);
            if(actionLoading || photosLoading) {
                Gdiplus::Graphics g(hdc); GdiCanvas cv(g,g_res);
                float x=w-220.0f,y=h-64.0f;
                cv.fillRect({x,y,204,48},theme::surface,10); cv.strokeRect({x,y,204,48},theme::line,1,10);
                int phase=(GetTickCount64()/65)%12;
                for(int i=0;i<12;++i) { float a=i*0.523599f; cv.fillCircle(x+24+12*std::cos(a),y+24+12*std::sin(a),2.5f,rgb(220,48,65,45+((i+12-phase)%12)*18)); }
             cv.text("Завантаження…", x+45, y+14,
        theme::sansB(14), theme::ink,
        aa::Align::Left, 0.0f);
            }
        }
    }
    EndPaint(hwnd, &ps);
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT:
            paint(hwnd);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mm = reinterpret_cast<MINMAXINFO*>(lp);
            mm->ptMinTrackSize.x = (LONG)(1000 * g_scale);
            mm->ptMinTrackSize.y = (LONG)(640 * g_scale);
            return 0;
        }
        case WM_LBUTTONDOWN:
            g_pending = 0;
            if (g_app) { float x=GET_X_LPARAM(lp)/g_scale,y=GET_Y_LPARAM(lp)/g_scale; if(g_app->clickable(x,y)) queueAction(hwnd,[x,y](){g_app->click(x,y);}); else if(!actionLoading) g_app->click(x,y); }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_MOUSEMOVE:
            SetTimer(hwnd, 93, 33, nullptr);
            g_mx = GET_X_LPARAM(lp);
            g_my = GET_Y_LPARAM(lp);
            aa::Painter::mouseX = g_mx/g_scale; aa::Painter::mouseY = g_my/g_scale;
            { TRACKMOUSEEVENT t{sizeof(TRACKMOUSEEVENT),TME_LEAVE,hwnd,0}; TrackMouseEvent(&t); }
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        case WM_MOUSELEAVE:
            KillTimer(hwnd,93);
            aa::Painter::mouseX=aa::Painter::mouseY=-1000;
            InvalidateRect(hwnd,nullptr,FALSE); return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT && g_app != nullptr) {
                bool hand = g_app->clickable((float)g_mx / g_scale, (float)g_my / g_scale);
                if (hand) SetCursor(LoadCursor(nullptr, IDC_HAND));
                else SetCursor(LoadCursor(nullptr, IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_MOUSEWHEEL:
            g_pending += (float)GET_WHEEL_DELTA_WPARAM(wp) / 120.0f;
            if (g_lastTick == 0) g_lastTick = GetTickCount64();
            SetTimer(hwnd, SCROLL_TIMER, 10, nullptr);
            return 0;
        case WM_TIMER:
            if(wp==94) { if(actionLoading && pendingAction) { auto fn=std::move(pendingAction); pendingAction={}; fn(); actionLoading=false; } if(!photosLoading && !actionLoading) KillTimer(hwnd,94); InvalidateRect(hwnd,nullptr,FALSE); return 0; }
            if(wp==93) { if(g_app && g_app->clickable(g_mx/g_scale,g_my/g_scale)) InvalidateRect(hwnd,nullptr,FALSE); return 0; }
            if (wp == FADE_TIMER) InvalidateRect(hwnd, nullptr, FALSE);
            if (wp == SCROLL_TIMER) {
                // крок залежить від реального часу: навіть повільний кадр не гальмує прокрутку
                ULONGLONG now = GetTickCount64();
                float dt = (float)(now - g_lastTick);
                g_lastTick = now;
                float step = g_pending * (1.0f - std::exp(-dt / 70.0f));
                if (step < 0.03f && step > -0.03f) step = g_pending;
                if (g_app) g_app->wheel(step);
                g_pending -= step;
                if (g_pending == 0) {
                    KillTimer(hwnd, SCROLL_TIMER);
                    g_lastTick = 0;
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                UpdateWindow(hwnd);
            }
            return 0;
        case WM_CHAR:
            if (g_app && wp >= 32) {
                wchar_t ch = (wchar_t)wp;
                g_app->chars(narrow(std::wstring(1,ch)));
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_KEYDOWN:
            if (g_app) {
                if (wp == VK_BACK) g_app->key(Key::Backspace);
                if (wp == VK_RETURN) queueAction(hwnd,[](){g_app->key(Key::Enter);});
                if (wp == VK_ESCAPE) g_app->key(Key::Escape);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_PHOTO_DONE: photosLoading=false; InvalidateRect(hwnd,nullptr,FALSE); return 0;
        case WM_PHOTO_READY:  // нове фото на диску: забуваємо закешовані «файла нема» й перемальовуємо
            for (std::map<std::string, std::unique_ptr<Gdiplus::Image>>::iterator it = g_res.images.begin(); it != g_res.images.end();) {
                if (it->second) ++it;
                else it = g_res.images.erase(it);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware();  // без розмиття на екранах із масштабом 125–150 %
    HDC screen = GetDC(nullptr);
    g_scale = (float)GetDeviceCaps(screen, LOGPIXELSX) / 96.0f;
    ReleaseDC(nullptr, screen);

    Gdiplus::GdiplusStartupInput gsi;
    ULONG_PTR gdiToken = 0;
    Gdiplus::GdiplusStartup(&gdiToken, &gsi, nullptr);

    int exitCode = 0;
    {
        // де шукати data\ і assets\: поруч з exe та до 4 рівнів вище (Visual Studio кладе exe в out\build\x64-Debug\)
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring exeDir = dirOf(exe);
        std::wstring dirs[5] = {exeDir, exeDir + L"..\\", exeDir + L"..\\..\\", exeDir + L"..\\..\\..\\", exeDir + L"..\\..\\..\\..\\"};

        std::string json;
        for (const std::wstring& d : dirs)
            if (readFile(d + L"data\\catalog.json", json)) break;
        if (json.empty()) json = CATALOG_EMBEDDED;  // запасний варіант, вшитий у програму

        Catalog cat;
        std::string err;
        if (!loadCatalog(json, cat, err)) {
            MessageBoxW(nullptr, widen("Помилка довідника (data\\catalog.json):\n" + err).c_str(), L"AutoAdvisor", MB_OK | MB_ICONERROR);
            Gdiplus::GdiplusShutdown(gdiToken);
            return 1;
        }
        // картинки: програма перевіряє всі ці теки по черзі, тож нові файли знаходяться навіть без перебудови
        for (const std::wstring& d : dirs) g_res.assetDirs.push_back(d + L"assets\\img\\");

        App app(cat);
        g_app = &app;

        // стан між запусками: %APPDATA%\AutoAdvisor\state.txt
        wchar_t appdata[MAX_PATH];
        DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            std::wstring dir = std::wstring(appdata) + L"\\AutoAdvisor";
            CreateDirectoryW(dir.c_str(), nullptr);
            g_statePath = dir + L"\\state.txt";
            g_authDir = dir;
            loadAuthSession(g_authDir, g_accountEmail);
            std::string text;
            if (readFile(g_statePath, text)) app.importState(parseState(text));
        }
        app.setOnChange(saveState);

        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof wc;
        wc.lpfnWndProc = wndProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
        wc.hbrBackground = nullptr;
        wc.lpszClassName = L"AutoAdvisorWindow";
        RegisterClassExW(&wc);

        HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"AutoAdvisor — розумний вибір авто", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                    CW_USEDEFAULT, (int)(1280 * g_scale), (int)(840 * g_scale), nullptr, nullptr, inst, nullptr);
        if (hwnd == nullptr) {
            exitCode = 1;
        } else {
            app.setAccountLabel(g_accountEmail.empty() ? "" : "Мій акаунт");
            app.setOnAccountClick([&app, hwnd]() {
                AuthResult result = showAuthWindow(hwnd, g_authDir, g_accountEmail);
                if (result.authenticated) g_accountEmail = result.email;
                else if (result.signedOut) g_accountEmail.clear();
                // Якщо вікно просто закрили, поточний сеанс у пам'яті не змінюється.
                app.setAccountLabel(g_accountEmail.empty() ? "" : "Мій акаунт");
                InvalidateRect(hwnd, nullptr, FALSE);
            });
            ShowWindow(hwnd, SW_SHOWNORMAL);
            UpdateWindow(hwnd);

            // фото, яких ще нема в жодній теці assets\img, качаємо у фоні в теку поруч з exe
            std::vector<std::pair<std::string, std::string>> jobs;
            for (const Car& c : cat.cars) {
                if (c.img.empty() || c.wiki.empty()) continue;
                bool have = false;
                for (const std::wstring& d : g_res.assetDirs)
                    if (GetFileAttributesW((d + widen(c.img)).c_str()) != INVALID_FILE_ATTRIBUTES) have = true;
                if (!have) jobs.push_back(std::make_pair(c.img, c.wiki));
            }
            if (!jobs.empty()) {
                CreateDirectoryW((exeDir + L"assets").c_str(), nullptr);
                CreateDirectoryW((exeDir + L"assets\\img").c_str(), nullptr);
                photosLoading=true; SetTimer(hwnd,94,33,nullptr);
                std::thread(fetchPhotos, hwnd, jobs, exeDir + L"assets\\img\\").detach();
            }
            MSG msg;
            while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            exitCode = (int)msg.wParam;
        }
        saveState();
        g_app = nullptr;
        g_frame.destroy();
        g_old.destroy();
        g_mix.destroy();
        g_res.scaled.clear();
        g_res.images.clear();  // усі об'єкти GDI+ мають бути знищені до GdiplusShutdown
        g_res.fonts.clear();
    }
    Gdiplus::GdiplusShutdown(gdiToken);
    return exitCode;
}