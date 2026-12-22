// BaKey's windows on Windows: the main window (a Windows 11 style sidebar with the typing mode and the pages,
// settings as cards with their explanation written under each title), the onboarding, the About panel, the
// Acknowledgements window and the typing-log window. Drawn with GDI + GDI+ (DirectWrite for text with emoji),
// light or dark like Windows, sized for the screen's DPI, in Vietnamese, English or French (I18n.h).
#define _HAS_STD_BYTE 0
#include "Settings.h"
#include "Core.h"
#include "Prefs.h"
#include "KeyMap.h"
#include "Emoji.h"
#include "ExcludedApps.h"
#include "I18n.h"
#include "AccentPicker.h"
#include "Shortcuts.h"
#include "LearnedWords.h"
#include "Engine.h"
#include "Sync.h"
#include "resource.h"
#include <commctrl.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <objidl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <d2d1.h>
#include <dwrite.h>
#define GDIPVER 0x0110
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#include <algorithm>
#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <functional>
#include <thread>
#include <deque>
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")
using namespace Gdiplus;

namespace vikey { namespace ui {

using i18n::t;
using i18n::f;

// ---- look: palette (light / dark like Windows), DPI, fonts ------------------------------------------------
struct Palette {
    bool dark;
    COLORREF bg, card, border, sep, text, secondary, tertiary, accent, accentDown, onAccent,
             ctrl, ctrlDown, ctrlBorder, toggleOff, navSel, navHover, green, keycap;
};
static Palette P;
static int _themeOverride = -1;   // screenshots: 0 light, 1 dark
static bool systemDark() {
    HKEY h; DWORD v = 1, s = sizeof(v);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &h) == ERROR_SUCCESS) {
        RegQueryValueExW(h, L"AppsUseLightTheme", nullptr, nullptr, (LPBYTE)&v, &s); RegCloseKey(h);
    }
    return v == 0;
}
static void loadPalette() {
    bool dark = _themeOverride >= 0 ? _themeOverride == 1 : systemDark();
    // brand indigo #4F46E5 / #8C87FF (design/BRAND.md) is the only accent; greys follow Windows 11's own
    if (!dark) P = {false, RGB(243, 243, 245), RGB(255, 255, 255), RGB(228, 228, 232), RGB(236, 236, 240), RGB(24, 24, 28), RGB(91, 100, 114), RGB(150, 154, 162),
                    RGB(79, 70, 229), RGB(67, 56, 202), RGB(255, 255, 255), RGB(250, 250, 251), RGB(238, 238, 241), RGB(212, 212, 218), RGB(118, 118, 126),
                    RGB(232, 233, 252), RGB(233, 233, 237), RGB(30, 150, 80), RGB(255, 255, 255)};
    else P = {true, RGB(32, 32, 34), RGB(44, 44, 47), RGB(58, 58, 62), RGB(54, 54, 58), RGB(245, 245, 247), RGB(176, 180, 190), RGB(118, 120, 128),
              RGB(140, 135, 255), RGB(122, 116, 240), RGB(18, 16, 40), RGB(56, 56, 60), RGB(48, 48, 52), RGB(76, 76, 82), RGB(196, 196, 204),
              RGB(52, 51, 72), RGB(44, 44, 47), RGB(84, 200, 120), RGB(58, 58, 62)};
}

struct Fonts { HFONT body, bodySemi, tiny, tinySemi, caption, section, pageTitle, onbTitle, wordmark, wordmarkBig, mono, monoBold, icon, iconSmall; };
static std::map<int, Fonts> _fonts;
static Fonts* F = nullptr;
static int _dpi = 96;
static std::wstring _face = L"Segoe UI", _faceDisplay = L"Segoe UI", _iconFace = L"Segoe MDL2 Assets";
static int S(int v) { return MulDiv(v, _dpi, 96); }
static float SF(float v) { return v * _dpi / 96.0f; }
static bool fontExists(const wchar_t* name) {
    LOGFONTW lf = {}; lf.lfCharSet = DEFAULT_CHARSET; wcsncpy_s(lf.lfFaceName, name, _TRUNCATE); HDC dc = GetDC(nullptr); bool found = false;
    EnumFontFamiliesExW(dc, &lf, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) { *(bool*)p = true; return 0; }, (LPARAM)&found, 0);
    ReleaseDC(nullptr, dc); return found;
}
/// The fonts for a DPI (made once per DPI: windows on screens with different scaling each get theirs).
static void useDpi(int dpi) {
    _dpi = dpi > 0 ? dpi : 96;
    auto it = _fonts.find(_dpi);
    if (it == _fonts.end()) {
        auto mk = [](int px, int weight, const std::wstring& face) { return CreateFontW(-S(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face.c_str()); };
        Fonts fo;
        fo.body = mk(14, FW_NORMAL, _face); fo.bodySemi = mk(14, FW_SEMIBOLD, _face); fo.tiny = mk(12, FW_NORMAL, _face); fo.tinySemi = mk(12, FW_SEMIBOLD, _face);
        fo.caption = mk(13, FW_NORMAL, _face); fo.section = mk(14, FW_SEMIBOLD, _face); fo.pageTitle = mk(28, FW_SEMIBOLD, _faceDisplay);
        fo.onbTitle = mk(22, FW_SEMIBOLD, _faceDisplay); fo.wordmark = mk(22, FW_BOLD, _faceDisplay); fo.wordmarkBig = mk(30, FW_BOLD, _faceDisplay);
        fo.mono = mk(13, FW_NORMAL, L"Consolas"); fo.monoBold = mk(14, FW_BOLD, L"Consolas"); fo.icon = mk(16, FW_NORMAL, _iconFace); fo.iconSmall = mk(12, FW_NORMAL, _iconFace);
        it = _fonts.emplace(_dpi, fo).first;
    }
    F = &it->second;
}
static void useDpi(HWND h) { useDpi(h ? (int)GetDpiForWindow(h) : 96); }

static ULONG_PTR gdipToken = 0;
static HINSTANCE _inst;
static void registerClasses(HINSTANCE inst);
/// Dark popup menus and scroll bars where Windows allows it (uxtheme's unnamed exports, used by Windows' own apps).
static void allowDarkMenus() {
    static bool done = false; if (done) return; done = true;
    HMODULE ux = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!ux) return;
    typedef int (WINAPI* SetPreferredAppMode)(int); typedef void (WINAPI* FlushMenuThemes)();
    auto setMode = (SetPreferredAppMode)GetProcAddress(ux, MAKEINTRESOURCEA(135)); auto flush = (FlushMenuThemes)GetProcAddress(ux, MAKEINTRESOURCEA(136));
    if (setMode) setMode(1);   // AllowDark: menus follow the Windows setting
    if (flush) flush();
}
static void allowDarkFor(HWND h) {
    static auto allow = [] { typedef BOOL (WINAPI* Fn)(HWND, BOOL); HMODULE ux = GetModuleHandleW(L"uxtheme.dll"); return ux ? (Fn)GetProcAddress(ux, MAKEINTRESOURCEA(133)) : (Fn)nullptr; }();
    if (allow) allow(h, TRUE);
}
static void initLook() {
    if (gdipToken) return;
    GdiplusStartupInput in; GdiplusStartup(&gdipToken, &in, nullptr);
    if (fontExists(L"Segoe UI Variable Text")) { _face = L"Segoe UI Variable Text"; _faceDisplay = L"Segoe UI Variable Display"; }   // Windows 11
    _iconFace = fontExists(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";                                   // the same code points
    loadPalette();
    allowDarkMenus();
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES | ICC_LINK_CLASS | ICC_BAR_CLASSES}; InitCommonControlsEx(&icc);
}
/// The title bar in the window's own colours: dark with a dark theme, the same colour as the page on Windows 11.
static void styleFrame(HWND h, COLORREF caption) {
    BOOL dark = P.dark; DwmSetWindowAttribute(h, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
    DwmSetWindowAttribute(h, 35 /*DWMWA_CAPTION_COLOR*/, &caption, sizeof(caption));
    allowDarkFor(h);
}
static Color gp(COLORREF c, BYTE a = 255) { return Color(a, GetRValue(c), GetGValue(c), GetBValue(c)); }
static COLORREF mix(COLORREF a, COLORREF b, float t) { return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t), (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t), (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t)); }
static void roundRect(Graphics& g, RectF r, float radius, Color fill, Color stroke, float strokeW = 1) {
    GraphicsPath p; float d = std::min(radius * 2, std::min(r.Width, r.Height));
    p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90); p.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90); p.CloseFigure();
    if (fill.GetA()) { SolidBrush b(fill); g.FillPath(&b, &p); }
    if (stroke.GetA()) { Pen pen(stroke, strokeW); g.DrawPath(&pen, &p); }
}
/// A card: filled, with a hairline border (Windows 11 settings cards).
static void card(Graphics& g, int x, int y, int w, int h, COLORREF fill = 0xFFFFFFFF) {
    roundRect(g, RectF(x + 0.5f, y + 0.5f, (float)w - 1, (float)h - 1), SF(7), gp(fill == 0xFFFFFFFF ? P.card : fill), gp(P.border));
}
static int currentHotkey() { int hk = prefs::getInt(L"SwitchKeyStatus", 0); return hk ? hk : 0x7A000206; }
static std::wstring hotkeyDisplay(int hk) {
    std::wstring s;
    if (HAS_CONTROL(hk)) s += L"Ctrl+"; if (HAS_OPTION(hk)) s += L"Alt+"; if (HAS_SHIFT(hk)) s += std::wstring(t("key.shift")) + L"+"; if (HAS_COMMAND(hk)) s += L"Win+";
    int k = GET_SWITCH_KEY(hk);
    if (k != 0xFE) {
        Uint16 ch = keyCodeToCharacter(k | CAPS_MASK);
        if (k == KEY_SPACE) s += t("key.space"); else if (k == KEY_RETURN) s += t("key.enter"); else if (k == KEY_TAB) s += L"Tab"; else if (ch) s += (wchar_t)ch; else s += L"?";
    } else if (!s.empty()) s.pop_back();
    return s.empty() ? L"—" : s;
}
static bool frenchOn() { return prefs::getInt(L"French", 1) != 0; }
// BaKey: how long a letter is held before its accents show (AccentHoldMs)
static const int kAccentDelays[] = {250, 350, 450, 600, 800, 1000};
static std::vector<std::wstring> accentDelayLabels() {
    std::vector<std::wstring> v; for (int ms : kAccentDelays) v.push_back(f("accentms.n", {std::to_wstring(ms)})); return v;
}
static int accentDelayIndex() {
    int ms = prefs::getInt(L"AccentHoldMs", 450), best = 0;
    for (int i = 0; i < 6; i++) if (abs(kAccentDelays[i] - ms) < abs(kAccentDelays[best] - ms)) best = i;
    return best;
}
static std::wstring otherModeName() { return frenchOn() ? t("mode.enfr") : t("mode.en"); }
static int textWidth(HDC dc, HFONT fnt, const std::wstring& s) { SelectObject(dc, fnt); SIZE sz = {}; GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &sz); return sz.cx; }
static int textWidth(HFONT fnt, const std::wstring& s) { HDC dc = GetDC(nullptr); int w = textWidth(dc, fnt, s); ReleaseDC(nullptr, dc); return w; }
static int textHeight(HFONT fnt, const std::wstring& s, int width) {   // wrapped height
    HDC dc = GetDC(nullptr); SelectObject(dc, fnt); RECT r = {0, 0, width, 0}; DrawTextW(dc, s.c_str(), -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX); ReleaseDC(nullptr, dc); return r.bottom;
}
static void text(HDC dc, const std::wstring& s, RECT r, HFONT fnt, COLORREF c, UINT fmt = DT_LEFT | DT_SINGLELINE | DT_VCENTER) {
    SelectObject(dc, fnt); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT); DrawTextW(dc, s.c_str(), -1, &r, fmt | DT_NOPREFIX);
}
static int wordmarkWidth(HDC dc, HFONT fnt) { return textWidth(dc, fnt, L"BaKey"); }
/// "Ba" in the text colour, "Key" in brand indigo, bold (BRAND.md's wordmark rules, with the fork's name).
static void drawWordmark(HDC dc, HFONT fnt, int x, int y) {
    SelectObject(dc, fnt); SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, P.text); TextOutW(dc, x, y, L"Ba", 2);
    SetTextColor(dc, P.accent); TextOutW(dc, x + textWidth(dc, fnt, L"Ba"), y, L"Key", 3);
}
/// Text that may hold emoji: DirectWrite draws colour glyphs (GDI draws them black and white).
static void colorText(HDC dc, const std::wstring& s, RECT r, float px, COLORREF c) {
    static ID2D1Factory* d2d = nullptr; static IDWriteFactory* dw = nullptr; static ID2D1DCRenderTarget* rt = nullptr;
    if (!d2d) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d);
    if (!dw) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&dw);
    if (!rt && d2d) { D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96); d2d->CreateDCRenderTarget(&props, &rt); }
    if (!rt || !dw) { SetTextColor(dc, c); DrawTextW(dc, s.c_str(), -1, &r, DT_WORDBREAK | DT_NOPREFIX); return; }
    IDWriteTextFormat* fmt = nullptr; dw->CreateTextFormat(_face.c_str(), nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, L"vi", &fmt);
    if (!fmt) return;
    rt->BindDC(dc, &r); rt->BeginDraw(); rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    ID2D1SolidColorBrush* b = nullptr; rt->CreateSolidColorBrush(D2D1::ColorF(GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f), &b);
    if (b) { rt->DrawTextW(s.c_str(), (UINT32)s.size(), fmt, D2D1::RectF(0, 0, (float)(r.right - r.left), (float)(r.bottom - r.top)), b, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT); b->Release(); }
    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) { rt->Release(); rt = nullptr; }
    fmt->Release();
}
static bool hasEmoji(const std::wstring& s) { for (wchar_t c : s) if (c >= 0xD800 && c <= 0xDBFF) return true; return false; }
/// The middle of the screen with the mouse (Mac 1.0.16/1.0.18 centerExactly), inside its work area.
static void centerOnMouseScreen(HWND h) {
    POINT p; GetCursorPos(&p); MONITORINFO mi = {sizeof(mi)}; GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &mi);
    RECT r; GetWindowRect(h, &r); int w = r.right - r.left, hh = r.bottom - r.top; RECT a = mi.rcWork;
    int x = (a.left + a.right - w) / 2, y = (a.top + a.bottom - hh) / 2;
    if (y < a.top) y = a.top; if (x < a.left) x = a.left;
    SetWindowPos(h, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
/// A window of `w` x `h` client pixels at the DPI of the screen with the mouse, no taller than that screen.
static HWND makeWindow(const wchar_t* cls, const wchar_t* title, DWORD style, int w, int h) {
    POINT p; GetCursorPos(&p); MONITORINFO mi = {sizeof(mi)}; GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &mi);
    HWND win = CreateWindowExW(0, cls, title, style, mi.rcWork.left, mi.rcWork.top, 100, 100, nullptr, nullptr, _inst, nullptr);
    useDpi(win);
    RECT r = {0, 0, S(w), S(h)}; AdjustWindowRectExForDpi(&r, style, FALSE, 0, _dpi);
    int height = std::min((int)(r.bottom - r.top), (int)(mi.rcWork.bottom - mi.rcWork.top));
    SetWindowPos(win, nullptr, 0, 0, r.right - r.left, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    return win;
}
static void bringToFront(HWND h) { ShowWindow(h, SW_SHOW); SetForegroundWindow(h); }
static std::wstring menuText(const std::wstring& s) { std::wstring t2; for (wchar_t c : s) { t2 += c; if (c == L'&') t2 += L'&'; } return t2; }   // && shows one &

/// Double-buffered painting of a window.
struct Paint {
    HWND h; PAINTSTRUCT ps; HDC dc, mem; HBITMAP bmp; HGDIOBJ old; RECT rc;
    explicit Paint(HWND w, COLORREF bg) : h(w) {
        dc = BeginPaint(h, &ps); GetClientRect(h, &rc);
        mem = CreateCompatibleDC(dc); bmp = CreateCompatibleBitmap(dc, std::max(1, (int)rc.right), std::max(1, (int)rc.bottom)); old = SelectObject(mem, bmp);
        HBRUSH b = CreateSolidBrush(bg); FillRect(mem, &rc, b); DeleteObject(b); SetBkMode(mem, TRANSPARENT);
    }
    ~Paint() { BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY); SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem); EndPaint(h, &ps); }
};

// Lines of text with links, drawn by hand so they can be centred (About) and hit-tested.
struct Seg { std::wstring text; std::wstring url; HFONT font; COLORREF color; };
struct Link { RECT r; std::wstring url; };
static int drawSegs(HDC dc, const std::vector<Seg>& segs, int x, int y, int width, bool center, std::vector<Link>& links) {
    int total = 0, h = 0;
    for (auto& s : segs) { total += textWidth(dc, s.font, s.text); TEXTMETRICW tm; GetTextMetricsW(dc, &tm); h = std::max(h, (int)tm.tmHeight); }
    int cx = center ? x + (width - total) / 2 : x;
    SetBkMode(dc, TRANSPARENT);
    for (auto& s : segs) {
        int w = textWidth(dc, s.font, s.text); SetTextColor(dc, s.url.empty() ? s.color : P.accent);
        TextOutW(dc, cx, y, s.text.c_str(), (int)s.text.size());
        if (!s.url.empty()) links.push_back({{cx, y, cx + w, y + h}, s.url});
        cx += w;
    }
    return h;
}
static const Link* linkAt(const std::vector<Link>& links, LPARAM lp) { POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}; for (auto& l : links) if (PtInRect(&l.r, p)) return &l; return nullptr; }

// ---- custom controls -----------------------------------------------------------------------
// The background a control sits on (a card, a page). Stored as colour + 1 so 0 means "card".
static COLORREF bgOf(HWND h) { UINT_PTR v = (UINT_PTR)GetPropW(h, L"vkbg"); return v ? (COLORREF)(v - 1) : P.card; }
static void setBg(HWND h, COLORREF c) { SetPropW(h, L"vkbg", (HANDLE)(UINT_PTR)(c + 1)); }
static void notifyParent(HWND h) { SendMessageW(GetParent(h), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(h), BN_CLICKED), (LPARAM)h); }
static bool hovered(HWND h) { return GetPropW(h, L"vkhover") != nullptr; }
/// Hover tracking for the controls that light up under the mouse.
static void trackHover(HWND h, UINT m) {
    if (m == WM_MOUSEMOVE && !hovered(h)) { SetPropW(h, L"vkhover", (HANDLE)1); TRACKMOUSEEVENT te = {sizeof(te), TME_LEAVE, h, 0}; TrackMouseEvent(&te); InvalidateRect(h, nullptr, FALSE); }
    else if (m == WM_MOUSELEAVE) { RemovePropW(h, L"vkhover"); InvalidateRect(h, nullptr, FALSE); }
}
static void dropProps(HWND h) { for (const wchar_t* p : {L"vkbg", L"vkdown", L"vkmenu", L"vkhover", L"vkkeys"}) RemovePropW(h, p); }

