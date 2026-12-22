// BaKey: where the text cursor of the app in front is on screen, for popups that open next to it (AccentPicker.cpp).
#pragma once
#include <windows.h>

namespace vikey { namespace caret {

/// How a position was found, most precise first. FIELD is the text field's start, WINDOW a spot low in the window in
/// front (where chats have their text field): both when the app does not say where its cursor is.
enum Source { NONE, CLASSIC, ACCESSIBLE, UIA_TEXT, FIELD, WINDOW };
struct Place { RECT rect = {}; Source source = NONE; };

/// The Win32 caret (classic text fields). Instant, never blocks: safe on the keyboard hook's thread.
bool win32(Place& out);
/// The spot low in the window in front, or the mouse pointer when there is no window. Instant too.
Place windowPlace();
/// Asks the app in front through MSAA and UI Automation (browsers, WhatsApp and other web apps, Office, new Windows
/// apps). It can block for seconds on a busy app: never call it on the keyboard hook's thread. The thread needs COM.
/// `early` gets the MSAA answer as soon as it is known, before the slower UI Automation check.
Place ask(void (*early)(const Place&, void*) = nullptr, void* context = nullptr);

}} // namespace
