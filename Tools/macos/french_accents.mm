// French accents on the Mac ("tres" -> "très"): real callback and engine, keys sent to an offscreen AppKit field.
#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>
#include "Engine.h"

extern "C" {
    void VikeyInit();
    void RequestNewSession();
    void OnActiveAppChanged();
    CGEventRef VikeyEventCallback(CGEventTapProxy, CGEventType, CGEventRef, void*);
}
extern int vPerformLayoutCompat;
static NSTextView* editor;

@interface FrontAppFixture : NSObject
@property(nonatomic, copy) NSString* bundleIdentifier;
@property(nonatomic, copy) NSString* localizedName;
@property(nonatomic) pid_t processIdentifier;
@end
@implementation FrontAppFixture
@end

CFArrayRef CGWindowListCopyWindowInfo(CGWindowListOption, CGWindowID) { return (CFArrayRef)CFBridgingRetain(@[]); }
void CGEventTapPostEvent(CGEventTapProxy, CGEventRef event) {
    if (CGEventGetType(event) != kCGEventKeyDown) return;
    if (CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode) == KEY_DELETE) { [editor deleteBackward:nil]; return; }
    UniChar text[20]; UniCharCount n = 0;
    CGEventKeyboardGetUnicodeString(event, 20, &n, text);
    [editor insertText:[NSString stringWithCharacters:text length:n] replacementRange:NSMakeRange(NSNotFound, 0)];
}

static void press(CGKeyCode key, CGEventFlags flags, NSString* text, bool repeat = false) {
    CGEventSourceRef source = CGEventSourceCreate(kCGEventSourceStateHIDSystemState);
    CGEventRef event = CGEventCreateKeyboardEvent(source, key, true);
    CGEventSetFlags(event, flags);
    if (repeat) CGEventSetIntegerValueField(event, kCGKeyboardEventAutorepeat, 1);
    if (VikeyEventCallback(nullptr, kCGEventKeyDown, event, nullptr)) {
        if (key == KEY_DELETE) [editor deleteBackward:nil];
        else if (text.length) [editor insertText:text replacementRange:NSMakeRange(NSNotFound, 0)];
    }
    CFRelease(event); CFRelease(source);
}
/// "<" is Backspace, "`" is ⌥E then E (é from the dead key), "~" is E held down (the menu of accents swallows the
/// repeats), anything else is typed on a US keyboard.
static void type(NSString* keys) {
    static NSString* shifted = @"!)?:\"", *bases = @"10/;'";
    for (NSUInteger i = 0; i < keys.length; i++) {
        unichar c = [keys characterAtIndex:i];
        NSString* s = [NSString stringWithCharacters:&c length:1];
        if (c == '<') { press(KEY_DELETE, 0, nil); continue; }
        if (c == '~') { press(KEY_E, 0, @"e"); for (int r = 0; r < 3; r++) press(KEY_E, 0, nil, true); continue; }
        if (c == '`') { press(KEY_E, kCGEventFlagMaskAlternate, nil); press(KEY_E, 0, @"é"); continue; }
        unichar base = c; bool shift = false;
        if (c >= 'A' && c <= 'Z') { base = c + 32; shift = true; }
        NSUInteger at = [shifted rangeOfString:s].location;
        if (at != NSNotFound) { base = [bases characterAtIndex:at]; shift = true; }
        CGKeyCode key = 0xFFFF;
        for (CGKeyCode k = 0; k < 128; k++) if (keyCodeToCharacter(k) == base) { key = k; break; }
        if (key == 0xFFFF) { fprintf(stderr, "no key for U+%04X\n", (unsigned)c); exit(2); }
        press(key, shift ? kCGEventFlagMaskShift : 0, s);
    }
}

