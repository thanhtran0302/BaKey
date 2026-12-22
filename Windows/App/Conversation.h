// Per-conversation memory: which chat is open in a messaging app, told from what the app shows. Plain text rules only
// (no Windows calls), so Tests/conversation_test.cpp runs them anywhere; Site.cpp reads the texts.
#pragma once
#include <string>
namespace vikey { namespace conversation {

/// How a messaging app tells which chat is open.
enum Source {
    NONE,       // not a messaging app
    TITLE,      // the window title carries the chat's name (Telegram, Discord, Slack, Teams)
    WHATSAPP,   // the header of the open chat, read through UI Automation (the title is only "WhatsApp")
    FIELD,      // the name of the message field ("Message to Alice"), when the app gives it one
};
Source sourceOfApp(const std::wstring& exe);
/// Same for a messaging site open in a browser. The sites whose address names the chat are in chatFromUrl().
Source sourceOfHost(const std::wstring& host);

/// The chat named by a window title, without the unread count and the app's own name; empty when it names none.
std::wstring chatFromTitle(const std::wstring& title);
/// The part of a messaging site's address that names the chat (messenger.com/t/123 -> "123"); empty when none does.
/// `url` is as the address bar shows it, with or without https://.
std::wstring chatFromUrl(const std::wstring& host, const std::wstring& url);
/// Text without invisible direction marks and outer spaces.
std::wstring clean(const std::wstring& s);
/// The name WhatsApp gives an icon ("default-contact-refreshed"): not a contact's name.
bool looksLikeIcon(const std::wstring& s);
/// What is stored instead of the chat's name: 16 hex digits.
std::string fingerprint(const std::wstring& chat);

}}
