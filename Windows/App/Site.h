// Per-website and per-chat memory: the host of the active tab of the browser in front and the chat open in a messaging
// app, read through UI Automation.
#pragma once
#include <windows.h>
#include <string>
namespace vikey { namespace site {
bool isBrowser(const std::wstring& exe);
/// Posted to the owner window every second with the place in front; no parameters: read it with lastPlace().
const UINT WM_SITE = WM_APP + 6;
/// Where the person types, as last read by the site thread, and the window it was read from: the read can take seconds,
/// so the receiver drops it when another window is in front by now.
struct Place {
    HWND window = nullptr;
    std::wstring host;       // the active tab's site (empty: not a browser, or no URL)
    std::wstring chat;       // what tells the open chat from the others (empty: not a messaging app, or none open)
    std::wstring chatName;   // the same, for the tray menu; never stored
};
Place lastPlace();
/// Reads the place soon (after a click, say) instead of at the next second; does not block.
void lookSoon();
/// Starts the UI Automation threads: one checks password fields, one polls the site every second (the active tab can
/// change without any event we see). UI Automation calls into other apps can block for seconds; on the hook thread
/// every mouse move would wait with them.
void start(HWND owner);
/// True while a password field has the focus, and also from a focus change until it has been checked: those keys
/// go through unchanged and stay out of the typing log.
bool focusedIsPassword();
/// Re-checks the focused control soon (call on focus events, with the event's hwnd, idObject and idChild); does not block.
void pollPassword(HWND hwnd, LONG idObject, LONG idChild);
}}
