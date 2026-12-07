// AutoAdvisor для Windows: нативне вікно (Win32 + GDI+). Без браузера, без сервера, без HTML.
#include <windows.h>
#include <windowsx.h>

#include <fstream>
#include <iterator>
#include <string>

#include "../../core/catalog_embedded.hpp"
#include "../../ui/app.hpp"
#include "gdi_canvas.hpp"

using namespace aa;

namespace {

App* g_app = nullptr;
GdiResources g_res;
Gdiplus::Bitmap* g_back = nullptr;
int g_backW = 0, g_backH = 0;
float g_scale = 1.0f;
int g_mx = -1, g_my = -1;
std::wstring g_statePath;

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
        if (g_back == nullptr || g_backW != w || g_backH != h) {
            delete g_back;
            g_back = new Gdiplus::Bitmap(w, h, PixelFormat32bppPARGB);
            g_backW = w;
            g_backH = h;
        }
        {
            Gdiplus::Graphics g(g_back);
            g.ScaleTransform(g_scale, g_scale);
            GdiCanvas cv(g, g_res);
            g_app->draw(cv, (float)w / g_scale, (float)h / g_scale);
        }
        Gdiplus::Graphics wg(hdc);
        wg.DrawImage(g_back, 0, 0, w, h);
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
            if (g_app) g_app->click((float)GET_X_LPARAM(lp) / g_scale, (float)GET_Y_LPARAM(lp) / g_scale);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_MOUSEMOVE:
            g_mx = GET_X_LPARAM(lp);
            g_my = GET_Y_LPARAM(lp);
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT && g_app != nullptr) {
                bool hand = g_app->clickable((float)g_mx / g_scale, (float)g_my / g_scale);
                if (hand) SetCursor(LoadCursor(nullptr, IDC_HAND));
                else SetCursor(LoadCursor(nullptr, IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_MOUSEWHEEL:
            if (g_app) g_app->wheel((float)GET_WHEEL_DELTA_WPARAM(wp) / 120.0f);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_CHAR:
            if (g_app && wp >= 32) {
                wchar_t ch = (wchar_t)wp;
                g_app->chars(narrow(std::wstring(1, ch)));
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_KEYDOWN:
            if (g_app) {
                if (wp == VK_BACK) g_app->key(Key::Backspace);
                if (wp == VK_RETURN) g_app->key(Key::Enter);
                if (wp == VK_ESCAPE) g_app->key(Key::Escape);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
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
        // де шукати data\ і assets\: поруч з exe та на 1–2 рівні вище (запуск із теки збірки)
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring exeDir = dirOf(exe);
        std::wstring dirs[3] = {exeDir, exeDir + L"..\\", exeDir + L"..\\..\\"};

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
        for (const std::wstring& d : dirs) {
            if (GetFileAttributesW((d + L"assets\\img").c_str()) != INVALID_FILE_ATTRIBUTES) {
                g_res.assetDir = d + L"assets\\img\\";
                break;
            }
        }

        App app(cat);
        g_app = &app;

        // стан між запусками: %APPDATA%\AutoAdvisor\state.txt
        wchar_t appdata[MAX_PATH];
        DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            std::wstring dir = std::wstring(appdata) + L"\\AutoAdvisor";
            CreateDirectoryW(dir.c_str(), nullptr);
            g_statePath = dir + L"\\state.txt";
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
            ShowWindow(hwnd, SW_SHOWNORMAL);
            UpdateWindow(hwnd);
            MSG msg;
            while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            exitCode = (int)msg.wParam;
        }
        saveState();
        g_app = nullptr;
        delete g_back;
        g_back = nullptr;
        g_res.images.clear();  // усі об'єкти GDI+ мають бути знищені до GdiplusShutdown
        g_res.fonts.clear();
    }
    Gdiplus::GdiplusShutdown(gdiToken);
    return exitCode;
}
