// Settings sync (App/Sync.h): two PCs, played by two registry keys (HKCU\Software\BaKeyTestA / B) sharing one folder,
// and export / import. check.ps1 runs it. Never touches the real HKCU\Software\BaKey.
#include "Sync.h"
#include "Prefs.h"
#include "Shortcuts.h"
#include <windows.h>
#include <cstdio>
#include <string>

using namespace vikey;

static int _fails = 0, _applied = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); _fails++; } } while (0)

static const wchar_t* A = L"Software\\BaKeyTestA";
static const wchar_t* B = L"Software\\BaKeyTestB";
static const wchar_t* C = L"Software\\BaKeyTestC";
static void pc(const wchar_t* root) { prefs::useRootForTests(root); shortcuts::reload(); }
static std::wstring text(const std::wstring& key) { for (auto& i : shortcuts::all()) if (i.key == key) return i.text; return L""; }
static void wipe() { for (auto r : {A, B, C}) RegDeleteTreeW(HKEY_CURRENT_USER, r); }

int main() {
    wipe();
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    std::wstring dir = std::wstring(tmp) + L"bakey-sync-test";
    CreateDirectoryW(dir.c_str(), nullptr);
    std::wstring file = dir + L"\\" + sync::FILE_NAME, exported = dir + L"\\export.txt";
    DeleteFileW(file.c_str()); DeleteFileW(exported.c_str());
    sync::setOnApplied([] { _applied++; });

    // PC A: its settings, two shortcuts, learned words (line breaks and tabs), then the sync folder: the file is written
    pc(A);
    prefs::setInt(L"French", 0); prefs::setInt(L"AccentHoldMs", 600); prefs::setInt(L"InputMethod", 1);
    prefs::setString(L"LearnedWords", L"tres\ttr\u00e8s\t3\nou\to\u00f9\t1");
    shortcuts::put(L"tl", L"tr\u1ea3 l\u1eddi"); shortcuts::put(L"mtn", L"maintenant");
    CHECK(sync::start(dir) == sync::STARTED_WROTE);
    CHECK(GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES);
    CHECK(sync::state() == sync::SYNC_OK);

    // PC B: its own shortcut and a setting, then the same folder: A's settings come in, shortcuts are merged
    pc(B);
    prefs::setInt(L"TelexStyle", 2); prefs::setInt(L"French", 1);
    shortcuts::put(L"brb", L"be right back"); shortcuts::put(L"mtn", L"mtn on B");
    _applied = 0;
    CHECK(sync::start(dir) == sync::STARTED_MERGED);
    CHECK(_applied == 1);
    CHECK(prefs::getInt(L"French", -1) == 0);                 // the file's setting wins
    CHECK(prefs::getInt(L"AccentHoldMs", -1) == 600);
    CHECK(prefs::getInt(L"TelexStyle", -1) == 2);              // one the file didn't have stays
    CHECK(!prefs::has(L"InputMethod"));                        // the typing mode of the moment doesn't travel
    CHECK(prefs::getString(L"LearnedWords", L"") == L"tres\ttr\u00e8s\t3\nou\to\u00f9\t1");
    CHECK(text(L"tl") == L"tr\u1ea3 l\u1eddi");
    CHECK(text(L"brb") == L"be right back");
    CHECK(text(L"mtn") == L"maintenant");                      // same abbreviation: the file's text

    // A: takes in what B added (TelexStyle, brb)
    pc(A); _applied = 0; sync::tick();
    CHECK(_applied == 1);
    CHECK(prefs::getInt(L"TelexStyle", -1) == 2);
    CHECK(text(L"brb") == L"be right back");
    sync::tick(); CHECK(_applied == 1);                        // nothing new: nothing applied again

    // A removes a shortcut and changes a setting: on B the shortcut goes too
    shortcuts::remove(L"mtn"); prefs::setInt(L"Spelling", 0);
    sync::tick();
    pc(B); _applied = 0; sync::tick();
    CHECK(_applied == 1);
    CHECK(text(L"mtn").empty());
    CHECK(text(L"tl") == L"tr\u1ea3 l\u1eddi");
    CHECK(prefs::getInt(L"Spelling", -1) == 0);
    sync::tick(); CHECK(_applied == 1);
    pc(A); sync::tick(); CHECK(_applied == 1);                 // A and B agree: no back and forth

    // a damaged file is never written over
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD put; WriteFile(h, "garbage", 7, &put, nullptr); CloseHandle(h);
    shortcuts::put(L"ok", L"d'accord"); sync::tick();
    CHECK(sync::state() == sync::SYNC_UNREADABLE);
    char buf[16] = {0}; h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    ReadFile(h, buf, 15, &put, nullptr); CloseHandle(h);
    CHECK(std::string(buf) == "garbage");
    sync::stop(); CHECK(sync::folder().empty()); CHECK(sync::state() == sync::SYNC_OFF);

    // export from A, import into a new PC C: settings set, shortcuts added; a file that isn't BaKey's changes nothing
    CHECK(sync::exportTo(exported));
    pc(C); shortcuts::put(L"cc", L"only on C"); _applied = 0;
    sync::ImportResult r = sync::importFrom(exported);
    CHECK(r.ok); CHECK(r.shortcuts == 3); CHECK(_applied == 1);
    CHECK(prefs::getInt(L"French", -1) == 0); CHECK(prefs::getInt(L"Spelling", -1) == 0);
    CHECK(text(L"cc") == L"only on C"); CHECK(text(L"ok") == L"d'accord");
    r = sync::importFrom(exported); CHECK(r.ok && r.settings == 0 && r.shortcuts == 0);
    r = sync::importFrom(file); CHECK(!r.ok);                  // the "garbage" file

    wipe(); DeleteFileW(file.c_str()); DeleteFileW(exported.c_str()); RemoveDirectoryW(dir.c_str());
    printf(_fails ? "sync: %d FAILED\n" : "sync: ok\n", _fails);
    return _fails ? 1 : 0;
}
