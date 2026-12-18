//
//  Driver.cpp
//  Vikey
//

#include "Driver.h"
#include <cstring>

static Uint16 letterKeys[26] = {KEY_A,KEY_B,KEY_C,KEY_D,KEY_E,KEY_F,KEY_G,KEY_H,KEY_I,KEY_J,KEY_K,KEY_L,KEY_M,KEY_N,
                                KEY_O,KEY_P,KEY_Q,KEY_R,KEY_S,KEY_T,KEY_U,KEY_V,KEY_W,KEY_X,KEY_Y,KEY_Z};
static bool isLetterKey(Uint16 key) { for (Uint16 k : letterKeys) if (k == key) return true; return false; }
static bool isWhitespace(Uint16 key) { return key == KEY_SPACE || key == KEY_RETURN || key == KEY_ENTER || key == KEY_TAB; }
static bool isWordStart(Uint16 key, bool shift) { return isWhitespace(key) || (key == KEY_9 && shift) || key == KEY_LEFT_BRACKET || key == KEY_QUOTE; }
static char16_t charOf(Uint32 d) { return (d & CHAR_CODE_MASK) ? (char16_t)(d & 0xFFFF) : (char16_t)keyCodeToCharacter(d); }
static char16_t typedChar(Uint16 key, bool shift) {
    if (key == KEY_RETURN || key == KEY_ENTER) return u'\n';
    return keyCodeToCharacter(key | (shift ? CAPS_MASK : 0));
}

VikeyDriver::VikeyDriver() { H = (vKeyHookState*)vKeyInit(); }

/// BaKey: l' d' j' qu'... : the word after an elision is French ("l'hotel" -> "l'hôtel").
static bool isElision(const char* w) {
    static const char* E[] = {"l", "d", "j", "m", "n", "s", "t", "c", "qu", "jusqu", "lorsqu", "puisqu", nullptr};
    char low[8]; int n = 0;
    for (; w[n] && n < 7; n++) low[n] = (w[n] >= 'A' && w[n] <= 'Z') ? w[n] + 32 : w[n];
    if (w[n]) return false;
    low[n] = 0;
    for (int i = 0; E[i]; i++) if (!strcmp(low, E[i])) return true;
    return false;
}

/// BaKey: the word's French spelling with accents ("tres" -> "très"), or 0 (see vFrenchAccentWord).
int VikeyDriver::frenchAccents(const Uint32* keys, int count, const Uint32* prev, int prevCount, Uint16* out) {
    if (!vFrenchAccents || count < 2 || count >= 40 || prevCount >= 40) return 0;
    char w[40], p[40];
    for (int i = 0; i < count; i++) { Uint16 c = keyCodeToCharacter(keys[i]); if (c > 0x7F) return 0; w[i] = (char)c; }
    w[count] = 0;
    for (int i = 0; i < prevCount; i++) { Uint16 c = keyCodeToCharacter(prev[i]); p[i] = c > 0x7F ? '?' : (char)c; }
    p[prevCount] = 0;
    return vFrenchAccentWord(w, p, prevLang, false, out);
}
int VikeyDriver::frenchAccents(const char* word, const char* prev, bool vietnamese, Uint16* out) {
    if (!vFrenchAccents) return 0;
    return vFrenchAccentWord(word, prev, prevLang, vietnamese, out);
}

