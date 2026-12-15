#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include "auth.hpp"
#include "../../ui/theme.hpp"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <wincrypt.h>
#include <bcrypt.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cctype>
#include <fstream>
#include <iterator>
#include <memory>
#include <initializer_list>
#include <sstream>
#include <string>
#include <vector>
#include <future>
#include <chrono>

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")

namespace aa { namespace {

const wchar_t* kClass = L"AutoAdvisorAuthWindow";

enum : int {
    ID_EMAIL = 101,
    ID_PASS = 102,
    ID_CONFIRM = 103,
    ID_ACTION = 104,
    ID_SWITCH = 105,
    ID_LOGOUT = 106,
    ID_STATUS = 107,
    ID_REMEMBER = 108,
    ID_ACCOUNT_EMAIL = 109,
    ID_CHANGE_ACCOUNT = 110,
    ID_BACK = 111,
    ID_SHOW_PASS = 112, ID_PICK = 113, ID_EMAIL_PICK = 114
};

struct Ctx {
    std::wstring dir;
    std::string current;
    bool signup = false;
    bool forceLogin = false;
    bool statusError = false;
    bool passwordVisible = false;
    bool done = false;
    int loading = 0;
    std::future<bool> authWork;
    HWND hover = nullptr;
    AuthResult result;

    HWND email = nullptr;
    HWND pick = nullptr;
    HWND emailPick = nullptr;
    HWND pass = nullptr;
    HWND showPass = nullptr;
    HWND confirm = nullptr;
    HWND status = nullptr;
    HWND action = nullptr;
    HWND sw = nullptr;
    HWND rememberBox = nullptr;
    HWND accountEmail = nullptr;
    HWND logout = nullptr;
    HWND changeAccount = nullptr;
    HWND back = nullptr;

    HFONT font = nullptr;
    HBRUSH editBrush = nullptr;
    HBRUSH whiteBrush = nullptr;
    HBRUSH checkBrush = nullptr;
};

std::wstring path(const std::wstring& dir, const wchar_t* file) {
    if (dir.empty()) return std::wstring(file);
    const wchar_t last = dir.back();
    return dir + ((last == L'\\' || last == L'/') ? L"" : L"\\") + file;
}

std::string hex(const std::vector<unsigned char>& bytes) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (unsigned char b : bytes) {
        out += digits[b >> 4];
        out += digits[b & 15];
    }
    return out;
}

bool unhex(const std::string& text, std::vector<unsigned char>& bytes) {
    if (text.size() % 2 != 0) return false;
    bytes.clear();
    bytes.reserve(text.size() / 2);
    for (size_t i = 0; i < text.size(); i += 2) {
        unsigned value = 0;
        std::istringstream in(text.substr(i, 2));
        in >> std::hex >> value;
        if (in.fail() || value > 255) return false;
        bytes.push_back(static_cast<unsigned char>(value));
    }
    return true;
}

bool derivePasswordHash(const std::string& password,
                        const std::vector<unsigned char>& salt,
                        std::vector<unsigned char>& out) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr,
                                    BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0) return false;

    out.resize(32);
    const NTSTATUS result = BCryptDeriveKeyPBKDF2(
        algorithm,
        reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
        static_cast<ULONG>(password.size()),
        const_cast<PUCHAR>(salt.data()),
        static_cast<ULONG>(salt.size()),
        210000,
        out.data(),
        static_cast<ULONG>(out.size()),
        0);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return result == 0;
}

std::string getText(HWND control) {
    const int length = GetWindowTextLengthW(control);
    std::wstring wide(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(control, &wide[0], length + 1);
    wide.resize(static_cast<size_t>(length));

    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(bytes), '\0');
    if (bytes > 0) WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, &out[0], bytes, nullptr, nullptr);
    return out;
}

void wipe(std::string& value) {
    if (!value.empty()) SecureZeroMemory(&value[0], value.size());
    value.clear();
}

void setStatus(Ctx* c, const std::wstring& message, bool error = false) {
    c->statusError = error;
    SetWindowTextW(c->status, message.c_str());
    InvalidateRect(c->status, nullptr, TRUE);
}

size_t utf8CharacterCount(const std::string& value) {
    size_t count = 0;
    for (unsigned char byte : value)
        if ((byte & 0xC0) != 0x80) ++count;
    return count;
}

bool validEmail(const std::string& value) {
    const size_t firstAt = value.find('@');
    const size_t lastAt = value.rfind('@');
    const size_t dot = firstAt == std::string::npos ? std::string::npos : value.find('.', firstAt + 1);
    return value.size() >= 5 && value.size() <= 254 && firstAt != std::string::npos &&
           firstAt > 0 && firstAt == lastAt && dot != std::string::npos &&
           dot > firstAt + 1 && dot + 1 < value.size() && value.find("..") == std::string::npos &&
           value.find_first_of(" |\r\n\t") == std::string::npos;
}