// Toggle switch (Windows 11): "On"/"Off" then the switch. GWLP_USERDATA = on/off; BN_CLICKED to the parent on change.
static LRESULT CALLBACK toggleProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    trackHover(h, m);
    switch (m) {
    case WM_PAINT: {
        useDpi(h); Paint p(h, bgOf(h)); Graphics g(p.mem); g.SetSmoothingMode(SmoothingModeAntiAlias);
        bool on = GetWindowLongPtrW(h, GWLP_USERDATA) != 0, enabled = IsWindowEnabled(h), hov = hovered(h) && enabled;
        float sw = SF(40), sh = SF(20), sx = p.rc.right - sw - 1, sy = (p.rc.bottom - sh) / 2;
        BYTE a = enabled ? 255 : 100;
        if (on) roundRect(g, RectF(sx, sy, sw, sh), sh / 2, gp(hov ? P.accentDown : P.accent, a), Color(0, 0, 0, 0));
        else roundRect(g, RectF(sx + 0.5f, sy + 0.5f, sw - 1, sh - 1), sh / 2, gp(hov ? P.ctrlDown : bgOf(h), a), gp(P.toggleOff, a), SF(1));
        float d = SF(hov ? 14.0f : 12.0f), kx = on ? sx + sw - d - (sh - d) / 2 : sx + (sh - d) / 2;
        SolidBrush knob(on ? gp(P.onAccent, a) : gp(P.toggleOff, a)); g.FillEllipse(&knob, kx, sy + (sh - d) / 2, d, d);
        RECT tr = {0, 0, (LONG)(sx - SF(10)), p.rc.bottom};
        text(p.mem, on ? t("on") : t("off"), tr, F->body, enabled ? P.text : P.tertiary, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
        if (GetFocus() == h && GetPropW(h, L"vkkeys")) { roundRect(g, RectF(sx - SF(3), sy - SF(3), sw + SF(6), sh + SF(6)), sh / 2 + SF(3), Color(0, 0, 0, 0), gp(P.text), SF(1.5f)); }
        return 0; }
    case WM_LBUTTONUP: case WM_KEYUP:
        if (m == WM_KEYUP && w != VK_SPACE) break;
        if (!IsWindowEnabled(h)) return 0;
        if (m == WM_KEYUP) SetPropW(h, L"vkkeys", (HANDLE)1); else RemovePropW(h, L"vkkeys");
        SetWindowLongPtrW(h, GWLP_USERDATA, !GetWindowLongPtrW(h, GWLP_USERDATA)); InvalidateRect(h, nullptr, FALSE);
        notifyParent(h); return 0;
    case WM_LBUTTONDOWN: SetFocus(h); return 0;
    case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_ENABLE: InvalidateRect(h, nullptr, FALSE); break;
    case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, IsWindowEnabled(h) ? IDC_HAND : IDC_ARROW)); return TRUE;
    case WM_NCDESTROY: dropProps(h); RemovePropW(h, L"vkkeys"); break;
    }
    return DefWindowProcW(h, m, w, l);
}
static bool toggleOn(HWND h) { return GetWindowLongPtrW(h, GWLP_USERDATA) != 0; }
static void setToggle(HWND h, bool on) { SetWindowLongPtrW(h, GWLP_USERDATA, on); InvalidateRect(h, nullptr, FALSE); }

// The typing mode: two segments, Vietnamese | English (· French). GWLP_USERDATA = selected index; BN_CLICKED on change.
static LRESULT CALLBACK segProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PAINT: {
        useDpi(h); Paint p(h, bgOf(h)); Graphics g(p.mem); g.SetSmoothingMode(SmoothingModeAntiAlias);
        roundRect(g, RectF(0.5f, 0.5f, (float)p.rc.right - 1, (float)p.rc.bottom - 1), SF(7), gp(P.ctrlDown), gp(P.border));
        int sel = (int)GetWindowLongPtrW(h, GWLP_USERDATA); float half = p.rc.right / 2.0f;
        roundRect(g, RectF(sel * half + SF(3), SF(3), half - SF(6), (float)p.rc.bottom - SF(6)), SF(5), gp(P.accent), Color(0, 0, 0, 0));
        std::wstring labels[2] = {t("mode.vi"), otherModeName()};
        for (int i = 0; i < 2; i++) { RECT r = {(LONG)(i * half), 0, (LONG)((i + 1) * half), p.rc.bottom}; text(p.mem, labels[i], r, i == sel ? F->bodySemi : F->body, i == sel ? P.onAccent : P.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE); }
        return 0; }
    case WM_LBUTTONUP: { RECT rc; GetClientRect(h, &rc); int i = GET_X_LPARAM(l) < rc.right / 2 ? 0 : 1;
        if (i != (int)GetWindowLongPtrW(h, GWLP_USERDATA)) { SetWindowLongPtrW(h, GWLP_USERDATA, i); InvalidateRect(h, nullptr, FALSE); notifyParent(h); }
        return 0; }
    case WM_KEYDOWN: if (w == VK_LEFT || w == VK_RIGHT) { int i = w == VK_LEFT ? 0 : 1; if (i != (int)GetWindowLongPtrW(h, GWLP_USERDATA)) { SetWindowLongPtrW(h, GWLP_USERDATA, i); InvalidateRect(h, nullptr, FALSE); notifyParent(h); } } return 0;
    case WM_GETDLGCODE: return DLGC_WANTARROWS;
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE;
    case WM_NCDESTROY: dropProps(h); break;
    }
    return DefWindowProcW(h, m, w, l);
}

// Push button: "accent" (brand fill, GWLP_USERDATA = 1) or standard; with "vkmenu" a pull-down (title, then a chevron).
static LRESULT CALLBACK buttonProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    trackHover(h, m);
    switch (m) {
    case WM_PAINT: {
        useDpi(h); Paint p(h, bgOf(h)); Graphics g(p.mem); g.SetSmoothingMode(SmoothingModeAntiAlias);
        bool accent = GetWindowLongPtrW(h, GWLP_USERDATA) != 0, enabled = IsWindowEnabled(h), down = GetPropW(h, L"vkdown") != nullptr, hov = hovered(h);
        RectF r(0.5f, 0.5f, (float)p.rc.right - 1, (float)p.rc.bottom - 1);
        if (accent) roundRect(g, r, SF(5), gp(down || hov ? P.accentDown : P.accent, enabled ? 255 : 90), Color(0, 0, 0, 0));
        else roundRect(g, r, SF(5), gp(down ? P.ctrlDown : hov ? mix(P.ctrl, P.ctrlDown, 0.5f) : P.ctrl), gp(P.ctrlBorder));
        wchar_t tx[128]; GetWindowTextW(h, tx, 128);
        RECT tr = p.rc;
        if (GetPropW(h, L"vkmenu")) {
            tr.left += S(12); tr.right -= S(30);
            float cx = (float)p.rc.right - SF(16), cy = p.rc.bottom / 2.0f;
            Pen pen(gp(accent ? P.onAccent : (enabled ? P.secondary : P.tertiary)), SF(1.4f));
            PointF pts[3] = {{cx - SF(4), cy - SF(2)}, {cx, cy + SF(2)}, {cx + SF(4), cy - SF(2)}}; g.DrawLines(&pen, pts, 3);
            text(p.mem, tx, tr, F->body, accent ? P.onAccent : (enabled ? P.text : P.tertiary), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else text(p.mem, tx, tr, accent ? F->bodySemi : F->body, accent ? P.onAccent : (enabled ? P.text : P.tertiary), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (GetFocus() == h && GetPropW(h, L"vkkeys")) roundRect(g, RectF(SF(2), SF(2), p.rc.right - SF(4), p.rc.bottom - SF(4)), SF(4), Color(0, 0, 0, 0), gp(accent ? P.onAccent : P.text), SF(1.2f));
        return 0; }
    case WM_LBUTTONDOWN: SetPropW(h, L"vkdown", (HANDLE)1); RemovePropW(h, L"vkkeys"); SetCapture(h); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: {
        bool was = GetPropW(h, L"vkdown") != nullptr; RemovePropW(h, L"vkdown"); ReleaseCapture(); InvalidateRect(h, nullptr, FALSE);
        RECT rc; GetClientRect(h, &rc); POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (was && PtInRect(&rc, pt) && IsWindowEnabled(h)) notifyParent(h);
        return 0; }
    case WM_KEYUP: if ((w == VK_SPACE || w == VK_RETURN) && IsWindowEnabled(h)) { SetPropW(h, L"vkkeys", (HANDLE)1); InvalidateRect(h, nullptr, FALSE); notifyParent(h); } return 0;
    case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_ENABLE: InvalidateRect(h, nullptr, FALSE); break;
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, IDC_ARROW)); return TRUE;
    case WM_NCDESTROY: dropProps(h); RemovePropW(h, L"vkkeys"); break;
    }
    return DefWindowProcW(h, m, w, l);
}

// Shortcut recorder (HotkeyRecorder.swift): click it, press a combination. The switch shortcut also takes modifiers
// alone (Ctrl+Shift); the emoji shortcut needs a key with Ctrl, Alt or Win.
struct Recorder { const wchar_t* pref; bool modsOnly; bool recording; int value; };
static Recorder* rec(HWND h) { return (Recorder*)GetWindowLongPtrW(h, GWLP_USERDATA); }
static void afterHotkeyChange();
static void commitRecorder(HWND h, int value) {
    Recorder* r = rec(h);
    if (!r->modsOnly) {   // the emoji shortcut: a key with Ctrl/Alt/Win, and not the language switch
        if (!(value & 0x700)) return;
        if ((value & 0xFFF) == (currentHotkey() & 0xFFF)) return;
        r->value = value & ~0x8000;
    } else {              // the language switch: not the emoji picker's keys (only while the picker is on)
        if (prefs::getInt(L"EmojiPicker", 0) && (value & 0xFFF) == (prefs::getInt(L"EmojiHotkey", 0) & 0xFFF)) return;
        r->value = value | (currentHotkey() & 0x8000);
    }
    r->recording = false; prefs::setInt(r->pref, r->value); core::reloadSettings(); InvalidateRect(h, nullptr, FALSE);
    notifyParent(h);
    afterHotkeyChange();
}
static bool isModVk(DWORD vk) { return vk == VK_CONTROL || vk == VK_MENU || vk == VK_SHIFT || vk == VK_LWIN || vk == VK_RWIN || vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_LMENU || vk == VK_RMENU || vk == VK_LSHIFT || vk == VK_RSHIFT; }
static LRESULT CALLBACK hotkeyProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Recorder* r = rec(h);
    trackHover(h, m);
    switch (m) {
    case WM_PAINT: {
        useDpi(h); Paint p(h, bgOf(h)); Graphics g(p.mem); g.SetSmoothingMode(SmoothingModeAntiAlias);
        bool recording = r && r->recording;
        RectF rr(0.5f, 0.5f, (float)p.rc.right - 1, (float)p.rc.bottom - 1);
        roundRect(g, rr, SF(5), gp(recording ? P.card : hovered(h) ? mix(P.ctrl, P.ctrlDown, 0.5f) : P.ctrl), gp(recording ? P.accent : P.ctrlBorder), recording ? SF(2) : SF(1));
        if (!recording) { Pen kb(gp(P.secondary), SF(1.2f)); float kx = SF(12), ky = p.rc.bottom / 2.0f - SF(5); g.DrawRectangle(&kb, kx, ky, SF(14), SF(10)); g.DrawLine(&kb, kx + SF(3), ky + SF(7), kx + SF(11), ky + SF(7)); }
        std::wstring tx = recording ? t("rec.recording") : (r && r->value == 0) ? t("rec.none") : hotkeyDisplay(r ? r->value : 0);
        RECT tr = p.rc; if (!recording) tr.left += S(20);
        text(p.mem, tx, tr, recording ? F->body : F->bodySemi, recording ? P.accent : (r && r->value == 0 ? P.secondary : P.text), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return 0; }
    case WM_LBUTTONUP: if (r) { if (r->recording) { r->recording = false; } else { SetFocus(h); r->recording = true; } InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_KILLFOCUS: if (r) r->recording = false; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_GETDLGCODE: return r && r->recording ? DLGC_WANTALLKEYS : 0;   // Tab moves on unless it records
    case WM_CHAR: case WM_SYSCHAR: return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: {
        if (!r) return 0;
        if (!r->recording) { if (w == VK_SPACE || w == VK_RETURN) { r->recording = true; InvalidateRect(h, nullptr, FALSE); } else if (w == VK_TAB) return DefWindowProcW(h, m, w, l); return 0; }
        DWORD vk = (DWORD)w;
        bool ctrl = GetKeyState(VK_CONTROL) < 0, alt = GetKeyState(VK_MENU) < 0, shift = GetKeyState(VK_SHIFT) < 0, win = GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0;
        if (vk == VK_ESCAPE && !ctrl && !alt && !win && !shift) { r->recording = false; InvalidateRect(h, nullptr, FALSE); return 0; }   // Esc cancels
        if (isModVk(vk)) return 0;   // modifiers alone: committed on key-up
        int key = (int)engineKey(vk); if (key == KEY_EMPTY) return 0;
        if (!(ctrl || alt || win || shift)) return 0;   // a key alone is not a shortcut
        commitRecorder(h, key | (ctrl ? 0x100 : 0) | (alt ? 0x200 : 0) | (win ? 0x400 : 0) | (shift ? 0x800 : 0));
        return 0; }
    case WM_KEYUP: case WM_SYSKEYUP: {
        if (!r || !r->recording || !r->modsOnly) return 0;
        DWORD vk = (DWORD)w; if (!isModVk(vk)) return 0;
        // modifiers only: the combination that was held when the first one is released, at least two of them
        int mods = (vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_CONTROL || GetKeyState(VK_CONTROL) < 0 ? 0x100 : 0) | (vk == VK_LMENU || vk == VK_RMENU || vk == VK_MENU || GetKeyState(VK_MENU) < 0 ? 0x200 : 0) |
                   (vk == VK_LWIN || vk == VK_RWIN || GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0 ? 0x400 : 0) | (vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_SHIFT || GetKeyState(VK_SHIFT) < 0 ? 0x800 : 0);
        int n = !!(mods & 0x100) + !!(mods & 0x200) + !!(mods & 0x400) + !!(mods & 0x800);
        if (n < 2) return 0;
        commitRecorder(h, 0xFE | mods); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE;
    case WM_NCDESTROY: delete r; SetWindowLongPtrW(h, GWLP_USERDATA, 0); dropProps(h); break;
    }
    return DefWindowProcW(h, m, w, l);
}

// Sidebar navigation (Windows 11 Settings): an icon and a title per page; the selected one on a tinted pill with an
// accent bar. GWLP_USERDATA = selected index; BN_CLICKED on change; the arrow keys move.
struct NavDef { const wchar_t* id; const char* title; wchar_t icon; };
static const NavDef NAV[] = {   // Segoe Fluent Icons: Settings, Switch, Font, Characters, LightningBolt, Emoji2, Blocked
    {L"general", "nav.general", 0xE713}, {L"auto", "nav.auto", 0xE8AB}, {L"viet", "nav.viet", 0xE8D2}, {L"accents", "nav.accents", 0xE8C1},
    {L"shortcuts", "nav.shortcuts", 0xE945}, {L"emoji", "nav.emoji", 0xE76E}, {L"excluded", "nav.excluded", 0xE733}};
enum { T_GENERAL, T_AUTO, T_VIET, T_ACCENTS, T_SHORTCUTS, T_EMOJI, T_EXCLUDED };
static const int NAV_COUNT = 7, NAV_H = 40, NAV_GAP = 4;
static bool _navKeys = false;   // the nav was last used with the arrow keys: show the focus ring
static LRESULT CALLBACK navProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    int sel = (int)GetWindowLongPtrW(h, GWLP_USERDATA);
    auto select = [&](int i) {
        if (i < 0 || i >= NAV_COUNT || i == sel) return;
        SetWindowLongPtrW(h, GWLP_USERDATA, i); InvalidateRect(h, nullptr, FALSE); notifyParent(h);
    };
    auto itemAt = [&](int y) { useDpi(h); int i = y / S(NAV_H + NAV_GAP); return y - i * S(NAV_H + NAV_GAP) < S(NAV_H) ? i : -1; };
    switch (m) {
    case WM_PAINT: {
        useDpi(h); Paint p(h, P.bg); Graphics g(p.mem); g.SetSmoothingMode(SmoothingModeAntiAlias);
        int hot = (int)(INT_PTR)GetPropW(h, L"vkhot") - 1;
        for (int i = 0; i < NAV_COUNT; i++) {
            int y = i * S(NAV_H + NAV_GAP); bool on = i == sel;
            if (on || i == hot) roundRect(g, RectF(0, (float)y, (float)p.rc.right, (float)S(NAV_H)), SF(6), gp(on ? P.navSel : P.navHover), Color(0, 0, 0, 0));
            if (on) roundRect(g, RectF(0, y + SF(12), SF(3), SF(NAV_H - 24)), SF(1.5f), gp(P.accent), Color(0, 0, 0, 0));
            RECT ir = {S(14), y, S(14) + S(20), y + S(NAV_H)}; text(p.mem, std::wstring(1, NAV[i].icon), ir, F->icon, on ? P.accent : P.secondary, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            RECT tr = {S(46), y, p.rc.right - S(8), y + S(NAV_H)}; text(p.mem, t(NAV[i].title), tr, on ? F->bodySemi : F->body, P.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (on && GetFocus() == h && _navKeys) roundRect(g, RectF(SF(1), y + SF(1), p.rc.right - SF(2), SF(NAV_H) - SF(2)), SF(6), Color(0, 0, 0, 0), gp(P.text), SF(1.5f));
        }
        return 0; }
    case WM_MOUSEMOVE: {
        int i = itemAt(GET_Y_LPARAM(l)); if ((int)(INT_PTR)GetPropW(h, L"vkhot") - 1 != i) { SetPropW(h, L"vkhot", (HANDLE)(INT_PTR)(i + 1)); InvalidateRect(h, nullptr, FALSE); }
        TRACKMOUSEEVENT te = {sizeof(te), TME_LEAVE, h, 0}; TrackMouseEvent(&te); return 0; }
    case WM_MOUSELEAVE: RemovePropW(h, L"vkhot"); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: _navKeys = false; SetFocus(h); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: select(itemAt(GET_Y_LPARAM(l))); return 0;
    case WM_KEYDOWN:
        if (w == VK_UP || w == VK_DOWN) { _navKeys = true; select(sel + (w == VK_UP ? -1 : 1)); InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_GETDLGCODE: return DLGC_WANTARROWS;
    case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE;
    case WM_NCDESTROY: RemovePropW(h, L"vkhot"); break;
    }
    return DefWindowProcW(h, m, w, l);
}

// A remove button: a circle with a minus, red under the mouse; BN_CLICKED to the parent.
static LRESULT CALLBACK minusProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    trackHover(h, m);
    switch (m) {
    case WM_PAINT: {
        useDpi(h); Paint p(h, bgOf(h)); Graphics g(p.mem); g.SetSmoothingMode(SmoothingModeAntiAlias);
        bool down = GetPropW(h, L"vkdown") != nullptr; COLORREF c = hovered(h) || down ? RGB(209, 67, 67) : P.secondary;
        float d = std::min(p.rc.right, p.rc.bottom) - SF(4), x = (p.rc.right - d) / 2, y = (p.rc.bottom - d) / 2;
        bool ring = GetFocus() == h && GetPropW(h, L"vkkeys"); if (ring) c = RGB(209, 67, 67);
        Pen pen(gp(c), SF(1.3f)); g.DrawEllipse(&pen, x, y, d, d); g.DrawLine(&pen, x + d * 0.3f, y + d / 2, x + d * 0.7f, y + d / 2);
        if (ring) { Pen rp(gp(P.text), SF(1.5f)); g.DrawEllipse(&rp, x - SF(1.5f), y - SF(1.5f), d + SF(3), d + SF(3)); }
        return 0; }
    case WM_LBUTTONDOWN: SetPropW(h, L"vkdown", (HANDLE)1); SetCapture(h); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: {
        bool was = GetPropW(h, L"vkdown") != nullptr; RemovePropW(h, L"vkdown"); ReleaseCapture(); InvalidateRect(h, nullptr, FALSE);
        RECT rc; GetClientRect(h, &rc); POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (was && PtInRect(&rc, pt)) notifyParent(h);
        return 0; }
    case WM_KEYUP: if (w == VK_SPACE || w == VK_RETURN || w == VK_DELETE) { SetPropW(h, L"vkkeys", (HANDLE)1); notifyParent(h); } return 0;   // reached with Tab
    case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE;
    case WM_NCDESTROY: dropProps(h); break;
    }
    return DefWindowProcW(h, m, w, l);
}

static LRESULT CALLBACK pageProc(HWND h, UINT m, WPARAM w, LPARAM l);
static void registerClasses(HINSTANCE inst) {
    static bool done = false; if (done) return; done = true;
    struct { const wchar_t* name; WNDPROC proc; } cls[] = {{L"BaKeyToggle", toggleProc}, {L"BaKeySegmented", segProc}, {L"BaKeyHotkey", hotkeyProc}, {L"BaKeyButton", buttonProc},
                                                         {L"BaKeyNav", navProc}, {L"BaKeyMinus", minusProc}, {L"BaKeyPage", pageProc}};
    for (auto& c : cls) { WNDCLASSW wc = {}; wc.lpfnWndProc = c.proc; wc.hInstance = inst; wc.lpszClassName = c.name; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc); }
}
/// Every text field: Ctrl+A selects all, Ctrl+Backspace deletes the word before the caret (a plain EDIT beeps or
/// types a box for them).
static LRESULT CALLBACK editKeysProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    switch (m) {
    case WM_CHAR:
        if (w == 1) { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }   // Ctrl+A
        if (w == 0x7F) {                                                 // Ctrl+Backspace
            DWORD a = 0, b = 0; SendMessageW(h, EM_GETSEL, (WPARAM)&a, (LPARAM)&b);
            if (a == b) {
                int n = GetWindowTextLengthW(h); std::wstring s(n + 1, 0); GetWindowTextW(h, &s[0], n + 1);
                DWORD i = std::min(a, (DWORD)n); while (i > 0 && iswspace(s[i - 1])) i--;
                if (i > 0 && iswalnum(s[i - 1])) { while (i > 0 && iswalnum(s[i - 1])) i--; } else if (i > 0) i--;
                SendMessageW(h, EM_SETSEL, i, b);
            }
            SendMessageW(h, EM_REPLACESEL, TRUE, (LPARAM)L""); core::resetTyping(); return 0;
        }
        break;
    case WM_NCDESTROY: RemoveWindowSubclass(h, editKeysProc, 0); break;
    }
    return DefSubclassProc(h, m, w, l);
}
static HWND makeChild(HWND parent, const wchar_t* cls, const wchar_t* tx, DWORD style, int x, int y, int w, int h, int id, HFONT fnt = nullptr) {
    HWND c = CreateWindowW(cls, tx, WS_CHILD | WS_VISIBLE | style, x, y, w, h, parent, (HMENU)(INT_PTR)id, nullptr, nullptr);
    if (c && _wcsicmp(cls, L"EDIT") == 0) SetWindowSubclass(c, editKeysProc, 0, 0);
    if (fnt) SendMessageW(c, WM_SETFONT, (WPARAM)fnt, TRUE); return c;
}
static HWND makeRecorder(HWND parent, const wchar_t* pref, bool modsOnly, int value, int x, int y, int w, int h, int id, COLORREF bg) {
    HWND c = makeChild(parent, L"BaKeyHotkey", L"", WS_TABSTOP, x, y, w, h, id); setBg(c, bg);
    SetWindowLongPtrW(c, GWLP_USERDATA, (LONG_PTR)new Recorder{pref, modsOnly, false, value});
    return c;
}
static HWND makeButton(HWND parent, const std::wstring& tx, bool accent, int x, int y, int w, int h, int id, COLORREF bg, bool menu = false) {
    HWND b = makeChild(parent, L"BaKeyButton", tx.c_str(), WS_TABSTOP, x, y, w, h, id); SetWindowLongPtrW(b, GWLP_USERDATA, accent); setBg(b, bg);
    if (menu) SetPropW(b, L"vkmenu", (HANDLE)1);
    return b;
}
static HWND makeToggle(HWND parent, bool on, int x, int y, int w, int h, int id, COLORREF bg) {
    HWND c = makeChild(parent, L"BaKeyToggle", L"", WS_TABSTOP, x, y, w, h, id); setBg(c, bg); setToggle(c, on); return c;
}
static void startRecording(HWND c) { if (Recorder* r = rec(c)) { SetFocus(c); r->recording = true; InvalidateRect(c, nullptr, FALSE); } }
static void destroyChildren(HWND h) { std::vector<HWND> kids; for (HWND c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) kids.push_back(c); for (HWND c : kids) DestroyWindow(c); }
/// A menu under a pull-down button; returns the chosen index or -1.
static int popupChoice(HWND owner, HWND button, const std::vector<std::wstring>& items, int sel) {
    HMENU m = CreatePopupMenu();
    for (size_t i = 0; i < items.size(); i++) AppendMenuW(m, MF_STRING | ((int)i == sel ? MF_CHECKED : 0), 1 + i, menuText(items[i]).c_str());
    RECT r; GetWindowRect(button, &r);
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN | TPM_NONOTIFY, r.left, r.bottom + S(2), 0, owner, nullptr);
    DestroyMenu(m); return cmd - 1;
}

