#include "Core.h"
#include "Site.h"
#include "Conversation.h"
#include "KeyMap.h"
#include "AccentPicker.h"
#include "Prefs.h"
#include "ExcludedApps.h"
#include "Shortcuts.h"
#include "LearnedWords.h"
#include "Engine.h"
#include <psapi.h>
#include <mmsystem.h>
#include "resource.h"
#include <vector>
#include <string>
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <thread>
#include <map>
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "winmm.lib")

// Settings the engine reads (see Engine.h). Same defaults as the macOS app.
int vLanguage = 1, vSwitchKeyStatus = 0x7A000206, vCheckSpelling = 1, vUseModernOrthography = 1;
int vRestoreIfWrongSpelling = 1, vFixRecommendBrowser = 1, vUseSmartSwitchKey = 1, vOtherLanguage = 1;
int vAutoSwitchByTyping = 1, vPerformLayoutCompat = 0;
// Emoji picker (Settings.cpp): its hotkey (0 = off); while it is open keys go to the picker, not the engine (Windows' own shortcuts and media keys excepted)
static int vEmojiHotkey = 0;
static volatile bool vEmojiOpen = false;
static HWND vEmojiWindow = nullptr;

namespace vikey { namespace core {

/// The switch sound (Tony picked "sparkle", 2026-10-29): two tiny notes, rising into Vietnamese, falling into
/// English. The same WAVs as the Mac's .caf files, embedded in Vikey.exe (Vikey.rc).
static void PlaySwitchSound(int language) {
    static const void* data[2] = {nullptr, nullptr};
    int i = language == 1 ? 1 : 0;
    if (!data[i]) {
        HRSRC r = FindResourceW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(i ? IDR_SOUND_VI : IDR_SOUND_EN), RT_RCDATA);
        HGLOBAL g = r ? LoadResource(GetModuleHandleW(nullptr), r) : nullptr;
        data[i] = g ? LockResource(g) : nullptr;
    }
    if (!data[i]) { MessageBeep(MB_OK); return; }
    PlaySoundW((LPCWSTR)data[i], nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

// Marks keystrokes Vikey posts itself, so the hook can skip them (dwExtraInfo).
static const ULONG_PTR VIKEY_EVENT_TAG = 0x0F341991;
static const int EMPTY_HOTKEY = 0xFE0000FE;

// modifier flags, mirroring CGEventFlags usage on macOS
enum : unsigned { F_SHIFT = 1, F_CONTROL = 2, F_ALT = 4, F_WIN = 8, F_CAPS = 16 };
#define OTHER_CONTROL_KEY ((_flag & F_CONTROL) || (_flag & F_ALT) || (_flag & F_WIN))

static HHOOK _kbHook = nullptr, _mouseHook = nullptr;
static HWINEVENTHOOK _focusHook = nullptr, _fgHook = nullptr;
static vKeyHookState* pData = nullptr;
static unsigned _flag = 0, _lastFlag = 0;
static bool _modifierChordUsed = false;   // the modifiers held went with a click or another key: no modifier-only hotkey until all are released
static DWORD _hotkeyVk = 0;               // the hotkey's key while it is down (with or without its modifiers): the LL hook has no repeat flag, so key-downs before its key-up are auto-repeat
static Uint16 _keycode = 0;
static DWORD _keyVk = 0, _keyExtended = 0;   // the key as Windows sent it: re-sent as is after a restore (Home, numpad 1...)
static bool _hasJustUsedHotKey = false;
static std::function<void(int)> _observer;
static std::wstring _frontApp = L"UnknownApp";   // exe name of the app in front
static std::wstring _frontAppPath;                // and its full path (the tray menu shows its name)
static std::wstring _siteHost;                    // host of the browser tab in front (Phase 3)
static bool _otherInputLanguage = false;          // Japanese/Chinese IME layout active
static int _languageTemp = 0;
static std::vector<Byte> savedSmartSwitchKeyData;
static DWORD _emojiVk = 0;   // the emoji hotkey's key while it is down: key-downs before its key-up are auto-repeat (held: opens or closes once)

// ---- Excluded apps (App/Model/ExcludedApps.swift) -----------------------------------------------------
// "ExcludedApps" (edited in the main window, remote-control apps listed by default): while one of them is in front Vikey
// passes every key through untouched, so no Vietnamese typing and no auto switch (typing there goes to another machine).
// The language hotkey still works.
static std::vector<std::wstring> _excludedApps;   // lowercase exe names
static bool _frontExcluded = false;
static std::wstring lowerCase(std::wstring s) { std::transform(s.begin(), s.end(), s.begin(), ::towlower); return s; }
static void UpdateFrontExcluded() {
    std::wstring f = lowerCase(_frontApp);
    _frontExcluded = std::find(_excludedApps.begin(), _excludedApps.end(), f) != _excludedApps.end();
}
/// The keys go to an excluded app: not when one of Vikey's own windows is in front (the Guide's practice fields), which
/// keeps the app before it as the context.
bool excludedAppInFront() {
    if (!_frontExcluded) return false;
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid != GetCurrentProcessId();
}

// ---- Auto switch per app ----------------------------------------------------------------------------
// "AutoSwitchByTyping" is the default for every app. "AutoSwitchPerApp" (set from the tray menu; "exe:0|exe:1", ':' and
// '|' are in no file name) overrides it for one app. A choice equal to the default is not stored.
static std::map<std::wstring, int> _autoPerApp;   // lowercase exe name -> 0/1
static void LoadAutoSwitchPerApp() {
    _autoPerApp.clear();
    std::wstring s = prefs::getString(L"AutoSwitchPerApp", L"") + L"|";
    size_t a = 0;
    for (size_t b; (b = s.find(L'|', a)) != std::wstring::npos; a = b + 1) {
        std::wstring item = s.substr(a, b - a); size_t c = item.rfind(L':');
        if (c != std::wstring::npos && c > 0) _autoPerApp[lowerCase(item.substr(0, c))] = item.substr(c + 1) == L"0" ? 0 : 1;
    }
}
static void SaveAutoSwitchPerApp() {
    std::wstring s;
    for (auto& kv : _autoPerApp) { if (!s.empty()) s += L"|"; s += kv.first + (kv.second ? L":1" : L":0"); }
    if (s.empty()) prefs::remove(L"AutoSwitchPerApp"); else prefs::setString(L"AutoSwitchPerApp", s);
}
static int AutoSwitchGlobal() { return prefs::getInt(L"AutoSwitchByTyping", 1) ? 1 : 0; }
static int AutoSwitchForApp(const std::wstring& app) {
    auto it = _autoPerApp.find(lowerCase(app));
    return it != _autoPerApp.end() ? it->second : AutoSwitchGlobal();
}

// ---- Auto switch by typing (same state machine as VikeyCore.mm) --------------------------
static Uint32 _enKeys[MAX_BUFF];
static int _enCount = 0;
static bool _enValid = true;
static bool _enAfterShortcut = false;
static bool _enAfterDouble = false;
// ← then → back to the same spot inside a word: the English word is still the one being typed (D51)
static Uint32 _enNavKeys[MAX_BUFF]; static int _enNavCount = 0, _enNavPrevN = 0, _enNavOffset = 0;
static bool _enNavValid = true, _enNavAfterDouble = false;
static Uint32 _enPrevKeys[2][MAX_BUFF];
static int _enPrevCounts[2];
static int _enPrevN = 0;
static bool _enPrevRestored = false;   // _enPrevKeys[0] was put back to English by auto switch (D35)

struct AutoFixUndo {
    bool active; bool breakGone; int removeCount; wchar_t text[MAX_BUFF + 1]; int textCount; int language;   // breakGone: the first Backspace took the break key (D61)
    Uint32 keys[MAX_BUFF]; int keyCount;   // the keys of the original word (English mode can go on typing it after an undo, D32)
    int learnSide; char learnLetters[48];  // BaKey (LearnedWords.h): undoing this fix teaches the word, -1 = nothing to learn
};
static AutoFixUndo _autoFixUndo = {};
// after an undo the restored word stays the current word; finishing it unchanged doesn't redo the fix (D32)
static Uint32 _undoneKeys[MAX_BUFF];
static int _undoneCount = 0;

static void StartEnglishWord(bool valid) { _enCount = 0; _enValid = valid; _enAfterShortcut = false; }
// BaKey (LearnedWords.h): an undone fix counts as a correction once the next key keeps the word as put back (a space,
// Enter, Tab or punctuation). Backspace or a letter (the undo was a way into the word: D61, still open), a click or a
// switch: it doesn't count.
static int _learnSide = -1; static char _learnLetters[48];
static void LearnDrop() { _learnSide = -1; }
static void ResetEnglishWord(bool valid) { _enAfterDouble = false; _undoneCount = 0; StartEnglishWord(valid); _enPrevN = 0; _enNavOffset = 0; vAutoSwitchForget(); }   // also the D51 round trip: after a click or a switch → must not bring the old word back

// ---- BaKey: text shortcuts (Shortcuts.h) ------------------------------------------------------------------
// The letters and digits typed since the last space or punctuation, as typed. Space after one of the user's shortcuts
// ("tl") erases it and types its text ("trả lời ") instead. Only a word that starts after a space, punctuation, a click
// or a new field counts: after ← → or a Backspace into what was there, what is before the cursor isn't known.
static std::wstring _scWord; static bool _scValid = true;
static int _fieldMode = 0;   // core::setFieldMode
static void ScReset(bool valid) { _scWord.clear(); _scValid = valid; }

// ---- BaKey: French accents put back ("tres" -> "très", vFrenchAccents; same logic as Engine/Driver.cpp) ----------------
static bool _faWordFrench = false;   // this word has accents (dead key, accent picker): French for sure
static int _faPrevLang = 0;          // the word before: 1 French for sure, 2 typed in Vietnamese, 0 go by its letters
static std::string _faViPrev;        // Vietnamese mode: the word before, plain letters followed by a space
static void FaReset() { _faWordFrench = false; _faPrevLang = 0; _faViPrev.clear(); }

// ---- Typing log ------------------------------------------------------------------------
static int vAccentHold = 1, vAccentHoldMs = 450;   // BaKey: press-and-hold accent picker (AccentPicker.h)
int vTypingLogKeys = 0, vTypingLogEnabled = 0;   // keys of each word: opt-in, off by default (#15); the log itself is a debug feature, off
static std::string _tlPending;
static std::mutex _tlMutex;
static wchar_t _tlWord[64]; static int _tlWordLen = 0; static int _tlWordLang = 1; static bool _tlWordTruncated = false;
static bool _tlSinceAuto = false;
static std::wstring _tlApp;

static std::string utf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr); return s;
}
static std::string jsonEscape(const std::string& s) {
    std::string o; for (unsigned char c : s) { if (c == '"' || c == '\\') { o += '\\'; o += c; } else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o += c; } return o;
}
std::wstring typingLogPath() { return prefs::appDataDir() + L"\\typing-log.jsonl"; }
static std::string TLTime() {
    SYSTEMTIME st; GetLocalTime(&st); TIME_ZONE_INFORMATION tz; DWORD r = GetTimeZoneInformation(&tz);
    long bias = -(tz.Bias + (r == TIME_ZONE_ID_DAYLIGHT ? tz.DaylightBias : tz.StandardBias));
    char b[64]; snprintf(b, sizeof b, "%04d-%02d-%02dT%02d:%02d:%02d.%03d%c%02ld:%02ld", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, bias < 0 ? '-' : '+', labs(bias) / 60, labs(bias) % 60);
    return b;
}
static std::string TLToday() { SYSTEMTIME st; GetLocalTime(&st); char b[16]; snprintf(b, sizeof b, "%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay); return b; }
static void TLCount(const char* name) {
    if (!vTypingLogEnabled) return;
    std::string day = TLToday();
    std::wstring key = L"TLStat_" + std::wstring(day.begin(), day.end()) + L"_" + std::wstring(name, name + strlen(name));
    prefs::setInt(key.c_str(), prefs::getInt(key.c_str(), 0) + 1);
}
void flushTypingLog() {
    std::string chunk; { std::lock_guard<std::mutex> g(_tlMutex); chunk.swap(_tlPending); }
    if (chunk.empty()) return;
    std::wstring path = typingLogPath();
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad) && (fad.nFileSizeHigh || fad.nFileSizeLow > 20u * 1024 * 1024)) {
        std::wstring old = path.substr(0, path.size() - 6) + L".1.jsonl";
        DeleteFileW(old.c_str()); MoveFileW(path.c_str(), old.c_str());
    }
    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD w; WriteFile(h, chunk.data(), (DWORD)chunk.size(), &w, nullptr); CloseHandle(h);
}
void clearTypingLog() {
    { std::lock_guard<std::mutex> g(_tlMutex); _tlPending.clear(); }
    std::wstring path = typingLogPath(); DeleteFileW(path.c_str()); DeleteFileW((path.substr(0, path.size() - 6) + L".1.jsonl").c_str());
}
static bool TLKeysAllowed() {
    static const wchar_t* excluded[] = { // password managers and terminals (sudo/ssh passwords are typed in plain view of the hook)
        L"1password.exe", L"bitwarden.exe", L"keepassxc.exe", L"keepass.exe", L"lastpass.exe", L"dashlane.exe", L"enpass.exe", L"nordpass.exe",
        L"windowsterminal.exe", L"cmd.exe", L"powershell.exe", L"pwsh.exe", L"putty.exe", L"wezterm-gui.exe", L"alacritty.exe", L"conhost.exe", L"openconsole.exe", L"termius.exe" };
    std::wstring app = _tlApp; std::transform(app.begin(), app.end(), app.begin(), ::towlower);
    for (auto e : excluded) if (app == e) return false;
    if (site::focusedIsPassword()) return false;   // like secure input on macOS: never the keys of a password field
    return vTypingLogKeys != 0;
}
static void TLWrite(std::string fields) {
    if (!vTypingLogEnabled) return;
    std::string line = "{" + fields + ",\"t\":\"" + TLTime() + "\",\"app\":\"" + jsonEscape(utf8(_tlApp)) + "\"";
    if (!_siteHost.empty()) line += ",\"site\":\"" + jsonEscape(utf8(_siteHost)) + "\"";
    line += "}\n";
    bool flush;
    { std::lock_guard<std::mutex> g(_tlMutex); _tlPending += line; flush = _tlPending.size() > 8192; }
    if (flush) flushTypingLog();
}
static const char* TLLang(int lang) { return lang ? "vi" : "en"; }
static void TLEndWord(const std::string& reason) {
    if (_tlWordLen == 0) return;
    bool hasLetter = false; for (int x = 0; x < _tlWordLen; x++) if (_tlWord[x] != 0x232B) { hasLetter = true; break; }
    if (hasLetter) TLCount(_tlWordLang ? "words_vi" : "words_en");
    if (hasLetter && TLKeysAllowed()) {
        std::string f = std::string("\"e\":\"word\",\"lang\":\"") + TLLang(_tlWordLang) + "\",\"keys\":\"" + jsonEscape(utf8(std::wstring(_tlWord, _tlWordLen))) + "\",\"end\":\"" + jsonEscape(reason) + "\"";
        if (_tlWordTruncated) f += ",\"truncated\":true";
        TLWrite(f);
    }
    _tlWordLen = 0; _tlWordTruncated = false;
}
static void TLAppendChar(wchar_t c) { if (_tlWordLen == 0) _tlWordLang = vLanguage; if (_tlWordLen < 64) _tlWord[_tlWordLen++] = c; else _tlWordTruncated = true; }
static std::string TLKeyName(Uint16 key, bool shift) {
    switch (key) { case KEY_SPACE: return "space"; case KEY_RETURN: case KEY_ENTER: return "enter"; case KEY_TAB: return "tab"; case KEY_ESC: return "esc";
                   case KEY_LEFT: case KEY_RIGHT: case KEY_UP: case KEY_DOWN: return "arrow"; }
    Uint16 ch = keyCodeToCharacter(key | (shift ? CAPS_MASK : 0));
    return ch ? utf8(std::wstring(1, (wchar_t)ch)) : "other";
}
static void TLNoteKey(Uint16 key, unsigned flags) {
    if (!vTypingLogEnabled) return;
    _tlSinceAuto = false;
    bool shift = flags & F_SHIFT;
    if (flags & (F_CONTROL | F_ALT | F_WIN)) {
        std::string combo; if (flags & F_CONTROL) combo += "Ctrl+"; if (flags & F_ALT) combo += "Alt+"; if (shift) combo += "Shift+"; if (flags & F_WIN) combo += "Win+";
        std::string k = key == KEY_DELETE ? "Backspace" : TLKeyName(key, false); std::transform(k.begin(), k.end(), k.begin(), ::toupper); combo += k;
        TLEndWord(combo); return;
    }
    bool caps = shift || (flags & F_CAPS);
    if (key == KEY_DELETE) { TLAppendChar(0x232B); return; }
    bool letter = false; for (Uint16 k : {KEY_A,KEY_B,KEY_C,KEY_D,KEY_E,KEY_F,KEY_G,KEY_H,KEY_I,KEY_J,KEY_K,KEY_L,KEY_M,KEY_N,KEY_O,KEY_P,KEY_Q,KEY_R,KEY_S,KEY_T,KEY_U,KEY_V,KEY_W,KEY_X,KEY_Y,KEY_Z}) if (k == key) letter = true;
    if (letter || (IS_NUMBER_KEY(key) && !shift)) { Uint16 ch = keyCodeToCharacter(key | (caps ? CAPS_MASK : 0)); if (ch) TLAppendChar((wchar_t)ch); return; }
    TLEndWord(TLKeyName(key, shift));
}
static void TLNoteClick() { _tlSinceAuto = false; TLEndWord("click"); }
static void TLAuto(const char* rule, int to) { TLCount((std::string("auto_") + rule).c_str()); TLWrite(std::string("\"e\":\"auto\",\"rule\":\"") + rule + "\",\"to\":\"" + TLLang(to) + "\""); _tlSinceAuto = true; }
static void TLManual(const char* via, int to) {
    TLEndWord("switch"); bool afterAuto = _tlSinceAuto; _tlSinceAuto = false;
    TLCount("manual"); if (afterAuto) TLCount("manual_after_auto");
    TLWrite(std::string("\"e\":\"manual\",\"via\":\"") + via + "\",\"to\":\"" + TLLang(to) + "\"" + (afterAuto ? ",\"after_auto\":true" : ""));
}
static void TLUndo() { TLEndWord("undo"); _tlSinceAuto = false; TLCount("undo"); TLWrite(std::string("\"e\":\"undo\",\"via\":\"backspace\",\"to\":\"") + TLLang(_autoFixUndo.language) + "\""); }
static void TLContext(int to) { TLEndWord("context"); TLCount("context"); TLWrite(std::string("\"e\":\"context\",\"to\":\"") + TLLang(to) + "\""); }

// ---- Front app / smart switch -----------------------------------------------------------
std::wstring frontAppName() { return _frontApp; }

/// The taskbar and its notification area: clicking Vikey's tray icon brings them to the front, but the app being typed in
/// is still the one before (the Mac's menu bar never becomes the front app).
static bool isTaskbar(HWND w) {
    wchar_t cls[64] = {0}; GetClassNameW(w, cls, 64);
    return !wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"Shell_SecondaryTrayWnd") || !wcscmp(cls, L"NotifyIconOverflowWindow") ||
           !wcscmp(cls, L"TopLevelWindowForOverflowXamlIsland");
}
/// Our own windows and the taskbar: the app being typed in (and its website) stays the context.
static bool keepsContext(HWND w) {
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId() || (w && isTaskbar(w));
}
// The tray menu's name for an app: read from its exe's version info on a worker when the app comes to the front (the
// exe can be on a slow network share, and this thread runs the hooks). Until it's read, the menu shows the exe name.
static std::mutex _namesMutex;
static std::map<std::wstring, std::wstring> _names;   // exe path -> name; "" while it's being read
static void readDisplayName(const std::wstring& path) {
    if (path.empty()) return;
    { std::lock_guard<std::mutex> g(_namesMutex); if (_names.count(path)) return; _names[path] = L""; }
    std::thread([path] { std::wstring n = excluded::displayName(path); std::lock_guard<std::mutex> g(_namesMutex); _names[path] = n; }).detach();
}
static void queryFrontMostApp() {
    HWND w = GetForegroundWindow(); DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    if (keepsContext(w)) return;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    wchar_t path[MAX_PATH] = {0}; DWORD n = MAX_PATH;
    std::wstring name = L"UnknownApp", full;
    if (p) { if (QueryFullProcessImageNameW(p, 0, path, &n)) { full = path; size_t i = full.find_last_of(L'\\'); name = i == std::wstring::npos ? full : full.substr(i + 1); } CloseHandle(p); }
    _frontApp = name; _frontAppPath = full;
    readDisplayName(full);
}

