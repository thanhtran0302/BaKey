// BaKey: where the text cursor of the app in front is on screen (see Caret.h).
#include "Caret.h"
#include <oleacc.h>
#include <uiautomation.h>
#include <algorithm>
#include <cwchar>

namespace vikey { namespace caret {

template <class T> static void release(T*& p) { if (p) { p->Release(); p = nullptr; } }

bool win32(Place& out) {
    HWND fg = GetForegroundWindow(); GUITHREADINFO gi = {sizeof(gi)};
    if (!fg || !GetGUIThreadInfo(GetWindowThreadProcessId(fg, nullptr), &gi) || !gi.hwndCaret || IsRectEmpty(&gi.rcCaret)) return false;
    out.rect = gi.rcCaret; MapWindowPoints(gi.hwndCaret, nullptr, (POINT*)&out.rect, 2); out.source = CLASSIC;
    return true;
}

Place windowPlace() {
    Place p; RECT w; HWND fg = GetForegroundWindow();
    if (fg && !IsIconic(fg) && GetWindowRect(fg, &w) && !IsRectEmpty(&w)) {
        LONG x = (w.left + w.right) / 2, y = w.bottom - (w.bottom - w.top) / 8;
        p.rect = {x, y, x + 1, y + 1}; p.source = WINDOW; return p;
    }
    POINT m = {}; GetCursorPos(&m); p.rect = {m.x, m.y, m.x + 1, m.y + 16}; return p;
}

/// Some apps answer with a leftover or empty caret: a real one has a height, and lies inside `box`.
static bool plausible(const RECT& r, RECT box) {
    InflateRect(&box, 8, 8);
    LONG h = r.bottom - r.top; POINT middle = {r.left, (r.top + r.bottom) / 2};
    return h > 0 && h <= (box.bottom - box.top) && PtInRect(&box, middle);
}

static bool accessibleCaret(HWND h, const RECT& box, RECT& out) {
    IAccessible* acc = nullptr;
    if (!h || FAILED(AccessibleObjectFromWindow(h, (DWORD)OBJID_CARET, IID_IAccessible, (void**)&acc)) || !acc) return false;
    long x = 0, y = 0, w = 0, ht = 0; VARIANT self; self.vt = VT_I4; self.lVal = CHILDID_SELF;
    HRESULT hr = acc->accLocation(&x, &y, &w, &ht, self); acc->Release();
    if (FAILED(hr) || (!x && !y)) return false;
    RECT r = {x, y, x + std::max(1L, w), y + ht};
    if (!plausible(r, box)) return false;
    out = r; return true;
}

// Web content (Chromium: browsers, Electron, WebView2 apps such as WhatsApp) has its caret on an inner window, which is
// not the one Windows reports as focused.
struct WebSearch { RECT box; RECT found; bool ok; };
static BOOL CALLBACK tryWebWindow(HWND h, LPARAM l) {
    auto* s = (WebSearch*)l; wchar_t cls[64] = L""; GetClassNameW(h, cls, 64);
    if (wcscmp(cls, L"Chrome_RenderWidgetHostHWND") || !IsWindowVisible(h)) return TRUE;
    s->ok = accessibleCaret(h, s->box, s->found);
    return !s->ok;
}

/// The rectangle of a text range: the first (or last) line it covers. False when it has none.
static bool rangeRect(IUIAutomationTextRange* range, bool last, RECT& out) {
    SAFEARRAY* sa = nullptr; if (FAILED(range->GetBoundingRectangles(&sa)) || !sa) return false;
    LONG lo = 0, hi = -1; double* d = nullptr; bool ok = false;
    if (SUCCEEDED(SafeArrayGetLBound(sa, 1, &lo)) && SUCCEEDED(SafeArrayGetUBound(sa, 1, &hi)) && hi - lo + 1 >= 4 && SUCCEEDED(SafeArrayAccessData(sa, (void**)&d))) {
        double* r = last ? d + (hi - lo + 1) / 4 * 4 - 4 : d;   // left, top, width, height
        if (r[3] > 0) { out = {(LONG)r[0], (LONG)r[1], (LONG)(r[0] + r[2]), (LONG)(r[1] + r[3])}; ok = true; }
        SafeArrayUnaccessData(sa);
    }
    SafeArrayDestroy(sa);
    return ok;
}
/// The caret from the text range where it is. An empty range often has no rectangle, so the letter before it (the one
/// just typed) gives the place: its right edge.
static bool rangeCaret(IUIAutomationTextRange* at, RECT& out) {
    IUIAutomationTextRange* r = nullptr; int moved = 0; bool ok = false;
    if (SUCCEEDED(at->Clone(&r)) && r) {
        r->MoveEndpointByRange(TextPatternRangeEndpoint_Start, at, TextPatternRangeEndpoint_End);   // a selection: its end
        if (SUCCEEDED(r->MoveEndpointByUnit(TextPatternRangeEndpoint_Start, TextUnit_Character, -1, &moved)) && moved && rangeRect(r, true, out)) {
            out.left = out.right; out.right++; ok = true;
        }
        r->Release();
    }
    if (!ok && rangeRect(at, false, out)) { out.right = out.left + 1; ok = true; }
    return ok;
}
static bool textCaret(IUIAutomationElement* el, RECT& out) {
    bool ok = false; IUIAutomationTextRange* range = nullptr;
    IUIAutomationTextPattern2* t2 = nullptr; BOOL active = FALSE;
    if (SUCCEEDED(el->GetCurrentPatternAs(UIA_TextPattern2Id, IID_PPV_ARGS(&t2))) && t2) {
        if (SUCCEEDED(t2->GetCaretRange(&active, &range)) && range) ok = rangeCaret(range, out);
        release(range); t2->Release();
    }
    if (ok) return true;
    IUIAutomationTextPattern* t = nullptr;
    if (SUCCEEDED(el->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&t))) && t) {
        IUIAutomationTextRangeArray* sel = nullptr; int n = 0;
        if (SUCCEEDED(t->GetSelection(&sel)) && sel && SUCCEEDED(sel->get_Length(&n)) && n > 0 && SUCCEEDED(sel->GetElement(0, &range)) && range) ok = rangeCaret(range, out);
        release(range); release(sel); t->Release();
    }
    return ok;
}

