// Which chat is open (App/Conversation.h), and the language kept for each one. check.ps1 runs it.
#include "Conversation.h"
#include "SmartSwitchKey.h"
#include <cstdio>
using namespace vikey::conversation;

static int _fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); _fails++; } } while (0)

int main() {
    CHECK(sourceOfApp(L"WhatsApp.Root.exe") == WHATSAPP); CHECK(sourceOfApp(L"WhatsApp.exe") == WHATSAPP);
    CHECK(sourceOfApp(L"Telegram.exe") == TITLE); CHECK(sourceOfApp(L"Zalo.exe") == FIELD);
    CHECK(sourceOfApp(L"WindowsTerminal.exe") == NONE); CHECK(sourceOfApp(L"chrome.exe") == NONE);

    // a message coming in changes the title, not the chat
    CHECK(chatFromTitle(L"Alice") == L"Alice");
    CHECK(chatFromTitle(L"Alice \u2013 (3)") == L"Alice");
    CHECK(chatFromTitle(L"(3) Alice \u2013 (12)") == L"Alice");
    CHECK(chatFromTitle(L"\u200eAlice (99+)") == L"Alice");
    CHECK(chatFromTitle(L"Discord | @alice") == L"@alice"); CHECK(chatFromTitle(L"(2) Discord | @alice") == L"@alice");
    CHECK(chatFromTitle(L"Discord | #general | Acme") == L"#general | Acme");
    CHECK(chatFromTitle(L"alice (DM) - Acme - Slack") == L"alice (DM) | Acme");
    CHECK(chatFromTitle(L"! alice (DM) - Acme - 3 new items - Slack") == L"alice (DM) | Acme");
    CHECK(chatFromTitle(L"Chat | Alice | Microsoft Teams") == L"Chat | Alice");
    CHECK(chatFromTitle(L"Jean-Paul") == L"Jean-Paul");
    // no chat open
    CHECK(chatFromTitle(L"Telegram").empty()); CHECK(chatFromTitle(L"Telegram (5)").empty());
    CHECK(chatFromTitle(L"(1) Discord").empty()); CHECK(chatFromTitle(L"").empty()); CHECK(chatFromTitle(L"(3)").empty());

    CHECK(chatFromUrl(L"messenger.com", L"www.messenger.com/t/123/") == L"123");
    CHECK(chatFromUrl(L"messenger.com", L"https://www.messenger.com/e2ee/t/9?x=1") == L"9");
    CHECK(chatFromUrl(L"facebook.com", L"facebook.com/messages/t/7") == L"7"); CHECK(chatFromUrl(L"facebook.com", L"facebook.com/alice").empty());
    CHECK(chatFromUrl(L"discord.com", L"discord.com/channels/@me/42") == L"@me/42");
    CHECK(chatFromUrl(L"web.telegram.org", L"web.telegram.org/k/#@alice") == L"@alice"); CHECK(chatFromUrl(L"web.telegram.org", L"web.telegram.org/k/").empty());
    CHECK(chatFromUrl(L"messenger.com", L"messenger.com").empty()); CHECK(chatFromUrl(L"github.com", L"github.com/t/1").empty());

    CHECK(looksLikeIcon(L"default-contact-refreshed")); CHECK(!looksLikeIcon(L"Alice")); CHECK(!looksLikeIcon(L"alice")); CHECK(!looksLikeIcon(L"Jean-Paul"));
    CHECK(fingerprint(L"Alice").size() == 16); CHECK(fingerprint(L"Alice") == fingerprint(L"Alice")); CHECK(fingerprint(L"Alice") != fingerprint(L"Alicf"));

    // Alice in Vietnamese, Bob in English/French; still there after a restart
    std::string alice = "WhatsApp.Root.exe|~" + fingerprint(L"Alice"), bob = "WhatsApp.Root.exe|~" + fingerprint(L"Bob");
    initSmartSwitchKey(nullptr, 0);
    CHECK(getAppInputMethodStatus(alice, 1) == -1);   // never seen: the language stays as it is, and is kept for this chat
    CHECK(getAppInputMethodStatus(bob, 1) == -1); setAppInputMethodStatus(bob, 0);
    CHECK(getAppInputMethodStatus(alice, 0) == 1); CHECK(getAppInputMethodStatus(bob, 1) == 0);
    std::vector<Byte> data; getSmartSwitchKeySaveData(data); initSmartSwitchKey(data.data(), (int)data.size());
    CHECK(getAppInputMethodStatus(alice, 0) == 1); CHECK(getAppInputMethodStatus(bob, 1) == 0);

    if (_fails) printf("conversation: %d FAILED\n", _fails); else printf("conversation: ok\n");
    return _fails ? 1 : 0;
}