// The chat open in the messaging app in front (Conversation.h). Only its fingerprint is stored, never the name.
static std::wstring _chat, _chatName;
std::wstring frontChatName() { return vUseSmartSwitchKey ? _chatName : L""; }
// The place last seen in each window: coming back to it restores its language at once, not when UI Automation has read
// the site or the chat again.
struct SeenPlace { std::wstring app, host, chat, chatName; };
static std::map<HWND, SeenPlace> _seen;

static std::string SmartSwitchContextKey() {
    std::wstring k = _frontApp; if (!_siteHost.empty()) k += L"|" + _siteHost;
    std::string s = utf8(k); if (!_chat.empty()) s += "|~" + conversation::fingerprint(_chat);
    return s;
}
// Saved right after the current key is handled, not inside the keyboard hook: the whole per-app and per-site table is
// written to the registry, and an auto switch mid-typing would otherwise pay for it on the key (Mac: c334724).
static UINT_PTR _saveTimer = 0;
static void saveSmartSwitchKeyDataNow() {
    if (_saveTimer) { KillTimer(nullptr, _saveTimer); _saveTimer = 0; }
    getSmartSwitchKeySaveData(savedSmartSwitchKeyData);
    prefs::setBinary(L"smartSwitchKey", savedSmartSwitchKeyData.data(), (DWORD)savedSmartSwitchKeyData.size());
}
static void saveSmartSwitchKeyData() {
    if (_saveTimer) return;
    // a thread timer: its WM_TIMER is dispatched by the message loop once the hook has returned
    _saveTimer = SetTimer(nullptr, 0, 0, [](HWND, UINT, UINT_PTR, DWORD) { saveSmartSwitchKeyDataNow(); });
    if (!_saveTimer) saveSmartSwitchKeyDataNow();
}
static void VKLanguageChanged(bool rememberForContext) {
    // no language memory inside an excluded app (it would apply after un-excluding)
    if (rememberForContext && vUseSmartSwitchKey && !_frontExcluded) { setAppInputMethodStatus(SmartSwitchContextKey(), vLanguage); saveSmartSwitchKeyData(); }
    prefs::setInt(L"InputMethod", vLanguage);
    if (_observer) _observer(vLanguage);
}
static void ApplySmartSwitch() {
    _languageTemp = getAppInputMethodStatus(SmartSwitchContextKey(), vLanguage);
    if ((_languageTemp & 0x01) != vLanguage) {
        if (_languageTemp != -1) { vLanguage = _languageTemp & 0x01; VKLanguageChanged(false); TLContext(vLanguage); startNewSession(); }
        else saveSmartSwitchKeyData();
    }
}
static bool AutoSwitchPaused();
void onForegroundChanged() {
    // the tray icon brings the taskbar to the front: no context change (the tray menu's switch is for the site in front)
    if (keepsContext(GetForegroundWindow())) return;
    queryFrontMostApp();
    _siteHost.clear(); _chat.clear(); _chatName.clear();
    auto seen = _seen.find(GetForegroundWindow());
    if (seen != _seen.end() && seen->second.app == _frontApp) { _siteHost = seen->second.host; _chat = seen->second.chat; _chatName = seen->second.chatName; }
    site::lookSoon();
    ResetEnglishWord(true); _autoFixUndo.active = false;
    TLEndWord("app"); _tlApp = _frontApp; ScReset(true);
    // is it excluded now, and which auto switch setting applies (it can differ per app)
    UpdateFrontExcluded();
    // an excluded app came to the front with the picker open: the picker closes, so its keys go to the app
    if (_frontExcluded && vEmojiOpen && vEmojiWindow) { vEmojiOpen = false; PostMessageW(vEmojiWindow, WM_APP + 11, 0, 0); }
    if (!AutoSwitchPaused()) vAutoSwitchByTyping = AutoSwitchForApp(_frontApp);
    if (vUseSmartSwitchKey && !_frontExcluded) ApplySmartSwitch();   // no language memory inside an excluded app
    startNewSession();
}
void onPlaceChanged(const std::wstring& host, const std::wstring& chat, const std::wstring& chatName) {
    HWND w = GetForegroundWindow();
    if ((host == _siteHost && chat == _chat) || keepsContext(w)) return;   // the taskbar has no site: keep the browser's
    _siteHost = host; _chat = chat; _chatName = chatName;
    if (_seen.size() >= 64 && !_seen.count(w)) for (auto it = _seen.begin(); it != _seen.end();) { if (IsWindow(it->first)) ++it; else it = _seen.erase(it); }
    _seen[w] = {_frontApp, host, chat, chatName};
    ResetEnglishWord(true); _autoFixUndo.active = false;
    if (vUseSmartSwitchKey && !_frontExcluded) ApplySmartSwitch();
    startNewSession();
}

