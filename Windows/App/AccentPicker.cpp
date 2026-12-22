// BaKey: the press-and-hold accent picker (see AccentPicker.h).
#include "AccentPicker.h"
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <cwctype>
#include <algorithm>
#include <mutex>
#include <thread>
#include "Caret.h"

namespace vikey { namespace accent {

// The order of macOS 26 (its press-and-hold menu, ABC / US keyboard), so the numbers are the ones of a Mac: e then 2 is é.
// Sources: accent-pad.com/how-to-type-accents-on-mac (the e menu, captured on 26.6.2) and accentletters.wiki (every letter).
// Then, last, the Vietnamese letters macOS doesn't offer there but Telex makes (ă ơ ư đ).
static const struct { wchar_t base; const wchar_t* forms; } kForms[] = {
    {L'a', L"\u00e0\u00e1\u00e2\u00e4\u01ce\u00e6\u00e3\u00e5\u0101\u0103"},      // à á â ä ǎ æ ã å ā + ă
    {L'e', L"\u00e8\u00e9\u00ea\u00eb\u011b\u1ebd\u0113\u0117\u0119"},            // è é ê ë ě ẽ ē ė ę
    {L'i', L"\u00ec\u00ed\u00ee\u00ef\u01d0\u0129\u012b\u0131\u012f"},            // ì í î ï ǐ ĩ ī ı į
    {L'o', L"\u00f2\u00f3\u00f4\u00f6\u01d2\u0153\u00f8\u00f5\u014d\u01a1"},      // ò ó ô ö ǒ œ ø õ ō + ơ
    {L'u', L"\u00f9\u00fa\u00fb\u00fc\u01d4\u0169\u016b\u0171\u016f\u01b0"},      // ù ú û ü ǔ ũ ū ű ů + ư
    {L'c', L"\u00e7\u0107\u010d\u010b"},                                          // ç ć č ċ
    {L'n', L"\u00f1\u0144\u0146\u0148"},                                          // ñ ń ņ ň
    {L'y', L"\u00fd\u0177\u00ff"},                                                // ý ŷ ÿ
    {L's', L"\u00df\u015f\u0219\u015b\u0161"},                                    // ß ş ș ś š
    {L'z', L"\u017a\u017e\u017c"},                                                // ź ž ż
    {L'l', L"\u0142\u013c\u013e"},                                                // ł ļ ľ
    {L'd', L"\u010f\u00f0\u0111"},                                                // ď ð + đ
};

std::wstring candidates(wchar_t letter) {
    bool upper = iswupper(letter) != 0; wchar_t low = (wchar_t)towlower(letter);
    for (auto& f : kForms) if (f.base == low) {
        if (!upper) return f.forms;
        std::wstring s;
        for (const wchar_t* c = f.forms; *c; c++) {
            if (*c == 0x0131) continue;                                       // dotless i: its capital is the I already typed
            wchar_t u = *c; if (u != 0x00DF) CharUpperBuffW(&u, 1);           // ß has no single capital in common use
            s += u;
        }
        return s;
    }
    return L"";
}

// ---- The popup: Direct2D + DirectWrite, BaKey's look (design/BRAND.md: indigo accent, Windows 11 greys) ----------
// A white (or dark) card with rounded corners and the system shadow; each form big, its number in a small keycap below.
// The highlighted form is an indigo pill; the pointer gets a soft tint. It fades and slides in over ~120 ms.
static HWND _win = nullptr; static std::wstring _forms; static int _sel = -1, _hover = -1; static UINT _dpi = 96;
static ID2D1Factory* _d2d = nullptr; static IDWriteFactory* _dw = nullptr; static ID2D1HwndRenderTarget* _rt = nullptr;
static IDWriteTextFormat *_fLetter = nullptr, *_fNum = nullptr;
static int _fade = 0; static int _slideY = 0, _finalY = 0, _finalX = 0;
static const float CELL_W = 44, CELL_H = 58, PAD = 6, RADIUS = 9;
static const UINT_PTR TIMER_FADE = 1, TIMER_CARET = 2;
static const UINT WM_CARET = WM_APP + 1; static const UINT CARET_WAIT_MS = 250;
static void caretAnswered(unsigned request); static void caretTimedOut();
static float SF(float v) { return v * _dpi / 96.0f; }
static int S(float v) { return (int)(SF(v) + 0.5f); }

static int _themeOverride = -1;
void setThemeOverride(int theme) { _themeOverride = theme; }
static bool darkMode() {
    if (_themeOverride >= 0) return _themeOverride == 1;
    DWORD v = 1, n = sizeof(v);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &n);
    return v == 0;
}
template <class T> static void release(T*& p) { if (p) { p->Release(); p = nullptr; } }
static void dropGraphics() { release(_rt); release(_fLetter); release(_fNum); }
static void makeGraphics() {
    if (!_d2d) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &_d2d);
    if (!_dw) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&_dw);
    if (!_d2d || !_dw) return;
    RECT rc; GetClientRect(_win, &rc);
    if (!_rt) {
        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(), 96.0f, 96.0f);
        _d2d->CreateHwndRenderTarget(props, D2D1::HwndRenderTargetProperties(_win, D2D1::SizeU(rc.right, rc.bottom)), &_rt);
        if (_rt) _rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    } else _rt->Resize(D2D1::SizeU(rc.right, rc.bottom));
    if (!_fLetter) {
        // Segoe UI Variable on Windows 11 (DirectWrite falls back to Segoe UI on Windows 10)
        _dw->CreateTextFormat(L"Segoe UI Variable Display", nullptr, DWRITE_FONT_WEIGHT_SEMI_LIGHT, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, SF(25), L"", &_fLetter);
        _dw->CreateTextFormat(L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, SF(10.5f), L"", &_fNum);
        for (auto* f : {_fLetter, _fNum}) if (f) { f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); }
    }
}
static D2D1_COLOR_F rgb(UINT32 c, float a = 1.0f) { return D2D1::ColorF(c, a); }

