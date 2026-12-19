#include "Prefs.h"
#include <shlobj.h>
#include <mutex>

namespace vikey { namespace prefs {

static const wchar_t* ROOT = L"Software\\BaKey";
static bool _testRoot = false;
static const wchar_t* OLD_ROOT = L"Software\\Vikey";   // before the rename (and the upstream Vikey app's own key)
static const wchar_t* RUN_KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* RUN_VALUE = L"BaKey";
static const wchar_t* OLD_RUN_VALUE = L"Vikey";

const wchar_t* rootKey() { return ROOT; }
void useRootForTests(const wchar_t* root) { ROOT = root; _testRoot = true; }

static std::wstring folderOf(const std::wstring& path) { size_t at = path.find_last_of(L"\\/"); return at == std::wstring::npos ? L"" : path.substr(0, at); }

/// BaKey used to be built as Vikey.exe with its settings in HKCU\Software\Vikey. The first time BaKey's own key is
/// needed and doesn't exist yet, the old one is copied (not moved: an upstream Vikey may still use it). "Open at sign-in"
/// follows when the old Run entry was ours: it points to a Vikey.exe that is gone, or one next to this BaKey.exe.
static void migrateFromVikey() {
    if (_testRoot) return;
    HKEY h;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, ROOT, 0, KEY_READ, &h) == ERROR_SUCCESS) { RegCloseKey(h); return; }
    HKEY old; if (RegOpenKeyExW(HKEY_CURRENT_USER, OLD_ROOT, 0, KEY_READ, &old) != ERROR_SUCCESS) return;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, ROOT, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, nullptr, &h, nullptr) == ERROR_SUCCESS) {
        RegCopyTreeW(old, nullptr, h); RegCloseKey(h);
    }
    RegCloseKey(old);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_READ | KEY_WRITE, &h) != ERROR_SUCCESS) return;
    wchar_t cmd[MAX_PATH + 8] = {0}; DWORD size = sizeof(cmd) - sizeof(wchar_t), type = 0;
    if (RegQueryValueExW(h, OLD_RUN_VALUE, nullptr, &type, (LPBYTE)cmd, &size) == ERROR_SUCCESS && type == REG_SZ) {
        std::wstring oldExe = cmd; if (!oldExe.empty() && oldExe[0] == L'"') oldExe = oldExe.substr(1, oldExe.find(L'"', 1) - 1);
        wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
        bool ours = GetFileAttributesW(oldExe.c_str()) == INVALID_FILE_ATTRIBUTES || _wcsicmp(folderOf(oldExe).c_str(), folderOf(exe).c_str()) == 0;
        if (ours) {
            std::wstring now = L"\"" + std::wstring(exe) + L"\"";
            RegSetValueExW(h, RUN_VALUE, 0, REG_SZ, (const BYTE*)now.c_str(), (DWORD)((now.size() + 1) * sizeof(wchar_t)));
            RegDeleteValueW(h, OLD_RUN_VALUE);
        }
    }
    RegCloseKey(h);
}

static HKEY open(REGSAM access) {
    static std::once_flag once; std::call_once(once, migrateFromVikey);
    HKEY h = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, ROOT, 0, nullptr, REG_OPTION_NON_VOLATILE, access, nullptr, &h, nullptr) != ERROR_SUCCESS) return nullptr;
    return h;
}

bool has(const wchar_t* key) {
    HKEY h = open(KEY_READ); if (!h) return false;
    DWORD type = 0, size = 0;
    bool ok = RegQueryValueExW(h, key, nullptr, &type, nullptr, &size) == ERROR_SUCCESS;
    RegCloseKey(h); return ok;
}

int getInt(const wchar_t* key, int fallback) {
    HKEY h = open(KEY_READ); if (!h) return fallback;
    DWORD v = 0, size = sizeof(v), type = 0;
    int r = fallback;
    if (RegQueryValueExW(h, key, nullptr, &type, (LPBYTE)&v, &size) == ERROR_SUCCESS && type == REG_DWORD) r = (int)v;
    RegCloseKey(h); return r;
}