// ---- The tray menu: auto switch for the app in front ----------------------------------------------------
bool frontAppExcluded() { return _frontExcluded; }
bool autoSwitchForFrontApp() { return AutoSwitchForApp(_frontApp) != 0; }
std::wstring frontAppDisplayName() {
    std::lock_guard<std::mutex> g(_namesMutex);
    auto it = _names.find(_frontAppPath);
    return it == _names.end() || it->second.empty() ? _frontApp : it->second;
}

// ---- Other input language (Japanese, Chinese...) ------------------------------------------
static void updateOtherInputLanguage() {
    HWND w = GetForegroundWindow(); DWORD tid = GetWindowThreadProcessId(w, nullptr);
    HKL hkl = GetKeyboardLayout(tid); LANGID lang = LOWORD((DWORD_PTR)hkl); WORD primary = PRIMARYLANGID(lang);
    _otherInputLanguage = !(primary == LANG_ENGLISH || primary == LANG_VIETNAMESE || primary == LANG_NEUTRAL || (vFrench && primary == LANG_FRENCH));
}

// ---- Pause auto switch after a manual switch (D21) ------------------------------------------
static ULONGLONG _autoPauseUntil = 0;
static bool AutoSwitchPaused() { return GetTickCount64() < _autoPauseUntil; }
static void PauseAutoSwitchAfterManual() {
    if (prefs::has(L"PauseAutoAfterManual") && !prefs::getInt(L"PauseAutoAfterManual", 1)) return;
    _autoPauseUntil = GetTickCount64() + 5000;
    vAutoSwitchByTyping = 0;
}
static void checkPauseExpired() {
    if (_autoPauseUntil && !AutoSwitchPaused()) {
        _autoPauseUntil = 0;
        vAutoSwitchByTyping = AutoSwitchForApp(_frontApp);
        StartEnglishWord(false);   // the word being typed now wasn't followed from its start
    }
}
/// Remembers the choice for the app in front (the tray menu).
void setAutoSwitchForFrontApp(bool on) {
    std::wstring app = lowerCase(_frontApp);
    if (app.empty() || app == L"unknownapp") return;
    if ((on ? 1 : 0) == AutoSwitchGlobal()) _autoPerApp.erase(app); else _autoPerApp[app] = on ? 1 : 0;
    SaveAutoSwitchPerApp();
    if (!AutoSwitchPaused()) vAutoSwitchByTyping = AutoSwitchForApp(_frontApp);
    StartEnglishWord(false);   // the word being typed now wasn't followed from its start
}

void reloadSettings() {
    vLanguage = prefs::getInt(L"InputMethod", 1) ? 1 : 0;
    vCheckSpelling = prefs::getInt(L"Spelling", 1); vSetCheckSpelling();
    vRestoreIfWrongSpelling = prefs::getInt(L"RestoreIfInvalidWord", 1);
    vUseModernOrthography = prefs::getInt(L"ModernOrthography", 1);
    vTeencode = prefs::getInt(L"Teencode", 1);       // D53: zui zẻ, zậy, gòy, thík
    vTelexStyle = prefs::getInt(L"TelexStyle", 0);   // D56: Telex / Simple Telex 1 / 2
    vFrench = prefs::getInt(L"French", 1);
    vFrenchAccents = prefs::getInt(L"FrenchAccents", 1);        // BaKey: "tres" -> "très" at the end of the word
    vAccentHold = prefs::getInt(L"AccentHold", 1);              // BaKey: press and hold a letter for its accents
    vAccentHoldMs = std::max(150, std::min(2000, prefs::getInt(L"AccentHoldMs", 450)));           // trilingual fork: French words stay as typed, dead keys compose
    vUseSmartSwitchKey = prefs::getInt(L"UseSmartSwitchKey", 1);
    shortcuts::reload();                                         // BaKey: text shortcuts
    learned::reload();                                           // BaKey: words learned from corrections
    LoadAutoSwitchPerApp();
    vAutoSwitchByTyping = AutoSwitchPaused() ? 0 : AutoSwitchForApp(_frontApp);
    _excludedApps = excluded::exeNames();
    UpdateFrontExcluded();
    vTypingLogKeys = prefs::getInt(L"TypingLogKeys", 0);
    vTypingLogEnabled = prefs::getInt(L"TypingLogEnabled", 0);
    int hotkey = prefs::getInt(L"SwitchKeyStatus", 0);
    vSwitchKeyStatus = hotkey ? hotkey : 0x7A000206;   // default Alt+Z (same bits as ⌥Z on macOS)
    vEmojiHotkey = prefs::getInt(L"EmojiPicker", 0) ? prefs::getInt(L"EmojiHotkey", 0) : 0;
    updateOtherInputLanguage();
    if (_observer) _observer(vLanguage);
}

// ---- Sending output ----------------------------------------------------------------------
static void inputKey(INPUT& in, WORD vk, bool down, DWORD extra = 0) {
    in = {}; in.type = INPUT_KEYBOARD; in.ki.wVk = vk; in.ki.dwFlags = (down ? 0 : KEYEVENTF_KEYUP) | extra; in.ki.dwExtraInfo = VIKEY_EVENT_TAG;
}
static void inputChar(INPUT& in, wchar_t c, bool down) {
    in = {}; in.type = INPUT_KEYBOARD; in.ki.wScan = c; in.ki.dwFlags = KEYEVENTF_UNICODE | (down ? 0 : KEYEVENTF_KEYUP); in.ki.dwExtraInfo = VIKEY_EVENT_TAG;
}
static std::vector<INPUT> _batch;
static void batchBackspaces(int n) { for (int i = 0; i < n; i++) { INPUT a, b; inputKey(a, VK_BACK, true); inputKey(b, VK_BACK, false); _batch.push_back(a); _batch.push_back(b); } }
static void batchText(const wchar_t* text, int count) { for (int i = 0; i < count; i++) { INPUT a, b; inputChar(a, text[i], true); inputChar(b, text[i], false); _batch.push_back(a); _batch.push_back(b); } }
/// A key press and release. Modifiers aren't sent: the user is still holding them (an injected Shift up would
/// release a Shift that is physically down, and the next letters would come out lowercase).
static void batchKey(WORD vk, DWORD extra = 0) {
    INPUT c, d;
    inputKey(c, vk, true, extra); inputKey(d, vk, false, extra); _batch.push_back(c); _batch.push_back(d);
}
static void flushBatch() { if (!_batch.empty()) { SendInput((UINT)_batch.size(), _batch.data(), sizeof(INPUT)); _batch.clear(); } }

static bool IsLetterKey(Uint16 key);
/// Types the engine's new characters; for a restore, also the key that triggered it.
static void batchEngineChars() {
    wchar_t text[MAX_BUFF + 2]; int n = 0;
    for (int k = pData->newCharCount - 1; k >= 0 && n < MAX_BUFF; k--) {
        Uint32 c = pData->charData[k];
        text[n++] = (c & CHAR_CODE_MASK) ? (wchar_t)(c & 0xFFFF) : (wchar_t)keyCodeToCharacter(c);
    }
    bool sendControlKey = false;
    if (pData->code == vRestore || pData->code == vRestoreAndStartNewSession) {
        Uint16 ch = keyCodeToCharacter(_keycode | ((_flag & F_SHIFT) || ((_flag & F_CAPS) && IsLetterKey(_keycode)) ? CAPS_MASK : 0));   // Caps Lock shifts letters only ("NAS," gave "NAS<")
        if (ch != 0) text[n++] = (wchar_t)ch; else sendControlKey = true;
    }
    if (pData->code == vRestoreAndStartNewSession) startNewSession();
    if (n > 0) batchText(text, n);
    // the key itself, not the engine's code for it: Home, End and numpad keys all reach the engine as Esc
    if (sendControlKey) { WORD vk = _keyVk ? (WORD)_keyVk : vkOf(_keycode); if (vk) batchKey(vk, _keyExtended); }
}

