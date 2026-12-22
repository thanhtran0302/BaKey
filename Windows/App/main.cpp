// BaKey for Windows: tray icon (VI / EN), menu, and the message loop the hooks need.
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <windowsx.h>
#include <vector>
#include <algorithm>
#include <objidl.h>   // IStream, which WIN32_LEAN_AND_MEAN leaves out and gdiplus.h needs
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#include "Core.h"
#include "Prefs.h"
#include "Site.h"
#include "Settings.h"
#include "Updater.h"
#include "Emoji.h"
#include "CrashReporter.h"
#include "I18n.h"
#include "Sync.h"
#include "../../Engine/Vietnamese.h"
#include "resource.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "gdiplus.lib")

static const UINT WM_TRAY = WM_APP + 1;
static const UINT WM_VIKEY_SETLANG = WM_APP + 2;   // tests: wParam = language (0 English, 1 Vietnamese)
static const UINT WM_VIKEY_EMOJI = WM_APP + 5;     // the emoji hotkey, posted from the keyboard hook
static const UINT WM_VIKEY_RELOAD = WM_APP + 7;    // tests: a setting changed in the registry (WM_APP + 6 is site::WM_SITE)
static const UINT WM_VIKEY_UILANG = WM_APP + 8;    // the interface language (or the French setting) changed: the tooltip follows
static const UINT WM_TASKBARCREATED = RegisterWindowMessageW(L"TaskbarCreated");   // Explorer (re)started: the tray is empty
static const UINT TIMER_FLUSH = 1;
static const UINT TIMER_SYNC = 2;    // the sync folder (Sync.h): a look every few seconds
enum { ID_VIET = 100, ID_ENG, ID_SETTINGS, ID_AUTOSWITCH, ID_UPDATE, ID_LOGTOGGLE, ID_LOG, ID_ABOUT, ID_QUIT, ID_FEEDBACK, ID_GUIDE, ID_AUTOSWITCH_APP };

static HWND _hwnd; static NOTIFYICONDATAW _nid = {};
static HICON _iconV, _iconE;