void setInt(const wchar_t* key, int value) {
    HKEY h = open(KEY_WRITE); if (!h) return;
    DWORD v = (DWORD)value;
    RegSetValueExW(h, key, 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
    RegCloseKey(h);
}

std::vector<BYTE> getBinary(const wchar_t* key) {
    std::vector<BYTE> out;
    HKEY h = open(KEY_READ); if (!h) return out;
    DWORD size = 0, type = 0;
    if (RegQueryValueExW(h, key, nullptr, &type, nullptr, &size) == ERROR_SUCCESS && size > 0) {
        out.resize(size);
        if (RegQueryValueExW(h, key, nullptr, &type, out.data(), &size) != ERROR_SUCCESS) out.clear();
    }
    RegCloseKey(h); return out;
}

void setBinary(const wchar_t* key, const BYTE* data, DWORD size) {
    HKEY h = open(KEY_WRITE); if (!h) return;
    RegSetValueExW(h, key, 0, REG_BINARY, data, size);
    RegCloseKey(h);
}

std::wstring getString(const wchar_t* key, const std::wstring& fallback) {
    HKEY h = open(KEY_READ); if (!h) return fallback;
    DWORD size = 0, type = 0;
    std::wstring r = fallback;
    // size first, like getBinary: a fixed 1024-character buffer gave ERROR_MORE_DATA (so the fallback) for long values (EmojiUsage)
    if (RegQueryValueExW(h, key, nullptr, &type, nullptr, &size) == ERROR_SUCCESS && type == REG_SZ) {
        std::vector<wchar_t> buf(size / sizeof(wchar_t) + 1, 0);   // +1: a terminator even if the stored value has none
        if (RegQueryValueExW(h, key, nullptr, &type, (LPBYTE)buf.data(), &size) == ERROR_SUCCESS && type == REG_SZ) r = buf.data();
    }
    RegCloseKey(h); return r;
}

void setString(const wchar_t* key, const std::wstring& value) {
    HKEY h = open(KEY_WRITE); if (!h) return;
    RegSetValueExW(h, key, 0, REG_SZ, (const BYTE*)value.c_str(), (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(h);
}

void remove(const wchar_t* key) {
    HKEY h = open(KEY_WRITE); if (!h) return;
    RegDeleteValueW(h, key); RegCloseKey(h);
}

std::wstring appDataDir() {
    wchar_t path[MAX_PATH] = {0};
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path);
    std::wstring dir = std::wstring(path) + L"\\BaKey";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

bool launchAtLogin() {
    HKEY h; if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_READ, &h) != ERROR_SUCCESS) return false;
    DWORD size = 0; bool ok = RegQueryValueExW(h, RUN_VALUE, nullptr, nullptr, nullptr, &size) == ERROR_SUCCESS;
    RegCloseKey(h); return ok;
}

void setLaunchAtLogin(bool on) {
    HKEY h; if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_WRITE, &h) != ERROR_SUCCESS) return;
    if (on) {
        wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring cmd = L"\"" + std::wstring(exe) + L"\"";
        RegSetValueExW(h, RUN_VALUE, 0, REG_SZ, (const BYTE*)cmd.c_str(), (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
    } else RegDeleteValueW(h, RUN_VALUE);
    RegCloseKey(h);
}

static const wchar_t* OLD_UNINSTALL_KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{7E2B5C1A-9D3F-4C7B-8E61-VIKEY0000001}_is1";

static std::wstring regString(HKEY h, const wchar_t* name) {
    wchar_t buf[MAX_PATH + 64] = {0}; DWORD size = sizeof(buf) - sizeof(wchar_t), type = 0;
    if (RegQueryValueExW(h, name, nullptr, &type, (LPBYTE)buf, &size) != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) return L"";
    return buf;
}

std::wstring oldBuildFolder() {
    HKEY h; if (RegOpenKeyExW(HKEY_CURRENT_USER, OLD_UNINSTALL_KEY, 0, KEY_READ, &h) != ERROR_SUCCESS) return L"";
    // upstream Vikey uses the same AppId but is listed as "Vikey": only ours is touched
    std::wstring name = regString(h, L"DisplayName"), dir = regString(h, L"InstallLocation");
    RegCloseKey(h);
    if (name.rfind(L"BaKey", 0) != 0 || dir.empty()) return L"";
    while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/')) dir.pop_back();
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (_wcsicmp(dir.c_str(), folderOf(exe).c_str()) == 0) return L"";   // never our own folder
    return dir;
}

void retireOldBuild() {
    std::wstring dir = oldBuildFolder(); if (dir.empty()) return;
    std::wstring oldExe = dir + L"\\Vikey.exe";
    HKEY run;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_READ | KEY_WRITE, &run) == ERROR_SUCCESS) {
        std::wstring cmd = regString(run, OLD_RUN_VALUE);
        if (!cmd.empty() && cmd[0] == L'"') cmd = cmd.substr(1, cmd.find(L'"', 1) - 1);
        if (!cmd.empty() && _wcsicmp(cmd.c_str(), oldExe.c_str()) == 0) {
            RegDeleteValueW(run, OLD_RUN_VALUE);
            RegCloseKey(run); run = nullptr;
            if (!launchAtLogin()) setLaunchAtLogin(true);   // it started at sign-in: BaKey does now
        }
        if (run) RegCloseKey(run);
    }
    WIN32_FIND_DATAW fd; HANDLE f = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (f != INVALID_HANDLE_VALUE) {
        do {   // only what its installer put there: the app and Inno's unins000.exe/.dat/.msg
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (_wcsicmp(fd.cFileName, L"Vikey.exe") == 0 || _wcsnicmp(fd.cFileName, L"unins", 5) == 0) DeleteFileW((dir + L"\\" + fd.cFileName).c_str());
        } while (FindNextFileW(f, &fd));
        FindClose(f);
    }
    if (GetFileAttributesW(oldExe.c_str()) != INVALID_FILE_ATTRIBUTES) return;   // still locked: the uninstall entry stays, next launch tries again
    RemoveDirectoryW(dir.c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER, OLD_UNINSTALL_KEY);
}