/// One UI Automation client per thread, with short timeouts (Windows 8+).
static IUIAutomation* client() {
    static thread_local IUIAutomation* uia = nullptr;
    if (uia) return uia;
    IUIAutomation2* u2 = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&u2))) && u2) {
        u2->put_ConnectionTimeout(1000); u2->put_TransactionTimeout(1000); uia = u2;
    } else CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&uia));
    return uia;
}

Place ask(void (*early)(const Place&, void*), void* context) {
    Place p; HWND fg = GetForegroundWindow(); RECT win;
    if (!fg || !GetWindowRect(fg, &win)) return windowPlace();
    GUITHREADINFO gi = {sizeof(gi)}; GetGUIThreadInfo(GetWindowThreadProcessId(fg, nullptr), &gi);
    if (accessibleCaret(gi.hwndFocus ? gi.hwndFocus : fg, win, p.rect)) p.source = ACCESSIBLE;
    else {
        WebSearch s = {win, {}, false}; EnumChildWindows(fg, tryWebWindow, (LPARAM)&s);
        if (s.ok) { p.rect = s.found; p.source = ACCESSIBLE; }
    }
    if (p.source && early) early(p, context);

    // UI Automation: the field with the focus. It confirms the caret found above (a leftover one is elsewhere), or finds it.
    IUIAutomation* uia = client(); IUIAutomationElement* el = nullptr;
    if (!uia || FAILED(uia->GetFocusedElement(&el)) || !el) return p.source ? p : windowPlace();
    RECT box = {}; bool hasBox = SUCCEEDED(el->get_CurrentBoundingRectangle(&box)) && !IsRectEmpty(&box);
    if (p.source && (!hasBox || plausible(p.rect, box))) { el->Release(); return p; }
    RECT r;
    if (textCaret(el, r) && plausible(r, hasBox ? box : win)) { p.rect = r; p.source = UIA_TEXT; }
    else if (hasBox && (box.bottom - box.top) * 3 <= win.bottom - win.top) { p.rect = {box.left, box.top, box.left + 1, box.bottom}; p.source = FIELD; }
    else p = windowPlace();
    el->Release();
    return p;
}

}} // namespace
