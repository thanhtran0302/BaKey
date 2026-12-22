#include "Sync.h"
#include "Prefs.h"
#include "Shortcuts.h"
#include <algorithm>
#include <map>
#include <vector>

namespace vikey { namespace sync {

// The settings that travel, with their type. Keep in step with the settings window; a new setting the person chooses
// goes here too. LearnWords / LearnedWords: the words BaKey learned from your corrections.
enum Kind { INT, STR };
struct Key { const wchar_t* name; Kind kind; };
static const Key KEYS[] = {
    {L"SwitchKeyStatus", INT}, {L"AutoSwitchByTyping", INT}, {L"PauseAutoAfterManual", INT}, {L"UseSmartSwitchKey", INT},
    {L"SmartSwitchPerSite", INT}, {L"SmartSwitchPerChat", INT}, {L"French", INT}, {L"TelexStyle", INT}, {L"ModernOrthography", INT}, {L"Spelling", INT},
    {L"RestoreIfInvalidWord", INT}, {L"Teencode", INT}, {L"AccentHold", INT}, {L"AccentHoldMs", INT}, {L"TextShortcutsOn", INT},
    {L"EmojiPicker", INT}, {L"EmojiHotkey", INT}, {L"EmojiSkinTone", INT}, {L"UILanguage", INT}, {L"AutoUpdate", INT},
    {L"LearnWords", INT}, {L"ExcludedApps", STR}, {L"AutoSwitchPerApp", STR}, {L"LearnedWords", STR},
};

struct Data {
    std::map<std::wstring, std::wstring> settings;   // name -> value as written in the file
    std::vector<shortcuts::Item> sc;                 // sorted by key
};

static std::function<void()> _onApplied;
void setOnApplied(std::function<void()> f) { _onApplied = std::move(f); }
static void applied() { if (_onApplied) _onApplied(); }

// ---- text ----
static std::string utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s;
}
static std::wstring wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w;
}
/// A setting's value on one line: line breaks (LearnedWords has some) written as \n, backslashes as \\.
static std::wstring escape(const std::wstring& v) {
    std::wstring o;
    for (wchar_t c : v) { if (c == L'\\') o += L"\\\\"; else if (c == L'\n') o += L"\\n"; else if (c == L'\t') o += L"\\t"; else if (c != L'\r') o += c; }
    return o;
}
static std::wstring unescape(const std::wstring& v) {
    std::wstring o;
    for (size_t i = 0; i < v.size(); i++) {
        if (v[i] == L'\\' && i + 1 < v.size()) { wchar_t n = v[++i]; o += n == L'n' ? L'\n' : n == L't' ? L'\t' : n; }
        else o += v[i];
    }
    return o;
}
static const Key* findKey(const std::wstring& name) {
    for (auto& k : KEYS) if (_wcsicmp(k.name, name.c_str()) == 0) return &k;
    return nullptr;
}

// ---- this PC ----
static Data local() {
    Data d;
    for (auto& k : KEYS) {
        if (!prefs::has(k.name)) continue;
        d.settings[k.name] = k.kind == INT ? std::to_wstring(prefs::getInt(k.name, 0)) : escape(prefs::getString(k.name, L""));
    }
    d.sc = shortcuts::all();
    return d;
}
/// Sets the file's settings here; its shortcuts replace ours (replace) or are added (merge). Returns how many changed.
static ImportResult apply(const Data& d, bool replaceShortcuts) {
    ImportResult r; r.ok = true;
    for (auto& kv : d.settings) {
        const Key* k = findKey(kv.first); if (!k) continue;
        if (k->kind == INT) {
            int v = _wtoi(kv.second.c_str());
            if (!prefs::has(k->name) || prefs::getInt(k->name, 0) != v) { prefs::setInt(k->name, v); r.settings++; }
        } else {
            std::wstring v = unescape(kv.second);
            if (!prefs::has(k->name) || prefs::getString(k->name, L"") != v) { prefs::setString(k->name, v); r.settings++; }
        }
    }
    auto mine = shortcuts::all();
    std::map<std::wstring, std::wstring> m;
    if (!replaceShortcuts) for (auto& i : mine) m[i.key] = i.text;
    for (auto& i : d.sc) { auto it = m.find(i.key); if (it == m.end() || it->second != i.text) r.shortcuts++; m[i.key] = i.text; }
    if (replaceShortcuts) for (auto& i : mine) if (!m.count(i.key)) r.shortcuts++;   // removed elsewhere
    std::vector<shortcuts::Item> items; for (auto& kv : m) items.push_back({kv.first, kv.second});
    bool same = items.size() == mine.size() && std::equal(items.begin(), items.end(), mine.begin(), [](const shortcuts::Item& a, const shortcuts::Item& b) { return a.key == b.key && a.text == b.text; });
    if (!same) shortcuts::setAll(items);
    return r;
}