/// The tray glyph, drawn with GDI+ at the size the taskbar uses (16 px at 100 %, 24 px at 150 %…), anti-aliased.
/// Vietnamese: the brand-indigo key with a white "VI". English (and French): the same key as a soft tint of the taskbar's
/// own ink with "EN", so the mode reads at a glance on a light or a dark taskbar.
static Gdiplus::Bitmap* drawTrayGlyph(bool vietnamese, bool dark, int z) {
    using namespace Gdiplus;
    Bitmap* bmp = new Bitmap(z, z, PixelFormat32bppARGB);
    Graphics g(bmp); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHalf); g.Clear(Color(0, 0, 0, 0));
    float u = z / 32.0f, x = 1 * u, y = 3 * u, w = 30 * u, h = 26 * u, d = 2 * 7 * u;
    GraphicsPath key;
    key.AddArc(x, y, d, d, 180, 90); key.AddArc(x + w - d, y, d, d, 270, 90);
    key.AddArc(x + w - d, y + h - d, d, d, 0, 90); key.AddArc(x, y + h - d, d, d, 90, 90); key.CloseFigure();
    Color ink = dark ? Color(255, 255, 255, 255) : Color(255, 27, 27, 27);
    SolidBrush fill(vietnamese ? Color(255, 0x4F, 0x46, 0xE5) : dark ? Color(64, 255, 255, 255) : Color(34, 0, 0, 0));
    g.FillPath(&fill, &key);
    // the letters as a path, centered on their own bounds (a cap-height box: no descenders in VI / EN)
    FontFamily family(L"Segoe UI"); GraphicsPath label; StringFormat fmt(StringFormat::GenericTypographic());
    label.AddString(vietnamese ? L"VI" : L"EN", -1, &family, FontStyleBold, 18.5f * u, PointF(0, 0), &fmt);
    RectF b; label.GetBounds(&b);
    Matrix m; m.Translate(x + w / 2 - (b.X + b.Width / 2), y + h / 2 - (b.Y + b.Height / 2)); label.Transform(&m);
    SolidBrush text(vietnamese ? Color(255, 255, 255, 255) : ink);
    g.FillPath(&text, &label);
    return bmp;
}
static HICON trayIcon(bool vietnamese, bool dark) {
    int z = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem());
    Gdiplus::Bitmap* bmp = drawTrayGlyph(vietnamese, dark, z);
    HICON h = nullptr; bmp->GetHICON(&h); delete bmp; return h;
}
/// --ui-shots: the tray glyphs too, at the usual taskbar sizes, light and dark.
static void saveTrayShots(const std::wstring& dir) {
    using namespace Gdiplus;
    UINT n = 0, size = 0; GetImageEncodersSize(&n, &size); if (!size) return;
    std::vector<BYTE> buf(size); ImageCodecInfo* info = (ImageCodecInfo*)buf.data(); GetImageEncoders(n, size, info);
    CLSID png = {}; bool found = false; for (UINT i = 0; i < n; i++) if (wcscmp(info[i].MimeType, L"image/png") == 0) { png = info[i].Clsid; found = true; }
    if (!found) return;
    for (int z : {16, 20, 24, 32}) for (int dark = 0; dark < 2; dark++) for (int vi = 0; vi < 2; vi++) {
        Bitmap* bmp = drawTrayGlyph(vi != 0, dark != 0, z);
        std::wstring path = dir + L"\\tray-" + (vi ? L"vi-" : L"en-") + (dark ? L"dark-" : L"light-") + std::to_wstring(z) + L".png";
        bmp->Save(path.c_str(), &png, nullptr); delete bmp;
    }
}
static bool darkTaskbar() {
    HKEY h; DWORD v = 1, s = sizeof(v);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &h) == ERROR_SUCCESS) { RegQueryValueExW(h, L"SystemUsesLightTheme", nullptr, nullptr, (LPBYTE)&v, &s); RegCloseKey(h); }
    return v == 0;
}
static void updateTray(int lang) {
    _nid.hIcon = lang ? _iconV : _iconE;
    using vikey::i18n::t;
    wcsncpy_s(_nid.szTip, lang ? t("tray.tip_vi") : vikey::prefs::getInt(L"French", 1) ? t("tray.tip_enfr") : t("tray.tip_en"), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &_nid);
}
static void toggle(const wchar_t* key, int fallback) { vikey::prefs::setInt(key, !vikey::prefs::getInt(key, fallback)); vikey::core::reloadSettings(); }
static std::wstring hotkeyLabel() {
    int hk = vikey::prefs::getInt(L"SwitchKeyStatus", 0); if (!hk) hk = 0x7A000206;
    std::wstring t; if (hk & 0x100) t += L"Ctrl+"; if (hk & 0x200) t += L"Alt+"; if (hk & 0x800) t += std::wstring(vikey::i18n::t("key.shift")) + L"+"; if (hk & 0x400) t += L"Win+";
    int k = hk & 0xFF; if (k != 0xFE) { unsigned short ch = keyCodeToCharacter((unsigned int)(k | 0x10000)); if (k == 49) t += vikey::i18n::t("key.space"); else if (ch) t += (wchar_t)ch; } else if (!t.empty()) t.pop_back();
    return t;
}
static void showMenu() {
    using namespace vikey;
    using i18n::t; using i18n::f;
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING | (core::language() ? MF_CHECKED : 0), ID_VIET, (std::wstring(t("tray.vietnamese")) + L"\t" + hotkeyLabel()).c_str());
    AppendMenuW(m, MF_STRING | (prefs::getInt(L"AutoSwitchByTyping", 1) ? MF_CHECKED : 0), ID_AUTOSWITCH, t("tray.autoswitch"));
    // per app: remembered for the app in front (the one before the tray click)
    std::wstring app; for (wchar_t c : core::frontAppDisplayName()) { app += c; if (c == L'&') app += L'&'; }   // && shows one &
    if (core::frontAppExcluded()) AppendMenuW(m, MF_STRING | MF_GRAYED, 0, f("tray.excluded", {app}).c_str());
    else AppendMenuW(m, MF_STRING | (core::autoSwitchForFrontApp() ? MF_CHECKED : 0), ID_AUTOSWITCH_APP, f("tray.autoswitch_in", {app}).c_str());
    // the chat whose language is being remembered: shows whether BaKey tells this app's chats apart
    if (!core::frontAppExcluded() && !core::frontChatName().empty()) {
        std::wstring chat; for (wchar_t c : core::frontChatName().substr(0, 60)) { chat += c; if (c == L'&') chat += L'&'; }
        AppendMenuW(m, MF_STRING | MF_GRAYED, 0, f("tray.chat", {chat}).c_str());
    }
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING | MF_DEFAULT, ID_SETTINGS, t("tray.open"));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, ID_GUIDE, t("tray.guide"));
    AppendMenuW(m, MF_STRING, ID_FEEDBACK, t("tray.feedback"));
    AppendMenuW(m, MF_STRING, ID_UPDATE, t("tray.update"));
    AppendMenuW(m, MF_STRING, ID_ABOUT, t("tray.about"));
    HMENU dbg = CreatePopupMenu();
    AppendMenuW(dbg, MF_STRING | (prefs::getInt(L"TypingLogEnabled", 0) ? MF_CHECKED : 0), ID_LOGTOGGLE, t("tray.log_toggle"));
    AppendMenuW(dbg, MF_STRING | (prefs::getInt(L"TypingLogEnabled", 0) ? 0 : MF_GRAYED), ID_LOG, t("tray.log_view"));
    AppendMenuW(m, MF_POPUP, (UINT_PTR)dbg, t("tray.debug"));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, ID_QUIT, t("tray.quit"));
    POINT pt; GetCursorPos(&pt); SetForegroundWindow(_hwnd);
    TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, _hwnd, nullptr);
    PostMessageW(_hwnd, WM_NULL, 0, 0);   // or the next menu vanishes at once (TrackPopupMenu remarks)
    DestroyMenu(m);
}
static LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    using namespace vikey;
    if (WM_TASKBARCREATED && msg == WM_TASKBARCREATED) { Shell_NotifyIconW(NIM_ADD, &_nid); return 0; }   // put the icon back (_nid has the current one)
    switch (msg) {
    case WM_TRAY:
        if (LOWORD(lp) == WM_LBUTTONUP) ui::showSettings(GetModuleHandleW(nullptr), false);
        else if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_CONTEXTMENU) showMenu();
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_VIET: core::setLanguageByUser(!core::language()); break;
        case ID_AUTOSWITCH: toggle(L"AutoSwitchByTyping", 1); break;
        case ID_AUTOSWITCH_APP: core::setAutoSwitchForFrontApp(!core::autoSwitchForFrontApp()); break;
        case ID_SETTINGS: ui::showSettings(GetModuleHandleW(nullptr), false); break;
        case ID_UPDATE: updater::checkNow(h); break;
        case ID_ABOUT: ui::showAbout(GetModuleHandleW(nullptr)); break;
        case ID_FEEDBACK: ShellExecuteW(nullptr, L"open", L"https://github.com/thanhtran0302/BaKey/issues", nullptr, nullptr, SW_SHOWNORMAL); break;
        case ID_GUIDE: ui::showOnboarding(GetModuleHandleW(nullptr)); break;
        case ID_LOGTOGGLE: toggle(L"TypingLogEnabled", 0); break;
        case ID_LOG: ui::showTypingLog(GetModuleHandleW(nullptr)); break;
        case ID_QUIT: updater::installPendingAndQuit(); DestroyWindow(h); break;
        }
        return 0;
    case WM_APP + 3: ui::showSettings(GetModuleHandleW(nullptr), false); return 0;
    case updater::WM_UPDATER: updater::onEvent(wp); return 0;
    case WM_VIKEY_SETLANG: core::setLanguageQuiet((int)wp); return 1;
    case WM_VIKEY_RELOAD: core::reloadSettings(); return 1;
    case WM_VIKEY_UILANG: updateTray(core::language()); return 0;
    case WM_VIKEY_EMOJI: if (emoji::isOpen() || !core::excludedAppInFront()) emoji::toggle(); return 0;   // an excluded app came to the front meanwhile: no picker there
    case WM_TIMER: if (wp == TIMER_FLUSH) core::flushTypingLog(); else if (wp == TIMER_SYNC) sync::tick(); return 0;
    case site::WM_SITE: { site::Place p = site::lastPlace(); if (p.window == GetForegroundWindow()) core::onPlaceChanged(p.host, p.chat, p.chatName); return 0; }
    case WM_SETTINGCHANGE: {
        if (!lp || wcscmp((LPCWSTR)lp, L"ImmersiveColorSet") != 0) return 0;   // a theme change: every other setting broadcast is ignored
        bool dark = darkTaskbar(); DestroyIcon(_iconV); DestroyIcon(_iconE); _iconV = trayIcon(true, dark); _iconE = trayIcon(false, dark); updateTray(core::language()); return 0; }
    case WM_DESTROY: core::stop(); Shell_NotifyIconW(NIM_DELETE, &_nid); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