bool registerUser(Ctx* c, const std::string& email, const std::string& password) {
    const std::wstring file = path(c->dir, L"accounts.db");
    std::ifstream in(file.c_str(), std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream row(line);
        std::string savedEmail;
        std::getline(row, savedEmail, '|');
        if (savedEmail == email) return false;
    }

    std::vector<unsigned char> salt(16), hash;
    if (BCryptGenRandom(nullptr, salt.data(), static_cast<ULONG>(salt.size()),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0 ||
        !derivePasswordHash(password, salt, hash)) return false;

    std::ofstream out(file.c_str(), std::ios::app | std::ios::binary);
    if (!out) return false;
    out << email << '|' << hex(salt) << '|' << hex(hash) << '\n';
    return static_cast<bool>(out);
}

bool loginUser(Ctx* c, const std::string& email, const std::string& password) {
    std::ifstream in(path(c->dir, L"accounts.db").c_str(), std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream row(line);
        std::string savedEmail, saltHex, hashHex;
        std::getline(row, savedEmail, '|');
        std::getline(row, saltHex, '|');
        std::getline(row, hashHex, '|');
        if (savedEmail != email) continue;

        std::vector<unsigned char> salt, expected, actual;
        if (!unhex(saltHex, salt) || !unhex(hashHex, expected) ||
            !derivePasswordHash(password, salt, actual) || actual.size() != expected.size()) return false;

        unsigned char difference = 0;
        for (size_t i = 0; i < actual.size(); ++i)
            difference |= static_cast<unsigned char>(actual[i] ^ expected[i]);
        return difference == 0;
    }
    return false;
}

bool saveSessionUser(Ctx* c, const std::string& email) {
    DATA_BLOB input{};
    input.cbData = static_cast<DWORD>(email.size());
    input.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(email.data()));
    DATA_BLOB encrypted{};
    if (!CryptProtectData(&input, L"AutoAdvisor session", nullptr, nullptr, nullptr, 0, &encrypted))
        return false;

    const std::wstring destination = path(c->dir, L"session.bin");
    const std::wstring temporary = path(c->dir, L"session.tmp");
    bool ok = false;
    {
        std::ofstream file(temporary.c_str(), std::ios::binary | std::ios::trunc);
        if (file) {
            file.write(reinterpret_cast<const char*>(encrypted.pbData), encrypted.cbData);
            ok = static_cast<bool>(file);
        }
    }
    LocalFree(encrypted.pbData);
    if (!ok) {
        DeleteFileW(temporary.c_str());
        return false;
    }

    if (!MoveFileExW(temporary.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temporary.c_str());
        return false;
    }
    return true;
}

void showLoginMode(Ctx* c) {
    const bool accountView = !c->current.empty() && !c->forceLogin;
    ShowWindow(c->email, accountView ? SW_HIDE : SW_SHOW);
    ShowWindow(c->pick, SW_HIDE);
    ShowWindow(c->emailPick, SW_HIDE);
    ShowWindow(c->pass, accountView ? SW_HIDE : SW_SHOW);
    ShowWindow(c->showPass, accountView ? SW_HIDE : SW_SHOW);
    ShowWindow(c->confirm, (!accountView && c->signup) ? SW_SHOW : SW_HIDE);
    ShowWindow(c->rememberBox, accountView ? SW_HIDE : SW_SHOW);
    ShowWindow(c->action, accountView ? SW_HIDE : SW_SHOW);
    ShowWindow(c->sw, accountView ? SW_HIDE : SW_SHOW);
    ShowWindow(c->status, accountView ? SW_HIDE : SW_SHOW);
    ShowWindow(c->accountEmail, accountView ? SW_SHOW : SW_HIDE);
    ShowWindow(c->logout, accountView ? SW_SHOW : SW_HIDE);
    ShowWindow(c->changeAccount, accountView ? SW_SHOW : SW_HIDE);

    SetWindowTextW(c->action, c->signup ? L"Створити акаунт" : L"Увійти");
    SetWindowTextW(c->sw, c->signup ? L"Вже маєте акаунт? Увійти" : L"Немає акаунта? Зареєструватися");
    SetWindowTextW(c->accountEmail, [&]() {
        static std::wstring converted;
        const int n = MultiByteToWideChar(CP_UTF8, 0, c->current.data(), static_cast<int>(c->current.size()), nullptr, 0);
        converted.assign(static_cast<size_t>(n), L'\0');
        if (n > 0) MultiByteToWideChar(CP_UTF8, 0, c->current.data(), static_cast<int>(c->current.size()), &converted[0], n);
        return converted.c_str();
    }());

    if (accountView) {
        InvalidateRect(GetParent(c->email), nullptr, TRUE);
    } else {
        SetWindowTextW(c->pass, L"");
        SetWindowTextW(c->confirm, L"");
        InvalidateRect(GetParent(c->email), nullptr, TRUE);
        SetFocus(c->email);
    }
}

// ───────────────────────────── drawing helpers ─────────────────────────────
Gdiplus::Color color(BYTE r, BYTE g, BYTE b, BYTE a = 255) {
    if (!theme::darkMode) {
        if (r==16 && g==16) r=g=b=255;
        else if (r==24 && g==24) r=g=b=250;
        else if (r==35 && g==35) r=g=b=242;
        else if (r==56 || r==66) r=g=b=205;
        else if (r==245 && g==245 || r==242 && g==242 || r==220 && g==220 || r==215 && g==215 || r==210 && g==210 || r==170 || r==155) r=g=b=55;
    } else if (r==16 && g==16) r=g=b=0;
    return Gdiplus::Color(a, r, g, b);
}

