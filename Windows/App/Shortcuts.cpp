#include "Shortcuts.h"
#include "Prefs.h"
#include <windows.h>
#include <algorithm>
#include <map>

namespace vikey { namespace shortcuts {

static const wchar_t* PREF = L"TextShortcuts";
static std::map<std::wstring, std::wstring> _map;   // what the hook reads: key -> text
static bool _on = true;

static std::vector<Item> parse(const std::wstring& s) {
    std::vector<Item> out; size_t a = 0;
    while (a < s.size()) {
        size_t b = s.find(L'\n', a); if (b == std::wstring::npos) b = s.size();
        std::wstring line = s.substr(a, b - a); a = b + 1;
        size_t t = line.find(L'\t'); if (t == std::wstring::npos) continue;
        std::wstring k = normalizeKey(line.substr(0, t)), v = normalizeText(line.substr(t + 1));
        if (k.empty() || v.empty()) continue;
        auto same = std::find_if(out.begin(), out.end(), [&](const Item& i) { return i.key == k; });
        if (same != out.end()) same->text = v; else out.push_back({k, v});
    }
    std::sort(out.begin(), out.end(), [](const Item& x, const Item& y) { return x.key < y.key; });
    return out;
}
static void save(const std::vector<Item>& items) {
    std::wstring s;
    for (auto& i : items) { s += i.key; s += L'\t'; s += i.text; s += L'\n'; }
    if (s.empty()) prefs::remove(PREF); else prefs::setString(PREF, s);
    reload();
}

std::vector<Item> all() { return parse(prefs::getString(PREF, L"")); }
bool enabled() { return prefs::getInt(L"TextShortcutsOn", 1) != 0; }

std::wstring normalizeKey(const std::wstring& key) {
    if (key.empty() || (int)key.size() > MAX_KEY) return L"";
    std::wstring k;
    for (wchar_t c : key) {
        if (c >= L'A' && c <= L'Z') c = (wchar_t)(c + 32);
        if (!((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9'))) return L"";
        k += c;
    }
    return k;
}
std::wstring normalizeText(const std::wstring& text) {
    std::wstring t = text;
    for (auto& c : t) if (c == L'\t' || c == L'\r' || c == L'\n') c = L' ';
    size_t a = t.find_first_not_of(L' '), b = t.find_last_not_of(L' ');
    if (a == std::wstring::npos) return L"";
    t = t.substr(a, b - a + 1);
    if ((int)t.size() > MAX_TEXT) { t.resize(MAX_TEXT); if (IS_HIGH_SURROGATE(t.back())) t.pop_back(); }
    return t;
}

bool put(const std::wstring& key, const std::wstring& text) {
    std::wstring k = normalizeKey(key), v = normalizeText(text);
    if (k.empty() || v.empty()) return false;
    auto items = all();
    auto same = std::find_if(items.begin(), items.end(), [&](const Item& i) { return i.key == k; });
    if (same != items.end()) same->text = v; else items.push_back({k, v});
    std::sort(items.begin(), items.end(), [](const Item& x, const Item& y) { return x.key < y.key; });
    save(items);
    return true;
}
void remove(const std::wstring& key) {
    auto items = all(); std::wstring k = normalizeKey(key);
    items.erase(std::remove_if(items.begin(), items.end(), [&](const Item& i) { return i.key == k; }), items.end());
    save(items);
}

void setAll(const std::vector<Item>& items) {
    std::wstring s;
    for (auto& i : items) { s += i.key; s += L'\t'; s += i.text; s += L'\n'; }
    save(parse(s));   // parse normalizes, drops invalid ones, keeps the last of a key twice
}

void reload() {
    _on = enabled(); _map.clear();
    for (auto& i : all()) _map[i.key] = i.text;
}
bool expand(const std::wstring& typed, std::wstring& out) {
    if (!_on || _map.empty()) return false;
    std::wstring k = normalizeKey(typed); if (k.empty()) return false;
    auto it = _map.find(k); if (it == _map.end()) return false;
    out = it->second;
    // "Tl" or "TL": "Trả lời" (the first letter only; the text keeps its own case after it)
    if (typed[0] >= L'A' && typed[0] <= L'Z' && !out.empty() && !IS_HIGH_SURROGATE(out[0])) CharUpperBuffW(&out[0], 1);
    return true;
}

}} // namespace