static void paint(HWND h) {
    PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps);
    makeGraphics(); if (!_rt || !_fLetter || !_fNum) return;
    bool dark = darkMode();
    D2D1_COLOR_F bg = dark ? rgb(0x2C2C2F) : rgb(0xFFFFFF), text = dark ? rgb(0xF5F5F7) : rgb(0x18181C),
                 secondary = dark ? rgb(0xB0B4BE) : rgb(0x5B6472), keycap = dark ? rgb(0xFFFFFF, 0.08f) : rgb(0x000000, 0.05f),
                 brand = dark ? rgb(0x8C87FF) : rgb(0x4F46E5), onBrand = dark ? rgb(0x121028) : rgb(0xFFFFFF),
                 hover = dark ? rgb(0x8C87FF, 0.16f) : rgb(0x4F46E5, 0.08f);
    _rt->BeginDraw();
    _rt->Clear(bg);
    ID2D1SolidColorBrush* b = nullptr; _rt->CreateSolidColorBrush(text, &b);
    if (!b) { _rt->EndDraw(); return; }
    for (int i = 0; i < (int)_forms.size(); i++) {
        float x = SF(PAD) + i * SF(CELL_W), y = SF(PAD);
        D2D1_RECT_F cell = D2D1::RectF(x + SF(2), y, x + SF(CELL_W) - SF(2), y + SF(CELL_H));
        bool on = i == _sel, hov = !on && i == _hover;
        if (on || hov) { b->SetColor(on ? brand : hover); _rt->FillRoundedRectangle(D2D1::RoundedRect(cell, SF(RADIUS - 2), SF(RADIUS - 2)), b); }
        b->SetColor(on ? onBrand : text);
        _rt->DrawTextW(&_forms[i], 1, _fLetter, D2D1::RectF(cell.left, cell.top + SF(2), cell.right, cell.top + SF(37)), b, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
        if (i < 10) {   // the number to press (0 for the tenth), in a small keycap
            float cx = (cell.left + cell.right) / 2, ky = cell.top + SF(40);
            D2D1_RECT_F cap = D2D1::RectF(cx - SF(8), ky, cx + SF(8), ky + SF(14));
            if (!on) { b->SetColor(keycap); _rt->FillRoundedRectangle(D2D1::RoundedRect(cap, SF(4), SF(4)), b); }
            D2D1_COLOR_F nc = on ? onBrand : secondary; if (on) nc.a = 0.85f;
            b->SetColor(nc);
            wchar_t num = (wchar_t)(i == 9 ? L'0' : L'1' + i);
            _rt->DrawTextW(&num, 1, _fNum, cap, b);
        }
    }
    b->Release();
    if (_rt->EndDraw() == D2DERR_RECREATE_TARGET) dropGraphics();
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PAINT: paint(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;   // a click picks (in the mouse hook) without taking the focus
    case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE;
    case WM_MOUSEMOVE: {
        int i = (int)(((float)(short)LOWORD(l) - SF(PAD)) / SF(CELL_W)); if (i < 0 || i >= (int)_forms.size()) i = -1;
        if (i != _hover) { _hover = i; InvalidateRect(h, nullptr, FALSE); }
        TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0}; TrackMouseEvent(&t); return 0; }
    case WM_MOUSELEAVE: if (_hover != -1) { _hover = -1; InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_TIMER:
        if (w == TIMER_FADE) {   // ease out: fade in and slide 6 px into place
            _fade = std::min(255, _fade + 40);
            float t = _fade / 255.0f, e = 1 - (1 - t) * (1 - t) * (1 - t);
            SetLayeredWindowAttributes(h, 0, (BYTE)_fade, LWA_ALPHA);
            SetWindowPos(h, nullptr, _finalX, _finalY + (int)(_slideY * (1 - e)), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            if (_fade >= 255) KillTimer(h, TIMER_FADE);
        } else if (w == TIMER_CARET) caretTimedOut();
        return 0;
    case WM_CARET: caretAnswered((unsigned)w); return 0;
    case WM_DPICHANGED: dropGraphics(); return 0;
    case WM_DESTROY: dropGraphics(); _win = nullptr; return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// Where the text cursor is: classic text fields say at once. Any other app is asked on a thread of its own, since the
// answer can take a while and this thread also runs the keyboard hook; the picker opens when it comes. After
// CARET_WAIT_MS it opens with the best place known by then.
static bool _waiting = false; static unsigned _request = 0;   // main thread
static std::mutex _caretMutex; static HANDLE _caretWake = nullptr;
static unsigned _asked = 0, _answered = 0; static caret::Place _place;   // under _caretMutex: the request to answer, the one _place is for
static void publishPlace(const caret::Place& p, void* request) {
    std::lock_guard<std::mutex> g(_caretMutex);
    if (_asked == *(unsigned*)request) { _place = p; _answered = _asked; }
}
static void runCaret() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    for (;;) {
        WaitForSingleObject(_caretWake, INFINITE);
        unsigned request; { std::lock_guard<std::mutex> g(_caretMutex); request = _asked; }
        publishPlace(caret::ask(publishPlace, &request), &request);
        PostMessageW(_win, WM_CARET, request, 0);
    }
}
static void openAt(const RECT& caret);
static void stopWaiting() { _waiting = false; if (_win) KillTimer(_win, TIMER_CARET); }
static void caretAnswered(unsigned request) {
    if (!_waiting || request != _request) return;   // closed, or opened, meanwhile
    caret::Place p; { std::lock_guard<std::mutex> g(_caretMutex); p = _place; }
    stopWaiting(); openAt(p.rect);
}
static void caretTimedOut() {
    if (!_waiting) { KillTimer(_win, TIMER_CARET); return; }
    caret::Place p; { std::lock_guard<std::mutex> g(_caretMutex); if (_answered == _request) p = _place; }
    if (p.source == caret::NONE) p = caret::windowPlace();
    stopWaiting(); openAt(p.rect);
}

void show(HINSTANCE inst, const std::wstring& forms) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc = {}; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"BaKeyAccentPicker"; wc.style = CS_DROPSHADOW;
        wc.hCursor = LoadCursor(nullptr, IDC_HAND);
        RegisterClassW(&wc); registered = true;
    }
    hide();
    if (!_win) {
        _win = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED, L"BaKeyAccentPicker", L"", WS_POPUP,
                               0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
        if (!_win) return;
        DWORD round = 2; DwmSetWindowAttribute(_win, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE: round*/, &round, sizeof(round));
    }
    _forms = forms;
    caret::Place p; if (caret::win32(p)) { openAt(p.rect); return; }
    if (!_caretWake) { _caretWake = CreateEventW(nullptr, FALSE, FALSE, nullptr); std::thread(runCaret).detach(); }
    { std::lock_guard<std::mutex> g(_caretMutex); _asked = ++_request; }
    _waiting = true; SetTimer(_win, TIMER_CARET, CARET_WAIT_MS, nullptr); SetEvent(_caretWake);
}