int main(int argc, char** argv) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        editor = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 400, 36)];
        FrontAppFixture* app = [FrontAppFixture new];
        app.bundleIdentifier = @"com.apple.TextEdit";
        method_setImplementation(class_getInstanceMethod(NSWorkspace.class, @selector(frontmostApplication)),
                                 imp_implementationWithBlock(^id(NSWorkspace* w) { return app; }));
        VikeyInit();
        vTelexStyle = 0; vPerformLayoutCompat = 0; vOtherLanguage = 0; vUseSmartSwitchKey = 0;
        vCheckSpelling = 1; vRestoreIfWrongSpelling = 1; vUseModernOrthography = 1; vFrench = 1; vTeencode = 1; vSetCheckSpelling();

        if (argc > 1) {   // a file of messages: prints what each gives, to compare with Engine/Driver (trisim --french --accents)
            for (NSString* line in [[NSString stringWithContentsOfFile:@(argv[1]) encoding:NSUTF8StringEncoding error:nil] componentsSeparatedByString:@"\n"]) {
                if (!line.length) continue;
                vAutoSwitchByTyping = 1; vFrenchAccents = 1; editor.string = @"";
                OnActiveAppChanged(); vLanguage = 1; RequestNewSession();
                type(line);
                printf("%s\n", editor.string.UTF8String);
            }
            [NSUserDefaults.standardUserDefaults removePersistentDomainForName:NSProcessInfo.processInfo.processName];
            return 0;
        }

        struct Case { int lang, accents, workaround; NSString *keys, *want; int langAfter; } cases[] = {
            {0, 1, 1, @"tres ", @"très ", 0},                 {0, 1, 0, @"tres ", @"très ", 0},
            {0, 1, 1, @"Tres bien, etait ", @"Très bien, était ", 0},
            {0, 1, 1, @"l'hotel ", @"l'hôtel ", 0},           {0, 1, 1, @"voila!", @"voilà!", 0},
            {0, 1, 1, @"tres.", @"tres.", 0},                 {0, 1, 1, @"the cafe ", @"the cafe ", 0},
            {0, 1, 1, @"tres <", @"très", 0},                 {0, 1, 1, @"tres <<", @"tres", 0},
            {0, 1, 1, @"tres << ", @"tres ", 0},              {0, 0, 1, @"tres ", @"tres ", 0},
            {0, 1, 1, @"t`te ", @"téte ", 0},                 // ⌥E in the word: the letters after it are left alone
            {0, 1, 1, @"bonjour ", @"bonjour ", 0},
            {1, 1, 1, @"tres ", @"très ", 0},                 {1, 1, 0, @"tres ", @"très ", 0},
            {1, 1, 1, @"hopital ", @"hôpital ", 0},           {1, 1, 1, @"role ", @"role ", 1},   // alone: maybe English
            {1, 1, 1, @"l'hopital <<", @"l'hopital", -1},     {1, 1, 1, @"theatre ", @"theatre ", 1},
            {1, 1, 1, @"t~", @"te", 1},                       {0, 1, 1, @"t~te ", @"tete ", 0},
            {1, 1, 1, @"etait ", @"était ", 0},               {1, 1, 1, @"ca ", @"ca ", 1},
            {1, 1, 1, @"xin chaof ", @"xin chào ", 1},        {1, 1, 1, @"dduwowcj ", @"được ", 1},
            {1, 0, 1, @"role ", @"role ", -1},
        };
        int failed = 0;
        for (const Case& c : cases) {
            vLanguage = c.lang; vAutoSwitchByTyping = 1; vFrenchAccents = c.accents; vFixRecommendBrowser = c.workaround;
            editor.string = @"";
            OnActiveAppChanged(); vLanguage = c.lang; RequestNewSession();
            type(c.keys);
            bool ok = [editor.string isEqualToString:c.want] && (c.langAfter < 0 || vLanguage == c.langAfter);
            if (!ok) failed++;
            printf("%s %s mode, accents %d: \"%s\" -> \"%s\" (want \"%s\"), mode after %d\n", ok ? "PASS" : "FAIL", c.lang ? "VI" : "EN",
                   c.accents, c.keys.UTF8String, editor.string.UTF8String, c.want.UTF8String, vLanguage);
        }
        [NSUserDefaults.standardUserDefaults removePersistentDomainForName:NSProcessInfo.processInfo.processName];
        return failed ? 1 : 0;
    }
}