/// Sends the engine's result for the current key: backspaces, then the new characters.
static void SendEngineOutput() {
    // defeats address-bar autocomplete; not when the extra backspace would reach MAX_BUFF (the engine can ask for 31): then none would be sent
    if (vFixRecommendBrowser && pData->extCode != 4 && pData->backspaceCount < MAX_BUFF - 1) { wchar_t e = 0x202F; batchText(&e, 1); pData->backspaceCount++; }
    if (pData->backspaceCount > 0 && pData->backspaceCount < MAX_BUFF) batchBackspaces(pData->backspaceCount);
    batchEngineChars();
    flushBatch();
}

// ---- Hotkey ------------------------------------------------------------------------------
/// flags: for a key hotkey (Alt+Z) the key press's own, so Alt held and Z again switches again; for modifiers
/// alone (Ctrl+Shift) the most modifiers held before the release
static bool checkHotKey(int hotKeyData, unsigned flags, bool checkKeyCode = true) {
    if ((hotKeyData & (~0x8000)) == EMPTY_HOTKEY) return false;
    if (HAS_CONTROL(hotKeyData) ^ GET_BOOL(flags & F_CONTROL)) return false;
    if (HAS_OPTION(hotKeyData) ^ GET_BOOL(flags & F_ALT)) return false;
    if (HAS_COMMAND(hotKeyData) ^ GET_BOOL(flags & F_WIN)) return false;
    if (HAS_SHIFT(hotKeyData) ^ GET_BOOL(flags & F_SHIFT)) return false;
    if (checkKeyCode && GET_SWITCH_KEY(hotKeyData) != _keycode) return false;
    return true;
}
// a key or click with modifiers held: releasing them afterwards isn't the modifier-only hotkey
static void cancelModifierHotkey() { _lastFlag = 0; if (_flag & (F_SHIFT | F_CONTROL | F_ALT | F_WIN)) _modifierChordUsed = true; }
static void switchLanguage(const char* via) {
    PauseAutoSwitchAfterManual(); LearnDrop();
    FaReset();
    _autoFixUndo.active = false;
    ResetEnglishWord(true);
    vLanguage = vLanguage == 0 ? 1 : 0;
    TLManual(via, vLanguage);
    if (HAS_BEEP(vSwitchKeyStatus)) PlaySwitchSound(vLanguage);
    VKLanguageChanged(true);
    startNewSession();
}
void setLanguageByUser(int lang) {
    if (vLanguage == lang) return;
    PauseAutoSwitchAfterManual(); _autoFixUndo.active = false; ResetEnglishWord(true); LearnDrop();
    vLanguage = lang; TLManual("menu", vLanguage); VKLanguageChanged(true); startNewSession();
}
void setLanguageQuiet(int lang) {
    _autoFixUndo.active = false; ResetEnglishWord(true); _autoPauseUntil = 0; vAutoSwitchByTyping = AutoSwitchForApp(_frontApp);
    vLanguage = lang ? 1 : 0; VKLanguageChanged(false); startNewSession();
}
int language() { return vLanguage; }
void setLanguageObserver(std::function<void(int)> f) { _observer = f; }

// ---- Emoji picker (Settings.cpp) ------------------------------------------------------------
static std::function<void()> _emojiHandler;
void setEmojiHotkeyHandler(std::function<void()> f) { _emojiHandler = f; }
void setEmojiPickerOpen(bool open, HWND picker) { vEmojiWindow = picker; vEmojiOpen = open; }
/// Windows' own shortcuts while the picker is open: Win+D, Alt+Tab, Alt+F4, Ctrl+Esc (Alt+Backspace deletes a search
/// word, Ctrl+Alt is AltGr). The picker keeps every other key, like the Mac's panel.
static bool windowsShortcut(DWORD vk, unsigned flag) {
    if (flag & F_WIN) return true;
    if (flag & F_ALT) return !(flag & F_CONTROL) && vk != VK_BACK;
    return vk == VK_ESCAPE && (flag & F_CONTROL);
}
/// Volume, media, browser and launch keys, PrintScreen: they go on and the picker stays open.
static bool deviceKey(DWORD vk) { return vk == VK_SNAPSHOT || (vk >= VK_BROWSER_BACK && vk <= VK_LAUNCH_APP2); }
void resetTyping() { ResetEnglishWord(true); _autoFixUndo.active = false; LearnDrop(); startNewSession(); ScReset(true); FaReset(); }
void setFieldMode(int mode) { _fieldMode = mode; ScReset(true); }
void insertText(const std::wstring& text) {
    resetTyping();
    batchText(text.c_str(), (int)text.size());   // KEYEVENTF_UNICODE per UTF-16 unit: surrogate pairs arrive as one character
    flushBatch();
}

// ---- Auto switch helpers (same as VikeyCore.mm) ---------------------------------------------
static bool IsWhitespaceKey(Uint16 key) { return key == KEY_SPACE || key == KEY_RETURN || key == KEY_ENTER || key == KEY_TAB; }
static bool IsWordStartKey(Uint16 key, bool shift) { return IsWhitespaceKey(key) || (key == KEY_9 && shift) || key == KEY_LEFT_BRACKET || key == KEY_QUOTE; }
static bool IsLetterKey(Uint16 key) { for (Uint16 k : {KEY_A,KEY_B,KEY_C,KEY_D,KEY_E,KEY_F,KEY_G,KEY_H,KEY_I,KEY_J,KEY_K,KEY_L,KEY_M,KEY_N,KEY_O,KEY_P,KEY_Q,KEY_R,KEY_S,KEY_T,KEY_U,KEY_V,KEY_W,KEY_X,KEY_Y,KEY_Z}) if (k == key) return true; return false; }
static wchar_t CharacterOf(Uint32 data) { return (data & CHAR_CODE_MASK) ? (wchar_t)(data & 0xFFFF) : (wchar_t)keyCodeToCharacter(data); }

/// learnSide (LearnedWords.h): 0 a word turned Vietnamese in English mode, 1 a word put back to its keys in Vietnamese
/// mode, -1 another fix (a doubled key)
static void RememberAutoFix(int correctedCount, int learnSide = -1) {
    _autoFixUndo.active = false;
    _autoFixUndo.learnSide = -1;
    if (vAutoSwitchUndoCount <= 0 || correctedCount <= 0) return;
    for (int x = 0; x < vAutoSwitchUndoCount; x++) if ((vAutoSwitchUndoData[x] & 0xFFFF) == KEY_SPACE && !(vAutoSwitchUndoData[x] & CHAR_CODE_MASK)) return;
    Uint16 breakChar = keyCodeToCharacter(_keycode | ((_flag & F_SHIFT) || ((_flag & F_CAPS) && IsLetterKey(_keycode)) ? CAPS_MASK : 0));   // Caps Lock shifts letters only (Space + CAPS_MASK is 0)
    if (breakChar == 0) return;
    int n = 0;
    for (int x = 0; x < vAutoSwitchUndoCount && n < MAX_BUFF; x++) { wchar_t c = CharacterOf(vAutoSwitchUndoData[x]); if (c == 0) return; _autoFixUndo.text[n++] = c; }
    _autoFixUndo.textCount = n;
    _autoFixUndo.keyCount = 0;
    for (int x = 0; x < vAutoSwitchUndoCount && x < MAX_BUFF; x++) {
        if (vAutoSwitchUndoData[x] & CHAR_CODE_MASK) { _autoFixUndo.keyCount = 0; break; }   // shown text, not keys
        _autoFixUndo.keys[_autoFixUndo.keyCount++] = vAutoSwitchUndoData[x];
    }
    _autoFixUndo.removeCount = correctedCount + 1; _autoFixUndo.language = vLanguage; _autoFixUndo.breakGone = false; _autoFixUndo.active = true;
    // the word's letters: the keys typed (English mode), or the keys put back (Vietnamese mode)
    bool letters = learnSide == 0 ? _autoFixUndo.keyCount > 0 && vAutoSwitchLettersOf(_autoFixUndo.keys, _autoFixUndo.keyCount, _autoFixUndo.learnLetters)
                 : learnSide == 1 ? vAutoSwitchRestoredCount > 0 && vAutoSwitchLettersOf(vAutoSwitchRestoredKeys, vAutoSwitchRestoredCount, _autoFixUndo.learnLetters) &&
                                    vAutoSwitchIsVietnameseSpelling(_autoFixUndo.learnLetters)   // a word "restore if wrong spelling" would put back anyway: nothing to learn
                 : false;
    if (letters) _autoFixUndo.learnSide = learnSide;
}
static bool UndoAutoFixWithBackspace() {
    if (!_autoFixUndo.active) return false;
    _autoFixUndo.active = false;
    int removeCount = _autoFixUndo.removeCount;
    if (vFixRecommendBrowser) { wchar_t e = 0x202F; batchText(&e, 1); removeCount++; }
    batchBackspaces(removeCount);
    batchText(_autoFixUndo.text, _autoFixUndo.textCount);
    flushBatch();
    TLUndo();
    _learnSide = _autoFixUndo.learnSide; memcpy(_learnLetters, _autoFixUndo.learnLetters, sizeof _learnLetters);
    if (vLanguage != _autoFixUndo.language) { vLanguage = _autoFixUndo.language; VKLanguageChanged(true); }
    startNewSession();
    ResetEnglishWord(false);   // the cursor is at the end of a word we didn't see typed
    ScReset(false);            // a text shortcut put back stays as typed
    // back in English with the typed keys on screen: they are the current word again, so typing on
    // ("vaay" + "j") is checked as a whole ("vaayj" -> "vậy"); the same word again stays as typed (D32)
    if (vLanguage == 0 && _autoFixUndo.keyCount > 0) {
        memcpy(_enKeys, _autoFixUndo.keys, _autoFixUndo.keyCount * sizeof(Uint32));
        _enCount = _autoFixUndo.keyCount;
        _enValid = true;
        memcpy(_undoneKeys, _autoFixUndo.keys, _autoFixUndo.keyCount * sizeof(Uint32));
        _undoneCount = _autoFixUndo.keyCount;
    }
    return true;
}
static void AutoSwitchTo(int language, const char* rule) {
    if (vLanguage == language) return;
    TLAuto(rule, language); vLanguage = language; VKLanguageChanged(true); startNewSession(); vAutoSwitchForget();
}
static void ApplyAutoSwitchToEnglish(int correctedCount, bool atWordBreak) {
    vAutoSwitchRequest = -1;
    if (atWordBreak) RememberAutoFix(correctedCount, 1); else _autoFixUndo.active = false;
    AutoSwitchTo(0, atWordBreak ? "vi_word_to_en" : "double_key");
    ResetEnglishWord(atWordBreak && IsWhitespaceKey(_keycode));   // mid-word: the rest of this word is not a whole word
    // D35: the word just put back to English is the previous word for look-back ("em is" + "ạ" -> "em í ạ")
    if (atWordBreak && _keycode == KEY_SPACE && vAutoSwitchRestoredCount > 0) {
        memcpy(_enPrevKeys[0], vAutoSwitchRestoredKeys, vAutoSwitchRestoredCount * sizeof(Uint32));
        _enPrevCounts[0] = vAutoSwitchRestoredCount;
        _enPrevN = 1;
        _enPrevRestored = true;
    }
    _enAfterDouble = !atWordBreak;   // at its end, "mixx" may become "mix"
}
/// BaKey: l' d' j' qu'... : the word after an elision is French ("l'hotel" -> "l'hôtel").
static bool FaElision(const char* w) {
    static const char* E[] = {"l", "d", "j", "m", "n", "s", "t", "c", "qu", "jusqu", "lorsqu", "puisqu", nullptr};
    char low[8]; int n = 0;
    for (; w[n] && n < 7; n++) low[n] = (w[n] >= 'A' && w[n] <= 'Z') ? w[n] + 32 : w[n];
    if (w[n]) return false;
    low[n] = 0;
    for (int i = 0; E[i]; i++) if (!strcmp(low, E[i])) return true;
    return false;
}
/// The keys' letters ("Tres"); false when one isn't a..z.
static bool FaLetters(const Uint32* keys, int count, char* out, int size) {
    if (count >= size) return false;
    for (int i = 0; i < count; i++) { Uint16 c = keyCodeToCharacter(keys[i]); if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return false; out[i] = (char)c; }
    out[count] = 0;
    return true;
}
/// Replaces the word just before the cursor (remove characters, the break key included when it is on screen already)
/// with its accents and the break key.
static void FaSend(int remove, const Uint16* acc, int n, wchar_t brk) {
    if (vFixRecommendBrowser) { wchar_t e = 0x202F; batchText(&e, 1); remove++; }   // an address bar's suggestion goes first
    batchBackspaces(remove);
    wchar_t text[48]; int k = 0;
    for (int i = 0; i < n && k < 46; i++) text[k++] = (wchar_t)acc[i];
    text[k++] = brk;
    batchText(text, k);
    flushBatch();
    TLCount("fr_accent");
}
/// The break keys that put accents back: space , ; ! ? : ) (not '.': "schema.sql"; not Enter, which sends, D62)
static bool FaBreakKey() {
    bool shift = (_flag & F_SHIFT) != 0;
    return _keycode == KEY_SPACE || _keycode == KEY_COMMA || _keycode == KEY_SEMICOLON || (shift && (_keycode == KEY_SLASH || _keycode == KEY_1 || _keycode == KEY_0));
}
static wchar_t FaBreakChar() { return (wchar_t)keyCodeToCharacter(_keycode | ((_flag & F_SHIFT) ? CAPS_MASK : 0)); }

