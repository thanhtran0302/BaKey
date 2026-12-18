// BaKey: words BaKey learns from the user's corrections. When the user undoes an automatic switch (Backspace twice
// right after it, D61) and then goes on with the word as it was put back (a space, Enter or punctuation next), that
// counts as one correction of that word. At the second one, BaKey learns the word: auto switch never changes it that
// way again (Vietnamese mode: it stays Vietnamese; English mode: it stays as typed). Engine.h vAutoSwitchLearned*.
// Kept on this PC only, in HKCU\Software\BaKey: "LearnWords" (default 1) and "LearnedWords", one
// "letters<TAB>side<TAB>count" per line (side 1 = stays Vietnamese, 0 = stays as typed).
#pragma once
#include <string>
#include <vector>

namespace vikey { namespace learned {

struct Item { std::wstring letters; int side; int count; };

/// Corrections of the same word needed before it is learned.
static const int THRESHOLD = 2;
/// At most this many words are kept (learned ones first, then the most recent).
static const int MAX_WORDS = 1000;

bool enabled();
void setEnabled(bool on);
/// The words learned (count >= THRESHOLD), sorted.
std::vector<Item> all();
void remove(const std::wstring& letters, int side);
/// Forgets every word, learned or not.
void clear();

// ---- for the keyboard hook ----
/// Re-reads the list into the engine (core::reloadSettings calls it).
void reload();
/// One correction of this word (lowercase letters a-z) toward side. true: the word is learned now.
bool noteCorrection(const char* letters, int side);

}} // namespace