/// The window belongs to BaKey's old Vikey.exe (in the folder its installer recorded), not to the upstream Vikey app.
static bool isOldBuildWindow(HWND w, const std::wstring& folder) {
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) return false;
    wchar_t path[MAX_PATH]; DWORD n = MAX_PATH; bool ok = QueryFullProcessImageNameW(p, 0, path, &n) != 0;
    CloseHandle(p); if (!ok) return false;
    std::wstring exe = path; size_t at = exe.find_last_of(L"\\/");
    return at != std::wstring::npos && _wcsicmp(exe.substr(0, at).c_str(), folder.c_str()) == 0;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    vikey::crash::install();           // a crash leaves a text report (no typed text) for the next launch
    vikey::crash::selfTestIfAsked();   // hidden: --crash-self-test
    {   // hidden: --ui-shots=<folder> writes every window as PNGs (CI screenshots), without the keyboard hook
        int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        for (int i = 1; argv && i < argc; i++) if (wcsncmp(argv[i], L"--ui-shots=", 11) == 0) {
            SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
            vikey::ui::captureShots(inst, argv[i] + 11);
            { Gdiplus::GdiplusStartupInput gin; ULONG_PTR tok; Gdiplus::GdiplusStartup(&tok, &gin, nullptr); saveTrayShots(argv[i] + 11); }
            LocalFree(argv); return 0;
        }
        if (argv) LocalFree(argv);
    }
    HANDLE single = CreateMutexW(nullptr, TRUE, L"Local\\BaKeyRunning");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {   // already running: opening the app again shows its window, like on macOS
        HWND t = FindWindowW(L"BaKeyTray", nullptr);
        if (t) { DWORD pid = 0; GetWindowThreadProcessId(t, &pid); AllowSetForegroundWindow(pid); PostMessageW(t, WM_APP + 3, 0, 0); }   // our foreground right goes to the running BaKey: its window comes to the front
        return 0;
    }
    // Vikey running too: two keyboard hooks would change every word twice. Its hidden tray window quits on WM_CLOSE.
    // BaKey's own build from before the rename (Vikey.exe, still started at sign-in after an update) is closed and
    // removed without asking; the dialog is only for the upstream Vikey app.
    std::wstring oldBuild = vikey::prefs::oldBuildFolder();
    if (HWND other = FindWindowW(L"VikeyTray", nullptr)) {
        if (oldBuild.empty() || !isOldBuildWindow(other, oldBuild)) {
            if (MessageBoxW(nullptr, vikey::i18n::t("vikey_running"), vikey::i18n::appName(), MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
        }
        DWORD pid = 0; GetWindowThreadProcessId(other, &pid);
        HANDLE proc = OpenProcess(SYNCHRONIZE, FALSE, pid);
        PostMessageW(other, WM_CLOSE, 0, 0);
        for (int i = 0; i < 50 && IsWindow(other); i++) Sleep(100);
        if (proc) { WaitForSingleObject(proc, 3000); CloseHandle(proc); }   // the exe is unlocked once the process is gone
    }
    if (!oldBuild.empty()) vikey::prefs::retireOldBuild();
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (vikey::updater::installPendingAtLaunch()) return 0;   // an update downloaded earlier installs now and relaunches BaKey
    vikey::prefs::migrateFromOpenKey();
    WNDCLASSW wc = {}; wc.lpfnWndProc = wndProc; wc.hInstance = inst; wc.lpszClassName = L"BaKeyTray";
    RegisterClassW(&wc);
    // hidden top-level, not HWND_MESSAGE: a message-only window gets no broadcasts (TaskbarCreated, WM_SETTINGCHANGE);
    // WS_EX_TOOLWINDOW keeps it out of the taskbar and Alt+Tab
    _hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, L"BaKeyTray", L"BaKey", 0, 0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    Gdiplus::GdiplusStartupInput gin; ULONG_PTR gdipToken; Gdiplus::GdiplusStartup(&gdipToken, &gin, nullptr);   // the tray glyphs
    bool dark = darkTaskbar(); _iconV = trayIcon(true, dark); _iconE = trayIcon(false, dark);
    _nid.cbSize = sizeof(_nid); _nid.hWnd = _hwnd; _nid.uID = 1; _nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; _nid.uCallbackMessage = WM_TRAY; _nid.hIcon = _iconV;
    wcscpy_s(_nid.szTip, vikey::i18n::appName());
    Shell_NotifyIconW(NIM_ADD, &_nid);
    vikey::core::setLanguageObserver([](int lang) { updateTray(lang); vikey::ui::languageChanged(lang); });
    if (!vikey::core::start()) { MessageBoxW(nullptr, vikey::i18n::t("hook_fail"), vikey::i18n::appName(), MB_ICONERROR); return 1; }
    updateTray(vikey::core::language());
    vikey::emoji::install(inst);
    vikey::core::setEmojiHotkeyHandler([] { PostMessageW(_hwnd, WM_VIKEY_EMOJI, 0, 0); });   // not inside the hook: opening can take a moment
    if (!vikey::prefs::has(L"FirstRunDone")) vikey::ui::showSettings(inst, true);
    SetTimer(_hwnd, TIMER_FLUSH, 10000, nullptr);
    // settings taken in from a file or another PC: the core, the emoji picker, every open window and the tray follow
    vikey::sync::setOnApplied([] { vikey::core::reloadSettings(); vikey::emoji::settingsChanged(); vikey::ui::uiLanguageChanged(); });
    vikey::sync::tick();
    SetTimer(_hwnd, TIMER_SYNC, 3000, nullptr);
    vikey::updater::start(_hwnd);
    vikey::crash::checkAtLaunch();   // after a crash: ask to send the report (on its own thread)
    vikey::site::start(_hwnd);   // per-website memory and password fields, read off the hook thread
    MSG msg; while (GetMessageW(&msg, nullptr, 0, 0)) { if (vikey::ui::handleKey(msg)) continue; TranslateMessage(&msg); DispatchMessageW(&msg); }
    ReleaseMutex(single); CloseHandle(single);
    return 0;
}
