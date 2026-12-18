// BaKey: words learned from an undone automatic switch (Engine.h vAutoSwitchLearned*). A learned word stays the way the
// user put it back: Vietnamese in Vietnamese mode (side 1), as typed in English mode (side 0). Nothing else changes.
// usage: learned_test   (exit 1 on a failure)   keys: '<' Backspace, '|' VI/EN switch
#include "Driver.h"
#include <cstdio>
#include <string>
int vLanguage = 1, vSwitchKeyStatus = 0, vCheckSpelling = 1, vUseModernOrthography = 1, vRestoreIfWrongSpelling = 1,
    vFixRecommendBrowser = 1, vUseSmartSwitchKey = 1, vOtherLanguage = 1, vAutoSwitchByTyping = 1;
static Uint16 K(char c) { static const Uint16 L[26] = {KEY_A,KEY_B,KEY_C,KEY_D,KEY_E,KEY_F,KEY_G,KEY_H,KEY_I,KEY_J,KEY_K,KEY_L,KEY_M,KEY_N,KEY_O,KEY_P,KEY_Q,KEY_R,KEY_S,KEY_T,KEY_U,KEY_V,KEY_W,KEY_X,KEY_Y,KEY_Z};
    return c == ' ' ? KEY_SPACE : c == '<' ? KEY_DELETE : c == ',' ? KEY_COMMA : c == '.' ? KEY_DOT : L[c - 'a']; }
static std::string type(const char* keys) {
    VikeyDriver d; vLanguage = 1; d.resetContext(); std::u16string t;
    for (const char* p = keys; *p; p++) {
        if (*p == '|') { d.manualSwitch(0); continue; }
        const bool shift = *p >= 'A' && *p <= 'Z';
        const char letter = shift ? char(*p + ('a' - 'A')) : *p;
        VKEdit e = d.press(K(letter), shift, 0); for (int i = 0; i < e.deleteCount && !t.empty(); i++) t.pop_back(); t += e.text;
    }
    std::string o; for (char16_t c : t) { unsigned u = c; if (u < 0x80) o += (char)u; else if (u < 0x800) { o += (char)(0xC0 | u >> 6); o += (char)(0x80 | (u & 63)); } else { o += (char)(0xE0 | u >> 12); o += (char)(0x80 | ((u >> 6) & 63)); o += (char)(0x80 | (u & 63)); } }
    return o;
}
int main() {
    struct { const char* learnVi; const char* learnTyped; const char* keys; const char* want; const char* why; } cases[] = {
        {"", "", "his ", "his ", "nothing learned: an English word typed in Vietnamese mode is put back to its keys"},
        {"his", "", "his ", "hí ", "learned Vietnamese: it stays Vietnamese"},
        {"HIS", "", "His ", "Hí ", "whatever the case, learned or typed"},
        {"", "his", "his ", "his ", "learned as typed (English mode) doesn't change Vietnamese mode"},
        {"his", "", "his push ", "hí push ", "the next English word doesn't take a learned word back to its keys"},
        {"", "", "booj source vaay ", "bộ source vây ", "nothing learned: a Vietnamese word typed in English mode is fixed"},
        {"", "vaay", "booj source vaay ", "bộ source vaay ", "learned as typed: it stays as typed"},
        {"vaay", "", "booj source vaay ", "bộ source vây ", "learned Vietnamese doesn't change English mode"},
        {"", "vaay", "booj source vaayj ", "bộ source vậy ", "only that word: vaayj is still fixed"},
    };
    int fails = 0;
    for (auto& c : cases) {
        vAutoSwitchLearnedClear();
        if (*c.learnVi) vAutoSwitchLearnedAdd(c.learnVi, 1);
        if (*c.learnTyped) vAutoSwitchLearnedAdd(c.learnTyped, 0);
        std::string got = type(c.keys);
        if (got != c.want) { fails++; printf("FAIL: '%s' -> '%s', want '%s' (%s)\n", c.keys, got.c_str(), c.want, c.why); }
    }
    vAutoSwitchLearnedClear();
    char out[40]; Uint32 keys[4] = {KEY_D | CAPS_MASK, KEY_A, KEY_N, KEY_S};
    if (!vAutoSwitchLettersOf(keys, 4, out) || std::string(out) != "dans") { fails++; printf("FAIL: letters of Dans: '%s'\n", out); }
    if (vAutoSwitchIsLearned("dans", 0)) { fails++; printf("FAIL: cleared list still has dans\n"); }
    vAutoSwitchLearnedAdd("x", 0); vAutoSwitchLearnedAdd("d4ns", 0);
    if (vAutoSwitchIsLearned("x", 0) || vAutoSwitchIsLearned("d4ns", 0)) { fails++; printf("FAIL: one letter or a digit was learned\n"); }
    printf("learned words: %s\n", fails ? "FAIL" : "ok");
    return fails ? 1 : 0;
}
