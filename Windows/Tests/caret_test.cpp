// The accent picker opens next to the text cursor in a web app (Chromium, the engine of WhatsApp, Slack, Discord...).
// Opens Edge as an app window on a page laid out like a chat, with the cursor after a few words in a field at the
// bottom; the mouse pointer is far away, at the top left. The page works out where its cursor is and says so in its
// title; the picker must open right above it.
// usage: bakey_caret_test [screenshot.png]   exit code: 0 ok, 1 failed, 2 could not run (no Edge, or never in front)
#include <windows.h>
#include <objidl.h>
#include <algorithm>
using std::min; using std::max;
#include <gdiplus.h>
#include <shellapi.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include "AccentPicker.h"
#include "Caret.h"
using namespace vikey;

static const char* PAGE = R"(<!doctype html><meta charset=utf-8><title>loading</title>
<style>body{margin:0;height:100vh;display:flex;flex-direction:column;font:16px Segoe UI;background:#efeae2}
#talk{flex:1;padding:24px}#talk p{background:#fff;border-radius:8px;padding:10px 14px;width:max-content}
#bar{background:#f0f2f5;padding:12px 60px}#box{background:#fff;border-radius:8px;padding:10px 14px;outline:0;min-height:22px}</style>
<div id=talk><p>Salut, tu viens ce soir ?</div><div id=bar><div id=box contenteditable role=textbox>Oui, bien sur, on se retrouve au cafe</div></div>
<script>
const box = document.getElementById('box');
function place() {
  box.focus(); const t = box.firstChild, s = getSelection(); s.collapse(t, t.length);
  const r = document.createRange(); r.setStart(t, t.length - 1); r.setEnd(t, t.length); const b = r.getBoundingClientRect(), k = devicePixelRatio;
  const side = (outerWidth - innerWidth) / 2, top = outerHeight - innerHeight - side;
  document.title = 'caret ' + [(screenX + side + b.right) * k, (screenY + top + b.top) * k, (screenY + top + b.bottom) * k].map(Math.round).join(' ');
}
setInterval(place, 300);
</script>)";

static HWND _page = nullptr; static int _x, _top, _bottom;
static BOOL CALLBACK findPage(HWND h, LPARAM) {
    wchar_t t[200] = L""; GetWindowTextW(h, t, 200);
    if (IsWindowVisible(h) && swscanf_s(t, L"caret %d %d %d", &_x, &_top, &_bottom) == 3) { _page = h; return FALSE; }
    return TRUE;
}
static void pump(int ms) {
    for (ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end; Sleep(5)) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }
}
static void screenshot(const wchar_t* path) {
    using namespace Gdiplus; GdiplusStartupInput in; ULONG_PTR tok; GdiplusStartup(&tok, &in, nullptr);
    RECT r; GetWindowRect(_page, &r); int w = r.right - r.left, h = r.bottom - r.top;
    HDC s = GetDC(nullptr), m = CreateCompatibleDC(s); HBITMAP b = CreateCompatibleBitmap(s, w, h); SelectObject(m, b);
    BitBlt(m, 0, 0, w, h, s, r.left, r.top, SRCCOPY | CAPTUREBLT);
    { Bitmap img(b, nullptr); CLSID png; CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png); img.Save(path, &png, nullptr); }
    DeleteDC(m); DeleteObject(b); ReleaseDC(nullptr, s); GdiplusShutdown(tok);
}

int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp); std::wstring dir = tmp, html = dir + L"bakey_caret_test.html";
    std::ofstream(html.c_str(), std::ios::binary) << PAGE;
    std::wstring args = L"--app=\"file:///" + html + L"\" --user-data-dir=\"" + dir + L"bakey_caret_edge\" --no-first-run --no-default-browser-check --window-position=80,60 --window-size=900,620";
    SHELLEXECUTEINFOW e = {sizeof(e)}; e.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI; e.lpFile = L"msedge.exe"; e.lpParameters = args.c_str(); e.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&e)) { printf("caret: skipped, no Edge\n"); return 2; }
    for (int i = 0; i < 300 && !_page; i++) { Sleep(100); EnumWindows(findPage, 0); }
    if (!_page) { printf("caret: skipped, the page never loaded\n"); return 2; }
    for (int i = 0; i < 20 && GetForegroundWindow() != _page; i++) { keybd_event(VK_MENU, 0, 0, 0); keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0); SetForegroundWindow(_page); Sleep(200); }
    if (GetForegroundWindow() != _page) { printf("caret: skipped, the page is not in front\n"); PostMessageW(_page, WM_CLOSE, 0, 0); return 2; }
    SetCursorPos(5, 5);

    // Chromium builds its accessibility tree when first asked: BaKey's password check has done that long before a picker opens
    static const char* NAMES[] = {"none", "classic", "accessible", "UI Automation text", "field", "window"};
    caret::Place p; bool found = false;
    for (int i = 0; i < 20 && !found; i++) { p = caret::ask(); found = p.source == caret::ACCESSIBLE || p.source == caret::UIA_TEXT; if (!found) Sleep(250); }
    ULONGLONG t0 = GetTickCount64(); p = caret::ask(); ULONGLONG took = GetTickCount64() - t0;
    EnumWindows(findPage, 0);
    printf("page says caret at x %d, y %d-%d; found x %ld, y %ld-%ld (%s, %llu ms)\n", _x, _top, _bottom, p.rect.left, p.rect.top, p.rect.bottom, NAMES[p.source], took);
    bool ok = found && abs((int)p.rect.left - _x) <= 12 && abs((int)p.rect.top - _top) <= 12;

    accent::show(GetModuleHandleW(nullptr), accent::candidates(L'e')); pump(800);
    RECT w = {}; bool open = accent::isOpen() && IsWindowVisible(accent::window()) && GetWindowRect(accent::window(), &w);
    printf("picker: x %ld-%ld, y %ld-%ld\n", w.left, w.right, w.top, w.bottom);
    ok = ok && open && w.left <= _x && w.right >= _x && w.bottom <= _top + 12 && _top - w.bottom <= 40;
    if (argc > 1) screenshot(argv[1]);
    accent::hide();
    // closed before the app has answered: it must not open afterwards
    accent::show(GetModuleHandleW(nullptr), accent::candidates(L'e')); accent::hide(); pump(500);
    if (IsWindowVisible(accent::window())) { printf("picker opened after being closed\n"); ok = false; }
    PostMessageW(_page, WM_CLOSE, 0, 0);
    printf(ok ? "caret: ok\n" : "caret: FAIL\n");
    return ok ? 0 : 1;
}
