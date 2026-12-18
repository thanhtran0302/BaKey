// BaKey: your settings and text shortcuts on every PC.
// - Export / import: one text file (UTF-8, readable and editable), to copy by hand or keep as a backup.
// - Sync folder: pick a folder that OneDrive, Dropbox or Google Drive already syncs. BaKey keeps "BaKey-sync.txt" there
//   up to date and takes in what another PC wrote. No account, no server: the cloud drive does the transport.
//
// The file:
//   # comments
//   [settings]
//   French=1
//   ExcludedApps=mstsc.exe|AnyDesk.exe
//   [shortcuts]
//   tl=trả lời
//
// Only the settings that are the person's choices travel (sync()::KEYS): not the typing mode of the moment, the
// per-app language memory, the window's last page, the typing log, "open at sign-in" or the sync folder itself.
// Sync rule (sync::tick, every few seconds): BaKey remembers the state both sides last agreed on ("SyncHash"). Only this
// PC changed: the file is rewritten. Only the file changed: it is applied here (its shortcuts replace ours, so a removed
// shortcut goes everywhere). Both changed (the first time on a second PC, or two PCs offline): the file's settings win
// and the shortcuts are merged, the file's text winning for the same abbreviation. Settings are only ever set, never
// removed, so a file from an older BaKey that doesn't know a setting leaves it alone.
#pragma once
#include <windows.h>
#include <functional>
#include <string>

namespace vikey { namespace sync {

static const wchar_t* const FILE_NAME = L"BaKey-sync.txt";

/// Called on the UI thread after settings were taken in (import or sync): reload the core, the windows, the tray.
void setOnApplied(std::function<void()> f);

// ---- export / import ----
/// Writes this PC's settings and shortcuts. false: the file couldn't be written.
bool exportTo(const std::wstring& path);
struct ImportResult { bool ok = false; int settings = 0, shortcuts = 0; };
/// Takes in a file written by exportTo (or a sync file): its settings are set, its shortcuts added to ours (same
/// abbreviation: the file's text). ok false: not a BaKey file (nothing changed).
ImportResult importFrom(const std::wstring& path);

// ---- sync folder ----
/// The folder ("" = no sync). Kept in "SyncFolder", which itself doesn't travel.
std::wstring folder();
/// Starts syncing with this folder and syncs at once (taking in a file another PC left there). Returns what happened.
enum Started { STARTED_WROTE, STARTED_MERGED, STARTED_FAILED };
Started start(const std::wstring& dir);
void stop();
/// One sync step (main.cpp calls it on a timer). Calls the onApplied callback when settings were taken in.
void tick();
enum State { SYNC_OFF, SYNC_OK, SYNC_NO_FOLDER, SYNC_UNREADABLE, SYNC_UNWRITABLE };
State state();
/// When the folder and this PC last agreed (local time), zero if not since BaKey started.
SYSTEMTIME lastSync();

/// %OneDrive% (personal or work), "" if there is none: where the folder picker opens.
std::wstring oneDriveFolder();

}} // namespace