/// BaKey, Vietnamese mode: the break key went through the engine (e). before: the word on screen before it when it was
/// plain letters (beforeLen -1 otherwise). When the word now on screen is plain letters that French writes with accents
/// ("role" -> "rôle"), e is changed to show them. A word Vietnamese has too stays ("ca": the word before must read French).
void VikeyDriver::accentAfterVietnameseBreak(VKEdit& e, const char* before, int beforeLen, Uint16 key, bool shift) {
    auto isLetter = [](char16_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    std::string prev = viPrev; viPrev.clear();
    // the word stays in Vietnamese: it counts as Vietnamese, except plain letters right after l' j' qu'... ("j'ai")
    int wasLang = prevLang; prevLang = e.languageChanged ? 0 : wasLang == 1 && beforeLen > 0 ? 1 : 2;
    char16_t brk = typedChar(key, shift);
    if (e.text.empty() || e.text.back() != brk) return;
    std::u16string text = e.text.substr(0, e.text.size() - 1);
    // the word on screen now: (what was before, minus deleteCount) + text, back to the last non-letter
    size_t cut = text.size();
    while (cut > 0 && isLetter(text[cut - 1])) cut--;
    int prefix = 0;
    if (cut == 0) {   // no non-letter in the text: the word starts before it
        if (beforeLen >= 0 && e.deleteCount <= beforeLen) prefix = beforeLen - e.deleteCount;
        else if (beforeLen >= 0 || e.deleteCount != vAutoSwitchUndoCount) return;   // not sure where the word starts
    }
    std::string word(before, prefix > 0 ? prefix : 0);
    for (size_t i = cut; i < text.size(); i++) word.push_back((char)text[i]);
    if (word.empty() || word.size() >= 40) return;
    if (key == KEY_SPACE) viPrev = word;
    if (word.size() < 2) return;
    Uint16 acc[40];
    int lang = prevLang; prevLang = wasLang;
    int n = frenchAccents(word.c_str(), prev.c_str(), !e.languageChanged, acc);
    prevLang = lang;
    if (n != (int)word.size()) return;
    e.deleteCount += prefix;
    std::u16string t = text.substr(0, cut);   // earlier words the engine fixed, if any; then the whole word
    for (int i = 0; i < n; i++) t.push_back((char16_t)acc[i]);
    t.push_back(brk);
    e.text = t;
    viPrev.clear();
    prevLang = 1;
    if (!e.languageChanged) {   // French: leave Vietnamese, like a word with é does; Backspace x2 puts the letters back
        undoText.assign(word.begin(), word.end()); undoKeyCount = 0;
        undoRemove = n + 1; undoLanguage = 1; undoBreakGone = false; undoActive = true;
        if (vAutoSwitchByTyping) { switchTo(0); e.languageChanged = true; enCount = 0; enValid = isWhitespace(key); prevN = 0; }
        else startNewSession();
    }
}

void VikeyDriver::engineOutput(VKEdit& e, Uint16 key, bool shift) {
    e.deleteCount = H->backspaceCount;
    for (int i = H->newCharCount - 1; i >= 0; i--) e.text.push_back(charOf(H->charData[i]));
    if (H->code == vRestore || H->code == vRestoreAndStartNewSession) { char16_t ch = typedChar(key, shift); if (ch) e.text.push_back(ch); }
    if (H->code == vRestoreAndStartNewSession) startNewSession();
}

void VikeyDriver::rememberFix(int corrected, Uint16 key, bool shift) {
    undoActive = false;
    char16_t brk = typedChar(key, shift);
    if (!brk || brk == u'\n' || vAutoSwitchUndoCount <= 0 || corrected <= 0) return;
    //only a fix of the last word is undone; one that also fixed earlier words stays (D20)
    for (int x = 0; x < vAutoSwitchUndoCount; x++)
        if ((vAutoSwitchUndoData[x] & 0xFFFF) == KEY_SPACE && !(vAutoSwitchUndoData[x] & CHAR_CODE_MASK)) return;
    undoText.clear();
    for (int x = 0; x < vAutoSwitchUndoCount; x++) undoText.push_back(charOf(vAutoSwitchUndoData[x]));
    //like the Mac: Backspace takes the break key too, the cursor ends up at the end of the original word
    undoKeyCount = 0;
    for (int x = 0; x < vAutoSwitchUndoCount && x < MAX_BUFF; x++) {
        if (vAutoSwitchUndoData[x] & CHAR_CODE_MASK) { undoKeyCount = 0; break; }
        undoKeys[undoKeyCount++] = vAutoSwitchUndoData[x];
    }
    undoRemove = corrected + 1;
    undoLanguage = vLanguage;
    undoBreakGone = false;
    undoActive = true;
}

void VikeyDriver::switchTo(int lang) { vLanguage = lang; startNewSession(); vAutoSwitchForget(); autoSwitches++; }

void VikeyDriver::updatePause(double now) {
    if (paused && now >= pauseUntil) {
        paused = false;
        vAutoSwitchByTyping = autoSwitch ? 1 : 0;
        enCount = 0; enValid = false;      //the word being typed now wasn't followed from its start
    }
    if (!paused) vAutoSwitchByTyping = autoSwitch ? 1 : 0;
}

void VikeyDriver::manualSwitch(double now) {
    undoActive = false; undoneCount = 0; prevLang = 0; wordFrench = false;
    enCount = 0; enValid = true; prevN = 0; enAfterDouble = false; vAutoSwitchForget();
    vLanguage = vLanguage ? 0 : 1;
    startNewSession();
    if (pauseAfterManual > 0) { paused = true; pauseUntil = now + pauseAfterManual; vAutoSwitchByTyping = 0; }
}

void VikeyDriver::setLanguage(int language) {
    if (vLanguage == language) return;
    vLanguage = language;
    resetContext();
}

void VikeyDriver::resetContext() {
    undoActive = false; undoneCount = 0; prevLang = 0; wordFrench = false;
    enCount = 0; enValid = true; prevN = 0; enAfterDouble = false;
    startNewSession();
    vAutoSwitchForget();
}

VKEdit VikeyDriver::pressAccented(char16_t ch, double now) {
    VKEdit e;
    updatePause(now);
    undoActive = false; undoneCount = 0;
    wordFrench = true;
    if (vLanguage == 1) {
        if (vAutoSwitchForeignLetter()) {
            e.deleteCount = H->backspaceCount;
            for (int i = H->newCharCount - 1; i >= 0; i--) e.text.push_back(charOf(H->charData[i]));
        }
        e.text.push_back(ch);
        if (vAutoSwitchByTyping) { switchTo(0); e.languageChanged = true; } else startNewSession();
        enCount = 0; enValid = false; prevN = 0; enAfterDouble = false;   //the rest of the word stays as typed
        return e;
    }
    e.text.push_back(ch);
    enValid = false;   //a word with an accented letter is never turned Vietnamese
    return e;
}

VKEdit VikeyDriver::press(Uint16 key, bool shift, double now) {
    VKEdit e;
    updatePause(now);
    //Backspace right after an auto-fix: the first one takes only the break key, the fixed word stays
    //("được " ⌫ "," -> "được,"); a second one right after puts the typed keys and the language back
    bool keepUndo = false;
    if (key == KEY_DELETE && undoActive && !undoBreakGone) { undoBreakGone = true; keepUndo = true; }
    else if (key == KEY_DELETE && undoActive) {
        undoActive = false;
        e.deleteCount = undoRemove - 1;   // the break key is gone already
        e.text = undoText;
        if (vLanguage != undoLanguage) { vLanguage = undoLanguage; e.languageChanged = true; }
        startNewSession();
        vAutoSwitchForget();
        enCount = 0; enValid = false; prevN = 0; enAfterDouble = false; undoneCount = 0;
        //back in English with the typed keys on screen: they are the current word again ("vaay" + "j" -> "vậy")
        if (vLanguage == 0 && undoKeyCount > 0) {
            memcpy(enKeys, undoKeys, undoKeyCount * sizeof(Uint32)); enCount = undoKeyCount; enValid = true;
            memcpy(undoneKeys, undoKeys, undoKeyCount * sizeof(Uint32)); undoneCount = undoKeyCount;
        }
        undos++;
        return e;
    }
    undoActive = keepUndo;
    if (vLanguage == 1) {
        vAutoSwitchRequest = -1;
        char before[40]; int beforeLen = vFrenchAccents ? vCurrentWordPlain(before, 40) : -1;
        bool brkKey = key == KEY_SPACE || key == KEY_COMMA || key == KEY_SEMICOLON ||   // not '.': "schema.sql"
                      (shift && (key == KEY_SLASH || key == KEY_1 || key == KEY_0));
        vKeyHandleEvent(vKeyEvent::Keyboard, vKeyEventState::KeyDown, key, shift ? 1 : 0, false);
        if (H->code == vDoNothing) {
            if (key == KEY_DELETE) e.deleteCount = 1;
            else { char16_t ch = typedChar(key, shift); if (ch) e.text.push_back(ch); }
        } else {
            bool atBreak = vAutoSwitchRequest == 0 && !isLetterKey(key);
            int corrected = H->newCharCount;
            engineOutput(e, key, shift);
            if (vAutoSwitchRequest == 0) {
                vAutoSwitchRequest = -1;
                if (atBreak) rememberFix(corrected, key, shift);
                switchTo(0);
                e.languageChanged = true;
                enCount = 0; enValid = atBreak && isWhitespace(key); prevN = 0;
                //D35: the word just put back to English is the previous word for look-back
                if (key == KEY_SPACE && vAutoSwitchRestoredCount > 0) {
                    memcpy(prevKeys[0], vAutoSwitchRestoredKeys, vAutoSwitchRestoredCount * sizeof(Uint32));
                    prevCounts[0] = vAutoSwitchRestoredCount; prevN = 1; prevRestored = true;
                }
                enAfterDouble = !atBreak;
            }
        }
        if (brkKey && vFrenchAccents && !wordFrench) accentAfterVietnameseBreak(e, before, beforeLen, key, shift);
        else if (key == KEY_QUOTE && !shift && beforeLen > 0 && isElision(before)) { prevLang = 1; viPrev.clear(); }
        else if (!isLetterKey(key) && key != KEY_DELETE) { prevLang = wordFrench && brkKey ? 1 : 0; viPrev.clear(); }
        if (!isLetterKey(key)) wordFrench = false;
        return e;
    }
    // English mode
    if (isLetterKey(key)) {
        if (enCount < MAX_BUFF - 2) enKeys[enCount++] = key | (shift ? CAPS_MASK : 0); else enValid = false;
        e.text.push_back(typedChar(key, shift));
        return e;
    }
    if (key == KEY_DELETE) {
        if (enCount == 0) { prevN = 0; enAfterDouble = false; }
        if (enCount > 0) enCount--; else enValid = false;
        e.deleteCount = 1;
        return e;
    }
    bool digit = false;
    for (Uint16 d : {KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9}) if (key == d) digit = true;
    if (digit && !shift) {   // digits after a space start a word of their own ("5trawm" -> "5trăm", D33); glued to letters, a code
        enValid = enCount == 0 && enValid; enCount = 0; prevN = 0; enAfterDouble = false;
        e.text.push_back(typedChar(key, shift));
        return e;
    }
    bool wordEnd = key == KEY_SPACE || key == KEY_COMMA || key == KEY_DOT || key == KEY_SEMICOLON || key == KEY_RETURN || key == KEY_ENTER ||
                   (shift && (key == KEY_SLASH || key == KEY_1 || key == KEY_QUOTE || key == KEY_0));
    // Enter sends what's on screen (D62): it ends the word but never fixes it; a word to fix gets a space or . first
    bool fixAt = wordEnd && key != KEY_RETURN && key != KEY_ENTER;
    int count = enCount; bool valid = enValid;
    bool afterDouble = enAfterDouble; enAfterDouble = false;
    if (afterDouble && fixAt && vAutoSwitchFixDoubledKey(enKeys, count)) {
        enCount = 0; enValid = isWhitespace(key); prevN = 0;
        int corrected = H->newCharCount;
        engineOutput(e, key, shift);
        rememberFix(corrected, key, shift);
        return e;
    }
    enCount = 0; enValid = isWordStart(key, shift);
    const Uint32* prev[2] = {prevKeys[0], prevKeys[1]};
    vAutoSwitchPrevRestored = prevRestored && prevN >= 1;
    bool same = undoneCount > 0 && count == undoneCount && !memcmp(enKeys, undoneKeys, count * sizeof(Uint32));
    if (wordEnd) undoneCount = 0;
    bool converted = fixAt && valid && count >= 2 && !same && vAutoSwitchCheckEnglishWord(enKeys, count, prev, prevCounts, prevN);
    // BaKey: a French word typed without its accents gets them ("tres" -> "très")
    Uint16 acc[40]; int na = 0;
    char16_t brk = typedChar(key, shift);
    if (!converted && fixAt && key != KEY_DOT && valid && !same && brk) na = frenchAccents(enKeys, count, prevKeys[0], prevN >= 1 ? prevCounts[0] : 0, acc);
    bool wasFrench = wordFrench || na > 0; wordFrench = false;
    if (wordEnd) prevLang = wasFrench ? 1 : 0;
    if (key == KEY_QUOTE && !shift) {
        char w[8]; int n = 0;
        if (valid) for (; n < count && n < 7; n++) w[n] = (char)keyCodeToCharacter(enKeys[n]);
        w[n] = 0;
        prevLang = valid && n == count && n > 0 && isElision(w) ? 1 : 0;
    }
    if (!converted && key == KEY_SPACE && valid && count >= 1) {
        prevRestored = false;
        memcpy(prevKeys[1], prevKeys[0], sizeof(prevKeys[0])); prevCounts[1] = prevCounts[0];
        memcpy(prevKeys[0], enKeys, count * sizeof(Uint32)); prevCounts[0] = count; if (prevN < 2) prevN++;
    } else prevN = 0;
    if (converted) {
        int corrected = H->newCharCount;
        engineOutput(e, key, shift);
        rememberFix(corrected, key, shift);
        switchTo(1);
        e.languageChanged = true;
        return e;
    }
    if (na == count && count > 0) {
        e.deleteCount = count;
        for (int i = 0; i < count; i++) e.text.push_back((char16_t)acc[i]);
        e.text.push_back(brk);
        // Backspace: the first takes the break key, a second puts the letters back as typed (like an auto-fix, D61)
        undoText.clear();
        for (int i = 0; i < count; i++) undoText.push_back((char16_t)keyCodeToCharacter(enKeys[i]));
        memcpy(undoKeys, enKeys, count * sizeof(Uint32)); undoKeyCount = count;
        undoRemove = count + 1; undoLanguage = vLanguage; undoBreakGone = false; undoActive = true;
        return e;
    }
    char16_t ch = typedChar(key, shift); if (ch) e.text.push_back(ch);
    return e;
}