static bool HandleEnglishKeyForAutoSwitch() {
    if (OTHER_CONTROL_KEY) { ResetEnglishWord(true); _enAfterShortcut = (_flag & (F_CONTROL | F_WIN)) != 0; return false; }
    bool shift = _flag & F_SHIFT; bool caps = shift || (_flag & F_CAPS);
    if ((_keycode == KEY_LEFT || _keycode == KEY_RIGHT) && !shift) {   // D51: ← → round trip inside a word
        if (_keycode == KEY_LEFT && _enNavOffset == 0 && (_enCount > 0 || _enPrevN > 0)) {
            memcpy(_enNavKeys, _enKeys, _enCount * sizeof(Uint32)); _enNavCount = _enCount; _enNavValid = _enValid;
            _enNavAfterDouble = _enAfterDouble; _enNavPrevN = _enPrevN; _enNavOffset = -1;
            StartEnglishWord(false); _enAfterDouble = false; _enPrevN = 0;
            return false;
        }
        if (_enNavOffset < 0) {
            if (_keycode == KEY_LEFT) _enNavOffset--;
            else if (++_enNavOffset == 0) {   // back at the word's end: it's that word again
                memcpy(_enKeys, _enNavKeys, _enNavCount * sizeof(Uint32)); _enCount = _enNavCount; _enValid = _enNavValid;
                _enAfterDouble = _enNavAfterDouble; _enPrevN = _enNavPrevN;
            }
            return false;
        }
    }
    _enNavOffset = 0;
    if (IsLetterKey(_keycode)) { if (_enCount < MAX_BUFF - 2) _enKeys[_enCount++] = _keycode | (caps ? CAPS_MASK : 0); else _enValid = false; _enAfterShortcut = false; return false; }
    if (_keycode == KEY_DELETE) {
        if (_enCount == 0) { _enPrevN = 0; _enAfterDouble = false; }
        if (_enCount > 0) _enCount--; else if (!_enAfterShortcut) _enValid = false;
        return false;
    }
    if (IS_NUMBER_KEY(_keycode) && !shift) {   // digits after a space start a word of their own ("5trawm" -> "5trăm", D33); glued to letters, a code
        _enValid = _enCount == 0 && _enValid;
        _enCount = 0;
        _enPrevN = 0;
        _enAfterDouble = false;
        return false;
    }
    bool wordEnd = _keycode == KEY_SPACE || _keycode == KEY_COMMA || _keycode == KEY_DOT || _keycode == KEY_SEMICOLON || _keycode == KEY_RETURN || _keycode == KEY_ENTER ||
                   (shift && (_keycode == KEY_SLASH || _keycode == KEY_1 || _keycode == KEY_QUOTE || _keycode == KEY_0));
    // Enter sends what's on screen (D62): it ends the word but never fixes it; a word to fix gets a space or . first
    bool fixAt = wordEnd && _keycode != KEY_RETURN && _keycode != KEY_ENTER;
    int count = _enCount; bool valid = _enValid; bool afterDouble = _enAfterDouble; _enAfterDouble = false;
    if (afterDouble && fixAt && vAutoSwitchFixDoubledKey(_enKeys, count)) {
        StartEnglishWord(IsWordStartKey(_keycode, shift)); _enPrevN = 0;
        int correctedCount = pData->newCharCount; SendEngineOutput(); RememberAutoFix(correctedCount); return true;
    }
    StartEnglishWord(IsWordStartKey(_keycode, shift));
    bool checked = fixAt && valid && count >= 2 && !(vOtherLanguage && _otherInputLanguage);
    if (_undoneCount > 0) {   // the word just put back by Backspace, finished unchanged: keep it as typed (D32)
        if (count == _undoneCount && !memcmp(_enKeys, _undoneKeys, count * sizeof(Uint32))) checked = false;
        if (wordEnd) _undoneCount = 0;
    }
    const Uint32* previous[2] = {_enPrevKeys[0], _enPrevKeys[1]};
    vAutoSwitchPrevRestored = _enPrevRestored && _enPrevN >= 1;
    bool converted = checked && vAutoSwitchCheckEnglishWord(_enKeys, count, previous, _enPrevCounts, _enPrevN);
    // BaKey: a French word typed without its accents gets them ("tres" -> "très ")
    Uint16 faAcc[40]; int faN = 0; char faWord[40], faPrev[40] = "";
    if (vFrenchAccents && !converted && checked && FaBreakKey() && FaLetters(_enKeys, count, faWord, 40)) {
        if (_enPrevN >= 1 && !FaLetters(_enPrevKeys[0], _enPrevCounts[0], faPrev, 40)) faPrev[0] = 0;
        faN = vFrenchAccentWord(faWord, faPrev, _faPrevLang, false, faAcc);
        if (faN != count) faN = 0;
    }
    if (wordEnd) _faPrevLang = _faWordFrench || faN ? 1 : 0;
    if (_keycode == KEY_QUOTE && !shift) { char w[40]; _faPrevLang = valid && FaLetters(_enKeys, count, w, 8) && FaElision(w) ? 1 : 0; }
    if (!IsLetterKey(_keycode)) _faWordFrench = false;
    // remember this word for look-back only if it was followed by a single space
    if (!converted && _keycode == KEY_SPACE && valid && count >= 1) {
        _enPrevRestored = false;
        memcpy(_enPrevKeys[1], _enPrevKeys[0], sizeof(_enPrevKeys[0])); _enPrevCounts[1] = _enPrevCounts[0];
        memcpy(_enPrevKeys[0], _enKeys, count * sizeof(Uint32)); _enPrevCounts[0] = count; if (_enPrevN < 2) _enPrevN++;
    } else _enPrevN = 0;
    if (!converted && faN) {
        FaSend(count, faAcc, faN, FaBreakChar());
        // Backspace: the first takes the break key, a second puts the letters back as typed (like an auto-fix, D61)
        _autoFixUndo = {}; _autoFixUndo.learnSide = -1;   // undoing an accent teaches auto switch nothing
        for (int i = 0; i < count; i++) _autoFixUndo.text[i] = (wchar_t)faWord[i];
        _autoFixUndo.textCount = count;
        memcpy(_autoFixUndo.keys, _enKeys, count * sizeof(Uint32)); _autoFixUndo.keyCount = count;
        _autoFixUndo.removeCount = count + 1; _autoFixUndo.language = vLanguage; _autoFixUndo.breakGone = false; _autoFixUndo.active = true;
        return true;
    }
    if (!converted) return false;
    int correctedCount = pData->newCharCount; SendEngineOutput(); RememberAutoFix(correctedCount, 0); AutoSwitchTo(1, "en_word_to_vi");
    return true;
}