void roundedRectPath(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, float radius) {
    const float d = (std::min)(radius * 2.0f, (std::min)(r.Width, r.Height));
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void leftRoundedPath(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, float radius) {
    const float d = radius * 2.0f;
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddLine(r.X + radius, r.Y, r.X + r.Width, r.Y);
    path.AddLine(r.X + r.Width, r.Y, r.X + r.Width, r.Y + r.Height);
    path.AddLine(r.X + r.Width, r.Y + r.Height, r.X + radius, r.Y + r.Height);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

Gdiplus::Font* makeFont(float size, Gdiplus::FontStyle style = Gdiplus::FontStyleRegular) {
    Gdiplus::FontFamily family(L"Zodiak");
    return new Gdiplus::Font(family.GetLastStatus() == Gdiplus::Ok ? L"Zodiak" : L"Georgia", size, style, Gdiplus::UnitPixel);
}

void drawText(Gdiplus::Graphics& g, const wchar_t* text, float x, float y,
              float width, float height, float size, Gdiplus::Color ink,
              Gdiplus::FontStyle style = Gdiplus::FontStyleRegular,
              Gdiplus::StringAlignment alignment = Gdiplus::StringAlignmentNear) {
    std::unique_ptr<Gdiplus::Font> font(makeFont(size, style));
    Gdiplus::SolidBrush brush(ink);
    Gdiplus::StringFormat format;
    format.SetAlignment(alignment);
    format.SetLineAlignment(Gdiplus::StringAlignmentNear);
    format.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    g.DrawString(text, -1, font.get(), Gdiplus::RectF(x, y, width, height), &format, &brush);
}

void drawCarPhoto(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring folder(exe);
    const auto slash = folder.find_last_of(L"\\/");
    if (slash != std::wstring::npos) folder.resize(slash + 1);
    Gdiplus::Image photo((folder + L"assets\\img\\auth_porsche.jpg").c_str());
    if (photo.GetLastStatus() != Gdiplus::Ok || !photo.GetWidth() || !photo.GetHeight()) return;
    Gdiplus::GraphicsPath clip;
    roundedRectPath(clip, Gdiplus::RectF(x,y,w,h), 16);
    auto state = g.Save();
    g.SetClip(&clip);
    const float scale = (std::max)(w / photo.GetWidth(), h / photo.GetHeight());
    const float iw = photo.GetWidth()*scale, ih = photo.GetHeight()*scale;
    g.DrawImage(&photo, Gdiplus::RectF(x+(w-iw)/2,y+(h-ih)/2,iw,ih));
    g.Restore(state);
}

void drawPage(HWND hwnd, Ctx* c) {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(hwnd, &paint);
    RECT client{};
    GetClientRect(hwnd, &client);
    const float width = static_cast<float>(client.right - client.left);
    const float height = static_cast<float>(client.bottom - client.top);

    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);

    Gdiplus::SolidBrush page(color(16, 16, 18));
    const Gdiplus::RectF pageBounds(0.0f, 0.0f, width, height);
    g.FillRectangle(&page, pageBounds);

    // Header / wordmark.
    Gdiplus::GraphicsPath logoPath;
    roundedRectPath(logoPath, Gdiplus::RectF(34, 16, 28, 28), 6);
    Gdiplus::SolidBrush logoBrush(color(91, 18, 33));
    g.FillPath(&logoBrush, &logoPath);
    drawText(g, L"A", 34, 18, 28, 26, 19, color(255, 255, 255), Gdiplus::FontStyleBold,
             Gdiplus::StringAlignmentCenter);
    drawText(g, L"AUTOADVISOR", 70, 22, 180, 22, 12, color(242, 242, 245), Gdiplus::FontStyleBold);

    // Main white card.
    const float cardX = 34.0f;
    const float cardY = 66.0f;
    const float cardW = width - 68.0f;
    const float cardH = (std::min)(500.0f, height - 150.0f);
    const float radius = 26.0f;
    Gdiplus::GraphicsPath cardPath;
    roundedRectPath(cardPath, Gdiplus::RectF(cardX, cardY, cardW, cardH), radius);
    Gdiplus::SolidBrush cardBrush(color(24, 24, 28));
    g.FillPath(&cardBrush, &cardPath);

    const float panelW = cardW * 0.445f;
    Gdiplus::GraphicsPath panelPath;
    leftRoundedPath(panelPath, Gdiplus::RectF(cardX, cardY, panelW, cardH), radius);
    Gdiplus::LinearGradientBrush panelBrush(
        Gdiplus::PointF(cardX, cardY), Gdiplus::PointF(cardX + panelW, cardY + cardH),
        color(67, 17, 30), color(111, 28, 48));
    g.FillPath(&panelBrush, &panelPath);

    // Editorial photo, using the supplied image rather than vector artwork.
    drawText(g, L"AUTOADVISOR  /  01", cardX + 28, cardY + 30, panelW - 56, 24, 12,
             color(246, 218, 223), Gdiplus::FontStyleBold);
    drawText(g, L"Не просто авто.", cardX + 28, cardY + 78, panelW - 56, 44, 30,
             color(255, 255, 255), Gdiplus::FontStyleBold);
    drawText(g, L"Ваше авто.", cardX + 28, cardY + 118, panelW - 56, 44, 30,
             color(255, 255, 255), Gdiplus::FontStyleBold);
    drawCarPhoto(g, cardX + 18, cardY + 180, panelW - 36, (panelW - 36) * 0.56f);
    drawText(g, L"Менше пошуку. Більше впевненості.", cardX + 28, cardY + cardH - 56,
             panelW - 56, 32, 13, color(246, 220, 224));

    // Right panel heading adapts to sign-in, sign-up and signed-in state.
    const float formX = cardX + panelW + 48.0f;
    const float formW = cardX + cardW - 48.0f - formX;
    const bool accountView = !c->current.empty() && !c->forceLogin;
    const wchar_t* heading = accountView ? L"Вітаємо в AutoAdvisor!" :
                             (c->signup ? L"Створіть акаунт" : L"Вхід");
    const wchar_t* subheading = accountView ? L"Ваш обліковий запис зараз активний." :
                                (c->signup ? L"Зареєструйтеся, щоб продовжити." :
                                             L"Увійдіть до свого акаунта AutoAdvisor.");
    drawText(g, heading, formX, cardY + 25, formW, 48, 32, color(245, 245, 248), Gdiplus::FontStyleBold);
    drawText(g, subheading, formX, cardY + 70, formW, 24, 11.5f, color(170, 172, 180));

    Gdiplus::GraphicsPath formOutline;
    roundedRectPath(formOutline, Gdiplus::RectF(formX - 22, cardY + 105, formW + 44, cardH - 115), 15);
    Gdiplus::Pen formBorder(color(56, 54, 60), 1.0f);
    g.DrawPath(&formBorder, &formOutline);
    if (!accountView) {
        const float inputY[3] = {cardY + (149), cardY + (215), cardY + 281};
        const int inputCount = c->signup ? 3 : 2;
        for (int i = 0; i < inputCount; ++i) {
            Gdiplus::GraphicsPath fieldPath;
            roundedRectPath(fieldPath, Gdiplus::RectF(formX, inputY[i], formW, 40), 7.0f);
            Gdiplus::SolidBrush fieldBrush(color(35, 35, 40));
            HWND fields[] = {c->email,c->pass,c->confirm};
            Gdiplus::Pen fieldPen(GetFocus()==fields[i] ? color(239,65,88) : color(66,64,70), GetFocus()==fields[i] ? 2.0f : 1.0f);
            g.FillPath(&fieldBrush, &fieldPath);
            g.DrawPath(&fieldPen, &fieldPath);
        }
    }

    if (accountView) {
        drawText(g, L"Ви увійшли як", formX, cardY + 158, formW, 22,
                 11, color(215, 215, 220), Gdiplus::FontStyleBold);
        drawText(g, L"Ви можете вийти з акаунта в будь-який момент.", formX, cardY + 205, formW, 24,
                 11, color(170, 172, 180));
    } else {
        drawText(g, L"Електронна пошта", formX, cardY + (129), formW, 19,
                 10.5f, color(220, 220, 225), Gdiplus::FontStyleBold);
        drawText(g, L"Пароль", formX, cardY + (195), formW, 19,
                 10.5f, color(220, 220, 225), Gdiplus::FontStyleBold);
        if (c->signup) {
            drawText(g, L"Підтвердження пароля", formX, cardY + 261, formW, 19,
                     10.5f, color(220, 220, 225), Gdiplus::FontStyleBold);
        }
    }

    // Footer.
    drawText(g, L"AutoAdvisor · Менше пошуку. Більше впевненості.",
             cardX, height - 38, 480, 18, 9, color(155, 158, 166));
    drawText(g, L"Дані акаунта зберігаються локально на цьому пристрої.",
             width - 430, height - 38, 396, 18, 9, color(155, 158, 166),
             Gdiplus::FontStyleRegular, Gdiplus::StringAlignmentFar);

    EndPaint(hwnd, &paint);
}

void layoutControls(HWND hwnd, Ctx* c) {
    RECT client{};
    GetClientRect(hwnd, &client);
    const int width = client.right - client.left;
    const int cardX = 34;
    const int cardY = 66;
    const int cardW = width - 68;
    const int panelW = static_cast<int>(cardW * 0.445f);
    const int formX = cardX + panelW + 48;
    const int formW = (std::max)(280, cardX + cardW - 48 - formX);
    const int fieldH = 40;

    const int emailY = cardY + (149);
    const int passY = cardY + (215);
    const int confirmY = cardY + 281;
    SetWindowPos(c->email, nullptr, formX + 13, emailY + 7, formW - 26, fieldH - 14, SWP_NOZORDER);
    SetWindowPos(c->pass, nullptr, formX + 13, passY + 7, formW - 108, fieldH - 14, SWP_NOZORDER);
    SetWindowPos(c->showPass, nullptr, formX + formW - 88, passY + 5, 76, fieldH - 10, SWP_NOZORDER);
    SetWindowPos(c->confirm, nullptr, formX + 13, confirmY + 7, formW - 26, fieldH - 14, SWP_NOZORDER);

    const bool compact = !c->signup;
    const int rememberY = cardY + (compact ? 280 : 348);
    const int statusY = cardY + (compact ? 310 : 376);
    const int actionY = cardY + (compact ? 390 : 402);
    const int switchY = cardY + (compact ? 447 : 449);

    SetWindowPos(c->rememberBox, nullptr, formX, rememberY, formW, 24, SWP_NOZORDER);
    SetWindowPos(c->status, nullptr, formX, statusY, formW, 26, SWP_NOZORDER);
    SetWindowPos(c->action, nullptr, formX, actionY, formW, 42, SWP_NOZORDER);
    SetWindowPos(c->sw, nullptr, formX, switchY, formW, 27, SWP_NOZORDER);

    SetWindowPos(c->accountEmail, nullptr, formX, cardY + 181, formW, 36, SWP_NOZORDER);
    SetWindowPos(c->logout, nullptr, formX, cardY + 254, formW, 44, SWP_NOZORDER);
    SetWindowPos(c->changeAccount, nullptr, formX, cardY + 313, formW, 28, SWP_NOZORDER);
    SetWindowPos(c->back, nullptr, width - 150, 15, 112, 28, SWP_NOZORDER);

    InvalidateRect(hwnd, nullptr, TRUE);
}

void clearPasswordFields(Ctx* c) {
    SetWindowTextW(c->pass, L"");
    SetWindowTextW(c->confirm, L"");
    c->passwordVisible = false;
    if (c->pass) {
        SendMessageW(c->pass, EM_SETPASSWORDCHAR, 0x25CF, 0);
        InvalidateRect(c->pass, nullptr, TRUE);
    }
    if (c->showPass) InvalidateRect(c->showPass, nullptr, TRUE);
}

void submit(Ctx* c) {
    std::string email = getText(c->email);
    std::string password = getText(c->pass);
    std::string confirmation = getText(c->confirm);
    std::transform(email.begin(), email.end(), email.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

    const auto fail = [&](const std::wstring& message) {
        wipe(password);
        wipe(confirmation);
        clearPasswordFields(c);
        setStatus(c, message, true);
    };

    if (!validEmail(email)) {
        fail(L"Введіть коректну електронну пошту.");
        return;
    }
    if (utf8CharacterCount(password) < 8 || utf8CharacterCount(password) > 128) {
        fail(L"Пароль має містити від 8 до 128 символів.");
        return;
    }

    if (c->signup) {
        if (password != confirmation) {
            fail(L"Паролі не збігаються. Перевірте обидва поля.");
            return;
        }
        if (!c->authWork.get()) {
            fail(L"Акаунт уже існує або не вдалося зберегти дані.");
            return;
        }
    } else if (!c->authWork.get()) {
        fail(L"Неправильна пошта або пароль.");
        return;
    }

    wipe(password);
    wipe(confirmation);

    if (SendMessageW(c->rememberBox, BM_GETCHECK, 0, 0) == BST_CHECKED) {
        if (!saveSessionUser(c, email)) {
            clearPasswordFields(c);
            setStatus(c, L"Не вдалося зберегти сеанс. Перевірте доступ до AppData.", true);
            return;
        }
    } else {
        clearAuthSession(c->dir);
    }

    clearPasswordFields(c);
    c->result.authenticated = true;
    c->result.email = email;
    c->result.signedOut = false;
    c->current = email;
    c->forceLogin = false;
    c->signup = false;
    showLoginMode(c);
    setStatus(c, L"Вхід успішний.");
}

void changeAccount(Ctx* c) {
    clearAuthSession(c->dir);
    c->current.clear();
    c->forceLogin = true;
    c->signup = false;
    c->result = {};
    c->result.signedOut = true;
    showLoginMode(c);
    setStatus(c, L"Увійдіть за допомогою іншого акаунта.");
    SetWindowTextW(c->email, L"");
    SetFocus(c->email);
}

void logout(Ctx* c) {
    clearAuthSession(c->dir);
    c->current.clear();
    c->forceLogin = true;
    c->signup = false;
    c->result = {};
    c->result.signedOut = true;
    showLoginMode(c);
    setStatus(c, L"Ви вийшли з акаунта.");
    SetWindowTextW(c->email, L"");
    SetFocus(c->email);
}

LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    Ctx* c = reinterpret_cast<Ctx*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const CREATESTRUCTW* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        c = static_cast<Ctx*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(c));
    }
    if (!c) return DefWindowProcW(hwnd, message, wParam, lParam);

    switch (message) {
    case WM_CREATE: {
        c->font = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Zodiak");
        c->editBrush = CreateSolidBrush((theme::darkMode ? RGB(35,35,40) : RGB(242,242,242)));
        c->whiteBrush = CreateSolidBrush((theme::darkMode ? RGB(24,24,28) : RGB(250,250,250)));
        c->checkBrush = CreateSolidBrush((theme::darkMode ? RGB(24,24,28) : RGB(250,250,250)));

        const DWORD editStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
        c->email = CreateWindowExW(0, L"EDIT", L"", editStyle,
                                   0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_EMAIL)),
                                   GetModuleHandleW(nullptr), nullptr);
        c->pass = CreateWindowExW(0, L"EDIT", L"", editStyle | ES_PASSWORD,
                                  0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_PASS)),
                                  GetModuleHandleW(nullptr), nullptr);
        c->showPass = CreateWindowW(L"BUTTON", L"Показати",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                    0, 0, 10, 10, hwnd,
                                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_SHOW_PASS)),
                                    GetModuleHandleW(nullptr), nullptr);
        c->confirm = CreateWindowExW(0, L"EDIT", L"", editStyle | ES_PASSWORD,
                                     0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_CONFIRM)),
                                     GetModuleHandleW(nullptr), nullptr);
        c->rememberBox = CreateWindowW(L"BUTTON", L"Залишатися в системі",
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX | BS_FLAT,
                                       0, 0, 10, 10, hwnd,
                                       reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_REMEMBER)),
                                       GetModuleHandleW(nullptr), nullptr);
        c->status = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                  0, 0, 10, 10, hwnd,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_STATUS)),
                                  GetModuleHandleW(nullptr), nullptr);
        c->action = CreateWindowW(L"BUTTON", L"Увійти",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | BS_DEFPUSHBUTTON,
                                  0, 0, 10, 10, hwnd,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_ACTION)),
                                  GetModuleHandleW(nullptr), nullptr);
        c->sw = CreateWindowW(L"BUTTON", L"Немає акаунта? Зареєструватися",
                              WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                              0, 0, 10, 10, hwnd,
                              reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_SWITCH)),
                              GetModuleHandleW(nullptr), nullptr);
        c->accountEmail = CreateWindowW(L"STATIC", L"", WS_CHILD | SS_LEFT,
                                        0, 0, 10, 10, hwnd,
                                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_ACCOUNT_EMAIL)),
                                        GetModuleHandleW(nullptr), nullptr);
        c->logout = CreateWindowW(L"BUTTON", L"Вийти з акаунта",
                                  WS_CHILD | WS_TABSTOP | BS_OWNERDRAW,
                                  0, 0, 10, 10, hwnd,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LOGOUT)),
                                  GetModuleHandleW(nullptr), nullptr);
        c->changeAccount = CreateWindowW(L"BUTTON", L"Увійти в інший акаунт",
                                         WS_CHILD | WS_TABSTOP | BS_OWNERDRAW,
                                         0, 0, 10, 10, hwnd,
                                         reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_CHANGE_ACCOUNT)),
                                         GetModuleHandleW(nullptr), nullptr);
        c->back = CreateWindowW(L"BUTTON", L"←  На головну",
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                0, 0, 10, 10, hwnd,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_BACK)),
                                GetModuleHandleW(nullptr), nullptr);

        for (HWND control : {c->pick, c->emailPick, c->email, c->pass, c->showPass, c->confirm, c->rememberBox,
                             c->status, c->action, c->sw, c->accountEmail,
                             c->logout, c->changeAccount, c->back}) {
            if (control) SendMessageW(control, WM_SETFONT,
                                      reinterpret_cast<WPARAM>(c->font), TRUE);
        }
        SendMessageW(c->rememberBox, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(c->email, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Введіть електронну пошту"));
        SendMessageW(c->pass, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Введіть пароль"));
        SendMessageW(c->confirm, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Повторіть пароль"));
        if (!c->current.empty()) SetWindowTextW(c->email, [&]() {
            static std::wstring converted;
            const int n = MultiByteToWideChar(CP_UTF8, 0, c->current.data(),
                                              static_cast<int>(c->current.size()), nullptr, 0);
            converted.assign(static_cast<size_t>(n), L'\0');
            if (n > 0) MultiByteToWideChar(CP_UTF8, 0, c->current.data(),
                                          static_cast<int>(c->current.size()), &converted[0], n);
            return converted.c_str();
        }());

        layoutControls(hwnd, c);
        showLoginMode(c);
        SetTimer(hwnd, 77, 35, nullptr);
        if (c->current.empty()) SetFocus(c->email);
        else SetFocus(c->logout);
        return 0;
    }
    case WM_TIMER:
        if (wParam == 77) {
            POINT pt{}; GetCursorPos(&pt); HWND next = WindowFromPoint(pt);
            if (GetParent(next)!=hwnd) next=nullptr;
            if (next!=c->hover) { if(c->hover) InvalidateRect(c->hover,nullptr,FALSE); c->hover=next; if(next) InvalidateRect(next,nullptr,FALSE); }
            if(c->hover && (GetWindowLongPtrW(c->hover,GWL_STYLE)&BS_TYPEMASK)==BS_OWNERDRAW) InvalidateRect(c->hover,nullptr,FALSE);
            if(c->loading) { c->loading = c->loading % 35 + 1; if(c->authWork.wait_for(std::chrono::seconds(0)) == std::future_status::ready) { c->loading=0; for(HWND h:{c->email,c->pass,c->confirm,c->action,c->sw,c->showPass,c->rememberBox}) EnableWindow(h,TRUE); submit(c); layoutControls(hwnd,c); } InvalidateRect(c->action,nullptr,FALSE); }
            return 0;
        }
        break;
    case WM_SIZE:
        if (c->email) layoutControls(hwnd, c);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO* limits = reinterpret_cast<MINMAXINFO*>(lParam);
        limits->ptMinTrackSize.x = 960;
        limits->ptMinTrackSize.y = 680;
        return 0;
    }
    case WM_PAINT:
        drawPage(hwnd, c);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_CTLCOLOREDIT: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, (theme::darkMode ? RGB(245,245,248) : RGB(25,25,25)));
        SetBkColor(dc, (theme::darkMode ? RGB(35,35,40) : RGB(242,242,242)));
        return reinterpret_cast<LRESULT>(c->editBrush);
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        const int id = GetDlgCtrlID(reinterpret_cast<HWND>(lParam));
        SetBkMode(dc, TRANSPARENT);
        if (id == ID_STATUS) SetTextColor(dc, c->statusError ? RGB(184, 44, 58) : RGB(125, 128, 136));
        else SetTextColor(dc, (theme::darkMode ? RGB(235,235,240) : RGB(25,25,25)));
        return reinterpret_cast<LRESULT>(c->whiteBrush);
    }
    case WM_CTLCOLORBTN: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, (theme::darkMode ? RGB(220,220,225) : RGB(25,25,25)));
        return reinterpret_cast<LRESULT>(c->checkBrush);
    }
    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
        if (!item || item->CtlType != ODT_BUTTON) break;
        const int id = static_cast<int>(item->CtlID);
        Gdiplus::Graphics g(item->hDC);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const float x = static_cast<float>(item->rcItem.left);
        const float y = static_cast<float>(item->rcItem.top);
        const float w = static_cast<float>(item->rcItem.right - item->rcItem.left);
        const float h = static_cast<float>(item->rcItem.bottom - item->rcItem.top);
        const bool pressed = (item->itemState & ODS_SELECTED) != 0;
        const bool hovered = c->hover == item->hwndItem;
        const bool focused = (item->itemState & ODS_FOCUS) != 0;

        g.Clear(id == ID_BACK ? color(16,16,18) : color(24,24,28));
        if (id == ID_ACTION || id == ID_LOGOUT) {
            Gdiplus::GraphicsPath buttonPath;
            roundedRectPath(buttonPath, Gdiplus::RectF(x+(pressed?3:1), y+(pressed?3:1), w-(pressed?6:2), h-(pressed?6:2)), 9.0f);
            Gdiplus::SolidBrush buttonBrush(pressed ? color(166, 31, 49) : (hovered ? color(240, 55, 80) : color(197, 38, 58)));
            g.FillPath(&buttonBrush, &buttonPath);
            if(c->loading && id==ID_ACTION) {
                // Original vector micro-interaction: moving road, rolling wheels, progress.
                float phase=c->loading/36.0f;
                Gdiplus::SolidBrush white(color(250,250,250)), tire(color(22,22,24));
                Gdiplus::Pen road(color(255,255,255,150),1.5f);
                float pos=x+w*0.5f-24, cy=y+3;
                for(int i=0;i<5;++i) { float q=x+8+std::fmod(i*(w-16)/5+(1-phase)*w,w-16); g.DrawLine(&road,q,cy+21,q+8,cy+21); }
                Gdiplus::PointF body[]={{pos,cy+13},{pos+4,cy+8},{pos+13,cy+7},{pos+20,cy+1},{pos+34,cy+1},{pos+42,cy+8},{pos+48,cy+11},{pos+48,cy+16},{pos,cy+16}};
                g.FillPolygon(&white,body,9);
                for(float dx:{10.0f,38.0f}) { g.FillEllipse(&tire,pos+dx-4,cy+12,8.0f,8.0f); float angle=phase*35; g.DrawLine(&road,pos+dx-3*std::cos(angle),cy+16-3*std::sin(angle),pos+dx+3*std::cos(angle),cy+16+3*std::sin(angle)); }
                drawText(g,L"Завантаження…",x,y+23,w,18,11,color(255,255,255),Gdiplus::FontStyleBold,Gdiplus::StringAlignmentCenter);
                g.FillRectangle(&white,x+4,y+h-3,(w-8)*phase,2.0f);
                return TRUE;
            }
            drawText(g, id == ID_LOGOUT ? L"Вийти з акаунта" :
                     (c->signup ? L"Створити акаунт" : L"Увійти"),
                     x, y + (h - 24) / 2, w, 24, 13, color(255, 255, 255),
                     Gdiplus::FontStyleBold, Gdiplus::StringAlignmentCenter);
        } else if (id == ID_SHOW_PASS) {
            drawText(g, c->passwordVisible ? L"Сховати" : L"Показати",
                     x, y + 5, w, h - 6, 9.5f, color(245, 140, 150),
                     Gdiplus::FontStyleRegular, Gdiplus::StringAlignmentCenter);
        } else if (id == ID_SWITCH || id == ID_CHANGE_ACCOUNT) {
            const wchar_t* label = id == ID_CHANGE_ACCOUNT ? L"Увійти в інший акаунт" :
                (c->signup ? L"Вже маєте акаунт? Увійти" : L"Немає акаунта? Зареєструватися");
            drawText(g, label, x, y + 3, w, h - 4, 11, color(245, 115, 130),
                     Gdiplus::FontStyleBold, Gdiplus::StringAlignmentCenter);
        } else if (id == ID_BACK) {
            drawText(g, L"←  На головну", x, y + 5, w, h - 6, 10.5f,
                     color(210, 210, 215), Gdiplus::FontStyleRegular,
                     Gdiplus::StringAlignmentFar);
        }
        if (focused || hovered) {
            Gdiplus::Pen focusPen(color(245, 75, 100, 220), hovered ? 1.5f+0.8f*std::sin(GetTickCount64()%1000*0.006283185f) : 1.0f);
            Gdiplus::GraphicsPath focusPath;
            roundedRectPath(focusPath, Gdiplus::RectF(x + 2, y + 2, w - 4, h - 4), 7);
            g.DrawPath(&focusPen, &focusPath);
        }
        return TRUE;
    }
    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        if (id == ID_ACTION && HIWORD(wParam) == BN_CLICKED) {
            if (!c->loading) {
                auto email=getText(c->email), password=getText(c->pass), confirmation=getText(c->confirm);
                std::transform(email.begin(),email.end(),email.begin(),[](unsigned char ch){return static_cast<char>(std::tolower(ch));});
                bool signup=c->signup; auto dir=c->dir;
                c->authWork=std::async(std::launch::async,[email,password,confirmation,signup,dir]() mutable {
                    Ctx local; local.dir=dir;
                    bool valid=validEmail(email) && utf8CharacterCount(password)>=8 && utf8CharacterCount(password)<=128 && (!signup || password==confirmation);
                    bool ok=valid && (signup?registerUser(&local,email,password):loginUser(&local,email,password));
                    wipe(password); wipe(confirmation); return ok;
                }); wipe(password); wipe(confirmation);
                c->loading=1; for(HWND h:{c->email,c->pass,c->confirm,c->action,c->sw,c->showPass,c->rememberBox}) EnableWindow(h,FALSE); InvalidateRect(c->action,nullptr,FALSE); }
            return 0;
        }
        if (id == ID_SHOW_PASS && HIWORD(wParam) == BN_CLICKED) {
            c->passwordVisible = !c->passwordVisible;
            SendMessageW(c->pass, EM_SETPASSWORDCHAR,
                         c->passwordVisible ? 0 : 0x25CF, 0);
            InvalidateRect(c->pass, nullptr, TRUE);
            InvalidateRect(c->showPass, nullptr, TRUE);
            SetFocus(c->pass);
            return 0;
        }
        if (id == ID_SWITCH && HIWORD(wParam) == BN_CLICKED) {
            c->signup = !c->signup;
            clearPasswordFields(c);
            setStatus(c, c->signup ? L"Створіть новий акаунт. Пароль — від 8 до 128 символів." :
                                     L"Увійдіть до свого акаунта.");
            layoutControls(hwnd, c);
            showLoginMode(c);
            return 0;
        }
        if (id == ID_LOGOUT && HIWORD(wParam) == BN_CLICKED) {
            logout(c);
            return 0;
        }
        if (id == ID_CHANGE_ACCOUNT && HIWORD(wParam) == BN_CLICKED) {
            changeAccount(c);
            return 0;
        }
        if (id == ID_BACK && HIWORD(wParam) == BN_CLICKED) {
            if(c->loading) return 0;
            c->done = true;
            DestroyWindow(hwnd);
            return 0;
        }
        if (id == ID_REMEMBER && HIWORD(wParam) == BN_CLICKED) return 0;
        if ((id == ID_EMAIL || id == ID_PASS || id == ID_CONFIRM) && (HIWORD(wParam) == EN_SETFOCUS || HIWORD(wParam) == EN_KILLFOCUS)) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        break;
    }
    case WM_CLOSE:
        if(c->loading) return 0;
        c->done = true;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd,77);
        return 0;
    case WM_NCDESTROY:
        if (c->font) DeleteObject(c->font);
        if (c->editBrush) DeleteObject(c->editBrush);
        if (c->whiteBrush) DeleteObject(c->whiteBrush);
        if (c->checkBrush) DeleteObject(c->checkBrush);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

} // namespace

