// Settings in HKCU\Software\BaKey (copied once from HKCU\Software\Vikey, the name before the rename), same key names as the macOS app's UserDefaults.
#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace vikey { namespace prefs {

int getInt(const wchar_t* key, int fallback);
bool has(const wchar_t* key);
void setInt(const wchar_t* key, int value);
std::vector<BYTE> getBinary(const wchar_t* key);
void setBinary(const wchar_t* key, const BYTE* data, DWORD size);
std::wstring getString(const wchar_t* key, const std::wstring& fallback);
void setString(const wchar_t* key, const std::wstring& value);
void remove(const wchar_t* key);
/// "Software\\BaKey", under HKEY_CURRENT_USER.
const wchar_t* rootKey();
/// Tests only (Tests/sync_test.cpp): another key instead, to play two PCs without touching the real settings.
void useRootForTests(const wchar_t* root);

/// %LOCALAPPDATA%\BaKey, created if needed.
std::wstring appDataDir();

/// Run at login via HKCU\...\Run.
bool launchAtLogin();
void setLaunchAtLogin(bool on);

/// BaKey's own builds from before the rename (1.0.x) were Vikey.exe in %LOCALAPPDATA%\Programs\Vikey, installed under
/// upstream Vikey's AppId but listed as "BaKey" in Installed apps, and started at sign-in by the Run value "Vikey". The
/// new installer has its own AppId and folder, so updating left that copy in place: it kept starting with Windows.
/// The old copy's folder (InstallLocation, no trailing backslash), or empty when there is none.
std::wstring oldBuildFolder();
/// Removes that old copy like its uninstaller would (folder, uninstall entry, Run "Vikey"), without running the
/// uninstaller: it would also delete the Start menu "BaKey" shortcut, which is now the new BaKey's. Our sign-in
/// entry takes over if the old one was the only one. Call once the old copy is closed; a file still locked is retried
/// at the next launch.
void retireOldBuild();

/// Settings from an OpenKey install (HKCU\SOFTWARE\TuyenMai\OpenKey), copied once.
void migrateFromOpenKey();

}} // namespace