// ---- Trilingual fork: French accents from US-International dead keys -------------------------------
// Windows composes a dead key with the next letter inside the app, so the hook would see ' as a word break and e as a
// new word, and Telex would turn "e" + "s" into "é" over the "è" Windows already made ("très" -> "tré"). Instead the
// hook keeps the dead key, composes the letter itself (the US-International table below) and tells the engine the word
// has a letter Telex never makes: the word is French, keys Telex changed are put back (vAutoSwitchForeignLetter).
enum DeadAccent { DA_NONE, DA_ACUTE, DA_GRAVE, DA_CIRC, DA_DIAER, DA_TILDE };
static DeadAccent _dead = DA_NONE; static DWORD _deadVk = 0; static bool _deadShift = false;
static bool UsInternational() {
    HWND w = GetForegroundWindow(); HKL hkl = GetKeyboardLayout(GetWindowThreadProcessId(w, nullptr));
    // US-International ("00020409"), or any layout where ' is a dead key (the HKL of a layout varies with how it was added)
    return ((DWORD_PTR)hkl & 0xFFFFFFFF) == 0xF0010409 || (MapVirtualKeyExW(VK_OEM_7, MAPVK_VK_TO_CHAR, hkl) & 0x80000000) != 0;
}
static DeadAccent DeadAccentOf(DWORD vk, bool shift) {
    if (vk == VK_OEM_7) return shift ? DA_DIAER : DA_ACUTE;
    if (vk == VK_OEM_3) return shift ? DA_TILDE : DA_GRAVE;
    if (vk == '6' && shift) return DA_CIRC;
    return DA_NONE;
}
static wchar_t DeadSymbol(DeadAccent a) {
    switch (a) { case DA_ACUTE: return L'\''; case DA_GRAVE: return L'`'; case DA_CIRC: return L'^'; case DA_DIAER: return L'"'; case DA_TILDE: return L'~'; default: return 0; }
}
/// The letter US-International makes from the accent and a base letter, or 0.
static wchar_t ComposeDead(DeadAccent a, wchar_t c) {
    static const struct { DeadAccent a; const wchar_t* from; const wchar_t* to; } T[] = {
        {DA_ACUTE, L"aeiouycAEIOUYC", L"\u00e1\u00e9\u00ed\u00f3\u00fa\u00fd\u00e7\u00c1\u00c9\u00cd\u00d3\u00da\u00dd\u00c7"},
        {DA_GRAVE, L"aeiouAEIOU", L"\u00e0\u00e8\u00ec\u00f2\u00f9\u00c0\u00c8\u00cc\u00d2\u00d9"},
        {DA_CIRC, L"aeiouAEIOU", L"\u00e2\u00ea\u00ee\u00f4\u00fb\u00c2\u00ca\u00ce\u00d4\u00db"},
        {DA_DIAER, L"aeiouyAEIOU", L"\u00e4\u00eb\u00ef\u00f6\u00fc\u00ff\u00c4\u00cb\u00cf\u00d6\u00dc"},
        {DA_TILDE, L"aonAON", L"\u00e3\u00f5\u00f1\u00c3\u00d5\u00d1"},
    };
    for (auto& t : T) if (t.a == a) for (int i = 0; t.from[i]; i++) if (t.from[i] == c) return t.to[i];
    return 0;
}
static void SendChar(wchar_t c) { batchText(&c, 1); flushBatch(); }
/// A letter Telex never makes arrived inside the current word (é from a dead key).
static void HandleAccentedLetter(wchar_t ch) {
    _faWordFrench = true;
    _autoFixUndo.active = false; _scValid = false;   // "é" is no shortcut letter
    if (vLanguage == 1 && !(vOtherLanguage && _otherInputLanguage)) {
        if (vAutoSwitchForeignLetter()) { pData->code = vWillProcess; SendEngineOutput(); }   // keys Telex changed go back
        SendChar(ch);
        if (vAutoSwitchByTyping) AutoSwitchTo(0, "fr_accent"); else startNewSession();
        ResetEnglishWord(false);   // the rest of this word stays as typed
        return;
    }
    SendChar(ch);
    if (vLanguage == 0) _enValid = false;   // a word with an accented letter is never turned Vietnamese
}
static bool ProcessTypingKey();
/// The dead key's own character as a key (' then space = an apostrophe): the engine sees the key itself.
static void TypeDeadSymbol() {
    DeadAccent a = _dead; _dead = DA_NONE;
    Uint16 keycode = _keycode; unsigned flag = _flag; DWORD vk = _keyVk;
    _keycode = engineKey(_deadVk); _keyVk = _deadVk; _flag = (_flag & ~F_SHIFT) | (_deadShift ? F_SHIFT : 0);
    if (!ProcessTypingKey()) SendChar(DeadSymbol(a));
    _keycode = keycode; _flag = flag; _keyVk = vk;
}
/// -1: not a dead-key case, go on as usual. 1: consumed. 0: let the key through as typed.
static int HandleDeadKey(DWORD vk) {
    bool shift = (_flag & F_SHIFT) != 0, mod = (_flag & (F_CONTROL | F_ALT | F_WIN)) != 0;
    if (_dead != DA_NONE) {
        if (mod) { _dead = DA_NONE; return -1; }
        if (vk == VK_SPACE) { TypeDeadSymbol(); return 1; }
        DeadAccent a = DeadAccentOf(vk, shift);
        bool letter = vk >= 'A' && vk <= 'Z';
        wchar_t base = letter ? (wchar_t)((shift != ((_flag & F_CAPS) != 0)) ? vk : vk + 32) : 0;
        wchar_t composed = letter ? ComposeDead(_dead, base) : 0;
        if (composed) { _dead = DA_NONE; HandleAccentedLetter(composed); return 1; }
        TypeDeadSymbol();   // not composable: the accent, then the key as usual
        if (a != DA_NONE && UsInternational()) { _dead = a; _deadVk = vk; _deadShift = shift; return 1; }
        if (ProcessTypingKey()) return 1;
        // the accent went out through SendInput, so a key let through now would land before it: send it the same way
        Uint16 ch = keyCodeToCharacter(_keycode | ((_flag & F_SHIFT) || ((_flag & F_CAPS) && IsLetterKey(_keycode)) ? CAPS_MASK : 0));
        if (ch) { SendChar((wchar_t)ch); return 1; }
        return 0;
    }
    if (mod || _keycode == KEY_EMPTY) return -1;
    DeadAccent a = DeadAccentOf(vk, shift);
    if (a == DA_NONE || !UsInternational()) return -1;
    _dead = a; _deadVk = vk; _deadShift = shift;
    return 1;   // kept: the app never sees the dead key, so it can't compose on its own
}

// ---- BaKey: press and hold a letter for its accents (like macOS) ----------------------------------------------
// The letter is typed as usual on its key down. Held for AccentHoldMs, a picker of its accented forms opens above the
// text cursor and the key no longer repeats (macOS doesn't either). 1-9 (0: the tenth), ← → + Enter or a click replace the letter
// with the form picked; Esc closes; any other key closes it and types as usual.
static DWORD _holdVk = 0; static bool _holdUp = false; static wchar_t _holdLetter = 0; static UINT_PTR _holdTimer = 0; static HINSTANCE _hookInst = nullptr;
static bool IsVietnameseForm(wchar_t c) {
    switch (c) { case 0x0103: case 0x0102: case 0x01A1: case 0x01A0: case 0x01B0: case 0x01AF: case 0x0111: case 0x0110: return true; }
    return false;
}
static void CancelHold() { if (_holdTimer) { KillTimer(nullptr, _holdTimer); _holdTimer = 0; } _holdVk = 0; }
static void CALLBACK HoldTimerFired(HWND, UINT, UINT_PTR id, DWORD) {
    KillTimer(nullptr, id); if (id == _holdTimer) _holdTimer = 0;
    if (!_holdVk || GetAsyncKeyState((int)_holdVk) >= 0) return;   // let go already
    std::wstring forms = accent::candidates(_holdLetter);
    if (!forms.empty()) accent::show(_hookInst, forms);
}
static void HandleAccentedLetter(wchar_t ch);
/// Replaces the letter just typed (the held one) with the form picked.
static void PickAccent(int index) {
    const std::wstring forms = accent::shown();
    accent::hide();
    _scValid = false;   // the word now has a letter no shortcut has
    if (index < 0 || index >= (int)forms.size()) return;
    wchar_t ch = forms[index];
    _autoFixUndo.active = false;
    bool telex = vLanguage == 1 && !(vOtherLanguage && _otherInputLanguage);
    if (telex && IsVietnameseForm(ch)) {
        // Vietnamese mode: ă ơ ư are the letter + w and đ is d + d in Telex, so the engine keeps the word ("trươ…")
        Uint16 keycode = _keycode; unsigned flag = _flag; DWORD vk = _keyVk;
        _keycode = (ch == 0x0111 || ch == 0x0110) ? KEY_D : KEY_W; _keyVk = 0; _flag &= ~(F_SHIFT | F_CONTROL | F_ALT | F_WIN);
        vAutoSwitchRequest = -1;
        vKeyHandleEvent(vKeyEvent::Keyboard, vKeyEventState::KeyDown, _keycode, 0, false);
        bool done = pData->code != vDoNothing;
        if (done) SendEngineOutput();
        _keycode = keycode; _flag = flag; _keyVk = vk;
        if (done) return;
        startNewSession();   // Telex didn't take it: replace the letter as typed below
    }
    // take the letter back: through the engine in Vietnamese mode (it may hold Telex marks for the word), else a Backspace
    if (telex) {
        vKeyHandleEvent(vKeyEvent::Keyboard, vKeyEventState::KeyDown, KEY_DELETE, 0, false);
        if (pData->code == vDoNothing) { batchKey(VK_BACK); flushBatch(); } else SendEngineOutput();
    } else {
        batchKey(VK_BACK); flushBatch();
        if (vLanguage == 0 && _enCount > 0) _enCount--;
    }
    if (IsVietnameseForm(ch)) { SendChar(ch); if (vLanguage == 0) _enValid = false; else startNewSession(); return; }
    HandleAccentedLetter(ch);   // a French (Latin) accent: the word is not Vietnamese
}
/// Key downs while holding a letter or while the picker is open. -1: go on as usual. 1: consumed.
static int HandleAccentKey(DWORD vk) {
    bool mods = (_flag & (F_CONTROL | F_ALT | F_WIN)) != 0;
    if (accent::isOpen()) {
        int n = (int)accent::shown().size();
        if (vk == _holdVk && !_holdUp) return 1;                                // the letter still held: no repeat
        if (!mods && vk >= '1' && vk <= '9' && !(_flag & F_SHIFT)) { int i = (int)(vk - '1'); if (i < n) { PickAccent(i); return 1; } }
        if (!mods && vk >= VK_NUMPAD1 && vk <= VK_NUMPAD9) { int i = (int)(vk - VK_NUMPAD1); if (i < n) { PickAccent(i); return 1; } }
        if (!mods && n > 9 && (vk == VK_NUMPAD0 || (vk == '0' && !(_flag & F_SHIFT)))) { PickAccent(9); return 1; }   // the tenth
        if (vk == VK_RIGHT || vk == VK_TAB) { accent::select(accent::selected() < 0 ? 0 : (accent::selected() + 1) % n); return 1; }
        if (vk == VK_LEFT) { accent::select(accent::selected() <= 0 ? n - 1 : accent::selected() - 1); return 1; }
        if (vk == VK_RETURN && accent::selected() >= 0) { PickAccent(accent::selected()); return 1; }
        if (vk == VK_ESCAPE) { accent::hide(); return 1; }
        accent::hide();                                                         // anything else: close, then type it
        CancelHold();
        return -1;
    }
    if (vk == _holdVk) return _holdTimer || GetAsyncKeyState((int)vk) < 0 ? 1 : -1;   // auto-repeat while held: none
    CancelHold();
    if (!vAccentHold || mods || vk < 'A' || vk > 'Z') return -1;
    bool upper = ((_flag & F_SHIFT) != 0) != ((_flag & F_CAPS) != 0);
    wchar_t letter = (wchar_t)(upper ? vk : vk + 32);
    if (accent::candidates(letter).empty()) return -1;
    _holdVk = vk; _holdUp = false; _holdLetter = letter;
    _holdTimer = SetTimer(nullptr, 0, (UINT)vAccentHoldMs, HoldTimerFired);
    return -1;   // the letter itself goes on as usual
}

