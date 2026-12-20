// BaKey's windows: main window, onboarding, About, Acknowledgements, typing log (Settings.cpp).
#pragma once
#include <windows.h>
#include <string>
namespace vikey { namespace ui {
void showSettings(HINSTANCE inst, bool firstRun);   // firstRun shows the onboarding instead
void showOnboarding(HINSTANCE inst);
void showAbout(HINSTANCE inst);
void showAcknowledgements(HINSTANCE inst);
void showTypingLog(HINSTANCE inst);
void languageChanged(int lang);                     // the typing mode changed (Vietnamese / English-French)
void uiLanguageChanged();                           // the interface language changed (I18n.h)
/// Hidden --ui-shots=<folder>: every window in every interface language (and dark) as PNGs, then returns.
bool handleKey(const MSG& m);                       // Tab, Ctrl+Tab and Esc in BaKey's windows: true when handled
void captureShots(HINSTANCE inst, const std::wstring& dir);
}}
