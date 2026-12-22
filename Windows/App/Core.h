// The keyboard core on Windows: the low-level keyboard/mouse hooks that feed the Telex engine,
// smart switch per app/website, auto switch by typing, and the typing log. A port of
// App/Core/VikeyCore.mm (macOS) with the same behavior, decision for decision.
#pragma once
#include <windows.h>
#include <string>
#include <functional>

namespace vikey { namespace core {

bool start();                       // install hooks (needs a message loop on the calling thread)
void stop();
bool isRunning();
int language();                     // 0 English, 1 Vietnamese
void setLanguageByUser(int lang);   // from the tray menu / settings window
void setLanguageQuiet(int lang);    // tests: set the language without the 5 s pause or a log entry
void reloadSettings();              // after a setting changed in the registry
void onForegroundChanged();         // called by the foreground WinEvent hook
/// Per-site and per-chat memory: the tab's site and the open chat of the window in front (Site.h).
void onPlaceChanged(const std::wstring& host, const std::wstring& chat, const std::wstring& chatName);
std::wstring frontChatName();       // the chat whose language is remembered, or empty (the tray menu)
std::wstring frontAppName();

// The app in front, for the tray menu (MenuBarContent.swift): excluded apps (ExcludedApps.h) and auto switch per app.
bool frontAppExcluded();
bool excludedAppInFront();          // frontAppExcluded(), unless one of Vikey's own windows is in front (the Guide's practice)
bool autoSwitchForFrontApp();          // its own choice, else "AutoSwitchByTyping"
void setAutoSwitchForFrontApp(bool on);
std::wstring frontAppDisplayName();    // "Google Chrome" (the exe's description), else the exe name

/// Called on the UI thread whenever the language changes (menu icon, settings window).
void setLanguageObserver(std::function<void(int)> f);

// Emoji picker (Settings.cpp): called on the hook thread when its hotkey is pressed (EmojiPicker / EmojiHotkey prefs).
void setEmojiHotkeyHandler(std::function<void()> f);
/// While open, key downs go to the picker window as WM_APP+10 (wParam = VK, lParam = modifier flags: 1 Shift,
/// 2 Ctrl, 4 Alt, 8 Win, 16 Caps Lock); Windows' shortcuts (Alt+Tab, Win+D) or a click outside it post WM_APP+11
/// (close) and go on as usual, media keys just go on. The app in front keeps its cursor.
void setEmojiPickerOpen(bool open, HWND picker);
/// Forget the word being typed (the cursor moved to another field without a click).
void resetTyping();
/// BaKey's own text fields on the shortcuts page: 0 as usual, 1 no text shortcut expands (the text of a new shortcut),
/// 2 keys go through as typed, no Telex either (the shortcut's key: "dd" must stay "dd").
void setFieldMode(int mode);
/// Types text into the focused app (KEYEVENTF_UNICODE; surrogate pairs for astral emoji).
void insertText(const std::wstring& text);

// Typing log
std::wstring typingLogPath();
void flushTypingLog();
void clearTypingLog();

}} // namespace