/// BaKey, Vietnamese mode: a key that isn't a break for accents (a letter, ', Backspace...): follow the word before.
static void FaVietnameseOtherKey(const char* before, int beforeLen) {
    if (IsLetterKey(_keycode) || _keycode == KEY_DELETE) return;
    if (_keycode == KEY_QUOTE && !(_flag & F_SHIFT) && beforeLen > 0 && FaElision(before)) _faPrevLang = 1;
    else _faPrevLang = _faWordFrench && FaBreakKey() ? 1 : 0;
    _faViPrev.clear(); _faWordFrench = false;
}
/// BaKey, Vietnamese mode, the break key went through the engine. before: the word on screen before it when it was plain
/// letters (beforeLen -1 otherwise). sent: the engine typed its output (del, text, the break key included) and the key
/// is consumed; else nothing was typed and the key is still to go (true = done here). When the word now on screen is
/// plain letters French writes with accents ("role" -> "rôle"), it gets them. Same as VikeyDriver::accentAfterVietnameseBreak.
static bool FaAfterVietnameseBreak(const char* before, int beforeLen, bool sent, int del, const std::wstring& sentText, bool switched) {
    auto isLetter = [](wchar_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    std::string prev = _faViPrev; _faViPrev.clear();
    int wasLang = _faPrevLang;
    _faPrevLang = switched ? 0 : wasLang == 1 && beforeLen > 0 ? 1 : 2;   // plain letters right after l' j'... ("j'ai") stay French
    _faWordFrench = false;
    wchar_t brk = FaBreakChar();
    std::wstring text = sentText;
    if (sent) { if (text.empty() || text.back() != brk) return false; text.pop_back(); }
    size_t cut = text.size();
    while (cut > 0 && isLetter(text[cut - 1])) cut--;
    int prefix = 0;
    if (cut == 0) {   // the word starts before what the engine typed
        if (beforeLen < 0 || del > beforeLen) return false;
        prefix = beforeLen - del;
    }
    std::string word(before, prefix);
    for (size_t i = cut; i < text.size(); i++) word.push_back((char)text[i]);
    if (word.empty() || word.size() >= 40) return false;
    if (_keycode == KEY_SPACE) _faViPrev = word;
    if (word.size() < 2) return false;
    Uint16 acc[40];
    int n = vFrenchAccentWord(word.c_str(), prev.c_str(), wasLang, !switched, acc);
    if (n != (int)word.size()) return false;
    FaSend(sent ? n + 1 : n, acc, n, brk);   // sent: the word and the break key are on screen already
    _faViPrev.clear(); _faPrevLang = 1;
    if (!switched) {   // French: leave Vietnamese like a word with é does; Backspace x2 puts the letters back
        _autoFixUndo = {}; _autoFixUndo.learnSide = -1;   // undoing an accent teaches auto switch nothing
        for (int i = 0; i < n; i++) _autoFixUndo.text[i] = (wchar_t)word[i];
        _autoFixUndo.textCount = n; _autoFixUndo.keyCount = 0;
        _autoFixUndo.removeCount = n + 1; _autoFixUndo.language = 1; _autoFixUndo.breakGone = false; _autoFixUndo.active = true;
        if (vAutoSwitchByTyping) { AutoSwitchTo(0, "fr_accent"); ResetEnglishWord(IsWhitespaceKey(_keycode)); } else startNewSession();
    }
    return true;
}

/// The key in _keycode/_flag, past hotkeys, exclusions and password fields: Telex and auto switch. true = consumed
/// (the engine sent its own output), false = the key goes on to the app as typed.
static bool ProcessTypingKey() {
    if (_learnSide >= 0) {   // BaKey: the key right after an undo says whether it was a correction (LearnedWords.h)
        bool shift = _flag & F_SHIFT;
        bool keeps = !(OTHER_CONTROL_KEY) && (IsWhitespaceKey(_keycode) || _keycode == KEY_COMMA || _keycode == KEY_DOT || _keycode == KEY_SEMICOLON ||
                     (shift && (_keycode == KEY_SLASH || _keycode == KEY_1 || _keycode == KEY_0)));
        if (keeps) learned::noteCorrection(_learnLetters, _learnSide);
        LearnDrop();
    }

    // Backspace right after an automatic correction (D61): the first takes only the break key and keeps the
    // correction ("được " ⌫ "," -> "được,"); a second one right after undoes it. Any other key ends that chance
    bool keepUndo = false;
    if (_keycode == KEY_DELETE && _autoFixUndo.active && !(OTHER_CONTROL_KEY)) {
        if (!_autoFixUndo.breakGone) { _autoFixUndo.breakGone = true; _autoFixUndo.removeCount--; keepUndo = true; }
        else if (UndoAutoFixWithBackspace()) return true;
    }
    _autoFixUndo.active = keepUndo;
    TLNoteKey(_keycode, _flag);

    updateOtherInputLanguage();   // every key: Win+Space can switch to a Japanese/Chinese IME in the same window
    if (vLanguage == 0) {
        if (vAutoSwitchByTyping && HandleEnglishKeyForAutoSwitch()) return true;
        return false;
    }
    if (vOtherLanguage && _otherInputLanguage) return false;

    vAutoSwitchRequest = -1;
    bool faBreak = vFrenchAccents && FaBreakKey() && !_faWordFrench;
    char faBefore[40]; int faBeforeLen = faBreak || _keycode == KEY_QUOTE ? vCurrentWordPlain(faBefore, 40) : -1;
    vKeyHandleEvent(vKeyEvent::Keyboard, vKeyEventState::KeyDown, _keycode,
                    (_flag & F_SHIFT) ? 1 : ((_flag & F_CAPS) ? 2 : 0), OTHER_CONTROL_KEY);
    if (pData->code == vDoNothing) {
        if (faBreak) return FaAfterVietnameseBreak(faBefore, faBeforeLen, false, 0, std::wstring(), false);
        FaVietnameseOtherKey(faBefore, faBeforeLen);
        return false;
    }
    if (pData->code == vWillProcess || pData->code == vRestore || pData->code == vRestoreAndStartNewSession) {
        bool autoSwitchAtBreak = vAutoSwitchRequest == 0 && !IsLetterKey(_keycode);
        int correctedCount = pData->newCharCount;
        // what the engine is about to type (for the French accents after it)
        int faDel = pData->backspaceCount; std::wstring faText;
        if (faBreak) {
            for (int k = pData->newCharCount - 1; k >= 0; k--) { Uint32 c = pData->charData[k]; faText += (c & CHAR_CODE_MASK) ? (wchar_t)(c & 0xFFFF) : (wchar_t)keyCodeToCharacter(c); }
            if (pData->code == vRestore || pData->code == vRestoreAndStartNewSession) faText += FaBreakChar();
        }
        SendEngineOutput();
        bool switched = vAutoSwitchRequest == 0;
        if (vAutoSwitchRequest == 0) ApplyAutoSwitchToEnglish(correctedCount, autoSwitchAtBreak);
        if (faBreak) FaAfterVietnameseBreak(faBefore, faBeforeLen, true, faDel, faText, switched);
        else FaVietnameseOtherKey(faBefore, faBeforeLen);
    }
    return true;   // consumed
}

// ---- BaKey: text shortcuts ------------------------------------------------------------------------------
static bool IsShortcutLetter(DWORD vk) { return vk >= 'A' && vk <= 'Z'; }
static bool IsShortcutDigit(DWORD vk) { return ((vk >= '0' && vk <= '9') && !(_flag & F_SHIFT)) || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9); }
/// Follows the word being typed (before the key is handled).
static void ScNoteKey(DWORD vk) {
    if (_flag & (F_CONTROL | F_ALT | F_WIN)) { ScReset(false); return; }   // Ctrl+V, Ctrl+Z…: the text before the cursor changed
    if (IsShortcutLetter(vk) || IsShortcutDigit(vk)) {
        if (!_scValid) return;
        if ((int)_scWord.size() >= shortcuts::MAX_KEY) { _scValid = false; return; }
        bool upper = IsShortcutLetter(vk) && (((_flag & F_SHIFT) != 0) != ((_flag & F_CAPS) != 0));
        wchar_t c = vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9 ? (wchar_t)(L'0' + (vk - VK_NUMPAD0)) : IsShortcutLetter(vk) && !upper ? (wchar_t)(vk + 32) : (wchar_t)vk;
        _scWord += c; return;
    }
    if (vk == VK_BACK) { if (_scWord.empty()) _scValid = false; else _scWord.pop_back(); return; }
    switch (vk) {   // the cursor moves or text goes: what is before it isn't known
    case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT: case VK_DELETE: case VK_INSERT: case VK_ESCAPE:
        ScReset(false); return;
    }
    // Telex: [ and ] are ơ and ư, letters of the word
    if (vLanguage == 1 && vTelexStyle == 0 && (vk == VK_OEM_4 || vk == VK_OEM_6)) { ScReset(false); return; }
    ScReset(true);   // space, Enter, Tab, punctuation: a new word starts
}
/// Space right after a shortcut: erases it and types its text and the space. true = done (the space is consumed).
/// Backspace right after it takes the space, a second one puts the shortcut back (like an automatic correction, D61).
static bool TryExpandShortcut(DWORD vk) {
    if (vk != VK_SPACE || (_flag & (F_CONTROL | F_ALT | F_WIN)) || !_scValid || _scWord.empty() || _fieldMode) return false;
    std::wstring text; if (!shortcuts::expand(_scWord, text)) return false;
    int onScreen = (int)_scWord.size();
    if (vLanguage == 1 && !(vOtherLanguage && _otherInputLanguage)) { int n = vCurrentWordLength(); if (n > 0) onScreen = n; }   // Telex may show fewer ("dd" is "đ")
    int removeCount = onScreen;
    if (vFixRecommendBrowser) { wchar_t e = 0x202F; batchText(&e, 1); removeCount++; }   // an address bar's suggestion goes first
    batchBackspaces(removeCount);
    std::wstring out = text + L" ";
    batchText(out.c_str(), (int)out.size());
    flushBatch();
    TLEndWord("shortcut");
    // Backspace undo: the text and the space, back to the shortcut as typed
    int shown = 0; for (wchar_t c : out) if (!IS_LOW_SURROGATE(c)) shown++;   // a Backspace takes a whole emoji
    _autoFixUndo = {}; _autoFixUndo.learnSide = -1;
    int n = 0; for (wchar_t c : _scWord) if (n < MAX_BUFF) _autoFixUndo.text[n++] = c;
    _autoFixUndo.textCount = n; _autoFixUndo.keyCount = 0; _autoFixUndo.removeCount = shown; _autoFixUndo.language = vLanguage;
    _autoFixUndo.breakGone = false;
    startNewSession(); ResetEnglishWord(true);
    _autoFixUndo.active = shown < 200;   // a long text: Backspace just deletes
    ScReset(true);
    return true;
}

// ---- Hooks --------------------------------------------------------------------------------
static bool modifierVk(DWORD vk, bool down) {
    unsigned bit = 0;
    switch (vk) { case VK_LSHIFT: case VK_RSHIFT: case VK_SHIFT: bit = F_SHIFT; break; case VK_LCONTROL: case VK_RCONTROL: case VK_CONTROL: bit = F_CONTROL; break;
                  case VK_LMENU: case VK_RMENU: case VK_MENU: bit = F_ALT; break; case VK_LWIN: case VK_RWIN: bit = F_WIN; break; default: return false; }
    if (down) _flag |= bit; else _flag &= ~bit;
    return true;
}