// ---- the file ----
/// The part that matters (no comments): what is compared between this PC and the file.
static std::wstring body(const Data& d) {
    std::wstring s = L"[settings]\n";
    for (auto& kv : d.settings) s += kv.first + L"=" + kv.second + L"\n";
    s += L"[shortcuts]\n";
    for (auto& i : d.sc) s += i.key + L"=" + i.text + L"\n";
    return s;
}
static std::wstring hashOf(const Data& d) {
    unsigned long long h = 1469598103934665603ULL;
    for (wchar_t c : body(d)) { h ^= (unsigned long long)c; h *= 1099511628211ULL; }
    wchar_t buf[20]; swprintf_s(buf, L"%016llx", h); return buf;
}
static std::string fileText(const Data& d) {
    std::wstring s = L"# BaKey : réglages et raccourcis / settings and text shortcuts / cài đặt và gõ tắt\r\n"
                     L"# BaKey > Général > Importer… (or a sync folder: BaKey > General > Sync)\r\n";
    std::wstring b = body(d);
    for (size_t a = 0; a < b.size();) { size_t e = b.find(L'\n', a); s += b.substr(a, e - a) + L"\r\n"; a = e + 1; }
    return "\xEF\xBB\xBF" + utf8(s);
}
/// false: not a BaKey file (no [settings] or [shortcuts] section).
static bool parse(const std::string& raw, Data& d) {
    std::string s = raw.compare(0, 3, "\xEF\xBB\xBF") == 0 ? raw.substr(3) : raw;
    std::wstring w = wide(s);
    enum { NONE, SETTINGS, SHORTCUTS } sec = NONE; bool any = false;
    std::vector<shortcuts::Item> sc;
    for (size_t a = 0; a <= w.size();) {
        size_t e = w.find(L'\n', a); if (e == std::wstring::npos) e = w.size();
        std::wstring line = w.substr(a, e - a); a = e + 1;
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.empty() || line[0] == L'#' || line[0] == L';') { if (e == w.size()) break; continue; }
        if (_wcsicmp(line.c_str(), L"[settings]") == 0) { sec = SETTINGS; any = true; }
        else if (_wcsicmp(line.c_str(), L"[shortcuts]") == 0) { sec = SHORTCUTS; any = true; }
        else if (line[0] == L'[') sec = NONE;   // a section from a newer BaKey
        else {
            size_t eq = line.find(L'='); if (eq == std::wstring::npos) continue;
            std::wstring k = line.substr(0, eq), v = line.substr(eq + 1);
            while (!k.empty() && k.back() == L' ') k.pop_back();
            if (sec == SETTINGS) {
                const Key* key = findKey(k); if (!key) continue;
                if (key->kind == INT) {
                    size_t i = v.find_first_not_of(L' '); if (i == std::wstring::npos) continue;
                    v = v.substr(i); while (!v.empty() && v.back() == L' ') v.pop_back();
                    bool num = !v.empty(); for (size_t j = 0; j < v.size(); j++) if (!(iswdigit(v[j]) || (j == 0 && v[j] == L'-'))) num = false;
                    if (!num) continue;
                    v = std::to_wstring(_wtoi(v.c_str()));
                }
                d.settings[key->name] = v;
            } else if (sec == SHORTCUTS) {
                std::wstring nk = shortcuts::normalizeKey(k), nv = shortcuts::normalizeText(v);
                if (nk.empty() || nv.empty()) continue;
                auto same = std::find_if(sc.begin(), sc.end(), [&](const shortcuts::Item& i) { return i.key == nk; });
                if (same != sc.end()) same->text = nv; else sc.push_back({nk, nv});
            }
        }
        if (e == w.size()) break;
    }
    std::sort(sc.begin(), sc.end(), [](const shortcuts::Item& x, const shortcuts::Item& y) { return x.key < y.key; });
    d.sc = sc;
    return any;
}
static bool readFile(const std::wstring& path, std::string& out) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size; bool ok = GetFileSizeEx(f, &size) && size.QuadPart < 16 * 1024 * 1024;
    if (ok) {
        out.resize((size_t)size.QuadPart); DWORD got = 0;
        ok = out.empty() || (ReadFile(f, &out[0], (DWORD)out.size(), &got, nullptr) && got == out.size());
    }
    CloseHandle(f); return ok;
}
/// Written next to it, then moved over it: another PC (or the cloud drive) never reads half a file.
static bool writeFile(const std::wstring& path, const std::string& data) {
    std::wstring tmp = path + L".tmp";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0; bool ok = WriteFile(f, data.data(), (DWORD)data.size(), &put, nullptr) && put == data.size();
    CloseHandle(f);
    if (ok) ok = MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileW(tmp.c_str());
    return ok;
}