// ---- main window -----------------------------------------------------------------------------------------
// A sidebar (wordmark, the typing mode with its shortcut, the pages) and the selected page: a title, a line on what it
// is for, then each setting as a card with its title, its explanation and its control. The page scrolls when it is
// taller than the window (a long list of excluded apps, a small screen). Reopens on the last page ("MainWindowTab").
enum { C_SEG = 200, C_HOTKEY, C_BEEP, C_AUTO, C_PAUSE, C_SMART, C_SITE, C_MARK, C_SPELL, C_RESTORE, C_LOGIN, C_UPDATE, C_LOGKEYS, C_EMOJI, C_EMOJIKEY, C_FEEDBACK, C_STYLE,
       C_TEEN, C_NAV, C_EXCL_ADD, C_EXCL_DEFAULTS, C_FRENCH, C_ACCENT, C_ACCENTMS, C_ACCTRY, C_UILANG, C_GUIDE, C_ABOUT, C_SC_ON, C_SC_KEY, C_SC_TEXT, C_SC_ADD, C_SC_TRY,
       C_SYNC, C_EXPORT, C_IMPORT, C_LEARN, C_LEARN_CLEAR, C_FRACC, C_CHAT,
       L_REFRESH = 300, L_OPEN, L_CLEAR, O_BACK = 500, O_NEXT, O_REC, O_BEEP, O_EMOJI, O_EMOJIKEY, O_ACCTRY, O_EDIT = 520, C_EXCL_REMOVE = 600, C_SC_REMOVE = 2000, C_LEARN_REMOVE = 4000 };
