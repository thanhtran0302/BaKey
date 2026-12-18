// The interface language of BaKey's menus and windows: Vietnamese, English or French.
// "UILanguage" pref: 0 = same as Windows (default), 1 = Tiếng Việt, 2 = English, 3 = Français.
// This is only the language of the app's own text; the typing language (Vietnamese / English-French) is core::language().
#pragma once
#include <string>
#include <initializer_list>

namespace vikey { namespace i18n {

enum Lang { VI = 0, EN = 1, FR = 2 };

int setting();                 // the pref: 0 auto, 1 vi, 2 en, 3 fr
void setSetting(int value);    // saves the pref (the caller rebuilds its windows)
Lang lang();                   // the language in use
void overrideLang(int lang);   // screenshots: use this language without touching the pref (-1 = off)

/// The text for a key in the current language; the key itself when it is missing (shows up in screenshots).
const wchar_t* t(const char* key);
/// t(key) with {0}, {1}… replaced by the arguments.
std::wstring f(const char* key, std::initializer_list<std::wstring> args);

/// The app's display name in every window, menu and dialog.
const wchar_t* appName();

}} // namespace
