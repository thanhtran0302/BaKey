#include "LearnedWords.h"
#include "Prefs.h"
#include "Engine.h"
#include <windows.h>
#include <algorithm>

namespace vikey { namespace learned {

static const wchar_t* PREF = L"LearnedWords";

static bool validLetters(const std::wstring& w) {
    if (w.size() < 2 || w.size() > 32) return false;
    for (wchar_t c : w) if (c < L'a' || c > L'z') return false;
    return true;
}
/// Every word kept, learned or not, in the order saved (oldest first).
static std::vector<Item> load() {
    std::vector<Item> out; std::wstring s = prefs::getString(PREF, L""); size_t a = 0;
    while (a < s.size()) {
        size_t b = s.find(L'\n', a); if (b == std::wstring::npos) b = s.size();
        std::wstring line = s.substr(a, b - a); a = b + 1;
        size_t t1 = line.find(L'\t'); if (t1 == std::wstring::npos) continue;
        size_t t2 = line.find(L'\t', t1 + 1); if (t2 == std::wstring::npos) continue;
        Item i{line.substr(0, t1), _wtoi(line.substr(t1 + 1, t2 - t1 - 1).c_str()), _wtoi(line.substr(t2 + 1).c_str())};
        if (!validLetters(i.letters) || (i.side != 0 && i.side != 1) || i.count < 1) continue;
        auto same = std::find_if(out.begin(), out.end(), [&](const Item& o) { return o.letters == i.letters && o.side == i.side; });
        if (same != out.end()) same->count = std::max(same->count, i.count); else out.push_back(i);
    }
    return out;
}
static void save(std::vector<Item> items) {
    if ((int)items.size() > MAX_WORDS) {   // too many: drop the oldest words not learned yet, then the oldest learned
        int extra = (int)items.size() - MAX_WORDS;
        for (int pass = 0; pass < 2 && extra > 0; pass++)
            for (auto it = items.begin(); it != items.end() && extra > 0;)
                if (pass == 1 || it->count < THRESHOLD) { it = items.erase(it); extra--; } else ++it;
    }
    std::wstring s;
    for (auto& i : items) { s += i.letters; s += L'\t'; s += std::to_wstring(i.side); s += L'\t'; s += std::to_wstring(i.count); s += L'\n'; }
    if (s.empty()) prefs::remove(PREF); else prefs::setString(PREF, s);
}

bool enabled() { return prefs::getInt(L"LearnWords", 1) != 0; }
void setEnabled(bool on) { prefs::setInt(L"LearnWords", on ? 1 : 0); reload(); }

std::vector<Item> all() {
    std::vector<Item> out;
    for (auto& i : load()) if (i.count >= THRESHOLD) out.push_back(i);
    std::sort(out.begin(), out.end(), [](const Item& x, const Item& y) { return x.letters != y.letters ? x.letters < y.letters : x.side > y.side; });
    return out;
}
void remove(const std::wstring& letters, int side) {
    auto items = load();
    items.erase(std::remove_if(items.begin(), items.end(), [&](const Item& i) { return i.letters == letters && i.side == side; }), items.end());
    save(items); reload();
}
void clear() { prefs::remove(PREF); reload(); }

void reload() {
    vAutoSwitchLearnedClear();
    if (!enabled()) return;
    for (auto& i : load()) if (i.count >= THRESHOLD) {
        std::string a(i.letters.begin(), i.letters.end());   // a-z only
        vAutoSwitchLearnedAdd(a.c_str(), i.side);
    }
}

bool noteCorrection(const char* letters, int side) {
    if (!letters || (side != 0 && side != 1) || !enabled()) return false;
    std::wstring w; for (const char* p = letters; *p; p++) w += (wchar_t)*p;
    if (!validLetters(w)) return false;
    auto items = load();
    auto it = std::find_if(items.begin(), items.end(), [&](const Item& i) { return i.letters == w && i.side == side; });
    Item i = it != items.end() ? *it : Item{w, side, 0};
    if (it != items.end()) items.erase(it);
    i.count = std::min(i.count + 1, 999);
    items.push_back(i);   // the most recent last
    save(items);
    if (i.count != THRESHOLD) return false;
    vAutoSwitchLearnedAdd(letters, side);
    return true;
}

}} // namespace