bool loadAuthSession(const std::wstring& dataDir, std::string& email) {
    std::ifstream file(path(dataDir, L"session.bin").c_str(), std::ios::binary);
    std::vector<BYTE> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (bytes.empty()) return false;

    DATA_BLOB encrypted{};
    encrypted.cbData = static_cast<DWORD>(bytes.size());
    encrypted.pbData = bytes.data();
    DATA_BLOB decrypted{};
    if (!CryptUnprotectData(&encrypted, nullptr, nullptr, nullptr, nullptr, 0, &decrypted)) {
        clearAuthSession(dataDir); // discard a damaged or no-longer-decryptable session
        return false;
    }

    email.assign(reinterpret_cast<const char*>(decrypted.pbData), decrypted.cbData);
    LocalFree(decrypted.pbData);
    if (!validEmail(email)) {
        email.clear();
        clearAuthSession(dataDir);
        return false;
    }
    return true;
}

void clearAuthSession(const std::wstring& dataDir) {
    DeleteFileW(path(dataDir, L"session.bin").c_str());
    DeleteFileW(path(dataDir, L"session.tmp").c_str());
}

AuthResult showAuthWindow(HWND owner, const std::wstring& dataDir, const std::string& currentEmail) {
    Ctx context;
    context.dir = dataDir;
    context.current = currentEmail;

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = proc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    windowClass.lpszClassName = kClass;
    if (!RegisterClassExW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return {};

    const DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_POPUP;
    HWND window = CreateWindowExW(WS_EX_DLGMODALFRAME, kClass,
                                  L"AutoAdvisor — обліковий запис", style | WS_VISIBLE,
                                  CW_USEDEFAULT, CW_USEDEFAULT, 1050, 690,
                                  owner, nullptr, windowClass.hInstance, &context);
    if (!window) return {};

    // Center over the owner window where possible; otherwise center on the screen.
    RECT windowRect{};
    GetWindowRect(window, &windowRect);
    int x = 0, y = 0;
    if (owner && IsWindow(owner)) {
        RECT ownerRect{};
        GetWindowRect(owner, &ownerRect);
        x = ownerRect.left + ((ownerRect.right - ownerRect.left) - (windowRect.right - windowRect.left)) / 2;
        y = ownerRect.top + ((ownerRect.bottom - ownerRect.top) - (windowRect.bottom - windowRect.top)) / 2;
    } else {
        x = (GetSystemMetrics(SM_CXSCREEN) - (windowRect.right - windowRect.left)) / 2;
        y = (GetSystemMetrics(SM_CYSCREEN) - (windowRect.bottom - windowRect.top)) / 2;
    }
    SetWindowPos(window, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    if (owner && IsWindow(owner)) EnableWindow(owner, FALSE);
    MSG message{};
    while (IsWindow(window)) {
        const BOOL result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) break;
        if (!IsDialogMessageW(window, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (owner && IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    return context.result;
}

} // namespace aa
