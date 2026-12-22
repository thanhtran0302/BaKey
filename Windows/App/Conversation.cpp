#include "Conversation.h"
#include <cstdint>
#include <cstdio>
#include <cwctype>
#include <vector>

namespace vikey { namespace conversation {

static std::wstring lower(std::wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }
static bool digit(wchar_t c) { return c >= L'0' && c <= L'9'; }

Source sourceOfApp(const std::wstring& exeIn) {
    std::wstring exe = lower(exeIn);
    if (exe.rfind(L"whatsapp", 0) == 0) return WHATSAPP;   // WhatsApp.exe, WhatsApp.Root.exe, the beta
    for (auto e : {L"telegram.exe", L"discord.exe", L"discordptb.exe", L"discordcanary.exe", L"slack.exe", L"ms-teams.exe", L"teams.exe"})
        if (exe == e) return TITLE;
    for (auto e : {L"messenger.exe", L"zalo.exe", L"signal.exe", L"viber.exe", L"line.exe"})
        if (exe == e) return FIELD;
    return NONE;
}
Source sourceOfHost(const std::wstring& host) {
    if (host == L"web.whatsapp.com") return WHATSAPP;
    if (host == L"chat.zalo.me") return FIELD;
    return NONE;
}

std::wstring clean(const std::wstring& s) {
    std::wstring o;
    for (wchar_t c : s) {
        if ((c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069) || c == 0xFEFF) continue;
        o += c == 0xA0 || c == L'\n' || c == L'\r' || c == L'\t' ? L' ' : c;
    }
    size_t a = o.find_first_not_of(L' '); if (a == std::wstring::npos) return L"";
    return o.substr(a, o.find_last_not_of(L' ') - a + 1);
}

/// "(3)", "(99+)": an unread count.
static bool isCount(const std::wstring& s) {
    if (s.size() < 3 || s.front() != L'(' || s.back() != L')') return false;
    for (size_t i = 1; i + 1 < s.size(); i++) if (!digit(s[i]) && !(s[i] == L'+' && i + 2 == s.size() && i > 1)) return false;
    return true;
}
/// A part of a title without the unread marks around it: "(3) Alice", "! alice", "Alice (12)".
static std::wstring withoutMarks(std::wstring s) {
    for (;;) {
        s = clean(s);
        if (s.size() > 2 && (s[0] == L'!' || s[0] == L'*' || s[0] == 0x2022) && s[1] == L' ') { s = s.substr(2); continue; }
        size_t e = s.find(L')');
        if (!s.empty() && s[0] == L'(' && e != std::wstring::npos && isCount(s.substr(0, e + 1))) { s = s.substr(e + 1); continue; }
        size_t b = s.rfind(L'(');
        if (b != std::wstring::npos && isCount(s.substr(b))) { s = s.substr(0, b); continue; }
        return s;
    }
}

std::wstring chatFromTitle(const std::wstring& titleIn) {
    std::wstring title = clean(titleIn), out;
    std::vector<std::wstring> parts; size_t a = 0;
    for (size_t i = 0; i + 2 < title.size(); i++)
        if (title[i] == L' ' && title[i + 2] == L' ' && (title[i + 1] == L'-' || title[i + 1] == L'|' || title[i + 1] == 0x2013 || title[i + 1] == 0x2014)) {
            parts.push_back(title.substr(a, i - a)); a = i + 3; i += 2;
        }
    parts.push_back(title.substr(a));
    for (size_t i = 0; i < parts.size(); i++) {
        std::wstring p = withoutMarks(parts[i]), l = lower(p);
        if (p.empty() || l == L"telegram" || l == L"telegram desktop" || l == L"discord" || l == L"slack" || l == L"microsoft teams") continue;
        // Slack: "alice (DM) - Acme - 3 new items - Slack"
        size_t d = 0; while (d < p.size() && digit(p[d])) d++;
        if (i > 0 && i + 1 < parts.size() && d > 0 && d < p.size() && p[d] == L' ') continue;
        if (!out.empty()) out += L" | ";
        out += p;
    }
    return out;
}

std::wstring chatFromUrl(const std::wstring& host, const std::wstring& url) {
    size_t p = url.find(L"://"); p = url.find(L'/', p == std::wstring::npos ? 0 : p + 3);
    if (p == std::wstring::npos) return L"";
    std::wstring rest = url.substr(p);
    if (host == L"web.telegram.org") { size_t h = rest.find(L'#'); return h == std::wstring::npos ? L"" : rest.substr(h + 1); }
    size_t q = rest.find_first_of(L"?#"); if (q != std::wstring::npos) rest = rest.substr(0, q);
    while (!rest.empty() && rest.back() == L'/') rest.pop_back();
    struct Rule { const wchar_t *host, *prefix; };
    static const Rule rules[] = {
        {L"messenger.com", L"/t/"}, {L"messenger.com", L"/e2ee/t/"}, {L"facebook.com", L"/messages/t/"}, {L"facebook.com", L"/messages/e2ee/t/"},
        {L"instagram.com", L"/direct/t/"}, {L"discord.com", L"/channels/"}, {L"app.slack.com", L"/client/"},
        {L"linkedin.com", L"/messaging/thread/"}, {L"x.com", L"/messages/"},
    };
    for (auto& r : rules) if (host == r.host && rest.rfind(r.prefix, 0) == 0) return rest.substr(std::wstring(r.prefix).size());
    return L"";
}

bool looksLikeIcon(const std::wstring& s) {
    bool dash = false;
    for (wchar_t c : s) { if (c == L'-' || c == L'_') dash = true; else if (!digit(c) && !(c >= L'a' && c <= L'z')) return false; }
    return dash;
}

std::string fingerprint(const std::wstring& chat) {
    uint64_t h = 14695981039346656037ull;   // FNV-1a
    for (wchar_t c : chat) for (int i = 0; i < 2; i++) { h ^= ((unsigned)c >> (8 * i)) & 0xFF; h *= 1099511628211ull; }
    char b[17]; snprintf(b, sizeof b, "%08x%08x", (unsigned)(h >> 32), (unsigned)h);
    return b;
}

}}