// ---- export / import ----
bool exportTo(const std::wstring& path) { return writeFile(path, fileText(local())); }

ImportResult importFrom(const std::wstring& path) {
    std::string raw; Data d;
    if (!readFile(path, raw) || !parse(raw, d)) return {};
    ImportResult r = apply(d, false);
    if (r.settings || r.shortcuts) applied();
    return r;
}

// ---- sync folder ----
static State _state = SYNC_OFF;
static SYSTEMTIME _last = {};
static FILETIME _seenWrite = {}; static ULONGLONG _seenSize = ~0ULL;   // the file as last read
static Data _file; static bool _fileOk = false;

std::wstring folder() { return prefs::getString(L"SyncFolder", L""); }
static std::wstring filePath() { std::wstring d = folder(); if (d.empty()) return L""; if (d.back() != L'\\') d += L'\\'; return d + FILE_NAME; }
State state() { return folder().empty() ? SYNC_OFF : _state; }
SYSTEMTIME lastSync() { return _last; }
static void agreed(const std::wstring& hash) { prefs::setString(L"SyncHash", hash); _state = SYNC_OK; GetLocalTime(&_last); }

static bool push(const Data& d) {
    if (!writeFile(filePath(), fileText(d))) { _state = SYNC_UNWRITABLE; return false; }
    _seenSize = ~0ULL;   // read again next time (its new date), which finds the same content
    agreed(hashOf(d)); return true;
}

/// One step; returns true when this PC's settings changed.
static bool step() {
    std::wstring dir = folder(); if (dir.empty()) { _state = SYNC_OFF; return false; }
    DWORD attr = GetFileAttributesW(dir.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) { _state = SYNC_NO_FOLDER; return false; }
    Data mine = local(); std::wstring hMine = hashOf(mine), base = prefs::getString(L"SyncHash", L"");
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(filePath().c_str(), GetFileExInfoStandard, &fa)) { push(mine); return false; }   // no file yet
    ULONGLONG size = ((ULONGLONG)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
    if (size != _seenSize || CompareFileTime(&fa.ftLastWriteTime, &_seenWrite) != 0) {
        std::string raw; Data d;
        _fileOk = readFile(filePath(), raw) && parse(raw, d);
        if (_fileOk) { _file = d; _seenSize = size; _seenWrite = fa.ftLastWriteTime; }
    }
    if (!_fileOk) { _state = SYNC_UNREADABLE; return false; }   // never written over: it may be a half-synced copy
    std::wstring hFile = hashOf(_file);
    if (hFile == hMine) { if (base != hMine || _state != SYNC_OK) agreed(hMine); return false; }
    if (hFile == base) { push(mine); return false; }   // only this PC changed
    ImportResult r = apply(_file, hMine == base);   // only the file changed: its shortcuts replace ours; both: merged
    // a setting this PC has and the file lacks (an older BaKey wrote it) stays here: the file gets it, or the two
    // would never agree
    Data now = local();
    if (hashOf(now) == hFile) agreed(hFile); else push(now);
    return r.settings || r.shortcuts;
}

void tick() { if (step()) applied(); }

Started start(const std::wstring& dir) {
    prefs::setString(L"SyncFolder", dir);
    prefs::remove(L"SyncHash");   // nothing agreed with this folder yet: a file already there is merged
    _seenSize = ~0ULL; _fileOk = false;
    bool hadFile = GetFileAttributesW(filePath().c_str()) != INVALID_FILE_ATTRIBUTES;
    bool changed = step();
    if (changed) applied();
    if (_state != SYNC_OK) return STARTED_FAILED;
    return hadFile ? STARTED_MERGED : STARTED_WROTE;
}

void stop() { prefs::remove(L"SyncFolder"); prefs::remove(L"SyncHash"); _state = SYNC_OFF; _last = {}; _fileOk = false; _seenSize = ~0ULL; }

std::wstring oneDriveFolder() {
    for (const wchar_t* v : {L"OneDrive", L"OneDriveConsumer", L"OneDriveCommercial"}) {
        wchar_t buf[MAX_PATH]; DWORD n = GetEnvironmentVariableW(v, buf, MAX_PATH);
        if (n && n < MAX_PATH && GetFileAttributesW(buf) != INVALID_FILE_ATTRIBUTES) return buf;
    }
    return L"";
}

}} // namespace