/// Opens the picker for _forms next to this text cursor.
static void openAt(const RECT& caret) {
    HMONITOR mon = MonitorFromPoint({caret.left, caret.top}, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {sizeof(mi)}; GetMonitorInfoW(mon, &mi);
    UINT dx = 96, dy = 96;
    typedef HRESULT(WINAPI* GetDpiForMonitorFn)(HMONITOR, int, UINT*, UINT*);
    static GetDpiForMonitorFn dpiFn = [] { HMODULE m = LoadLibraryW(L"shcore.dll"); return m ? (GetDpiForMonitorFn)GetProcAddress(m, "GetDpiForMonitor") : nullptr; }();
    UINT newDpi = dpiFn && SUCCEEDED(dpiFn(mon, 0, &dx, &dy)) ? dx : 96;
    if (newDpi != _dpi) { _dpi = newDpi; release(_fLetter); release(_fNum); }
    int w = S(PAD) * 2 + S(CELL_W) * (int)_forms.size(), h = S(PAD) * 2 + S(CELL_H);
    int x = caret.left - S(PAD) - S(CELL_W) / 2, y = caret.top - h - S(8);           // above the letter, like macOS
    _slideY = S(6);
    if (y < mi.rcWork.top) { y = caret.bottom + S(8); _slideY = -S(6); }            // no room above: below, sliding down
    x = std::max((int)mi.rcWork.left, std::min(x, (int)mi.rcWork.right - w));
    _finalX = x; _finalY = y;
    COLORREF border = darkMode() ? RGB(58, 58, 62) : RGB(222, 222, 228);
    DwmSetWindowAttribute(_win, 34 /*DWMWA_BORDER_COLOR*/, &border, sizeof(border));
    _fade = 0; SetLayeredWindowAttributes(_win, 0, 0, LWA_ALPHA);
    SetWindowPos(_win, HWND_TOPMOST, x, y + _slideY, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    if (_rt) { RECT rc; GetClientRect(_win, &rc); _rt->Resize(D2D1::SizeU(rc.right, rc.bottom)); }
    InvalidateRect(_win, nullptr, FALSE); UpdateWindow(_win);
    SetTimer(_win, TIMER_FADE, 15, nullptr);
}

void hide() { stopWaiting(); if (_win) { KillTimer(_win, TIMER_FADE); ShowWindow(_win, SW_HIDE); } _forms.clear(); _sel = -1; _hover = -1; }
bool isOpen() { return _win && !_forms.empty() && (_waiting || IsWindowVisible(_win)); }   // about to open counts: its keys already work
int selected() { return _sel; }
void select(int i) { _sel = _forms.empty() ? -1 : std::max(0, std::min(i, (int)_forms.size() - 1)); if (_win) InvalidateRect(_win, nullptr, FALSE); }
const std::wstring& shown() { return _forms; }
HWND window() { return _win; }
int hitTest(POINT p) {
    if (!isOpen() || _waiting) return -1;
    RECT r; GetWindowRect(_win, &r); if (!PtInRect(&r, p)) return -1;
    int i = (p.x - r.left - S(PAD)) / S(CELL_W);
    return i >= 0 && i < (int)_forms.size() ? i : -1;
}

}} // namespace
