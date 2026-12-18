// BaKey: text shortcuts ("tl" + Space -> "trả lời", "mtn" + Space -> "maintenant"), in every app.
// Kept in HKCU\Software\BaKey: "TextShortcuts" (one "key<TAB>text" per line) and "TextShortcutsOn" (default 1).
// A key is 1 to 24 letters a-z or digits, kept in lowercase and matched whatever the case typed; the text is one line.
#pragma once
#include <string>
#include <vector>

namespace vikey { namespace shortcuts {

struct Item { std::wstring key, text; };

static const int MAX_KEY = 24, MAX_TEXT = 500;

/// The saved shortcuts, sorted by key.
std::vector<Item> all();
/// Adds a shortcut, or replaces the text of the one with this key. false: the key or the text isn't allowed.
bool put(const std::wstring& key, const std::wstring& text);
void remove(const std::wstring& key);
/// Replaces every shortcut with these (normalized; invalid ones dropped). The settings sync (Sync.h) uses it.
void setAll(const std::vector<Item>& items);
bool enabled();

/// A key as stored (lowercase), or "" if it isn't one (empty, too long, a character other than a-z 0-9).
std::wstring normalizeKey(const std::wstring& key);
/// The text as stored: tabs and line breaks become spaces, spaces around it go, at most MAX_TEXT characters.
std::wstring normalizeText(const std::wstring& text);

// ---- for the keyboard hook ----
/// Re-reads the shortcuts (core::reloadSettings calls it).
void reload();
/// The text for the word typed (letters and digits as typed): true and `out` set if it is a shortcut. A capital
/// typed first capitalizes the text's first letter ("Tl" gives "Trả lời").
bool expand(const std::wstring& typed, std::wstring& out);

}} // namespace
