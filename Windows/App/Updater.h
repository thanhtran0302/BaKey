// Updates from BaKey's GitHub releases (github.com/thanhtran0302/BaKey/releases/latest), published by the
// "Publier BaKey" workflow: each release has BaKey-<version>-<x64|arm64>-Setup.exe. Checks daily when
// "Automatic updates" is on, downloads the installer (HTTPS, from GitHub only) and installs it when BaKey quits
// (or at the next launch). "Check for updates…" checks now and asks. Pref UpdateFeedURL overrides the URL (tests).
#pragma once
#include <windows.h>
namespace vikey { namespace updater {
const UINT WM_UPDATER = WM_APP + 4;   // posted to the owner: wParam = Event
enum Event { EvUpToDate = 1, EvFailed, EvAvailable, EvDownloaded };
void start(HWND owner);               // first check after a short delay, then daily
void checkNow(HWND owner);            // manual check; the result is shown to the user
void onEvent(WPARAM ev);              // the owner's handler for WM_UPDATER
bool installPendingAndQuit();         // at quit: runs a downloaded, verified installer; true if it did
bool installPendingAtLaunch();        // at launch: a verified newer installer waits → run it and exit
}}
