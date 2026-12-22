// BaKey: press and hold a letter to pick an accent, like macOS. Holding a letter shows a small row of its accented
// forms (macOS's, in its order, then Vietnamese ones) near the text cursor; 1-9 and 0, arrows + Enter or a click pick one.
// The picker never takes the focus: Core.cpp's keyboard hook routes the keys to it while it is open.
#pragma once
#include <windows.h>
#include <string>

namespace vikey { namespace accent {

/// The accented forms of a letter, in the picker's order ("" when the letter has none). Uppercase for an uppercase letter.
std::wstring candidates(wchar_t letter);
/// Shows the picker for these candidates next to the text cursor of the app in front (at once, or within 250 ms when the
/// app has to be asked where its cursor is).
void show(HINSTANCE inst, const std::wstring& candidates);
void hide();
bool isOpen();
/// The highlighted candidate (-1: none), moved by the arrows.
int selected();
void select(int index);
/// The candidate under this screen point, or -1 (a click on the picker).
int hitTest(POINT screen);
const std::wstring& shown();
/// Screenshots: the picker window, and its theme forced (0 light, 1 dark, -1 the system's).
HWND window();
void setThemeOverride(int theme);

}} // namespace