static const UINT WM_REBUILD = WM_APP + 20;
static const UINT WM_UILANG_TRAY = WM_APP + 8;   // to the tray window: the interface language changed (main.cpp)
static const int WIN_W = 860, WIN_H = 620, SB = 256, PX = 32, PR = 36;   // logical pixels; SB = sidebar width
static HWND _win, _seg, _nav, _page, _logWin, _logList, _logSummary, _logGrid, _aboutWin, _onbWin, _ackWin, _tooltip;
static std::map<int, HWND> _ctl;
struct PRow { int y, h; std::wstring title, desc; int ctlId; HICON icon; bool muted; };
struct PHead { int y; std::wstring text; };
enum ArtKind { ART_ACCENT_HERO, ART_ACCENT_LETTERS };
struct PArt { int y, h; ArtKind kind; };   // painted illustrations (the accents page)
static std::vector<PRow> _rows; static std::vector<PHead> _heads; static std::vector<PArt> _arts;
static std::wstring _pageTitle, _pageSub; static int _subY = 0, _subH = 0;
static int _tab = 0;                     // index into NAV
static int _scroll = 0, _contentH = 0;   // the page's scroll offset and height (pixels)
static int _dragFrom = -1, _dragScroll = 0;
static std::vector<std::wstring> _exclShown;   // the excluded entries listed, in the order of their remove buttons
// The excluded apps that are installed, found on a worker: finding them reads the Start menu's shortcuts, and one can
// point at a slow network share, while this thread also runs the keyboard hook. The page shows the last ones found.
struct ExclApp { std::wstring entry, path, name; HICON icon; };
static std::vector<ExclApp> _exclApps;
static const UINT WM_EXCLAPPS = WM_APP + 31;   // a look finished: wParam = its generation, lParam = new std::vector<ExclApp>
static unsigned _exclGeneration = 0;           // the latest look; a slower earlier one must not overwrite it
static void freeExclApps(std::vector<ExclApp>& apps) { for (auto& a : apps) if (a.icon) DestroyIcon(a.icon); apps.clear(); }
static void lookForInstalled(bool again) {   // again: the page opened, so look on disk again (an app may have been installed)
    unsigned gen = ++_exclGeneration; HWND win = _win; std::vector<std::wstring> entries = excluded::all(); int px = S(20);
    std::thread([gen, win, entries, again, px] {
        if (again) excluded::refreshInstalled();
        auto* apps = new std::vector<ExclApp>();
        for (auto& e : entries) {   // installed apps only; the others stay excluded in case they get installed
            std::wstring path = excluded::installedPath(e); if (path.empty()) continue;
            HICON ic = nullptr; PrivateExtractIconsW(path.c_str(), 0, px, px, &ic, nullptr, 1, 0);
            apps->push_back({e, path, excluded::displayName(path), ic});
        }
        if (!PostMessageW(win, WM_EXCLAPPS, gen, (LPARAM)apps)) { freeExclApps(*apps); delete apps; }   // the window closed meanwhile
    }).detach();
}
static std::deque<std::wstring> _tipTexts;     // tooltip strings made at run time (the tooltip keeps a pointer)
static void addTip(HWND ctl, const wchar_t* tx) {
    if (!_tooltip) { _tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASS, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, _page, nullptr, nullptr, nullptr); SendMessageW(_tooltip, TTM_SETMAXTIPWIDTH, 0, S(360)); }
    TOOLINFOW ti = {sizeof(ti)}; ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS; ti.hwnd = _page; ti.uId = (UINT_PTR)ctl; ti.lpszText = (LPWSTR)tx; SendMessageW(_tooltip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

// Page layout, in pixels of the page (unscrolled).
static int _y;
static int cardW() { RECT rc; GetClientRect(_page, &rc); return rc.right - S(PX) - S(PR); }
static void section(const std::wstring& title) { if (!_heads.empty() || _y > _subY + _subH + S(24)) _y += S(14); _heads.push_back({_y, title}); _y += S(28); }
/// A setting card: its title and explanation on the left, room for a `cw` x `ch` control on the right.
/// Returns the control's position.
static POINT addRow(const std::wstring& title, const std::wstring& desc, int cw, int ch, int id, HICON icon = nullptr) {
    int left = S(18) + (icon ? S(32) : 0), descW = cardW() - left - S(18) - (cw ? cw + S(20) : 0);
    int th = S(20), dh = desc.empty() ? 0 : textHeight(F->caption, desc, descW) + (hasEmoji(desc) ? S(4) : 0);
    int h = std::max(S(desc.empty() ? 52 : 66), S(14) + th + (dh ? S(2) + dh : 0) + S(14));
    _rows.push_back({_y, h, title, desc, id, icon, false});
    POINT p = {S(PX) + cardW() - S(18) - cw, _y + (h - ch) / 2};
    _y += h + S(4);
    return p;
}
static HWND pageChild(const wchar_t* cls, const wchar_t* tx, DWORD style, POINT p, int w, int h, int id) { HWND c = makeChild(_page, cls, tx, style, p.x, p.y, w, h, id); setBg(c, P.card); _ctl[id] = c; return c; }
static HWND toggleRow(const std::wstring& title, const std::wstring& desc, int id, bool on) {
    int w = S(28) + std::max(textWidth(F->body, t("on")), textWidth(F->body, t("off"))) + S(52);
    POINT p = addRow(title, desc, w, S(26), id); HWND c = pageChild(L"BaKeyToggle", L"", WS_TABSTOP, p, w, S(26), id); setToggle(c, on); return c;
}
static HWND recorderRow(const std::wstring& title, const std::wstring& desc, const wchar_t* pref, bool modsOnly, int value, int id) {
    POINT p = addRow(title, desc, S(170), S(34), id);
    HWND c = makeRecorder(_page, pref, modsOnly, value, p.x, p.y, S(170), S(34), id, P.card); _ctl[id] = c; return c;
}
static HWND dropdownRow(const std::wstring& title, const std::wstring& desc, int id, const std::vector<std::wstring>& items, int sel) {
    int w = S(150); for (auto& it : items) w = std::max(w, textWidth(F->body, it) + S(48));
    POINT p = addRow(title, desc, w, S(34), id);
    HWND b = makeButton(_page, items[std::max(0, std::min(sel, (int)items.size() - 1))], false, p.x, p.y, w, S(34), id, P.card, true); _ctl[id] = b; return b;
}
static HWND buttonRow(const std::wstring& title, const std::wstring& desc, int id, const std::wstring& label) {
    int w = std::max(S(100), textWidth(F->body, label) + S(36));
    POINT p = addRow(title, desc, w, S(34), id);
    HWND b = makeButton(_page, label, false, p.x, p.y, w, S(34), id, P.card); _ctl[id] = b; return b;
}

static bool hasCtl(int id) { auto it = _ctl.find(id); return it != _ctl.end() && it->second; }
static void refreshEnabled() {
    if (hasCtl(C_AUTO) && hasCtl(C_PAUSE)) EnableWindow(_ctl[C_PAUSE], toggleOn(_ctl[C_AUTO]));
    if (hasCtl(C_SMART) && hasCtl(C_SITE)) EnableWindow(_ctl[C_SITE], toggleOn(_ctl[C_SMART]));
    if (hasCtl(C_SMART) && hasCtl(C_CHAT)) EnableWindow(_ctl[C_CHAT], toggleOn(_ctl[C_SMART]));
    if (hasCtl(C_ACCENT) && hasCtl(C_ACCENTMS)) EnableWindow(_ctl[C_ACCENTMS], toggleOn(_ctl[C_ACCENT]));
    if (hasCtl(C_FRACC)) EnableWindow(_ctl[C_FRACC], frenchOn());   // French words are told apart only with French on
    if (hasCtl(C_SPELL) && hasCtl(C_RESTORE)) EnableWindow(_ctl[C_RESTORE], toggleOn(_ctl[C_SPELL]));
    for (auto& r : _rows) r.muted = r.ctlId && hasCtl(r.ctlId) && !IsWindowEnabled(_ctl[r.ctlId]);
    if (_page) InvalidateRect(_page, nullptr, FALSE);
}
/// Same key and modifiers: the beep bit and the default's legacy high bits (0x7A000206) don't count (Hotkey.sameKeys).
static bool sameKeys(int a, int b) { return (a & 0xFFF) == (b & 0xFFF); }

static void paintMain(HWND h) {
    useDpi(h); Paint p(h, P.bg); Graphics g(p.mem); g.SetSmoothingMode(SmoothingModeAntiAlias);
    // header: icon + wordmark
    HICON icon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, S(32), S(32), LR_DEFAULTCOLOR);
    if (icon) { DrawIconEx(p.mem, S(22), S(22), icon, S(32), S(32), 0, nullptr, DI_NORMAL); DestroyIcon(icon); }
    TEXTMETRICW tm; SelectObject(p.mem, F->wordmark); GetTextMetricsW(p.mem, &tm);
    drawWordmark(p.mem, F->wordmark, S(64), S(22) + (S(32) - tm.tmHeight) / 2);
    // the typing mode: a card with the switch and its shortcut
    card(g, S(16), S(74), S(SB - 32), S(116));
    RECT lr = {S(30), S(84), S(SB - 30), S(104)}; text(p.mem, t("mode.label"), lr, F->tinySemi, P.secondary);
    RECT hr = {S(30), S(150), S(SB - 30), S(178)};
    text(p.mem, f("hint", {hotkeyDisplay(currentHotkey())}), hr, F->tiny, P.secondary, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    // footer: the version
    RECT vr = {S(24), p.rc.bottom - S(36), S(SB - 16), p.rc.bottom - S(14)};
    text(p.mem, std::wstring(i18n::appName()) + L" " VIKEY_VERSION_W, vr, F->tiny, P.tertiary);
}

// The accents page: a picture of the picker as it opens (a held key, then its row of accented forms), and every letter
// that has accents with its forms, in the picker's order.
static int drawKeycap(Graphics& g, HDC mem, const std::wstring& k, int x, int y, int hgt, HFONT fnt, int minW = 0) {
    int kw = std::max(minW, textWidth(mem, fnt, k) + S(16));
    roundRect(g, RectF((float)x, (float)y, (float)kw, (float)hgt), SF(6), gp(P.keycap), gp(P.ctrlBorder));
    Pen under(gp(P.ctrlBorder), SF(2)); g.DrawLine(&under, x + SF(5), (float)(y + hgt), x + kw - SF(5), (float)(y + hgt));
    RECT kr = {x, y, x + kw, y + hgt}; text(mem, k, kr, fnt, P.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE); return kw;
}
static void drawPickerMock(Graphics& g, HDC mem, const std::wstring& forms, int x, int y, int maxW) {
    // like AccentPicker.cpp: a rounded bubble, each form with its number, the first one on an indigo pill
    int n = (int)std::min<size_t>(forms.size(), 7), cell = S(40), pad = S(6);
    int w = std::min(maxW, n * cell + 2 * pad), hgt = S(56);
    for (int i = 3; i >= 1; i--) roundRect(g, RectF((float)x, (float)(y + i), (float)w, (float)hgt), SF(10), Color((BYTE)(P.dark ? 40 : 14), 0, 0, 0), Color(0, 0, 0, 0));
    roundRect(g, RectF((float)x, (float)y, (float)w, (float)hgt), SF(10), gp(P.card), gp(P.border));
    for (int i = 0; i < n; i++) {
        int cx = x + pad + i * cell; if (cx + cell > x + w) break;
        bool sel = i == 0;
        if (sel) roundRect(g, RectF((float)cx + SF(2), (float)y + SF(6), (float)cell - SF(4), (float)hgt - SF(12)), SF(7), gp(P.accent), Color(0, 0, 0, 0));
        RECT cr = {cx, y + S(6), cx + cell, y + S(34)}; text(mem, std::wstring(1, forms[i]), cr, F->onbTitle, sel ? P.onAccent : P.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT nr = {cx, y + S(33), cx + cell, y + S(48)}; text(mem, std::to_wstring(i + 1), nr, F->tiny, sel ? P.onAccent : P.tertiary, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}
static void paintAccentHero(Graphics& g, HDC mem, int x0, int y, int cw, int hgt) {
    card(g, x0, y, cw, hgt);
    // left: the held key, with "hold" under it
    int kx = x0 + S(28), ky = y + S(40);
    drawKeycap(g, mem, L"E", kx, ky, S(52), F->onbTitle, S(52));
    RECT hr = {kx - S(20), ky + S(60), kx + S(72), ky + S(80)}; text(mem, t("acc.hold"), hr, F->tinySemi, P.accent, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    // an arc around the key: the hold filling up
    Pen ring(gp(P.accent), SF(2.5f)); ring.SetStartCap(LineCapRound); ring.SetEndCap(LineCapRound);
    g.DrawArc(&ring, kx - SF(8), ky - SF(8), SF(68), SF(68), -90, 270);
    // arrow, then the picker
    int ax = kx + S(52) + S(22);
    RECT ar = {ax, ky, ax + S(30), ky + S(52)}; text(mem, L"\u2192", ar, F->onbTitle, P.tertiary, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    int px = ax + S(44);
    drawPickerMock(g, mem, accent::candidates(L'e'), px, ky - S(2), x0 + cw - S(24) - px);
    RECT cap = {px, ky + S(60), x0 + cw - S(24), ky + S(80)}; text(mem, t("acc.hero"), cap, F->caption, P.secondary, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    RECT top = {x0 + S(28), y + S(12), x0 + cw - S(24), y + S(30)}; text(mem, t("acc.hero.title"), top, F->section, P.text, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}
static void paintAccentLetters(Graphics& g, HDC mem, int x0, int y, int cw, int hgt) {
    card(g, x0, y, cw, hgt);
    static const wchar_t LETTERS[] = L"eaiouc" L"nyszld";
    int colW = (cw - S(36)) / 2;
    for (int i = 0; i < 12; i++) {
        int x = x0 + S(18) + (i / 6) * colW, ry = y + S(14) + (i % 6) * S(36);
        int kw = drawKeycap(g, mem, std::wstring(1, LETTERS[i]), x, ry, S(26), F->monoBold, S(30));
        std::wstring forms = accent::candidates(LETTERS[i]), spaced;
        for (size_t j = 0; j < forms.size(); j++) { if (j) spaced += L"  "; spaced += forms[j]; }
        RECT fr = {x + kw + S(14), ry, x + colW - S(8), ry + S(26)}; text(mem, spaced, fr, F->section, P.text, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    }
}

static void paintPage(HWND h) {
    useDpi(h); Paint p(h, P.bg); Graphics g(p.mem); g.SetSmoothingMode(SmoothingModeAntiAlias);
    int dy = -_scroll, cw = p.rc.right - S(PX) - S(PR), x0 = S(PX);
    RECT tr = {x0, S(26) + dy, x0 + cw, S(66) + dy}; text(p.mem, _pageTitle, tr, F->pageTitle, P.text);
    RECT sr = {x0, _subY + dy, x0 + cw, _subY + _subH + dy}; text(p.mem, _pageSub, sr, F->caption, P.secondary, DT_LEFT | DT_WORDBREAK);
    for (auto& hd : _heads) { RECT r = {x0 + S(2), hd.y + dy, x0 + cw, hd.y + S(22) + dy}; text(p.mem, hd.text, r, F->section, P.text); }
    for (auto& a : _arts) {
        int y = a.y + dy; if (y > p.rc.bottom || y + a.h < 0) continue;
        if (a.kind == ART_ACCENT_HERO) paintAccentHero(g, p.mem, x0, y, cw, a.h);
        else paintAccentLetters(g, p.mem, x0, y, cw, a.h);
    }
    for (auto& r : _rows) {
        int y = r.y + dy; if (y > p.rc.bottom || y + r.h < 0) continue;
        card(g, x0, y, cw, r.h);
        int left = x0 + S(18);
        if (r.icon) { DrawIconEx(p.mem, left, y + (r.h - S(20)) / 2, r.icon, S(20), S(20), 0, nullptr, DI_NORMAL); left += S(32); }
        int right = r.ctlId && hasCtl(r.ctlId) ? [&] { RECT cr; GetWindowRect(_ctl[r.ctlId], &cr); MapWindowPoints(nullptr, h, (POINT*)&cr, 2); return (int)cr.left - S(20); }() : x0 + cw - S(18);
        if (r.desc.empty()) { RECT rr = {left, y, right, y + r.h}; text(p.mem, r.title, rr, F->body, r.muted ? P.tertiary : P.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS); continue; }
        int dh = textHeight(F->caption, r.desc, right - left) + (hasEmoji(r.desc) ? S(4) : 0), th = S(20);
        int ty = y + (r.h - th - S(2) - dh) / 2;
        RECT rr = {left, ty, right, ty + th}; text(p.mem, r.title, rr, F->body, r.muted ? P.tertiary : P.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT dr = {left, ty + th + S(2), right, ty + th + S(2) + dh};
        if (hasEmoji(r.desc)) colorText(p.mem, r.desc, dr, SF(13), r.muted ? P.tertiary : P.secondary);
        else text(p.mem, r.desc, dr, F->caption, r.muted ? P.tertiary : P.secondary, DT_LEFT | DT_WORDBREAK);
    }
    for (int id : {C_ACCTRY, C_SC_KEY, C_SC_TEXT, C_SC_TRY}) {   // text fields: a text box drawn around the borderless edit
        if (!hasCtl(id)) continue;
        RECT er; GetWindowRect(_ctl[id], &er); MapWindowPoints(nullptr, h, (POINT*)&er, 2);
        RectF box(er.left - SF(12), er.top - SF(8), (float)(er.right - er.left) + SF(24), SF(36));
        roundRect(g, box, SF(6), gp(P.ctrl), gp(P.ctrlBorder));
        if (GetFocus() == _ctl[id]) roundRect(g, RectF(box.X + SF(1), box.GetBottom() - SF(2.5f), box.Width - SF(2), SF(2)), SF(1), gp(P.accent), Color(0, 0, 0, 0));
    }
    // a thin scroll indicator (drag it, or use the wheel)
    if (_contentH > p.rc.bottom) {
        float track = (float)p.rc.bottom - SF(16), th = std::max(SF(40), track * p.rc.bottom / _contentH);
        float ty = SF(8) + (track - th) * _scroll / (float)(_contentH - p.rc.bottom);
        roundRect(g, RectF(p.rc.right - SF(10), ty, SF(4), th), SF(2), gp(P.tertiary, 180), Color(0, 0, 0, 0));
    }
}

static void pageScrollTo(int pos) {
    if (!_page) return;
    RECT rc; GetClientRect(_page, &rc);
    pos = std::max(0, std::min(pos, std::max(0, _contentH - (int)rc.bottom)));
    if (pos == _scroll) return;
    ScrollWindowEx(_page, 0, _scroll - pos, nullptr, nullptr, nullptr, nullptr, SW_SCROLLCHILDREN);
    _scroll = pos;
    RedrawWindow(_page, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

static void buildExcludedRows() {
    _y += S(2);
    // the toolbar: add (a menu of the open apps, then a file picker) and back to the defaults
    int aw = std::max(S(150), textWidth(F->bodySemi, t("excl.add")) + S(56)), dw = std::max(S(110), textWidth(F->body, t("excl.defaults")) + S(36));
    HWND add = makeButton(_page, t("excl.add"), true, S(PX), _y, aw, S(34), C_EXCL_ADD, P.bg, true);
    HWND def = makeButton(_page, t("excl.defaults"), false, S(PX) + aw + S(10), _y, dw, S(34), C_EXCL_DEFAULTS, P.bg);
    _ctl[C_EXCL_ADD] = add; _ctl[C_EXCL_DEFAULTS] = def;
    _y += S(34) + S(18);
    _exclShown.clear();
    std::vector<std::wstring> list = excluded::all();
    for (auto& a : _exclApps) {
        if (std::find(list.begin(), list.end(), a.entry) == list.end()) continue;   // removed since the last look
        int i = (int)_exclShown.size(); _exclShown.push_back(a.entry);
        POINT p = addRow(a.name, L"", S(24), S(24), C_EXCL_REMOVE + i, a.icon ? a.icon : LoadIcon(nullptr, IDI_APPLICATION));
        HWND minus = pageChild(L"BaKeyMinus", L"", WS_TABSTOP, p, S(24), S(24), C_EXCL_REMOVE + i);
        _tipTexts.push_back(f("excl.remove", {a.name}) + L"\n" + a.path); addTip(minus, _tipTexts.back().c_str());
    }
    if (_exclShown.empty()) addRow(t("excl.empty"), L"", 0, 0, 0);
}

// ---- BaKey: text shortcuts page (Shortcuts.h) ----------------------------------------------------------------
// On top, the switch; then a card to add one (its abbreviation, its text, Add; Enter adds too); then the list, a click on
// one puts it back in the card to change its text; then a field to try them.
static void buildPage(bool keepScroll = true);
static std::vector<shortcuts::Item> _scShown;   // the shortcuts listed, in the order of their remove buttons
/// The fields on this page: the abbreviation is typed as is (no Telex: "dd" stays "dd"), letters and digits only;
/// no shortcut expands in the text of a new one. Enter in the abbreviation goes to the text, in the text it adds.
static LRESULT CALLBACK scEditProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    switch (m) {
    case WM_SETFOCUS: core::setFieldMode(id == C_SC_KEY ? 2 : id == C_SC_TEXT ? 1 : 0); break;
    case WM_KILLFOCUS: core::setFieldMode(0); break;
    case WM_KEYDOWN:
        if (w == VK_RETURN && id == C_SC_KEY && hasCtl(C_SC_TEXT)) { SetFocus(_ctl[C_SC_TEXT]); return 0; }
        if (w == VK_RETURN && id == C_SC_TEXT) { PostMessageW(_win, WM_COMMAND, MAKEWPARAM(C_SC_ADD, BN_CLICKED), 0); return 0; }
        if (w == VK_ESCAPE && (id == C_SC_KEY || id == C_SC_TEXT) && hasCtl(C_SC_KEY) && hasCtl(C_SC_TEXT)) {   // Esc: empty the card, back to the abbreviation
            SetWindowTextW(_ctl[C_SC_KEY], L""); SetWindowTextW(_ctl[C_SC_TEXT], L""); SetFocus(_ctl[C_SC_KEY]); return 0; }
        break;
    case WM_CHAR:
        if (w == L'\r' || w == L'\n' || w == 27) return 0;
        if (id == C_SC_KEY && w >= 32 && w != 0x7F && !((w >= L'a' && w <= L'z') || (w >= L'A' && w <= L'Z') || (w >= L'0' && w <= L'9'))) { MessageBeep(MB_OK); return 0; }
        break;
    case WM_NCDESTROY: RemoveWindowSubclass(h, scEditProc, id); break;
    }
    return DefSubclassProc(h, m, w, l);
}
static HWND scEdit(int id, int x, int y, int w, const std::wstring& cue, int limit) {
    HWND e = makeChild(_page, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL | (id == C_SC_KEY ? ES_LOWERCASE : 0), x + S(12), y + S(8), w - S(24), S(20), id, F->body);
    SendMessageW(e, EM_SETCUEBANNER, TRUE, (LPARAM)cue.c_str());
    SendMessageW(e, EM_LIMITTEXT, limit, 0);
    if (id != C_SC_TRY) SetWindowSubclass(e, scEditProc, id, 0);
    _ctl[id] = e; return e;
}
static void buildShortcutRows() {
    section(t("sec.settings"));
    toggleRow(t("sc.on"), t("sc.on.d"), C_SC_ON, shortcuts::enabled());
    section(t("sec.sc.new"));
    {   // abbreviation · text · Add
        int y = _y; addRow(L"", L"", 0, 0, 0);
        int x = S(PX) + S(16), right = S(PX) + cardW() - S(16), by = y + (S(52) - S(36)) / 2;
        int bw = std::max(S(96), textWidth(F->bodySemi, t("sc.add")) + S(40)), kw = S(170);
        scEdit(C_SC_KEY, x, by, kw, t("sc.key.cue"), shortcuts::MAX_KEY);
        scEdit(C_SC_TEXT, x + kw + S(10), by, right - bw - S(10) - (x + kw + S(10)), t("sc.text.cue"), shortcuts::MAX_TEXT);
        HWND b = makeButton(_page, t("sc.add"), true, right - bw, by, bw, S(36), C_SC_ADD, P.card); _ctl[C_SC_ADD] = b;
    }
    _scShown = shortcuts::all();
    section(f(_scShown.empty() ? "sec.sc.list" : "sec.sc.list.edit", {std::to_wstring(_scShown.size())}));
    for (size_t i = 0; i < _scShown.size(); i++) {
        POINT p = addRow(_scShown[i].key, _scShown[i].text, S(24), S(24), C_SC_REMOVE + (int)i);
        HWND minus = pageChild(L"BaKeyMinus", L"", WS_TABSTOP, p, S(24), S(24), C_SC_REMOVE + (int)i);
        _tipTexts.push_back(f("sc.remove", {_scShown[i].key})); addTip(minus, _tipTexts.back().c_str());
    }
    if (_scShown.empty()) addRow(t("sc.empty"), t("sc.empty.d"), 0, 0, 0);
    section(t("sec.acc.try"));
    { POINT p = addRow(t("acc.try"), t("sc.try.d"), S(240), S(36), C_SC_TRY);
      scEdit(C_SC_TRY, p.x, p.y, S(240), L"", 200); }
}
static void addShortcut() {
    if (!hasCtl(C_SC_KEY) || !hasCtl(C_SC_TEXT)) return;
    auto textOf = [](HWND e) { int n = GetWindowTextLengthW(e); std::wstring s(n + 1, 0); GetWindowTextW(e, &s[0], n + 1); s.resize(n); return s; };
    std::wstring k = shortcuts::normalizeKey(textOf(_ctl[C_SC_KEY])), v = shortcuts::normalizeText(textOf(_ctl[C_SC_TEXT]));
    if (k.empty() || v.empty()) { MessageBeep(MB_OK); SetFocus(_ctl[k.empty() ? C_SC_KEY : C_SC_TEXT]); return; }
    shortcuts::put(k, v);
    buildPage(true);
    if (hasCtl(C_SC_KEY)) SetFocus(_ctl[C_SC_KEY]);
}

// ---- BaKey: words learned from corrections (LearnedWords.h), on the auto-switch page ----------------------------
// The switch, then each word learned with what BaKey does with it now and a button to forget it, then "forget all".
static std::vector<learned::Item> _learnShown;   // the words listed, in the order of their remove buttons
static void buildLearnedRows() {
    section(t("sec.learn"));
    toggleRow(t("learn"), t("learn.d"), C_LEARN, learned::enabled());
    _learnShown = learned::all();
    section(f("sec.learn.list", {std::to_wstring(_learnShown.size())}));
    for (size_t i = 0; i < _learnShown.size(); i++) {
        auto& w = _learnShown[i];
        std::wstring desc = t("learn.typed");
        if (w.side == 1) {   // what it stays: the Vietnamese word ("his" -> "hí")
            std::string a(w.letters.begin(), w.letters.end()); Uint16 r[64]; int n = 0;
            vAutoSwitchWordScore(1, a.c_str(), r, &n);
            std::wstring vi; for (int x = 0; x < n && x < 64; x++) vi += (wchar_t)r[x];
            desc = f("learn.vi", {vi.empty() ? w.letters : vi});
        }
        POINT p = addRow(w.letters, desc, S(24), S(24), C_LEARN_REMOVE + (int)i);
        HWND minus = pageChild(L"BaKeyMinus", L"", WS_TABSTOP, p, S(24), S(24), C_LEARN_REMOVE + (int)i);
        _tipTexts.push_back(f("learn.remove", {w.letters})); addTip(minus, _tipTexts.back().c_str());
    }
    if (_learnShown.empty()) addRow(t("learn.empty"), t("learn.empty.d"), 0, 0, 0);
    else buttonRow(t("learn.clear"), t("learn.clear.d"), C_LEARN_CLEAR, t("learn.clear.btn"));
}

// ---- BaKey: sync and export (Sync.h), on the General page ----------------------------------------------------
static std::wstring syncDescription() {
    std::wstring dir = sync::folder();
    switch (sync::state()) {
    case sync::SYNC_OFF: return t("sync.d");
    case sync::SYNC_NO_FOLDER: return f("sync.nofolder", {dir});
    case sync::SYNC_UNREADABLE: return f("sync.unreadable", {dir});
    case sync::SYNC_UNWRITABLE: return f("sync.unwritable", {dir});
    default: return f("sync.on", {dir});
    }
}
/// The system's file dialog: a .txt to save (save) or to open, or a folder (folder). "" when cancelled.
static std::wstring fileDialog(bool save, bool folder, const std::wstring& name = L"", const std::wstring& startIn = L"") {
    IFileDialog* d = nullptr;
    if (FAILED(CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return L"";
    DWORD opts = 0; d->GetOptions(&opts);
    d->SetOptions(opts | FOS_FORCEFILESYSTEM | (folder ? FOS_PICKFOLDERS : 0) | (save ? FOS_OVERWRITEPROMPT : FOS_FILEMUSTEXIST));
    std::wstring label = t("file.text");
    COMDLG_FILTERSPEC spec[] = {{label.c_str(), L"*.txt"}};
    if (!folder) { d->SetFileTypes(1, spec); d->SetDefaultExtension(L"txt"); }
    if (!name.empty()) d->SetFileName(name.c_str());
    if (!startIn.empty()) { IShellItem* at = nullptr; if (SUCCEEDED(SHCreateItemFromParsingName(startIn.c_str(), nullptr, IID_PPV_ARGS(&at)))) { d->SetFolder(at); at->Release(); } }
    std::wstring out;
    if (SUCCEEDED(d->Show(_win))) {
        IShellItem* it = nullptr;
        if (SUCCEEDED(d->GetResult(&it))) { PWSTR p = nullptr; if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) { out = p; CoTaskMemFree(p); } it->Release(); }
    }
    d->Release(); return out;
}
static void syncClicked() {
    if (!sync::folder().empty()) { sync::stop(); buildPage(); return; }
    std::wstring dir = fileDialog(false, true, L"", sync::oneDriveFolder()); if (dir.empty()) return;
    sync::Started r = sync::start(dir);
    if (_win) buildPage();   // start() may have rebuilt the window already (settings taken in): the button follows either way
    std::wstring file = (dir.back() == L'\\' ? dir : dir + L"\\") + sync::FILE_NAME;
    if (r == sync::STARTED_FAILED) { sync::stop(); if (_win) buildPage(); MessageBoxW(_win, t("sync.failed"), i18n::appName(), MB_OK | MB_ICONWARNING); }
    else MessageBoxW(_win, f(r == sync::STARTED_MERGED ? "sync.merged" : "sync.started", {file}).c_str(), i18n::appName(), MB_OK | MB_ICONINFORMATION);
}
static void exportClicked() {
    wchar_t docs[MAX_PATH] = {0}; SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, docs);
    std::wstring path = fileDialog(true, false, t("export.file"), docs); if (path.empty()) return;
    if (sync::exportTo(path)) MessageBoxW(_win, f("export.done", {path}).c_str(), i18n::appName(), MB_OK | MB_ICONINFORMATION);
    else MessageBoxW(_win, t("export.fail"), i18n::appName(), MB_OK | MB_ICONWARNING);
}
static void importClicked() {
    std::wstring path = fileDialog(false, false); if (path.empty()) return;
    sync::ImportResult r = sync::importFrom(path);   // when something changed, every window is rebuilt (main.cpp)
    if (_win) buildPage();
    if (r.ok) MessageBoxW(_win, f("import.done", {std::to_wstring(r.settings), std::to_wstring(r.shortcuts)}).c_str(), i18n::appName(), MB_OK | MB_ICONINFORMATION);
    else MessageBoxW(_win, t("import.fail"), i18n::appName(), MB_OK | MB_ICONWARNING);
}

static void keyboardFocus(HWND c);
static void buildPage(bool keepScroll) {
    useDpi(_page);
    int keep = keepScroll ? _scroll : 0;
    // the focus stays on the same control after the rebuild (a toggle, a menu); after a removal, on the next one
    HWND fo = GetFocus(); bool foInPage = fo && _page && IsChild(_page, fo);
    int foId = foInPage ? GetDlgCtrlID(fo) : 0; bool foKeys = foInPage && GetPropW(fo, L"vkkeys");
    _scroll = 0;   // the page is laid out unscrolled, then scrolled back
    destroyChildren(_page);
    if (_tooltip) { DestroyWindow(_tooltip); _tooltip = nullptr; }
    for (auto it = _ctl.begin(); it != _ctl.end();) { if (it->first != C_SEG && it->first != C_NAV) it = _ctl.erase(it); else ++it; }
    _rows.clear(); _heads.clear(); _arts.clear(); _tipTexts.clear();
    static const char* SUBS[] = {"page.general", "page.auto", "page.viet", "page.accents", "page.shortcuts", "page.emoji", "page.excluded"};
    _pageTitle = t(NAV[_tab].title); _pageSub = t(SUBS[_tab]);
    _subY = S(70); _subH = textHeight(F->caption, _pageSub, cardW());
    _y = _subY + _subH + S(22);
    int hk = currentHotkey();
    switch (_tab) {
    case T_AUTO:
        section(t("sec.languages"));
        toggleRow(t("auto"), t("auto.d"), C_AUTO, prefs::getInt(L"AutoSwitchByTyping", 1) != 0);
        toggleRow(t("french"), t("french.d"), C_FRENCH, frenchOn());
        toggleRow(t("pause"), t("pause.d"), C_PAUSE, prefs::getInt(L"PauseAutoAfterManual", 1) != 0);
        section(t("sec.memory"));
        toggleRow(t("smart"), t("smart.d"), C_SMART, prefs::getInt(L"UseSmartSwitchKey", 1) != 0);
        toggleRow(t("site"), t("site.d"), C_SITE, prefs::getInt(L"SmartSwitchPerSite", 1) != 0);
        toggleRow(t("chat"), t("chat.d"), C_CHAT, prefs::getInt(L"SmartSwitchPerChat", 1) != 0);
        buildLearnedRows();
        break;
    case T_VIET:
        section(t("sec.telex"));
        dropdownRow(t("style"), t("style.d"), C_STYLE, {t("style.0"), t("style.1"), t("style.2")}, std::min(2, std::max(0, prefs::getInt(L"TelexStyle", 0))));
        dropdownRow(t("mark"), t("mark.d"), C_MARK, {L"hoà, thuý", L"hòa, thúy"}, prefs::getInt(L"ModernOrthography", 1) ? 0 : 1);
        section(t("sec.spelling"));
        toggleRow(t("spell"), t("spell.d"), C_SPELL, prefs::getInt(L"Spelling", 1) != 0);
        toggleRow(t("restore"), t("restore.d"), C_RESTORE, prefs::getInt(L"RestoreIfInvalidWord", 1) != 0);
        toggleRow(t("teen"), t("teen.d"), C_TEEN, prefs::getInt(L"Teencode", 1) != 0);
        break;
    case T_ACCENTS: {
        _arts.push_back({_y, S(156), ART_ACCENT_HERO}); _y += S(156) + S(4);
        section(t("sec.acc.how"));
        addRow(t("acc.how1"), t("acc.how1.d"), 0, 0, 0);
        addRow(t("acc.how2"), t("acc.how2.d"), 0, 0, 0);
        addRow(t("acc.how3"), t("acc.how3.d"), 0, 0, 0);
        section(t("sec.settings"));
        toggleRow(t("fracc"), t("fracc.d"), C_FRACC, prefs::getInt(L"FrenchAccents", 1) != 0);
        toggleRow(t("accent"), t("accent.d"), C_ACCENT, prefs::getInt(L"AccentHold", 1) != 0);
        dropdownRow(t("accentms"), t("accentms.d"), C_ACCENTMS, accentDelayLabels(), accentDelayIndex());
        section(t("sec.acc.try"));
        { POINT p = addRow(t("acc.try"), t("acc.try.d"), S(240), S(36), C_ACCTRY);
          HWND e = makeChild(_page, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, p.x + S(12), p.y + S(8), S(240) - S(24), S(20), C_ACCTRY, F->body);
          _ctl[C_ACCTRY] = e; }
        section(t("sec.acc.letters"));
        _arts.push_back({_y, S(18) + 6 * S(36) + S(10), ART_ACCENT_LETTERS}); _y += S(18) + 6 * S(36) + S(10) + S(4);
        break; }
    case T_SHORTCUTS:
        buildShortcutRows();
        break;
    case T_EMOJI: {   // Emoji
        bool emojiOn = prefs::getInt(L"EmojiPicker", 0) != 0;
        toggleRow(t("emoji"), t("emoji.d"), C_EMOJI, emojiOn);
        HWND emojiRec = nullptr; int emojiKey = prefs::getInt(L"EmojiHotkey", 0);
        if (emojiOn) emojiRec = recorderRow(t("emojikey"), t("emojikey.d"), L"EmojiHotkey", false, emojiKey, C_EMOJIKEY);
        if (emojiRec && emojiKey == 0 && GetForegroundWindow() == _win) startRecording(emojiRec);   // first time the feature is turned on here: record right away
        break; }
    case T_EXCLUDED:
        buildExcludedRows();
        break;
    default: {   // General
        section(t("sec.switch"));
        recorderRow(t("hotkey"), t("hotkey.d"), L"SwitchKeyStatus", true, hk, C_HOTKEY);
        toggleRow(t("beep"), t("beep.d"), C_BEEP, HAS_BEEP(hk) != 0);
        section(t("sec.interface"));
        dropdownRow(t("uilang"), t("uilang.d"), C_UILANG, {t("uilang.auto"), L"Tiếng Việt", L"English", L"Français"}, i18n::setting());
        section(t("sec.sync"));
        buttonRow(t("sync"), syncDescription(), C_SYNC, sync::folder().empty() ? t("sync.choose") : t("sync.stop"));
        buttonRow(t("export"), t("export.d"), C_EXPORT, t("btn.export"));
        buttonRow(t("import"), t("import.d"), C_IMPORT, t("btn.import"));
        section(t("sec.app"));
        toggleRow(t("login"), t("login.d"), C_LOGIN, prefs::launchAtLogin());
        toggleRow(t("update"), t("update.d"), C_UPDATE, prefs::getInt(L"AutoUpdate", 1) != 0);
        buttonRow(t("guide"), t("guide.d"), C_GUIDE, t("btn.open"));
        buttonRow(t("feedback"), t("feedback.d"), C_FEEDBACK, t("btn.send"));
        buttonRow(t("about"), f("about.version", {VIKEY_VERSION_W}), C_ABOUT, t("btn.view"));
        break; }
    }
    _contentH = _y + S(24);
    refreshEnabled();
    pageScrollTo(keep);
    HWND now = GetFocus();
    if (foInPage && !(now && IsChild(_page, now))) {
        int id = hasCtl(foId) ? foId : foId > C_EXCL_REMOVE && hasCtl(foId - 1) ? foId - 1 : 0;   // the last one removed: the one before
        if (id && IsWindowEnabled(_ctl[id])) { if (foKeys) keyboardFocus(_ctl[id]); else SetFocus(_ctl[id]); }
        else if (_nav) SetFocus(_nav);
    }
    RedrawWindow(_page, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

static void layoutMain() {
    useDpi(_win);
    RECT rc; GetClientRect(_win, &rc);
    if (_page) SetWindowPos(_page, nullptr, S(SB), 0, rc.right - S(SB), rc.bottom, SWP_NOZORDER | SWP_NOACTIVATE);
}
void languageChanged(int lang);
static void buildMain() {
    useDpi(_win);
    destroyChildren(_win);
    _ctl.clear(); _page = nullptr; _tooltip = nullptr;
    _seg = makeChild(_win, L"BaKeySegmented", L"", WS_TABSTOP, S(28), S(108), S(SB - 56), S(36), C_SEG); setBg(_seg, P.card); _ctl[C_SEG] = _seg;
    languageChanged(core::language());
    _nav = makeChild(_win, L"BaKeyNav", L"", WS_TABSTOP, S(14), S(208), S(SB - 28), NAV_COUNT * S(NAV_H + NAV_GAP), C_NAV); SetWindowLongPtrW(_nav, GWLP_USERDATA, _tab); _ctl[C_NAV] = _nav;
    RECT rc; GetClientRect(_win, &rc);
    _page = CreateWindowExW(WS_EX_CONTROLPARENT, L"BaKeyPage", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, S(SB), 0, rc.right - S(SB), rc.bottom, _win, nullptr, nullptr, nullptr);
    buildPage(false);
    RedrawWindow(_win, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

static void selectTab(int i, bool save = true) {
    _tab = i; if (save) prefs::setString(L"MainWindowTab", NAV[i].id);
    if (i == T_EXCLUDED) lookForInstalled(true);   // look again for the installed apps each time the page opens
    buildPage(false);
    HWND fo = GetFocus(); if (_nav && (!fo || fo == _win || fo == _page)) SetFocus(_nav);   // the nav keeps the focus, unless a recorder started recording
}

/// "Add an app": the apps with a window open, then "Choose another app…" (a file picker).
static std::vector<std::wstring> pickApps(HWND owner) {
    std::vector<std::wstring> out;
    HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    IFileOpenDialog* d = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) {
        std::wstring typeName = t("excl.filetype");
        COMDLG_FILTERSPEC types[] = {{typeName.c_str(), L"*.exe"}}; d->SetFileTypes(1, types);
        d->SetTitle(t("excl.pick_title")); d->SetOkButtonLabel(t("excl.pick_ok"));
        DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_ALLOWMULTISELECT | FOS_FILEMUSTEXIST | FOS_FORCEFILESYSTEM);
        wchar_t pf[MAX_PATH] = {0}; IShellItem* folder = nullptr;
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, pf)) && SUCCEEDED(SHCreateItemFromParsingName(pf, nullptr, IID_PPV_ARGS(&folder)))) { d->SetFolder(folder); folder->Release(); }
        IShellItemArray* items = nullptr;
        if (SUCCEEDED(d->Show(owner)) && SUCCEEDED(d->GetResults(&items))) {
            DWORD n = 0; items->GetCount(&n);
            for (DWORD i = 0; i < n; i++) {
                IShellItem* it = nullptr; PWSTR path = nullptr;
                if (SUCCEEDED(items->GetItemAt(i, &it)) && SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &path))) { out.push_back(path); CoTaskMemFree(path); }
                if (it) it->Release();
            }
            items->Release();
        }
        d->Release();
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return out;
}
static void excludedChanged() { core::reloadSettings(); lookForInstalled(false); buildPage(); }
// "Add an app": the apps with a window open are found on a worker (their names come from the exes' version info,
// on disk), then the menu opens.
static const UINT WM_RUNNINGAPPS = WM_APP + 32;   // lParam = new std::vector<excluded::RunningApp>
static bool _addMenuPending = false;
static void findRunningApps() {
    if (_addMenuPending) return;
    _addMenuPending = true; HWND win = _win;
    std::thread([win] {
        auto* apps = new std::vector<excluded::RunningApp>(excluded::runningApps());
        if (!PostMessageW(win, WM_RUNNINGAPPS, 0, (LPARAM)apps)) delete apps;   // the window closed meanwhile
    }).detach();
}
static void showAddMenu(HWND button, const std::vector<excluded::RunningApp>& apps) {
    HMENU m = CreatePopupMenu();
    for (size_t i = 0; i < apps.size(); i++) AppendMenuW(m, MF_STRING, 1000 + i, menuText(apps[i].name).c_str());
    if (!apps.empty()) AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, 999, t("excl.other"));
    RECT r; GetWindowRect(button, &r);
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN | TPM_NONOTIFY, r.left, r.bottom + S(2), 0, _win, nullptr);
    DestroyMenu(m);
    if (cmd >= 1000 && cmd - 1000 < (int)apps.size()) { excluded::add(apps[cmd - 1000].path); excludedChanged(); }
    else if (cmd == 999) { auto picked = pickApps(_win); for (auto& p : picked) excluded::add(p); if (!picked.empty()) excludedChanged(); }
}

void uiLanguageChanged();
static void themeChanged() {
    loadPalette();
    for (HWND h : {_win, _aboutWin, _ackWin}) if (h) styleFrame(h, h == _win ? P.bg : P.card);
    if (_onbWin) styleFrame(_onbWin, P.card);
    if (_win) buildMain();
    if (_onbWin) PostMessageW(_onbWin, WM_REBUILD, 0, 0);
    for (HWND h : {_aboutWin, _ackWin}) if (h) InvalidateRect(h, nullptr, FALSE);
}

static LRESULT CALLBACK pageProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: paintPage(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_COMMAND:
        if (LOWORD(wp) == C_ACCTRY || LOWORD(wp) == C_SC_KEY || LOWORD(wp) == C_SC_TEXT || LOWORD(wp) == C_SC_TRY) { if (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS) InvalidateRect(h, nullptr, FALSE); return 0; }
        return SendMessageW(_win, WM_COMMAND, wp, lp);   // the main window handles every control
    case WM_CTLCOLOREDIT: {
        static std::map<COLORREF, HBRUSH> brushes; HBRUSH& b = brushes[P.ctrl]; if (!b) b = CreateSolidBrush(P.ctrl);
        SetTextColor((HDC)wp, P.text); SetBkColor((HDC)wp, P.ctrl); return (LRESULT)b; }
    case WM_MOUSEWHEEL: pageScrollTo(_scroll - GET_WHEEL_DELTA_WPARAM(wp) * S(64) / WHEEL_DELTA); return 0;
    case WM_LBUTTONDOWN: {
        RECT rc; GetClientRect(h, &rc);
        if (_contentH > rc.bottom && GET_X_LPARAM(lp) > rc.right - S(16)) { _dragFrom = GET_Y_LPARAM(lp); _dragScroll = _scroll; SetCapture(h); return 0; }
        if (_tab == T_SHORTCUTS && hasCtl(C_SC_KEY) && hasCtl(C_SC_TEXT)) {   // a shortcut clicked: into the card, to change its text
            int y = GET_Y_LPARAM(lp) + _scroll;
            for (auto& r : _rows) if (r.ctlId >= C_SC_REMOVE && r.ctlId < C_SC_REMOVE + (int)_scShown.size() && y >= r.y && y < r.y + r.h) {
                auto& it = _scShown[r.ctlId - C_SC_REMOVE];
                SetWindowTextW(_ctl[C_SC_KEY], it.key.c_str()); SetWindowTextW(_ctl[C_SC_TEXT], it.text.c_str());
                SetFocus(_ctl[C_SC_TEXT]); SendMessageW(_ctl[C_SC_TEXT], EM_SETSEL, 0, -1);
                return 0;
            }
        }
        SetFocus(_nav);
        return 0; }
    case WM_MOUSEMOVE:
        if (_dragFrom >= 0) { RECT rc; GetClientRect(h, &rc); float track = (float)rc.bottom - S(16), th = std::max((float)S(40), track * rc.bottom / _contentH);
            if (track > th) pageScrollTo(_dragScroll + (int)((GET_Y_LPARAM(lp) - _dragFrom) * (_contentH - rc.bottom) / (track - th))); }
        return 0;
    case WM_LBUTTONUP: if (_dragFrom >= 0) { _dragFrom = -1; ReleaseCapture(); } return 0;
    case WM_KEYDOWN:
        if (wp == VK_PRIOR || wp == VK_NEXT) { RECT rc; GetClientRect(h, &rc); pageScrollTo(_scroll + (wp == VK_NEXT ? 1 : -1) * rc.bottom * 9 / 10); }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static LRESULT CALLBACK mainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: paintMain(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: layoutMain(); return 0;
    case WM_COMMAND: {
        useDpi(h);
        int id = LOWORD(wp); HWND c = (HWND)lp;
        auto flag = [&](const wchar_t* pref) { prefs::setInt(pref, toggleOn(c)); core::reloadSettings(); refreshEnabled(); };
        if (id >= C_EXCL_REMOVE && id < C_EXCL_REMOVE + (int)_exclShown.size()) { excluded::remove(_exclShown[id - C_EXCL_REMOVE]); excludedChanged(); return 0; }
        if (id >= C_SC_REMOVE && id < C_SC_REMOVE + (int)_scShown.size()) { shortcuts::remove(_scShown[id - C_SC_REMOVE].key); buildPage(); return 0; }
        if (id >= C_LEARN_REMOVE && id < C_LEARN_REMOVE + (int)_learnShown.size()) { auto& w = _learnShown[id - C_LEARN_REMOVE]; learned::remove(w.letters, w.side); buildPage(); return 0; }
        switch (id) {
        case C_SEG: core::setLanguageByUser(GetWindowLongPtrW(_seg, GWLP_USERDATA) == 0 ? 1 : 0); break;
        case C_NAV: selectTab((int)GetWindowLongPtrW(c, GWLP_USERDATA)); break;
        case C_HOTKEY: InvalidateRect(_win, nullptr, FALSE); break;
        case C_BEEP: { int hk = (currentHotkey() & ~0x8000) | (toggleOn(c) ? 0x8000 : 0); prefs::setInt(L"SwitchKeyStatus", hk); if (Recorder* r = rec(_ctl[C_HOTKEY])) r->value = hk; core::reloadSettings(); afterHotkeyChange(); break; }
        case C_AUTO: flag(L"AutoSwitchByTyping"); break;
        case C_FRENCH: flag(L"French"); if (_seg) InvalidateRect(_seg, nullptr, FALSE); if (HWND tray = FindWindowW(L"BaKeyTray", nullptr)) PostMessageW(tray, WM_UILANG_TRAY, 0, 0); break;
        case C_PAUSE: flag(L"PauseAutoAfterManual"); break;
        case C_SMART: flag(L"UseSmartSwitchKey"); break;
        case C_SITE: flag(L"SmartSwitchPerSite"); break;
        case C_CHAT: flag(L"SmartSwitchPerChat"); break;
        case C_ACCENT: flag(L"AccentHold"); break;
        case C_FRACC: flag(L"FrenchAccents"); break;
        case C_SC_ON: flag(L"TextShortcutsOn"); break;
        case C_LEARN: learned::setEnabled(toggleOn(c)); refreshEnabled(); break;
        case C_LEARN_CLEAR:
            if (MessageBoxW(h, t("learn.clear.body"), t("learn.clear.title"), MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) == IDOK) { learned::clear(); buildPage(); }
            break;
        case C_SC_ADD: addShortcut(); break;
        case C_ACCENTMS: { int i = popupChoice(_win, c, accentDelayLabels(), accentDelayIndex());
            if (i >= 0) { prefs::setInt(L"AccentHoldMs", kAccentDelays[i]); core::reloadSettings(); buildPage(); } break; }
        case C_STYLE: { int i = popupChoice(_win, c, {t("style.0"), t("style.1"), t("style.2")}, prefs::getInt(L"TelexStyle", 0));
            if (i >= 0) { prefs::setInt(L"TelexStyle", i); core::reloadSettings(); buildPage(); } break; }
        case C_MARK: { int i = popupChoice(_win, c, {L"hoà, thuý", L"hòa, thúy"}, prefs::getInt(L"ModernOrthography", 1) ? 0 : 1);
            if (i >= 0) { prefs::setInt(L"ModernOrthography", i == 0 ? 1 : 0); core::reloadSettings(); buildPage(); } break; }
        case C_UILANG: { int i = popupChoice(_win, c, {t("uilang.auto"), L"Tiếng Việt", L"English", L"Français"}, i18n::setting());
            if (i >= 0 && i != i18n::setting()) { i18n::setSetting(i); uiLanguageChanged(); } break; }
        case C_SPELL: flag(L"Spelling"); break;
        case C_RESTORE: flag(L"RestoreIfInvalidWord"); break;
        case C_TEEN: flag(L"Teencode"); break;
        case C_EMOJI: {
            bool on = toggleOn(c);
            if (on && sameKeys(prefs::getInt(L"EmojiHotkey", 0), currentHotkey())) prefs::setInt(L"EmojiHotkey", 0);   // a collision left from before: record it again
            prefs::setInt(L"EmojiPicker", on); core::reloadSettings(); emoji::settingsChanged(); afterHotkeyChange(); break; }
        case C_LOGIN: prefs::setLaunchAtLogin(toggleOn(c)); setToggle(c, prefs::launchAtLogin()); break;
        case C_UPDATE: prefs::setInt(L"AutoUpdate", toggleOn(c)); break;
        case C_SYNC: syncClicked(); break;
        case C_EXPORT: exportClicked(); break;
        case C_IMPORT: importClicked(); break;
        case C_GUIDE: showOnboarding(_inst); break;
        case C_ABOUT: showAbout(_inst); break;
        case C_FEEDBACK: ShellExecuteW(nullptr, L"open", L"https://github.com/thanhtran0302/BaKey/issues", nullptr, nullptr, SW_SHOWNORMAL); break;
        case C_EXCL_ADD: findRunningApps(); break;
        case C_EXCL_DEFAULTS: excluded::resetToDefaults(); excludedChanged(); break;
        }
        return 0; }
    case WM_MOUSEWHEEL: return SendMessageW(_page, msg, wp, lp);
    case WM_REBUILD: InvalidateRect(_win, nullptr, FALSE); buildPage(); return 0;
    case WM_RUNNINGAPPS: {
        auto* apps = (std::vector<excluded::RunningApp>*)lp; _addMenuPending = false;
        if (_tab == T_EXCLUDED && _ctl.count(C_EXCL_ADD)) showAddMenu(_ctl[C_EXCL_ADD], *apps);
        delete apps; return 0; }
    case WM_EXCLAPPS: {
        auto* apps = (std::vector<ExclApp>*)lp;
        if ((unsigned)wp == _exclGeneration) { freeExclApps(_exclApps); _exclApps.swap(*apps); if (_tab == T_EXCLUDED) buildPage(); }
        freeExclApps(*apps); delete apps; return 0; }
    case WM_DPICHANGED: {
        useDpi((int)HIWORD(wp)); RECT* r = (RECT*)lp;
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        buildMain(); return 0; }
    case WM_SETTINGCHANGE: if (lp && wcscmp((LPCWSTR)lp, L"ImmersiveColorSet") == 0 && _themeOverride < 0) themeChanged(); return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
        if (_tooltip) DestroyWindow(_tooltip);
        _win = nullptr; _seg = nullptr; _nav = nullptr; _page = nullptr; _tooltip = nullptr; _scroll = 0; _addMenuPending = false;
        _ctl.clear(); _rows.clear(); _heads.clear(); _exclShown.clear(); _scShown.clear(); _tipTexts.clear(); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void languageChanged(int lang) {
    if (_seg) { SetWindowLongPtrW(_seg, GWLP_USERDATA, lang ? 0 : 1); InvalidateRect(_seg, nullptr, FALSE); }
    if (_onbWin) InvalidateRect(_onbWin, nullptr, FALSE);
    emoji::languageChanged(lang);
}

static const DWORD MAIN_STYLE = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
static void openMain(HINSTANCE inst, int tab, bool save) {
    static bool reg = false;
    if (!reg) { WNDCLASSW wc = {}; wc.lpfnWndProc = mainProc; wc.hInstance = inst; wc.lpszClassName = L"BaKeyMain"; wc.hbrBackground = nullptr; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP)); RegisterClassW(&wc); reg = true; }
    _win = makeWindow(L"BaKeyMain", i18n::appName(), MAIN_STYLE, WIN_W, WIN_H);
    styleFrame(_win, P.bg);
    _tab = tab;
    if (_tab == T_EXCLUDED && save) lookForInstalled(true);
    buildMain();
    centerOnMouseScreen(_win);
}
void showSettings(HINSTANCE inst, bool firstRun) {
    _inst = inst; initLook(); registerClasses(inst);
    if (firstRun) { showOnboarding(inst); return; }
    if (_win) { bringToFront(_win); return; }
    std::wstring tb = prefs::getString(L"MainWindowTab", L"general"); int tab = 0;   // reopens on the last page
    for (int i = 0; i < NAV_COUNT; i++) if (tb == NAV[i].id) tab = i;
    openMain(inst, tab, true);
    bringToFront(_win);
}

// ---- keyboard: Tab, Ctrl+Tab, Esc in every window (main.cpp's loop asks before dispatching) ----------------
/// A control reached with the keyboard: its focus ring shows, a field selects its text, the page scrolls to it.
static void keyboardFocus(HWND c) {
    if (!c) return;
    SetFocus(c);
    wchar_t cls[32] = {0}; GetClassNameW(c, cls, 32);
    if (_wcsicmp(cls, L"EDIT") == 0) SendMessageW(c, EM_SETSEL, 0, -1);
    else if (c == _nav) _navKeys = true;
    else SetPropW(c, L"vkkeys", (HANDLE)1);
    InvalidateRect(c, nullptr, FALSE);
    if (_page && GetParent(c) == _page) {
        RECT r, pr; GetWindowRect(c, &r); MapWindowPoints(nullptr, _page, (POINT*)&r, 2); GetClientRect(_page, &pr);
        int margin = S(56);
        if (r.top < margin) pageScrollTo(_scroll + r.top - margin);
        else if (r.bottom > pr.bottom - S(24)) pageScrollTo(_scroll + r.bottom - pr.bottom + margin);
    }
}
bool handleKey(const MSG& m) {
    if (m.message != WM_KEYDOWN) return false;
    HWND root = m.hwnd ? GetAncestor(m.hwnd, GA_ROOT) : nullptr;
    if (!root || (root != _win && root != _onbWin && root != _aboutWin && root != _ackWin && root != _logWin)) return false;
    HWND fo = GetFocus();
    if (fo && (SendMessageW(fo, WM_GETDLGCODE, m.wParam, (LPARAM)&m) & (DLGC_WANTALLKEYS | DLGC_WANTMESSAGE))) return false;   // a recorder recording
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
    if (root == _win && _nav && ((m.wParam == VK_TAB && ctrl) || (ctrl && (m.wParam == VK_PRIOR || m.wParam == VK_NEXT)))) {   // Ctrl+Tab: the next page
        bool back = m.wParam == VK_PRIOR || (m.wParam == VK_TAB && shift);
        int i = ((int)GetWindowLongPtrW(_nav, GWLP_USERDATA) + (back ? NAV_COUNT - 1 : 1)) % NAV_COUNT;
        SetWindowLongPtrW(_nav, GWLP_USERDATA, i); selectTab(i); keyboardFocus(_nav); InvalidateRect(_nav, nullptr, FALSE);
        return true;
    }
    if (m.wParam == VK_TAB && !ctrl) {
        if (fo && (SendMessageW(fo, WM_GETDLGCODE, m.wParam, (LPARAM)&m) & DLGC_WANTTAB)) return false;
        HWND from = fo && IsChild(root, fo) ? fo : nullptr;
        HWND next = GetNextDlgTabItem(root, from, shift);
        if (next && next != root) keyboardFocus(next);
        return true;
    }
    if (m.wParam == VK_ESCAPE && !ctrl && (root == _aboutWin || root == _ackWin || root == _logWin)) { PostMessageW(root, WM_CLOSE, 0, 0); return true; }   // the small windows close with Esc
    return false;
}

// ---- onboarding (OnboardingView.swift: welcome, practice, shortcut, emoji; no Accessibility on Windows) --------
enum OnbStep { S_WELCOME, S_PRACTICE, S_HOTKEY, S_ACCENT, S_EMOJI, S_COUNT };
static int _step = S_WELCOME;
static const int OW = 620, OH = 560, OP = 32;
static int ocw() { return S(OW) - 2 * S(OP); }
static const struct { const wchar_t* keys; const wchar_t* result; } PRACTICE[3] = {
    {L"order traf suwax nhes", L"order trà sữa nhé"}, {L"meeting lucs ba giowf nhes", L"meeting lúc ba giờ nhé"}, {L"thanks, camr own nhieeuf", L"thanks, cảm ơn nhiều"}};
static HWND _practiceEdit[3], _accentEdit; static bool _practiceOk[3], _accentOk;
static int _oy[8];   // y positions of the current step's painted parts
static std::wstring normalize(const std::wstring& s) {
    std::wstring tx = s; while (!tx.empty() && tx.back() == L' ') tx.pop_back(); size_t a = tx.find_first_not_of(L' '); tx = a == std::wstring::npos ? L"" : tx.substr(a);
    if (tx.empty()) return tx;
    int n = NormalizeString(NormalizationC, tx.c_str(), (int)tx.size(), nullptr, 0); std::wstring c(n > 0 ? n : 0, 0);
    if (n > 0) { n = NormalizeString(NormalizationC, tx.c_str(), (int)tx.size(), &c[0], n); c.resize(n > 0 ? n : 0); } else c = tx;
    if (!c.empty()) CharLowerBuffW(&c[0], (DWORD)c.size()); return c;
}
static std::wstring practiceText() { return core::language() == 1 ? std::wstring(t("onb.practice.vi")) : f("onb.practice.en", {hotkeyDisplay(currentHotkey())}); }
static LRESULT CALLBACK practiceEditProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    if (m == WM_KEYDOWN && w == VK_RETURN) { core::resetTyping(); int i = (int)id; SetFocus(_practiceEdit[std::min(i + 1, 2)]); return 0; }   // onSubmit
    if (m == WM_CHAR && (w == L'\r' || w == L'\n')) return 0;
    return DefSubclassProc(h, m, w, l);
}
static void buildOnboarding();
static void onbGo(int s) { _step = s; buildOnboarding(); }
static int onbFooterY() { return S(OH) - S(OP) - S(36); }
static void buildOnboarding() {
    useDpi(_onbWin);
    destroyChildren(_onbWin);
    for (auto& e : _practiceEdit) e = nullptr;
    _accentEdit = nullptr;
    int y = S(OP) + S(96), cw = ocw(), x0 = S(OP);
    bool emojiOn = prefs::getInt(L"EmojiPicker", 0) != 0; int emojiKey = prefs::getInt(L"EmojiHotkey", 0);
    switch (_step) {
    case S_WELCOME:
        _oy[0] = y; y += S(32) + S(10);
        _oy[1] = y; y += textHeight(F->body, t("onb.welcome.body"), cw) + S(18);
        _oy[2] = y;   // the Telex table
        break;
    case S_PRACTICE:
        _oy[0] = y; y += S(32) + S(10);
        _oy[1] = y; y += std::max(textHeight(F->body, t("onb.practice.vi"), cw), textHeight(F->body, f("onb.practice.en", {L"Ctrl+Shift+Z"}), cw)) + S(16);   // the same for VI and EN: switching must not move the fields (Tony)
        for (int i = 0; i < 3; i++) {
            _oy[2 + i] = y;
            HWND e = makeChild(_onbWin, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, x0 + S(12), y + S(24) + S(9), cw - S(52) - S(24), S(22), O_EDIT + i, F->body);
            SetWindowSubclass(e, practiceEditProc, i, 0);
            _practiceEdit[i] = e; _practiceOk[i] = false;
            y += S(24) + S(40) + S(14);
        }
        SetFocus(_practiceEdit[0]);
        break;
    case S_HOTKEY: {
        _oy[0] = y; y += S(32) + S(10);
        _oy[1] = y; y += textHeight(F->body, t("onb.hotkey.body"), cw) + S(18);
        makeRecorder(_onbWin, L"SwitchKeyStatus", true, currentHotkey(), x0, y, S(190), S(40), O_REC, P.card);
        _oy[2] = y; y += S(40) + S(20);
        _oy[3] = y;   // a row: the sound
        int tw = S(28) + std::max(textWidth(F->body, t("on")), textWidth(F->body, t("off"))) + S(52);
        makeToggle(_onbWin, HAS_BEEP(currentHotkey()) != 0, x0 + cw - S(16) - tw, y + (S(52) - S(26)) / 2, tw, S(26), O_BEEP, P.bg);
        break; }
    case S_ACCENT: {   // BaKey: press and hold a letter for its accents
        _oy[0] = y; y += S(32) + S(10);
        _oy[1] = y; y += textHeight(F->body, t("onb.accent.body"), cw) + S(16);
        _oy[2] = y; y += S(56) + S(22);   // the picture: a held key and its accents
        _oy[3] = y;                        // try it
        _accentEdit = makeChild(_onbWin, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, x0 + S(12), y + S(24) + S(9), cw - S(52) - S(24), S(22), O_ACCTRY, F->body);
        _accentOk = false; y += S(24) + S(40) + S(10);
        _oy[4] = y;                        // where to change it
        SetFocus(_accentEdit);
        break; }
    case S_EMOJI: {
        _oy[0] = y; y += S(32) + S(10);
        _oy[1] = y; y += textHeight(F->body, t("onb.emoji.body"), cw) + S(22);
        _oy[2] = y;   // rows: turn on, then the shortcut
        int tw = S(28) + std::max(textWidth(F->body, t("on")), textWidth(F->body, t("off"))) + S(52);
        makeToggle(_onbWin, emojiOn, x0 + cw - S(16) - tw, y + (S(52) - S(26)) / 2, tw, S(26), O_EMOJI, P.bg);
        y += S(52);
        _oy[3] = y; _oy[4] = -1;
        if (emojiOn) {
            HWND r = makeRecorder(_onbWin, L"EmojiHotkey", false, emojiKey, x0 + cw - S(16) - S(170), y + (S(56) - S(34)) / 2, S(170), S(34), O_EMOJIKEY, P.bg);
            y += S(56) + S(10);
            if (emojiKey == 0) { _oy[4] = y; if (GetForegroundWindow() == _onbWin) startRecording(r); }
        }
        break; }
    }
    // footer
    if (_step != S_WELCOME) makeButton(_onbWin, t("onb.back"), false, x0, onbFooterY(), std::max(S(110), textWidth(F->body, t("onb.back")) + S(36)), S(36), O_BACK, P.card);
    std::wstring next = _step == S_WELCOME ? t("onb.start") : _step == S_EMOJI ? t("onb.done") : t("onb.next");
    int nw = std::max(S(130), textWidth(F->bodySemi, next) + S(40));
    HWND nb = makeButton(_onbWin, next, true, x0 + cw - nw, onbFooterY(), nw, S(36), O_NEXT, P.card);
    if (_step == S_EMOJI && emojiOn && emojiKey == 0) EnableWindow(nb, FALSE);
    HWND fo = GetFocus(); if (IsWindowEnabled(nb) && !(fo && IsChild(_onbWin, fo))) SetFocus(nb);   // Enter or Space goes on
    SetWindowTextW(_onbWin, i18n::appName());
    InvalidateRect(_onbWin, nullptr, TRUE);
}
static void drawCheck(Graphics& g, float x, float y, bool ok) {
    float d = SF(22);
    if (ok) { SolidBrush b(gp(P.green)); g.FillEllipse(&b, x, y, d, d); Pen pen(Color(255, 255, 255, 255), SF(2.4f)); g.DrawLine(&pen, x + d * 0.27f, y + d * 0.52f, x + d * 0.43f, y + d * 0.68f); g.DrawLine(&pen, x + d * 0.43f, y + d * 0.68f, x + d * 0.73f, y + d * 0.34f); }
    else { Pen p(gp(P.ctrlBorder), SF(1.6f)); g.DrawEllipse(&p, x + SF(1), y + SF(1), d - SF(2), d - SF(2)); }
}
static void paintOnboarding(HWND h) {
    useDpi(h); Paint p(h, P.card); Graphics g(p.mem); g.SetSmoothingMode(SmoothingModeAntiAlias);
    HDC mem = p.mem; int x0 = S(OP), cw = ocw(), right = x0 + cw;
    // header: icon, wordmark, tagline, step and progress
    HICON icon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, S(48), S(48), LR_DEFAULTCOLOR);
    if (icon) { DrawIconEx(mem, x0, S(OP), icon, S(48), S(48), 0, nullptr, DI_NORMAL); DestroyIcon(icon); }
    drawWordmark(mem, F->wordmark, x0 + S(62), S(OP) - S(2));
    RECT tl = {x0 + S(62), S(OP) + S(26), right, S(OP) + S(48)}; text(mem, t("onb.tagline"), tl, F->caption, P.secondary, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    RECT st = {right - S(120), S(OP), right, S(OP) + S(20)}; text(mem, f("onb.step", {std::to_wstring(_step + 1), std::to_wstring((int)S_COUNT)}), st, F->tinySemi, P.secondary, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
    float segW = (cw - SF(6) * (S_COUNT - 1)) / S_COUNT;
    for (int i = 0; i < S_COUNT; i++) roundRect(g, RectF(x0 + i * (segW + SF(6)), (float)S(OP) + SF(66), segW, SF(4)), SF(2), gp(i <= _step ? P.accent : P.ctrlDown), Color(0, 0, 0, 0));
    auto title = [&](const std::wstring& tx, int y) { RECT r = {x0, y, right, y + S(32)}; text(mem, tx, r, F->onbTitle, P.text); return textWidth(mem, F->onbTitle, tx); };
    auto para = [&](const std::wstring& tx, int y, int hgt) { RECT r = {x0, y, right, y + hgt}; text(mem, tx, r, F->body, P.secondary, DT_LEFT | DT_WORDBREAK); };
    auto label = [&](const std::wstring& tx, int x, int y, int hgt, COLORREF c, HFONT fnt) { RECT r = {x, y, right, y + hgt}; text(mem, tx, r, fnt, c); };
    auto keycap = [&](const wchar_t* k, int x, int y) {
        int kw = textWidth(mem, F->monoBold, k) + S(16);
        roundRect(g, RectF((float)x, (float)y, (float)kw, SF(28)), SF(5), gp(P.keycap), gp(P.ctrlBorder));
        Pen under(gp(P.ctrlBorder), SF(2)); g.DrawLine(&under, x + SF(4), y + SF(28), x + kw - SF(4), y + SF(28));
        RECT kr = {x, y, x + kw, y + S(28)}; text(mem, k, kr, F->monoBold, P.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE); return kw;
    };
    switch (_step) {
    case S_WELCOME: {
        title(t("onb.welcome.title"), _oy[0]);
        para(t("onb.welcome.body"), _oy[1], S(80));
        static const wchar_t* LETTERS[8][2] = {{L"aa", L"â"}, {L"aw", L"ă"}, {L"ee", L"ê"}, {L"oo", L"ô"}, {L"ow", L"ơ"}, {L"uw", L"ư"}, {L"dd", L"đ"}, {L"w", L"ư"}};
        static const struct { const wchar_t* key; const wchar_t* result; const char* name; } TONES[6] = {
            {L"s", L"á", "tone.s"}, {L"f", L"à", "tone.f"}, {L"r", L"ả", "tone.r"}, {L"x", L"ã", "tone.x"}, {L"j", L"ạ", "tone.j"}, {L"z", L"a", "tone.z"}};
        int top = _oy[2], rowH = S(40), pad = S(16);
        int boxH = pad + 2 * rowH + S(14) + 2 * rowH + pad - S(12);
        roundRect(g, RectF((float)x0, (float)top, (float)cw, (float)boxH), SF(10), gp(P.bg), gp(P.border));
        int colW = (cw - 2 * pad) / 4;
        for (int i = 0; i < 8; i++) {
            int x = x0 + pad + (i % 4) * colW, y = top + pad + (i / 4) * rowH;
            int kw = keycap(LETTERS[i][0], x, y);
            label(L"→", x + kw + S(8), y, S(28), P.tertiary, F->tiny);
            label(LETTERS[i][1], x + kw + S(26), y, S(28), P.text, F->section);
        }
        int ty = top + pad + 2 * rowH + S(2);
        Pen sep(gp(P.border), SF(1)); g.DrawLine(&sep, (float)x0 + pad, (float)ty, (float)(x0 + cw - pad), (float)ty);
        colW = (cw - 2 * pad) / 3;
        for (int i = 0; i < 6; i++) {
            int x = x0 + pad + (i % 3) * colW, y = ty + S(12) + (i / 3) * rowH;
            int kw = keycap(TONES[i].key, x, y);
            label(L"→", x + kw + S(8), y, S(28), P.tertiary, F->tiny);
            label(TONES[i].result, x + kw + S(26), y, S(28), P.text, F->section);
            label(t(TONES[i].name), x + kw + S(46), y, S(28), P.secondary, F->caption);
        }
        break; }
    case S_PRACTICE: {
        title(t("onb.practice.title"), _oy[0]);
        para(practiceText(), _oy[1], S(60));
        for (int i = 0; i < 3; i++) {
            int y = _oy[2 + i], x = x0;
            label(t("onb.type"), x, y, S(22), P.secondary, F->caption); x += textWidth(mem, F->caption, t("onb.type")) + S(8);
            label(PRACTICE[i].keys, x, y, S(22), P.text, F->monoBold); x += textWidth(mem, F->monoBold, PRACTICE[i].keys) + S(8);
            label(L"→", x, y, S(22), P.tertiary, F->tiny); x += textWidth(mem, F->tiny, L"→") + S(8);
            label(PRACTICE[i].result, x, y, S(22), P.text, F->caption);
            bool focus = _practiceEdit[i] && GetFocus() == _practiceEdit[i];
            RectF box((float)x0, (float)(y + S(24)), (float)(cw - S(40)), SF(40));
            roundRect(g, box, SF(6), gp(P.ctrl), gp(_practiceOk[i] ? P.green : P.ctrlBorder));
            if (focus) roundRect(g, RectF(box.X + SF(1), box.GetBottom() - SF(2.5f), box.Width - SF(2), SF(2)), SF(1), gp(P.accent), Color(0, 0, 0, 0));
            drawCheck(g, (float)(right - S(24)), (float)(y + S(24) + S(9)), _practiceOk[i]);
        }
        break; }
    case S_HOTKEY: {
        title(t("onb.hotkey.title"), _oy[0]);
        para(t("onb.hotkey.body"), _oy[1], S(80));
        std::wstring now = f("onb.now", {core::language() == 1 ? std::wstring(t("mode.vi")) : otherModeName()});
        label(now, x0 + S(190) + S(16), _oy[2], S(40), P.secondary, F->body);
        roundRect(g, RectF((float)x0, (float)_oy[3], (float)cw, SF(52)), SF(7), gp(P.bg), gp(P.border));
        label(t("beep"), x0 + S(16), _oy[3], S(52), P.text, F->body);
        break; }
    case S_ACCENT: {
        title(t("onb.accent.title"), _oy[0]);
        para(t("onb.accent.body"), _oy[1], _oy[2] - _oy[1]);
        int kw = drawKeycap(g, mem, L"E", x0, _oy[2] + S(6), S(44), F->onbTitle, S(44));
        RECT ar = {x0 + kw + S(8), _oy[2], x0 + kw + S(38), _oy[2] + S(56)}; text(mem, L"\u2192", ar, F->onbTitle, P.tertiary, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawPickerMock(g, mem, accent::candidates(L'e'), x0 + kw + S(46), _oy[2], cw - kw - S(46));
        label(t("onb.accent.try"), x0, _oy[3], S(22), P.secondary, F->caption);
        RectF box((float)x0, (float)(_oy[3] + S(24)), (float)(cw - S(40)), SF(40));
        roundRect(g, box, SF(6), gp(P.ctrl), gp(_accentOk ? P.green : P.ctrlBorder));
        if (_accentEdit && GetFocus() == _accentEdit) roundRect(g, RectF(box.X + SF(1), box.GetBottom() - SF(2.5f), box.Width - SF(2), SF(2)), SF(1), gp(P.accent), Color(0, 0, 0, 0));
        drawCheck(g, (float)(right - S(24)), (float)(_oy[3] + S(24) + S(9)), _accentOk);
        RECT wr = {x0, _oy[4], right, _oy[4] + S(36)}; text(mem, prefs::getInt(L"AccentHold", 1) ? t("onb.accent.where") : t("onb.accent.off"), wr, F->caption, P.secondary, DT_LEFT | DT_WORDBREAK);
        break; }
    case S_EMOJI: {
        int tw = title(t("emoji"), _oy[0]);
        label(t("onb.optional"), x0 + tw + S(10), _oy[0] + S(4), S(28), P.secondary, F->caption);
        RECT pr = {x0, _oy[1], right, _oy[2] - S(14)};
        colorText(mem, t("onb.emoji.body"), pr, SF(14), P.secondary);
        bool on = prefs::getInt(L"EmojiPicker", 0) != 0;
        roundRect(g, RectF((float)x0, (float)_oy[2], (float)cw, SF(on ? 108 : 52)), SF(7), gp(P.bg), gp(P.border));
        label(t("onb.emoji.on"), x0 + S(16), _oy[2], S(52), P.text, F->body);
        if (on) { Pen sep(gp(P.border), SF(1)); g.DrawLine(&sep, (float)x0 + SF(16), (float)_oy[3], (float)(right - S(16)), (float)_oy[3]); label(t("emojikey"), x0 + S(16), _oy[3], S(56), P.text, F->body); }
        if (_oy[4] >= 0) label(t("onb.emoji.hint"), x0, _oy[4], S(22), P.secondary, F->caption);
        break; }
    }
    // footer line
    Pen sep(gp(P.border), SF(1)); g.DrawLine(&sep, 0.0f, (float)(onbFooterY() - S(20)), (float)p.rc.right, (float)(onbFooterY() - S(20)));
}
static LRESULT CALLBACK onbProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: paintOnboarding(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_COMMAND: {
        int id = LOWORD(wp); HWND c = (HWND)lp;
        if (id == O_ACCTRY) {   // done once an accented form was picked (é, or any other)
            if (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS) { InvalidateRect(h, nullptr, FALSE); return 0; }
            if (HIWORD(wp) != EN_CHANGE) return 0;
            wchar_t buf[256]; GetWindowTextW(c, buf, 256); bool ok = false;
            for (wchar_t* q = buf; *q; q++) if (*q >= 0xC0) ok = true;
            if (ok != _accentOk) { _accentOk = ok; InvalidateRect(h, nullptr, FALSE); }
            return 0;
        }
        if (id >= O_EDIT && id < O_EDIT + 3) {
            if (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS) { InvalidateRect(h, nullptr, FALSE); return 0; }
            if (HIWORD(wp) != EN_CHANGE) return 0;
            int i = id - O_EDIT; wchar_t buf[256]; GetWindowTextW(c, buf, 256);
            bool ok = normalize(buf) == normalize(PRACTICE[i].result);
            if (ok != _practiceOk[i]) { _practiceOk[i] = ok; InvalidateRect(h, nullptr, FALSE);
                if (ok && i + 1 < 3) { core::resetTyping(); SetFocus(_practiceEdit[i + 1]); } }   // the next field starts a new word, as after a click
            return 0;
        }
        switch (id) {
        case O_BACK: if (_step > 0) onbGo(_step - 1); break;
        case O_NEXT: if (_step == S_EMOJI) { prefs::setInt(L"OnboardingDone", 1); DestroyWindow(h); } else onbGo(_step + 1); break;
        case O_REC: InvalidateRect(h, nullptr, FALSE); if (_win) PostMessageW(_win, WM_REBUILD, 0, 0); break;
        case O_BEEP: { int hk = (currentHotkey() & ~0x8000) | (toggleOn(c) ? 0x8000 : 0); prefs::setInt(L"SwitchKeyStatus", hk); core::reloadSettings(); if (_win) PostMessageW(_win, WM_REBUILD, 0, 0); break; }
        case O_EMOJI: if (toggleOn(c) && (prefs::getInt(L"EmojiHotkey", 0) & 0xFFF) == (currentHotkey() & 0xFFF)) prefs::setInt(L"EmojiHotkey", 0);   // a collision left from before: record it again
            prefs::setInt(L"EmojiPicker", toggleOn(c)); core::reloadSettings(); emoji::settingsChanged(); PostMessageW(h, WM_REBUILD, 0, 0); if (_win) PostMessageW(_win, WM_REBUILD, 0, 0); break;
        case O_EMOJIKEY: PostMessageW(h, WM_REBUILD, 0, 0); break;
        }
        return 0; }
    case WM_REBUILD: buildOnboarding(); return 0;
    case WM_CTLCOLOREDIT: {
        static std::map<COLORREF, HBRUSH> brushes; HBRUSH& b = brushes[P.ctrl]; if (!b) b = CreateSolidBrush(P.ctrl);
        SetTextColor((HDC)wp, P.text); SetBkColor((HDC)wp, P.ctrl); return (LRESULT)b; }
    case WM_DPICHANGED: { useDpi((int)HIWORD(wp)); RECT* r = (RECT*)lp; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); buildOnboarding(); return 0; }
    case WM_SETTINGCHANGE: if (lp && wcscmp((LPCWSTR)lp, L"ImmersiveColorSet") == 0 && _themeOverride < 0) themeChanged(); return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: _onbWin = nullptr; return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static const DWORD ONB_STYLE = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
static void openOnboarding(HINSTANCE inst, int step) {
    static bool reg = false;
    if (!reg) { WNDCLASSW wc = {}; wc.lpfnWndProc = onbProc; wc.hInstance = inst; wc.lpszClassName = L"BaKeyOnboarding"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP)); RegisterClassW(&wc); reg = true; }
    _onbWin = makeWindow(L"BaKeyOnboarding", i18n::appName(), ONB_STYLE, OW, OH);
    styleFrame(_onbWin, P.card);
    _step = step;
    buildOnboarding();
    centerOnMouseScreen(_onbWin);
}
void showOnboarding(HINSTANCE inst) {
    _inst = inst; initLook(); registerClasses(inst);
    if (_onbWin) { bringToFront(_onbWin); return; }   // Mac: opened again later starts from the first step; an open one just comes forward
    int s = prefs::getInt(L"OnboardingStep", -1);       // screenshots
    openOnboarding(inst, s >= 0 && s < S_COUNT ? s : S_WELCOME);
    bringToFront(_onbWin);
    prefs::setInt(L"FirstRunDone", 1);
}
/// A shortcut or the emoji setting changed in one window: the other one shows it too.
static void afterHotkeyChange() {
    if (_win) { InvalidateRect(_win, nullptr, FALSE); PostMessageW(_win, WM_REBUILD, 0, 0); }
    if (_onbWin && _step != S_PRACTICE) PostMessageW(_onbWin, WM_REBUILD, 0, 0); else if (_onbWin) InvalidateRect(_onbWin, nullptr, FALSE);
}

// ---- acknowledgements (AcknowledgementsView.swift; App/Model/Acknowledgements.swift minus Sparkle) ----------------
/// BaKey's author: on the About window and first in the acknowledgements.
static const wchar_t* AUTHOR = L"Thanh Tran";
static const wchar_t* AUTHOR_URL = L"https://github.com/thanhtran0302";
struct Credit { const wchar_t* name; const wchar_t* by; const wchar_t* license; const wchar_t* url; };
static const Credit ACK_CODE[] = {
    {L"BaKey", AUTHOR, L"GPL-3.0", L"https://github.com/thanhtran0302/BaKey"},
    {L"Vikey", L"Tony Dinh", L"GPL-3.0", L"https://github.com/tonyminibot/Vikey"},
    {L"OpenKey", L"Tuyen Mai", L"GPL-3.0", L"https://github.com/tuyenvm/OpenKey"},
    {L"TweetNaCl", L"Daniel J. Bernstein et al.", L"public domain", L"https://tweetnacl.cr.yp.to"},
    {L"Inno Setup", L"Jordan Russell, Martijn Laan", L"Inno Setup License", L"https://jrsoftware.org/isinfo.php"},
};
static const Credit ACK_WORDS[] = {
    {L"FrequencyWords (OpenSubtitles 2018)", L"Hermit Dave", L"CC BY-SA 4.0", L"https://github.com/hermitdave/FrequencyWords"},
    {L"FineWeb-2 and FineWeb", L"Hugging Face", L"ODC-By 1.0", L"https://huggingface.co/datasets/HuggingFaceFW/fineweb-2"},
    {L"HPLT v2", L"High Performance Language Technologies", L"CC0", L"https://hplt-project.org"},
    {L"MADLAD-400", L"Google", L"ODC-By 1.0", L"https://huggingface.co/datasets/allenai/MADLAD-400"},
    {L"Reddit comments", L"tensorshield/reddit_dataset_157", L"MIT", L"https://huggingface.co/datasets/tensorshield/reddit_dataset_157"},
    {L"Vietnamese forums and reader comments", L"VnExpress, Tuổi Trẻ, Tinhte, Otofun, Dạy Nhau Học", L"word statistics", L"https://vikey.app/acknowledgements"},
    {L"Emoji names and keywords (CLDR)", L"Unicode, Inc.", L"Unicode License v3", L"https://cldr.unicode.org"},
    {L"Emojibase", L"Miles Johnson", L"MIT", L"https://emojibase.dev"},
};
static const Credit ACK_TEST[] = {
    {L"ViLexNorm", L"Nguyen et al., EACL 2024", L"CC BY-NC-SA 4.0", L"https://github.com/ngxtnhi/ViLexNorm"},
    {L"UIT-ViCTSD", L"UIT NLP Group", L"research use", L"https://huggingface.co/datasets/tarudesu/ViCTSD"},
    {L"VietMix", L"EACL 2026", L"research use", L"https://huggingface.co/datasets/razent/vietmix"},
    {L"Tap typing with touch sensing images", L"Google Research", L"CC BY 4.0", L"https://github.com/google-research-datasets/tap-typing-with-touch-sensing-images"},
    {L"How We Type: Mobile", L"Aalto University", L"research use", L"https://userinterfaces.aalto.fi/how-we-type-mobile"},
    {L"GitHub Typo Corpus", L"Hagiwara & Mita, LREC 2020", L"research use", L"https://github.com/mhagiwara/github-typo-corpus"},
    {L"Birkbeck spelling error corpus", L"Roger Mitton", L"free to use", L"https://www.dcs.bbk.ac.uk/~roger/corpora.html"},
    {L"Lists of common misspellings", L"Wikipedia", L"CC BY-SA 4.0", L"https://en.wikipedia.org/wiki/Wikipedia:Lists_of_common_misspellings"},
};
static const int AW = 540, AH = 620, AP = 28;
static int _ackScroll = 0, _ackContent = 0; static std::vector<Link> _ackLinks;
static int paintAck(HDC dc, Graphics* g, int top, bool draw) {   // returns the content height
    int y = top + S(AP), aw = S(AW) - (draw ? 0 : 0), x0 = S(AP), right = aw - S(AP); _ackLinks.clear();
    struct Sec { const char* title; const char* note; const Credit* items; int n; } secs[] = {
        {"ack.code", "ack.code.d", ACK_CODE, (int)(sizeof(ACK_CODE) / sizeof(*ACK_CODE))},
        {"ack.words", "ack.words.d", ACK_WORDS, (int)(sizeof(ACK_WORDS) / sizeof(*ACK_WORDS))},
        {"ack.test", "ack.test.d", ACK_TEST, (int)(sizeof(ACK_TEST) / sizeof(*ACK_TEST))}};
    SetBkMode(dc, TRANSPARENT);
    for (auto& s : secs) {
        if (draw) { RECT r = {x0, y, right, y + S(26)}; text(dc, t(s.title), r, F->onbTitle, P.text); }
        y += S(30) + S(4);
        int nh = textHeight(F->caption, t(s.note), right - x0);
        if (draw) { RECT r = {x0, y, right, y + nh}; text(dc, t(s.note), r, F->caption, P.secondary, DT_LEFT | DT_WORDBREAK); }
        y += nh + S(10);
        int n = s.n, ch = n * S(48);
        if (draw && g) roundRect(*g, RectF((float)x0, (float)y, (float)(right - x0), (float)ch), SF(8), gp(P.bg), gp(P.border));
        for (int i = 0; i < n; i++) {
            auto& c = s.items[i]; int ry = y + i * S(48);
            if (draw) {
                if (i && g) { Pen sp(gp(P.border), SF(1)); g->DrawLine(&sp, (float)x0 + SF(14), (float)ry, (float)right - SF(14), (float)ry); }
                int lw = textWidth(dc, F->tiny, c.license);
                std::vector<Seg> name = {{c.name, c.url, F->body, P.accent}}; drawSegs(dc, name, x0 + S(14), ry + S(6), right - x0 - lw - S(40), false, _ackLinks);
                RECT lr = {right - S(14) - lw, ry, right - S(14), ry + S(48)}; text(dc, c.license, lr, F->tiny, P.secondary, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
                RECT br = {x0 + S(14), ry + S(26), right - lw - S(28), ry + S(44)}; text(dc, c.by, br, F->tiny, P.secondary, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
        }
        y += ch + S(22);
    }
    return y - top + S(AP) - S(22);
}
static LRESULT CALLBACK ackProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: { useDpi(h); Paint p(h, P.card); Graphics g(p.mem); g.SetSmoothingMode(SmoothingModeAntiAlias); paintAck(p.mem, &g, -_ackScroll, true); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEWHEEL: case WM_VSCROLL: {
        useDpi(h); RECT rc; GetClientRect(h, &rc); int maxS = std::max(0, _ackContent - (int)rc.bottom), s = _ackScroll;
        if (msg == WM_MOUSEWHEEL) s -= GET_WHEEL_DELTA_WPARAM(wp) * S(64) / WHEEL_DELTA;
        else switch (LOWORD(wp)) { case SB_LINEUP: s -= S(30); break; case SB_LINEDOWN: s += S(30); break; case SB_PAGEUP: s -= rc.bottom; break; case SB_PAGEDOWN: s += rc.bottom; break; case SB_THUMBTRACK: case SB_THUMBPOSITION: { SCROLLINFO si = {sizeof(si), SIF_TRACKPOS}; GetScrollInfo(h, SB_VERT, &si); s = si.nTrackPos; break; } case SB_TOP: s = 0; break; case SB_BOTTOM: s = maxS; break; }
        _ackScroll = std::max(0, std::min(s, maxS)); SetScrollPos(h, SB_VERT, _ackScroll, TRUE); InvalidateRect(h, nullptr, FALSE); return 0; }
    case WM_SETCURSOR: { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); if (LOWORD(lp) == HTCLIENT) { SetCursor(LoadCursor(nullptr, linkAt(_ackLinks, MAKELPARAM(p.x, p.y)) ? IDC_HAND : IDC_ARROW)); return TRUE; } break; }
    case WM_LBUTTONUP: if (const Link* l = linkAt(_ackLinks, lp)) ShellExecuteW(nullptr, L"open", l->url.c_str(), nullptr, nullptr, SW_SHOW); return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: _ackWin = nullptr; return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void ackSetScroll() {
    useDpi(_ackWin); HDC dc = GetDC(_ackWin); _ackContent = paintAck(dc, nullptr, 0, false); ReleaseDC(_ackWin, dc); _ackScroll = 0;
    RECT rc; GetClientRect(_ackWin, &rc);
    SCROLLINFO si = {sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS, 0, _ackContent - 1, (UINT)rc.bottom, 0}; SetScrollInfo(_ackWin, SB_VERT, &si, TRUE);
}
void showAcknowledgements(HINSTANCE inst) {
    _inst = inst; initLook();
    if (_ackWin) { bringToFront(_ackWin); return; }
    static bool reg = false;
    if (!reg) { WNDCLASSW wc = {}; wc.lpfnWndProc = ackProc; wc.hInstance = inst; wc.lpszClassName = L"BaKeyAck"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP)); RegisterClassW(&wc); reg = true; }
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VSCROLL;
    _ackWin = makeWindow(L"BaKeyAck", t("about.ack"), style, AW, AH);
    styleFrame(_ackWin, P.card); if (P.dark) SetWindowTheme(_ackWin, L"DarkMode_Explorer", nullptr);
    ackSetScroll();
    centerOnMouseScreen(_ackWin);
    bringToFront(_ackWin);
}

// ---- about (the author, the forks it comes from and links) -------------------------------------------------------
static const int ABW = 380, ABH = 446;
static std::vector<Link> _aboutLinks;
static LRESULT CALLBACK aboutProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        useDpi(h); Paint p(h, P.card); HDC mem = p.mem; int W = p.rc.right;
        HICON icon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, S(88), S(88), LR_DEFAULTCOLOR);
        if (icon) { DrawIconEx(mem, (W - S(88)) / 2, S(30), icon, S(88), S(88), 0, nullptr, DI_NORMAL); DestroyIcon(icon); }
        drawWordmark(mem, F->wordmarkBig, (W - wordmarkWidth(mem, F->wordmarkBig)) / 2, S(128));
        RECT r2 = {0, S(170), W, S(190)}; text(mem, f("about.version", {VIKEY_VERSION_W}), r2, F->tiny, P.secondary, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        RECT r3 = {S(20), S(196), W - S(20), S(220)}; text(mem, t("about.tagline"), r3, F->body, P.text, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        _aboutLinks.clear(); int y = S(246);
        std::vector<std::vector<Seg>> lines = {
            {{t("about.made"), L"", F->bodySemi, P.text}, {AUTHOR, AUTHOR_URL, F->bodySemi, P.accent}},
            {},
            {{t("about.fork"), L"", F->tiny, P.secondary}, {L"Vikey", L"https://vikey.app", F->tiny, P.accent}, {t("about.fork_by"), L"", F->tiny, P.secondary}},
            {{t("about.based"), L"", F->tiny, P.secondary}, {L"OpenKey", L"https://github.com/tuyenvm/OpenKey", F->tiny, P.accent}, {t("about.based_by"), L"", F->tiny, P.secondary}},
            {{t("about.license"), L"", F->tiny, P.secondary}},
            {},
            {{L"GitHub", L"https://github.com/thanhtran0302/BaKey", F->tiny, P.accent}, {L"   ·   ", L"", F->tiny, P.tertiary}, {t("about.ack"), L"ack:", F->tiny, P.accent}}};
        for (auto& l : lines) { if (l.empty()) { y += S(14); continue; } y += drawSegs(mem, l, 0, y, W, true, _aboutLinks) + S(4); }
        return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); if (LOWORD(lp) == HTCLIENT) { SetCursor(LoadCursor(nullptr, linkAt(_aboutLinks, MAKELPARAM(p.x, p.y)) ? IDC_HAND : IDC_ARROW)); return TRUE; } break; }
    case WM_LBUTTONUP: if (const Link* l = linkAt(_aboutLinks, lp)) { if (l->url == L"ack:") showAcknowledgements(_inst); else ShellExecuteW(nullptr, L"open", l->url.c_str(), nullptr, nullptr, SW_SHOW); } return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: _aboutWin = nullptr; return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void openAbout(HINSTANCE inst) {
    static bool reg = false;
    if (!reg) { WNDCLASSW wc = {}; wc.lpfnWndProc = aboutProc; wc.hInstance = inst; wc.lpszClassName = L"BaKeyAbout"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP)); RegisterClassW(&wc); reg = true; }
    _aboutWin = makeWindow(L"BaKeyAbout", t("about.title"), WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, ABW, ABH);
    styleFrame(_aboutWin, P.card);
    centerOnMouseScreen(_aboutWin);
}
void showAbout(HINSTANCE inst) {
    _inst = inst; initLook();
    if (_aboutWin) { bringToFront(_aboutWin); return; }
    openAbout(inst);
    bringToFront(_aboutWin);
}

// ---- typing log window ------------------------------------------------------------------------
static std::wstring fromUtf8(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n); return w; }
static std::wstring jget(const std::wstring& j, const wchar_t* key) {   // flat JSON string field
    std::wstring k = L"\"" + std::wstring(key) + L"\":"; size_t p = j.find(k); if (p == std::wstring::npos) return L"";
    p += k.size(); if (p < j.size() && j[p] == L'"') { size_t e = p + 1; std::wstring out; while (e < j.size() && j[e] != L'"') { if (j[e] == L'\\' && e + 1 < j.size()) { e++; if (j[e] == L'u' && e + 4 < j.size()) { out += (wchar_t)wcstol(j.substr(e + 1, 4).c_str(), nullptr, 16); e += 4; } else out += j[e]; } else out += j[e]; e++; } return out; }
    size_t e = j.find_first_of(L",}", p); return j.substr(p, e - p);
}
struct Period { std::map<std::wstring, int> c; int get(const wchar_t* k) const { auto i = c.find(k); return i == c.end() ? 0 : i->second; } };
static Period sumStats(int days) {   // TLStat_<day>_<name> registry values
    Period p; HKEY h; if (RegOpenKeyExW(HKEY_CURRENT_USER, prefs::rootKey(), 0, KEY_READ, &h) != ERROR_SUCCESS) return p;
    SYSTEMTIME st; GetLocalTime(&st); FILETIME ft; SystemTimeToFileTime(&st, &ft); ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    std::wstring from = L"0000";
    if (days > 0) { u.QuadPart -= (ULONGLONG)(days - 1) * 864000000000ULL; ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart; SYSTEMTIME fs; FileTimeToSystemTime(&ft, &fs); wchar_t b[16]; swprintf_s(b, L"%04d-%02d-%02d", fs.wYear, fs.wMonth, fs.wDay); from = b; }
    for (DWORD i = 0;; i++) { wchar_t name[256]; DWORD nl = 256, type, v, vs = sizeof(v); LONG rc = RegEnumValueW(h, i, name, &nl, nullptr, &type, (LPBYTE)&v, &vs);
        if (rc == ERROR_MORE_DATA) continue;   // a longer value (the smart-switch table): not a counter
        if (rc != ERROR_SUCCESS) break;
        std::wstring n = name; if (n.rfind(L"TLStat_", 0) != 0 || type != REG_DWORD) continue; std::wstring day = n.substr(7, 10); if (day < from) continue; p.c[n.substr(18)] += (int)v; }
    RegCloseKey(h); return p;
}
struct LogRow { std::wstring time, place, title, detail; int kind; };   // kind: 0 word, 1 manual/undo (orange), 2 other (blue)
static const UINT WM_LOGROWS = WM_APP + 30;   // a background read finished: wParam = its generation, lParam = new std::vector<LogRow>
static unsigned _logGeneration = 0;           // the latest reload; a slower earlier one must not overwrite it
/// The last `limit` events, reading only the end of the file (lines are a few hundred bytes; the log can be 20 MB).
static std::vector<LogRow> readLogTail(const std::wstring& path, int limit) {
    std::vector<LogRow> out;
    HANDLE fh = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (fh == INVALID_HANDLE_VALUE) return out;
    LARGE_INTEGER size = {}; GetFileSizeEx(fh, &size);
    long long tail = (long long)limit * 1024;
    // from one byte before the tail: everything up to the first newline is a partial line (or, when the tail starts right
    // at a line, just that newline), so a whole record at the boundary is kept
    long long start = size.QuadPart > tail ? size.QuadPart - tail - 1 : 0;
    LARGE_INTEGER at; at.QuadPart = start; SetFilePointerEx(fh, at, nullptr, FILE_BEGIN);
    std::string data((size_t)(size.QuadPart - start), 0); DWORD got = 0;
    if (!data.empty()) ReadFile(fh, &data[0], (DWORD)data.size(), &got, nullptr);
    CloseHandle(fh); data.resize(got);
    if (start > 0) { size_t nl = data.find('\n'); if (nl == std::string::npos) return out; data.erase(0, nl + 1); }
    std::vector<std::string> lines; size_t a = 0;
    while (a < data.size()) { size_t b = data.find('\n', a); if (b == std::string::npos) b = data.size(); if (b > a) lines.push_back(data.substr(a, b - a)); a = b + 1; }
    for (auto li = lines.rbegin(); li != lines.rend() && (int)out.size() < limit; ++li) {
        std::wstring j = fromUtf8(*li); if (j.empty() || j[0] != L'{') continue;
        std::wstring e = jget(j, L"e"), to = jget(j, L"to") == L"vi" ? t("log.lang.vi") : t("log.lang.en"), tm = jget(j, L"t");
        LogRow r; r.time = tm.size() >= 19 ? tm.substr(5, 14) : tm; for (auto& ch : r.time) if (ch == L'T') ch = L' ';
        std::wstring app = jget(j, L"app"), site = jget(j, L"site"); r.place = site.empty() ? app : app + L" · " + site;
        if (e == L"word") { r.title = jget(j, L"lang") == L"vi" ? t("log.word.vi") : t("log.word.en"); r.detail = jget(j, L"keys") + L"   [" + jget(j, L"end") + L"]"; }
        else if (e == L"auto") { r.title = f("log.ev.auto", {to}); std::wstring rule = jget(j, L"rule"); r.detail = rule == L"vi_word_to_en" ? t("log.rule.vi2en") : rule == L"en_word_to_vi" ? t("log.rule.en2vi") : t("log.rule.double"); }
        else if (e == L"manual") { r.title = f("log.ev.manual", {to}); r.detail = std::wstring(jget(j, L"via") == L"menu" ? t("log.via.menu") : t("log.via.key")) + std::wstring(jget(j, L"after_auto") == L"true" ? t("log.after_auto") : L""); }
        else if (e == L"undo") { r.title = f("log.ev.undo", {to}); r.detail = t("log.undo.d"); }
        else if (e == L"context") { r.title = f("log.ev.context", {to}); }
        else r.title = e;
        r.kind = e == L"manual" || e == L"undo" ? 1 : (e == L"word" ? 0 : 2);
        out.push_back(r);
    }
    return out;
}
static void showLogRows(const std::vector<LogRow>& rows) {
    ListView_DeleteAllItems(_logList);
    for (int n = 0; n < (int)rows.size(); n++) {
        const LogRow& r = rows[n];
        LVITEMW it = {}; it.mask = LVIF_TEXT | LVIF_PARAM; it.iItem = n; it.pszText = (LPWSTR)r.time.c_str(); it.lParam = r.kind; ListView_InsertItem(_logList, &it);
        ListView_SetItemText(_logList, n, 1, (LPWSTR)r.place.c_str()); ListView_SetItemText(_logList, n, 2, (LPWSTR)r.title.c_str()); ListView_SetItemText(_logList, n, 3, (LPWSTR)r.detail.c_str());
    }
}
static void refreshLog() {
    // the stats as of the flush: a key typed while the rows are read isn't in them, so it isn't counted either
    Period p1 = sumStats(1), p7 = sumStats(7), pa = sumStats(0);
    core::flushTypingLog();
    auto autoN = [](const Period& p) { return p.get(L"auto_vi_word_to_en") + p.get(L"auto_en_word_to_vi") + p.get(L"auto_double_key"); };
    SetWindowTextW(_logSummary, f("log.summary", {std::to_wstring(p1.get(L"manual")), std::to_wstring(autoN(p1))}).c_str());
    const char* rows[][2] = {{"log.words", "words"}, {"log.manual", "manual"}, {"log.auto", "auto"}, {"log.vi2en", "auto_vi_word_to_en"}, {"log.en2vi", "auto_en_word_to_vi"},
                             {"log.double", "auto_double_key"}, {"log.undo", "undo"}, {"log.context", "context"}, {"log.rate", "rate"}};
    ListView_DeleteAllItems(_logGrid);
    const Period* ps[3] = {&p1, &p7, &pa};
    for (int r = 0; r < 9; r++) {
        LVITEMW it = {}; it.mask = LVIF_TEXT; it.iItem = r; it.pszText = (LPWSTR)t(rows[r][0]); ListView_InsertItem(_logGrid, &it);
        for (int c = 0; c < 3; c++) {
            const Period& p = *ps[c]; int words = p.get(L"words_vi") + p.get(L"words_en"); std::wstring v; wchar_t b[32];
            std::wstring key(rows[r][1], rows[r][1] + strlen(rows[r][1]));
            if (key == L"words") v = std::to_wstring(words); else if (key == L"auto") v = std::to_wstring(autoN(p));
            else if (key == L"rate") { if (words) { swprintf_s(b, L"%.1f", 100.0 * p.get(L"manual") / words); v = b; } else v = L"–"; }
            else v = std::to_wstring(p.get(key.c_str()));
            ListView_SetItemText(_logGrid, r, c + 1, (LPWSTR)v.c_str());
        }
    }
    // events, newest first: read off this thread, which also runs the keyboard hook (the file can be 20 MB)
    unsigned gen = ++_logGeneration; HWND win = _logWin; std::wstring path = core::typingLogPath();
    std::thread([gen, win, path] {
        auto* rows = new std::vector<LogRow>(readLogTail(path, 300));
        if (!PostMessageW(win, WM_LOGROWS, gen, (LPARAM)rows)) delete rows;   // the window closed meanwhile
    }).detach();
}
static LRESULT CALLBACK logProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND:
        if (LOWORD(wp) == L_REFRESH) refreshLog();
        else if (LOWORD(wp) == L_OPEN) { core::flushTypingLog(); std::wstring p = core::typingLogPath(); if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"/select,\"" + p + L"\"").c_str(), nullptr, SW_SHOW); else ShellExecuteW(nullptr, L"open", prefs::appDataDir().c_str(), nullptr, nullptr, SW_SHOW); }
        else if (LOWORD(wp) == L_CLEAR) { if (MessageBoxW(h, t("log.clear.body"), t("log.clear.title"), MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) == IDOK) { core::clearTypingLog(); HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, prefs::rootKey(), 0, KEY_READ | KEY_WRITE, &k) == ERROR_SUCCESS) { std::vector<std::wstring> del; for (DWORD i = 0;; i++) { wchar_t name[256]; DWORD nl = 256; if (RegEnumValueW(k, i, name, &nl, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break; if (wcsncmp(name, L"TLStat_", 7) == 0) del.push_back(name); } for (auto& d : del) RegDeleteValueW(k, d.c_str()); RegCloseKey(k); } refreshLog(); } }
        else if (LOWORD(wp) == C_LOGKEYS) { prefs::setInt(L"TypingLogKeys", toggleOn((HWND)lp)); core::reloadSettings(); }
        return 0;
    case WM_NOTIFY: { NMHDR* n = (NMHDR*)lp;
        if (n->hwndFrom == _logList && n->code == NM_CUSTOMDRAW) { NMLVCUSTOMDRAW* cd = (NMLVCUSTOMDRAW*)lp;
            if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) { cd->clrText = cd->nmcd.lItemlParam == 1 ? RGB(230, 120, 0) : (cd->nmcd.lItemlParam == 2 ? RGB(79, 70, 229) : RGB(24, 24, 28)); return CDRF_NEWFONT; } }
        return 0; }
    case WM_LOGROWS: { auto* rows = (std::vector<LogRow>*)lp; if ((unsigned)wp == _logGeneration && _logList) showLogRows(*rows); delete rows; return 0; }
    case WM_CTLCOLORSTATIC: SetBkMode((HDC)wp, TRANSPARENT); SetTextColor((HDC)wp, (HWND)lp == _logSummary ? RGB(24, 24, 28) : RGB(91, 100, 114)); return (LRESULT)GetStockObject(WHITE_BRUSH);
    case WM_SIZE: { useDpi(h); RECT r; GetClientRect(h, &r); MoveWindow(_logList, S(20), S(410), r.right - S(40), r.bottom - S(410) - S(56), TRUE);
        for (int id : {L_REFRESH, L_OPEN, L_CLEAR}) { HWND b = GetDlgItem(h, id); RECT br; GetWindowRect(b, &br); MapWindowPoints(nullptr, h, (POINT*)&br, 2); MoveWindow(b, id == L_CLEAR ? r.right - S(20) - (br.right - br.left) : br.left, r.bottom - S(44), br.right - br.left, S(30), TRUE); } return 0; }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: _logWin = nullptr; _logList = nullptr; return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