static LRESULT CALLBACK keyboardHook(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode != HC_ACTION) return CallNextHookEx(_kbHook, nCode, wParam, lParam);
    KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
    if (k->dwExtraInfo == VIKEY_EVENT_TAG) return CallNextHookEx(_kbHook, nCode, wParam, lParam);   // our own output
    bool down = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
    // modifiers as Windows has them, not only from the events seen here: keys let go on the lock screen (Win+L) or
    // after Ctrl+Alt+Del never reach the hook, and a Win or Alt left set stops Telex until that key is tapped again
    _flag = (GetKeyState(VK_CAPITAL) & 1 ? F_CAPS : 0) | (GetAsyncKeyState(VK_SHIFT) < 0 ? F_SHIFT : 0) | (GetAsyncKeyState(VK_CONTROL) < 0 ? F_CONTROL : 0) |
            (GetAsyncKeyState(VK_MENU) < 0 ? F_ALT : 0) | (GetAsyncKeyState(VK_LWIN) < 0 || GetAsyncKeyState(VK_RWIN) < 0 ? F_WIN : 0);
    checkPauseExpired();

    // modifier keys: track them, and detect a modifiers-only hotkey on release
    if (modifierVk(k->vkCode, down)) {
        if (_modifierChordUsed) {   // Ctrl+Alt+Shift-click, then letting go of Alt and Shift one by one, must not switch
            _lastFlag = 0;
            if (!(_flag & (F_SHIFT | F_CONTROL | F_ALT | F_WIN))) _modifierChordUsed = false;
        } else if (_lastFlag == 0 || _lastFlag < _flag) _lastFlag = _flag;
        else if (_lastFlag > _flag) {
            // only a hotkey without a key (a key hotkey fired on its key-down; _keycode is just the last key typed, so
            // Alt+Z, then Alt alone, flipped back). The key-up goes on: a swallowed one leaves the modifier held down.
            bool hit = GET_SWITCH_KEY(vSwitchKeyStatus) == 0xFE && checkHotKey(vSwitchKeyStatus, _lastFlag, false);
            _lastFlag = 0; _hasJustUsedHotKey = hit;
            if (hit) switchLanguage("hotkey");
        }
        return CallNextHookEx(_kbHook, nCode, wParam, lParam);
    }
    if (!down) {
        if (k->vkCode == _hotkeyVk) _hotkeyVk = 0; if (k->vkCode == _emojiVk) _emojiVk = 0;
        if (k->vkCode == _holdVk) { _holdUp = true; if (_holdTimer) { KillTimer(nullptr, _holdTimer); _holdTimer = 0; } if (!accent::isOpen()) _holdVk = 0; }   // the picker stays open after letting go, like macOS
        return CallNextHookEx(_kbHook, nCode, wParam, lParam);
    }

    _keycode = engineKey(k->vkCode);
    _keyVk = k->vkCode; _keyExtended = (k->flags & LLKHF_EXTENDED) ? KEYEVENTF_EXTENDEDKEY : 0;
    // emoji picker hotkey (opens and closes it): a key with exactly these modifiers
    // (not in an excluded app: there the key belongs to that app)
    if (vEmojiHotkey && !excludedAppInFront() && GET_SWITCH_KEY(vEmojiHotkey) == _keycode &&
        HAS_CONTROL(vEmojiHotkey) == GET_BOOL(_flag & F_CONTROL) && HAS_OPTION(vEmojiHotkey) == GET_BOOL(_flag & F_ALT) &&
        HAS_COMMAND(vEmojiHotkey) == GET_BOOL(_flag & F_WIN) && HAS_SHIFT(vEmojiHotkey) == GET_BOOL(_flag & F_SHIFT)) {
        cancelModifierHotkey();   // Ctrl+Shift+E: releasing Ctrl+Shift afterwards isn't the Ctrl+Shift hotkey
        bool repeat = k->vkCode == _emojiVk; _emojiVk = k->vkCode;
        if (repeat) return 1;     // held: open or close once per press, swallow the auto-repeat
        if (_emojiHandler) _emojiHandler();
        return 1;
    }
    if (k->vkCode != _emojiVk) _emojiVk = 0;
    // while open, the picker reads the keys it uses for its search (it does its own Telex reading); the app in front keeps
    // its cursor. Characters sent by other tools (VK_PACKET) go to it as characters.
    if (vEmojiOpen && vEmojiWindow) {
        if (k->vkCode == VK_PACKET) { PostMessageW(vEmojiWindow, WM_APP + 12, k->scanCode, 0); return 1; }
        if (windowsShortcut(k->vkCode, _flag)) { vEmojiOpen = false; PostMessageW(vEmojiWindow, WM_APP + 11, 0, 0); }   // closes it (closed now: the next key goes to the app) and goes on as usual
        else if (!deviceKey(k->vkCode)) { PostMessageW(vEmojiWindow, WM_APP + 10, k->vkCode, (LPARAM)_flag); return 1; }
    }
    if (_keycode == KEY_EMPTY) {   // F-keys, media keys...: not ours. A key typing a character still ends the word.
        cancelModifierHotkey();   // Ctrl+Shift+F5, Ctrl+Shift+numpad +: releasing Ctrl+Shift afterwards isn't the hotkey
        if (unmodeledKeyEndsWord(k->vkCode)) { TLEndWord("other"); resetTyping(); }
        return CallNextHookEx(_kbHook, nCode, wParam, lParam);
    }

    // a password field gets the keys exactly as typed, in both languages: no switch hotkey (Shift+Z types Z, as under the
    // Mac's secure input and Linux's password purpose), no Telex, no auto switch, no Backspace undo (also right after a
    // focus change, until the field has been checked)
    if (site::focusedIsPassword()) { cancelModifierHotkey(); _hotkeyVk = 0; resetTyping(); return CallNextHookEx(_kbHook, nCode, wParam, lParam); }

    // switch language hotkey
    if (GET_SWITCH_KEY(vSwitchKeyStatus) != _keycode) { cancelModifierHotkey(); _hotkeyVk = 0; }
    else {
        bool repeat = k->vkCode == _hotkeyVk; _hotkeyVk = k->vkCode;   // any press, matched or not: Alt+Shift+Z, then Shift up, mustn't switch on a repeat (the Mac's autorepeat flag)
        if (checkHotKey(vSwitchKeyStatus, _flag, GET_SWITCH_KEY(vSwitchKeyStatus) != 0xFE)) {
            if (repeat) return 1;   // holding Alt+Z: switch once per press, swallow the auto-repeat
            switchLanguage("hotkey"); _lastFlag = 0; _hasJustUsedHotKey = true; return 1;
        }
    }
    _hasJustUsedHotKey = _lastFlag != 0;

    // an excluded app (remote desktop...) is in front: every key goes through as typed
    if (excludedAppInFront()) return CallNextHookEx(_kbHook, nCode, wParam, lParam);
    // BaKey: the key of a new text shortcut is typed as is ("dd" stays "dd")
    if (_fieldMode == 2) { resetTyping(); return CallNextHookEx(_kbHook, nCode, wParam, lParam); }

    // trilingual fork: US-International dead keys (' ` ^ " ~) are composed here, so Telex sees é as a French letter
    // BaKey: press and hold a letter for its accents
    if (vAccentHold || accent::isOpen()) { int r = HandleAccentKey(k->vkCode); if (r >= 0) return 1; }
    // BaKey: text shortcuts ("tl" + Space -> "trả lời "); not while a dead key waits for its letter
    if (_dead == DA_NONE && TryExpandShortcut(k->vkCode)) { cancelModifierHotkey(); return 1; }
    ScNoteKey(k->vkCode);
    if (vFrench) { int r = HandleDeadKey(k->vkCode); if (r >= 0) return r ? 1 : CallNextHookEx(_kbHook, nCode, wParam, lParam); }
    return ProcessTypingKey() ? 1 : CallNextHookEx(_kbHook, nCode, wParam, lParam);
}

static LRESULT CALLBACK mouseHook(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN || wParam == WM_MBUTTONDOWN)) {
        if (accent::isOpen()) {   // BaKey: a click on the accent picker picks that form; elsewhere it closes the picker
            int i = accent::hitTest(((MSLLHOOKSTRUCT*)lParam)->pt);
            if (i >= 0) { PickAccent(i); CancelHold(); return 1; }
            accent::hide(); CancelHold();
        }
        if (vEmojiOpen && vEmojiWindow) {   // a click outside the picker closes it (the picker never takes the focus)
            RECT r; GetWindowRect(vEmojiWindow, &r); POINT p = ((MSLLHOOKSTRUCT*)lParam)->pt;
            if (!PtInRect(&r, p)) PostMessageW(vEmojiWindow, WM_APP + 11, 0, 0);
        }
        cancelModifierHotkey();   // Ctrl+Shift-click: the modifiers were for the click, so releasing them isn't the Ctrl+Shift hotkey
        _hotkeyVk = 0; _emojiVk = 0;   // a missed key-up (focus change, lock screen) must not swallow the next Alt+Z
        if (excludedAppInFront()) return CallNextHookEx(_mouseHook, nCode, wParam, lParam);   // an excluded app: Vikey stays out
        _autoFixUndo.active = false; LearnDrop(); TLNoteClick(); ScReset(true); FaReset();
        site::lookSoon();   // a click on another chat or tab
        if (vLanguage == 0) ResetEnglishWord(true);
        else vKeyHandleEvent(vKeyEvent::Mouse, vKeyEventState::MouseDown, 0);
    }
    return CallNextHookEx(_mouseHook, nCode, wParam, lParam);
}

static VOID CALLBACK foregroundHook(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) { _hotkeyVk = 0; _emojiVk = 0; updateOtherInputLanguage(); onForegroundChanged(); }

bool start() {
    if (_kbHook) return true;
    pData = (vKeyHookState*)vKeyInit();
    reloadSettings();
    std::vector<BYTE> data = prefs::getBinary(L"smartSwitchKey");
    initSmartSwitchKey(data.data(), (int)data.size());
    queryFrontMostApp(); _tlApp = _frontApp;
    UpdateFrontExcluded(); vAutoSwitchByTyping = AutoSwitchForApp(_frontApp);   // so the excluded-app check is right from the first key
    HINSTANCE inst = GetModuleHandleW(nullptr);
    _hookInst = inst;
    _kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, keyboardHook, inst, 0);
    _mouseHook = SetWindowsHookExW(WH_MOUSE_LL, mouseHook, inst, 0);
    _fgHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, foregroundHook, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    // focus moves (into a password field, say) are checked right away, not only on the 1 s poll
    _focusHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, nullptr, [](HWINEVENTHOOK, DWORD, HWND h, LONG obj, LONG child, DWORD, DWORD) { site::pollPassword(h, obj, child); }, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    return _kbHook != nullptr;
}
void stop() {
    flushTypingLog();
    if (_saveTimer) saveSmartSwitchKeyDataNow();
    if (_kbHook) UnhookWindowsHookEx(_kbHook); if (_mouseHook) UnhookWindowsHookEx(_mouseHook); if (_fgHook) UnhookWinEvent(_fgHook); if (_focusHook) UnhookWinEvent(_focusHook);
    _kbHook = nullptr; _mouseHook = nullptr; _fgHook = nullptr;
}
bool isRunning() { return _kbHook != nullptr; }

}} // namespace
