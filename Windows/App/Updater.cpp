#include "Updater.h"
#include "I18n.h"
#include "Prefs.h"
#include "resource.h"
#include <winhttp.h>
#include <shellapi.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <fstream>
#include <ctime>
extern "C" {
#include "third_party/tweetnacl.h"
void randombytes(unsigned char* b, unsigned long long n) { for (unsigned long long i = 0; i < n; i++) b[i] = 0; }   // never used: we only verify
}
#pragma comment(lib, "winhttp.lib")

namespace vikey { namespace updater {

#ifndef VIKEY_VERSION
#define VIKEY_VERSION "0.0.0"
#endif
#if defined(_M_ARM64)
static const wchar_t* ARCH = L"arm64";
#else
static const wchar_t* ARCH = L"x64";
#endif
// BaKey's releases on GitHub: the newest one, with an installer per architecture (BaKey-<version>-<arch>-Setup.exe),
// published by the "Publier BaKey" workflow (.github/workflows/bakey-release.yml).
static const wchar_t* DEFAULT_FEED = L"https://api.github.com/repos/thanhtran0302/BaKey/releases/latest";

struct Release { std::wstring version, url, notes; unsigned long long length = 0; };
static HWND _owner;
static std::atomic<bool> _busy{false};
static bool _manual = false;
static Release _found;                 // the newer release the last check found
static std::wstring _pendingPath;      // a downloaded + verified installer
static std::wstring _lastError;

// ---- helpers -------------------------------------------------------------------------------------
static std::string narrow(const std::wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
static std::wstring widen(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n); return w; }
/// "1.0.14" vs "1.0.9": numeric per part
static int compareVersions(const std::wstring& a, const std::wstring& b) {
    size_t i = 0, j = 0;
    while (i < a.size() || j < b.size()) {
        long x = 0, y = 0;
        while (i < a.size() && a[i] != L'.') { if (iswdigit(a[i])) x = x * 10 + (a[i] - L'0'); i++; }
        while (j < b.size() && b[j] != L'.') { if (iswdigit(b[j])) y = y * 10 + (b[j] - L'0'); j++; }
        if (x != y) return x < y ? -1 : 1;
        if (i < a.size()) i++; if (j < b.size()) j++;
    }
    return 0;
}
static std::wstring attr(const std::string& tag, const char* name) {
    std::string k = std::string(name) + "=\""; size_t p = tag.find(k); if (p == std::string::npos) return L"";
    p += k.size(); size_t e = tag.find('"', p); return widen(tag.substr(p, e - p));
}
static std::string element(const std::string& xml, const char* name) {
    std::string open = "<" + std::string(name) + ">", close = "</" + std::string(name) + ">";
    size_t p = xml.find(open); if (p == std::string::npos) return ""; p += open.size(); size_t e = xml.find(close, p); return e == std::string::npos ? "" : xml.substr(p, e - p);
}
static std::wstring stripHtml(const std::string& html) {
    std::string s = html; size_t p;
    if ((p = s.find("<![CDATA[")) != std::string::npos) { s = s.substr(p + 9); if ((p = s.find("]]>")) != std::string::npos) s = s.substr(0, p); }
    std::string out; bool in = false;
    for (size_t i = 0; i < s.size(); i++) { char c = s[i]; if (c == '<') { in = true; if (s.compare(i, 4, "<li>") == 0) out += "\n• "; continue; } if (c == '>') { in = false; continue; } if (!in && c != '\n' && c != '\r') out += c; }
    std::wstring w = widen(out); while (!w.empty() && iswspace(w.front())) w.erase(0, 1); while (!w.empty() && iswspace(w.back())) w.pop_back(); return w;
}

// ---- HTTP (WinHTTP) ------------------------------------------------------------------------------
static bool httpGet(const std::wstring& url, std::vector<unsigned char>& out, unsigned long long maxBytes = 200ull << 20, DWORD* statusOut = nullptr) {
    out.clear();
    URL_COMPONENTS uc = {sizeof(uc)}; wchar_t host[256], path[2048]; uc.lpszHostName = host; uc.dwHostNameLength = 256; uc.lpszUrlPath = path; uc.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) return false;
    HINTERNET s = WinHttpOpen(L"BaKey/" VIKEY_W(VIKEY_VERSION), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return false;
    bool ok = false;
    HINTERNET c = WinHttpConnect(s, host, uc.nPort, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    if (r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
        DWORD status = 0, sl = sizeof(status);
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sl, WINHTTP_NO_HEADER_INDEX);
        if (statusOut) *statusOut = status;
        if (status == 200) {
            ok = true; DWORD avail = 0;
            while (WinHttpQueryDataAvailable(r, &avail) && avail) {
                size_t at = out.size(); out.resize(at + avail); DWORD got = 0;
                if (!WinHttpReadData(r, out.data() + at, avail, &got)) { ok = false; break; }
                out.resize(at + got); if (out.size() > maxBytes) { ok = false; break; }
            }
        }
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); WinHttpCloseHandle(s);
    return ok;
}

// ---- feed: GitHub's "latest release" JSON ------------------------------------------------------
static std::wstring feedUrl() { std::wstring u = prefs::getString(L"UpdateFeedURL", L""); return u.empty() ? DEFAULT_FEED : u; }
/// The JSON string that follows `"key":` from `from` on (escapes decoded); npos-safe.
static std::string jsonString(const std::string& j, const char* key, size_t from = 0) {
    std::string k = std::string("\"") + key + "\":"; size_t p = j.find(k, from); if (p == std::string::npos) return "";
    p += k.size(); while (p < j.size() && j[p] == ' ') p++;
    if (p >= j.size() || j[p] != '"') return "";
    std::string out; size_t e = p + 1;
    for (; e < j.size() && j[e] != '"'; e++) {
        if (j[e] != '\\' || e + 1 >= j.size()) { out += j[e]; continue; }
        char c = j[++e];
        if (c == 'n') out += '\n'; else if (c == 'r') {} else if (c == 't') out += ' ';
        else if (c == 'u' && e + 4 < j.size()) { unsigned v = (unsigned)strtoul(j.substr(e + 1, 4).c_str(), nullptr, 16); e += 4;
            if (v < 0x80) out += (char)v; else if (v < 0x800) { out += (char)(0xC0 | (v >> 6)); out += (char)(0x80 | (v & 0x3F)); }
            else { out += (char)(0xE0 | (v >> 12)); out += (char)(0x80 | ((v >> 6) & 0x3F)); out += (char)(0x80 | (v & 0x3F)); } }
        else out += c;
    }
    return out;
}
/// The release's version (tag "v1.2.0" → "1.2.0") and this architecture's installer; false when it has none.
static bool releaseFromJson(const std::string& j, Release& r) {
    std::string tag = jsonString(j, "tag_name"); if (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V')) tag.erase(0, 1);
    if (tag.empty()) return false;
    r.version = widen(tag);
    std::wstring notes = widen(jsonString(j, "body")); if (notes.size() > 700) notes = notes.substr(0, 700) + L"…";
    r.notes = notes;
    std::string want = "BaKey-" + tag + "-" + narrow(ARCH) + "-Setup.exe";
    size_t at = std::string::npos;   // the asset whose name is exactly the installer's
    for (size_t p = j.find("\"name\":"); p != std::string::npos; p = j.find("\"name\":", p + 1))
        if (jsonString(j, "name", p) == want) { at = p; break; }
    if (at == std::string::npos) return false;
    size_t sz = j.find("\"size\":", at); if (sz != std::string::npos) r.length = _strtoui64(j.c_str() + sz + 7, nullptr, 10);
    std::string url = jsonString(j, "browser_download_url", at);
    // only from GitHub, over HTTPS
    if (url.rfind("https://github.com/thanhtran0302/BaKey/releases/download/", 0) != 0) return false;
    r.url = widen(url);
    return true;
}
static std::wstring updatesDir() { std::wstring d = prefs::appDataDir() + L"\\updates"; CreateDirectoryW(d.c_str(), nullptr); return d; }
static std::wstring installerPath(const Release& r) { return updatesDir() + L"\\BaKey-" + r.version + L"-" + ARCH + L"-Setup.exe"; }
static void rememberPending(const std::wstring& path, const std::wstring& version) { prefs::setString(L"PendingUpdatePath", path.c_str()); prefs::setString(L"PendingUpdateVersion", version.c_str()); _pendingPath = path; }
static void forgetPending() { prefs::remove(L"PendingUpdatePath"); prefs::remove(L"PendingUpdateVersion"); _pendingPath.clear(); }

/// Downloads and verifies the installer; keeps it for the install.
static bool download(const Release& r) {
    std::wstring path = installerPath(r);
    std::vector<unsigned char> file;
    if (!httpGet(r.url, file)) { _lastError = i18n::t("upd.dl_fail"); return false; }
    if (r.length && file.size() != r.length) { _lastError = i18n::t("upd.size"); return false; }
    if (file.size() < 2 || file[0] != 'M' || file[1] != 'Z') { _lastError = i18n::t("upd.sig"); return false; }   // a Windows program, not an error page
    std::ofstream f(path, std::ios::binary); f.write((const char*)file.data(), file.size()); f.close();
    if (!f) { _lastError = i18n::t("upd.write"); return false; }
    rememberPending(path, r.version);
    return true;
}
static bool runInstaller(const std::wstring& path, bool silent) {
    std::wstring args = std::wstring(silent ? L"/VERYSILENT" : L"/SILENT") + L" /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS /RELAUNCH=1";
    HINSTANCE h = ShellExecuteW(nullptr, L"open", path.c_str(), args.c_str(), nullptr, silent ? SW_HIDE : SW_SHOW);
    return (INT_PTR)h > 32;
}

// ---- checks ---------------------------------------------------------------------------------------
static void checkThread(bool manual) {
    std::vector<unsigned char> json; Event ev = EvFailed; DWORD status = 0;
    if (httpGet(feedUrl(), json, 4 << 20, &status) || status == 404) {   // 404: nothing published yet
        Release r; std::string s(json.begin(), json.end());
        prefs::setInt(L"LastUpdateCheck", (int)time(nullptr));
        if (status == 404 || !releaseFromJson(s, r) || compareVersions(r.version, widen(VIKEY_VERSION)) <= 0) ev = EvUpToDate;
        else {
            _found = r;
            if (manual) ev = EvAvailable;                      // ask first
            else ev = download(r) ? EvDownloaded : EvFailed;   // automatic: fetch now, install at quit
        }
    } else _lastError = i18n::t("upd.check_fail");
    _manual = manual; _busy = false;
    PostMessageW(_owner, WM_UPDATER, ev, 0);
}
static void check(bool manual) {
    if (_busy.exchange(true)) return;
    std::thread(checkThread, manual).detach();
}
void onEvent(WPARAM ev) {
    if (!_manual) return;   // automatic checks stay silent
    std::wstring cur = widen(VIKEY_VERSION);
    switch (ev) {
    case EvUpToDate: MessageBoxW(nullptr, i18n::f("upd.latest", {cur}).c_str(), i18n::appName(), MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND); break;
    case EvFailed: MessageBoxW(nullptr, _lastError.c_str(), i18n::appName(), MB_OK | MB_ICONWARNING | MB_SETFOREGROUND); break;
    case EvAvailable: {
        std::wstring head = i18n::f("upd.found", {_found.version}), body = i18n::f("upd.current", {cur});
        if (!_found.notes.empty()) body += L"\n\n" + _found.notes;
        body += L"\n\n" + std::wstring(i18n::t("upd.will"));
        TASKDIALOG_BUTTON btns[] = {{IDYES, i18n::t("upd.install")}, {IDNO, i18n::t("upd.later")}};
        TASKDIALOGCONFIG cfg = {sizeof(cfg)}; cfg.hInstance = GetModuleHandleW(nullptr); cfg.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        cfg.pszWindowTitle = i18n::appName(); cfg.pszMainIcon = MAKEINTRESOURCEW(IDI_APP); cfg.pszMainInstruction = head.c_str(); cfg.pszContent = body.c_str();
        cfg.pButtons = btns; cfg.cButtons = 2; cfg.nDefaultButton = IDYES;
        int pressed = 0; TaskDialogIndirect(&cfg, &pressed, nullptr, nullptr);
        if (pressed != IDYES) break;
        _busy = true;
        std::thread([] { bool ok = download(_found); _busy = false; _manual = true; PostMessageW(_owner, WM_UPDATER, ok ? EvDownloaded : EvFailed, 0); }).detach();
        break; }
    case EvDownloaded:
        if (runInstaller(_pendingPath, false)) { forgetPending(); PostMessageW(_owner, WM_CLOSE, 0, 0); }
        else MessageBoxW(nullptr, i18n::t("upd.run_fail"), i18n::appName(), MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
        break;
    }
}

static const UINT_PTR TIMER_UPDATE = 0x7001;
static void CALLBACK timerProc(HWND, UINT, UINT_PTR, DWORD) {
    if (!prefs::getInt(L"AutoUpdate", 1)) return;
    int last = prefs::getInt(L"LastUpdateCheck", 0);
    if (time(nullptr) - last >= 24 * 3600) check(false);
}
void start(HWND owner) {
    _owner = owner;
    _pendingPath = prefs::getString(L"PendingUpdatePath", L"");
    if (!_pendingPath.empty() && GetFileAttributesW(_pendingPath.c_str()) == INVALID_FILE_ATTRIBUTES) forgetPending();
    SetTimer(owner, TIMER_UPDATE, 60 * 60 * 1000, timerProc);                  // hourly: is a daily check due?
    std::thread([] { Sleep(20000); if (prefs::getInt(L"AutoUpdate", 1) && time(nullptr) - prefs::getInt(L"LastUpdateCheck", 0) >= 24 * 3600) check(false); }).detach();
}
void checkNow(HWND owner) { _owner = owner; check(true); }
bool installPendingAndQuit() {
    if (_pendingPath.empty()) return false;
    std::wstring v = prefs::getString(L"PendingUpdateVersion", L"");
    if (compareVersions(v, widen(VIKEY_VERSION)) <= 0) { DeleteFileW(_pendingPath.c_str()); forgetPending(); return false; }
    bool ok = runInstaller(_pendingPath, true);
    forgetPending();
    return ok;
}
bool installPendingAtLaunch() {
    std::wstring p = prefs::getString(L"PendingUpdatePath", L""), v = prefs::getString(L"PendingUpdateVersion", L"");
    if (p.empty()) return false;
    if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES || compareVersions(v, widen(VIKEY_VERSION)) <= 0) { DeleteFileW(p.c_str()); forgetPending(); return false; }
    forgetPending();
    return runInstaller(p, true);
}

}}