void showTypingLog(HINSTANCE inst) {
    _inst = inst; initLook(); registerClasses(inst);
    if (_logWin) { bringToFront(_logWin); refreshLog(); return; }
    static bool reg = false;
    if (!reg) { WNDCLASSW wc = {}; wc.lpfnWndProc = logProc; wc.hInstance = inst; wc.lpszClassName = L"BaKeyLog"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP)); RegisterClassW(&wc); reg = true; }
    _logWin = makeWindow(L"BaKeyLog", t("log.title"), WS_OVERLAPPEDWINDOW, 760, 600);
    HWND w = _logWin;
    auto btnW = [&](const char* k) { return std::max(S(90), textWidth(F->body, t(k)) + S(28)); };
    _logSummary = makeChild(w, L"STATIC", L"", SS_LEFT, S(20), S(20), S(700), S(26), 0, F->section);
    _logGrid = makeChild(w, WC_LISTVIEWW, L"", LVS_REPORT | LVS_NOSORTHEADER | LVS_SINGLESEL, S(20), S(52), S(720), S(252), 0, F->body);
    ListView_SetExtendedListViewStyle(_logGrid, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    const char* heads[] = {nullptr, "log.today", "log.7days", "log.all"}; int widths[] = {330, 120, 120, 120};
    for (int i = 0; i < 4; i++) { LVCOLUMNW c = {}; c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT; c.pszText = (LPWSTR)(heads[i] ? t(heads[i]) : L""); c.cx = S(widths[i]); c.fmt = i ? LVCFMT_RIGHT : LVCFMT_LEFT; ListView_InsertColumn(_logGrid, i, &c); }
    COLORREF white = RGB(255, 255, 255);
    HWND tg = makeChild(w, L"BaKeyToggle", L"", WS_TABSTOP, S(20), S(314), S(130), S(26), C_LOGKEYS); setBg(tg, white); setToggle(tg, prefs::getInt(L"TypingLogKeys", 0) != 0);   // off by default (#15)
    makeChild(w, L"STATIC", t("log.keys"), SS_LEFT, S(160), S(318), S(560), S(22), 0, F->body);
    makeChild(w, L"STATIC", t("log.keys.d"), SS_LEFT, S(160), S(342), S(580), S(52), 1, F->tiny);
    makeChild(w, L"STATIC", t("log.recent"), SS_LEFT, S(20), S(386), S(300), S(22), 0, F->bodySemi);
    _logList = makeChild(w, WC_LISTVIEWW, L"", LVS_REPORT | LVS_NOSORTHEADER | LVS_SINGLESEL, S(20), S(410), S(720), S(130), 0, F->body);
    ListView_SetExtendedListViewStyle(_logList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    const char* eh[] = {"log.col.time", "log.col.place", "log.col.event", "log.col.detail"}; int ew[] = {110, 160, 160, 270};
    for (int i = 0; i < 4; i++) { LVCOLUMNW c = {}; c.mask = LVCF_TEXT | LVCF_WIDTH; c.pszText = (LPWSTR)t(eh[i]); c.cx = S(ew[i]); ListView_InsertColumn(_logList, i, &c); }
    makeChild(w, L"BUTTON", t("log.refresh"), WS_TABSTOP, S(20), S(556), btnW("log.refresh"), S(30), L_REFRESH, F->body);
    makeChild(w, L"BUTTON", t("log.open"), WS_TABSTOP, S(28) + btnW("log.refresh"), S(556), btnW("log.open"), S(30), L_OPEN, F->body);
    makeChild(w, L"BUTTON", t("log.clear"), WS_TABSTOP, S(740) - btnW("log.clear"), S(556), btnW("log.clear"), S(30), L_CLEAR, F->body);
    // the window's own layout (WM_SIZE) puts the list and the buttons against the bottom edge
    RECT rc; GetClientRect(w, &rc); SendMessageW(w, WM_SIZE, 0, MAKELPARAM(rc.right, rc.bottom));
    refreshLog(); centerOnMouseScreen(_logWin); bringToFront(_logWin);
}

// ---- the interface language changed: every open window shows it -------------------------------------------------
void uiLanguageChanged() {
    if (_win) { SetWindowTextW(_win, i18n::appName()); buildMain(); }
    if (_onbWin) buildOnboarding();
    if (_aboutWin) { SetWindowTextW(_aboutWin, t("about.title")); InvalidateRect(_aboutWin, nullptr, FALSE); }
    if (_ackWin) { SetWindowTextW(_ackWin, t("about.ack")); ackSetScroll(); InvalidateRect(_ackWin, nullptr, FALSE); }
    if (_logWin) { DestroyWindow(_logWin); showTypingLog(_inst); }
    if (HWND tray = FindWindowW(L"BaKeyTray", nullptr)) PostMessageW(tray, WM_UILANG_TRAY, 0, 0);
}

// ---- screenshots (--ui-shots=<folder>): every window in every language, light and dark, for reviews ----------------
static int pngEncoder(CLSID* clsid) {
    UINT n = 0, size = 0; GetImageEncodersSize(&n, &size); if (!size) return -1;
    std::vector<BYTE> buf(size); ImageCodecInfo* info = (ImageCodecInfo*)buf.data(); GetImageEncoders(n, size, info);
    for (UINT i = 0; i < n; i++) if (wcscmp(info[i].MimeType, L"image/png") == 0) { *clsid = info[i].Clsid; return (int)i; }
    return -1;
}
static void pump(int ms) {
    DWORD end = GetTickCount() + ms;
    do { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(10); } while (GetTickCount() < end);
}
static void snap(HWND h, const std::wstring& file) {
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW | RDW_FRAME); pump(250);
    RECT r; GetWindowRect(h, &r); int w = r.right - r.left, hh = r.bottom - r.top;
    HDC sdc = GetDC(nullptr), mem = CreateCompatibleDC(sdc); HBITMAP bmp = CreateCompatibleBitmap(sdc, w, hh); HGDIOBJ old = SelectObject(mem, bmp);
    if (!PrintWindow(h, mem, 2 /*PW_RENDERFULLCONTENT*/)) BitBlt(mem, 0, 0, w, hh, sdc, r.left, r.top, SRCCOPY);
    SelectObject(mem, old);
    CLSID png; if (pngEncoder(&png) >= 0) { Bitmap b(bmp, nullptr); b.Save(file.c_str(), &png, nullptr); }
    DeleteObject(bmp); DeleteDC(mem); ReleaseDC(nullptr, sdc);
}
void captureShots(HINSTANCE inst, const std::wstring& dir) {
    _inst = inst; initLook(); registerClasses(inst);
    CreateDirectoryW(dir.c_str(), nullptr);
    static const wchar_t* LANGS[] = {L"vi", L"en", L"fr"};
    static const wchar_t* STEPS[] = {L"welcome", L"practice", L"shortcut", L"accents", L"emoji"};
    for (int theme = 0; theme < 2; theme++) {
        _themeOverride = theme; loadPalette();
        for (int lg = 0; lg < 3; lg++) {
            if (theme == 1 && lg != 2) continue;   // dark: French only
            i18n::overrideLang(lg);
            std::wstring pre = dir + L"\\" + LANGS[lg] + (theme ? L"-dark-" : L"-");
            openMain(inst, 0, false); ShowWindow(_win, SW_SHOWNOACTIVATE); pump(300);
            for (int tab = 0; tab < NAV_COUNT; tab++) {
                if (tab == T_EMOJI) { prefs::setInt(L"EmojiPicker", 1); prefs::setInt(L"EmojiHotkey", 0x20E | 0x300); }
                bool examples = tab == T_SHORTCUTS && shortcuts::all().empty();
                if (examples) {   // the page with a few shortcuts listed (taken away after the shot)
                    shortcuts::put(L"tl", L"trả lời"); shortcuts::put(L"mtn", L"maintenant"); shortcuts::put(L"btw", L"by the way");
                    shortcuts::put(L"addr", L"12 rue de la Paix, 75002 Paris"); shortcuts::put(L"cmn", L"Cảm ơn bạn nhiều nhé!");
                }   // the emoji page with its shortcut row
                SetWindowLongPtrW(_nav, GWLP_USERDATA, tab); selectTab(tab, false); pump(tab == T_EXCLUDED ? 1500 : 200);
                snap(_win, pre + L"main-" + NAV[tab].id + L".png");
                if (examples) for (auto& it : shortcuts::all()) shortcuts::remove(it.key);
                if (tab == T_ACCENTS) { pageScrollTo(100000); pump(200); snap(_win, pre + L"main-accents-bottom.png"); }
            }
            DestroyWindow(_win);
            for (int s = 0; s < S_COUNT; s++) { openOnboarding(inst, s); ShowWindow(_onbWin, SW_SHOWNOACTIVATE); pump(200); snap(_onbWin, pre + L"guide-" + STEPS[s] + L".png"); DestroyWindow(_onbWin); }
            openAbout(inst); ShowWindow(_aboutWin, SW_SHOWNOACTIVATE); pump(200); snap(_aboutWin, pre + L"about.png"); DestroyWindow(_aboutWin);
            if (lg == 2) {   // BaKey: the press-and-hold accent picker, as it opens and with a form highlighted
                accent::setThemeOverride(theme);
                accent::show(inst, accent::candidates(L'e')); pump(400); snap(accent::window(), pre + L"accent-e.png");
                accent::show(inst, accent::candidates(L'a')); accent::select(1); pump(400); snap(accent::window(), pre + L"accent-a-selected.png");
                accent::hide(); accent::setThemeOverride(-1);
            }
        }
    }
    i18n::overrideLang(-1); _themeOverride = -1; loadPalette();
}

}} // namespace