/// OpenKey's input type 2 / 3 were Simple Telex 1 / 2 (D56; VNI, 1, isn't in Vikey or BaKey). Its own one-time step, so people
/// who moved from OpenKey before Vikey had the setting get it too; a style already chosen in Vikey stays.
static void telexStyleFromOpenKey() {
    if (has(L"MigratedTelexStyle")) return;
    if (has(L"TelexStyle")) { setInt(L"MigratedTelexStyle", 1); return; }
    // done only once OpenKey's setting was read: if it can't be read now, the next start tries again
    HKEY h; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\TuyenMai\\OpenKey", 0, KEY_READ, &h) != ERROR_SUCCESS) return;
    DWORD v = 0, size = sizeof(v), type = 0;
    if (RegQueryValueExW(h, L"vInputType", nullptr, &type, (LPBYTE)&v, &size) == ERROR_SUCCESS && type == REG_DWORD) {
        if (v == 2 || v == 3) setInt(L"TelexStyle", (int)v - 1);
        setInt(L"MigratedTelexStyle", 1);
    }
    RegCloseKey(h);
}

/// An emoji hotkey saved before the recorder's rules (no Ctrl/Alt/Win, e.g. Shift+E, or the switch hotkey's keys) would
/// eat typing or the switch: cleared, so the settings ask for a new one (Mac: Migration.clearInvalidEmojiHotkey).
static void clearInvalidEmojiHotkey() {
    int k = getInt(L"EmojiHotkey", 0); if (k == 0) return;
    int sw = getInt(L"SwitchKeyStatus", 0); if (!sw) sw = 0x7A000206;
    if ((k & 0x700) == 0 || (k & 0xFFF) == (sw & 0xFFF)) setInt(L"EmojiHotkey", 0);
}

void migrateFromOpenKey() {
    clearInvalidEmojiHotkey();
    telexStyleFromOpenKey();
    if (has(L"MigratedFromOpenKey")) return;
    setInt(L"MigratedFromOpenKey", 1);
    HKEY h; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\TuyenMai\\OpenKey", 0, KEY_READ, &h) != ERROR_SUCCESS) return;
    struct { const wchar_t* from; const wchar_t* to; } map[] = {
        {L"vLanguage", L"InputMethod"}, {L"vCheckSpelling", L"Spelling"}, {L"vRestoreIfWrongSpelling", L"RestoreIfInvalidWord"},
        {L"vUseModernOrthography", L"ModernOrthography"}, {L"vUseSmartSwitchKey", L"UseSmartSwitchKey"}, {L"vSwitchKeyStatus", L"SwitchKeyStatus"},
    };
    for (auto& m : map) {
        DWORD v = 0, size = sizeof(v), type = 0;
        if (RegQueryValueExW(h, m.from, nullptr, &type, (LPBYTE)&v, &size) == ERROR_SUCCESS && type == REG_DWORD && !has(m.to)) setInt(m.to, (int)v);
    }
    DWORD size = 0, type = 0;
    if (RegQueryValueExW(h, L"smartSwitchKey", nullptr, &type, nullptr, &size) == ERROR_SUCCESS && size > 0 && !has(L"smartSwitchKey")) {
        std::vector<BYTE> d(size);
        if (RegQueryValueExW(h, L"smartSwitchKey", nullptr, &type, d.data(), &size) == ERROR_SUCCESS) setBinary(L"smartSwitchKey", d.data(), size);
    }
    RegCloseKey(h);
}

}} // namespace
