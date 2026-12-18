// Types tri_prep.py's output through Engine/Driver and prints the screen. usage: trisim typed.txt [--french] [--no-accent-api] [--accents]
#include "Driver.h"
#include <cstdio>
#include <cstring>
#include <string>
int vLanguage = 1, vSwitchKeyStatus = 0, vCheckSpelling = 1, vUseModernOrthography = 1, vRestoreIfWrongSpelling = 1,
    vFixRecommendBrowser = 1, vUseSmartSwitchKey = 1, vOtherLanguage = 1, vAutoSwitchByTyping = 1;
static Uint16 letterKey(char c) {
    static const Uint16 k[26] = {KEY_A,KEY_B,KEY_C,KEY_D,KEY_E,KEY_F,KEY_G,KEY_H,KEY_I,KEY_J,KEY_K,KEY_L,KEY_M,KEY_N,KEY_O,KEY_P,KEY_Q,KEY_R,KEY_S,KEY_T,KEY_U,KEY_V,KEY_W,KEY_X,KEY_Y,KEY_Z};
    return k[c - 'a'];
}
static bool keyFor(char c, Uint16& key, bool& shift) {
    shift = false;
    if (c >= 'a' && c <= 'z') { key = letterKey(c); return true; }
    if (c >= 'A' && c <= 'Z') { key = letterKey(c + 32); shift = true; return true; }
    static const Uint16 digits[10] = {KEY_0,KEY_1,KEY_2,KEY_3,KEY_4,KEY_5,KEY_6,KEY_7,KEY_8,KEY_9};
    if (c >= '0' && c <= '9') { key = digits[c - '0']; return true; }
    switch (c) {
        case ' ': key = KEY_SPACE; return true;   case ',': key = KEY_COMMA; return true;
        case '.': key = KEY_DOT; return true;     case ';': key = KEY_SEMICOLON; return true;
        case ':': key = KEY_SEMICOLON; shift = true; return true;
        case '?': key = KEY_SLASH; shift = true; return true;
        case '!': key = KEY_1; shift = true; return true;
        case '\'': key = KEY_QUOTE; return true;  case '"': key = KEY_QUOTE; shift = true; return true;
        case '(': key = KEY_9; shift = true; return true;  case ')': key = KEY_0; shift = true; return true;
        case '-': key = KEY_MINUS; return true;   case '/': key = KEY_SLASH; return true;
        case '\n': key = KEY_RETURN; return true;
    }
    return false;
}
static std::u16string decode(const std::string& s) {
    std::u16string o;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        if (c < 0x80) { o += c; i++; }
        else if ((c & 0xE0) == 0xC0) { o += (char16_t)(((c & 0x1F) << 6) | (s[i + 1] & 0x3F)); i += 2; }
        else { o += (char16_t)(((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F)); i += 3; }
    }
    return o;
}
static void put(const std::u16string& s) {
    std::string u;
    for (char16_t c : s) { if (c < 0x80) u += (char)c; else if (c < 0x800) { u += (char)(0xC0 | (c >> 6)); u += (char)(0x80 | (c & 0x3F)); }
        else { u += (char)(0xE0 | (c >> 12)); u += (char)(0x80 | ((c >> 6) & 0x3F)); u += (char)(0x80 | (c & 0x3F)); } }
    fputs(u.c_str(), stdout);
}
int main(int argc, char** argv) {
    bool accentApi = true;
    for (int i = 2; i < argc; i++) { if (!strcmp(argv[i], "--french")) vFrench = 1; if (!strcmp(argv[i], "--no-accent-api")) accentApi = false;
                                   if (!strcmp(argv[i], "--accents")) vFrenchAccents = 1; }
    FILE* f = fopen(argv[1], "r"); char line[4096];
    while (fgets(line, sizeof line, f)) {
        VikeyDriver d; vLanguage = 1; d.resetContext();    // each message starts fresh, in Vietnamese
        std::u16string screen, in = decode(line);
        for (char16_t c : in) {
            VKEdit e;
            if (c >= 0x80) {
                if (accentApi) e = d.pressAccented(c, 0);
                else { // today's Vikey on US-International: the dead key is a word break, then the bare letter is typed
                    screen += c; continue;  // (approximation: the letter lands as composed, Telex sees nothing)
                }
            } else { Uint16 k; bool sh; if (!keyFor((char)c, k, sh)) continue; if (c == '\n') { screen += u'\n'; continue; } e = d.press(k, sh, 0); }
            for (int i = 0; i < e.deleteCount && !screen.empty(); i++) screen.pop_back();
            screen += e.text;
        }
        put(screen);
    }
}
