#import "macos/MacBridge.h"
#import "macos/MacCandidatePanel.h"
#import "macos/MacConfigStore.h"
#import "macos/MacModeIcon.h"
#import "macos/MacSymbolPanel.h"
#include "test_runner.h"

#import <AppKit/AppKit.h>

TEST(MacBridgeUtf16RoundTrip) {
    using namespace zzhuyin::macos;

    // Empty, BMP Bopomofo/CJK, and surrogate pair (CJK Ext-B U+20000)
    const std::u16string empty;
    EXPECT_EQ(NSStringToU16String(U16StringToNSString(empty)), empty);

    const std::u16string bmp = u"ㄅㄆㄇㄈ 台灣繁體字";
    NSString* ns_bmp = U16StringToNSString(bmp);
    EXPECT_TRUE([ns_bmp isEqualToString:@"ㄅㄆㄇㄈ 台灣繁體字"]);
    EXPECT_EQ(NSStringToU16String(ns_bmp), bmp);

    const std::u16string extb = u"\xD840\xDC00"; // U+20000
    NSString* ns_extb = U16StringToNSString(extb);
    EXPECT_EQ(NSStringToU16String(ns_extb), extb);
}

TEST(MacBridgeSimplifiedConversion) {
    NSString* simp = zzhuyin::macos::ConvertToSimplifiedNSString(@"繁體中文輸入法");
    EXPECT_TRUE([simp isEqualToString:@"繁体中文输入法"]);
}

TEST(MacConfigStoreUserDefaultsRoundTrip) {
    using namespace zzhuyin;
    using namespace zzhuyin::macos;

    constexpr const char* kTestSuite = "com.buglife.inputmethod.ZZhuyin.UnitTest";
    MacConfigStore::Reset(kTestSuite);

    PersistedConfig in_cfg{};
    in_cfg.engine.layout = KeyboardLayout::GinYieh;
    in_cfg.engine.prompt_associate_phrase = true;
    in_cfg.engine.ignore_capslock = true;
    in_cfg.engine.output_simplified = true;
    in_cfg.engine.orientation = CandidateOrientation::Horizontal;
    in_cfg.engine.charset_filter.include_ext_a = true;
    in_cfg.ui.font_size_pt = 24;
    in_cfg.ui.theme_mode = ThemeMode::Dark;
    in_cfg.ui.dark_theme = true;

    EXPECT_TRUE(MacConfigStore::Save(in_cfg, kTestSuite));

    const PersistedConfig out_cfg = MacConfigStore::Load(kTestSuite);
    EXPECT_EQ(out_cfg.engine.layout, KeyboardLayout::GinYieh);
    EXPECT_TRUE(out_cfg.engine.prompt_associate_phrase);
    EXPECT_TRUE(out_cfg.engine.ignore_capslock);
    EXPECT_TRUE(out_cfg.engine.output_simplified);
    EXPECT_EQ(out_cfg.engine.orientation, CandidateOrientation::Horizontal);
    EXPECT_TRUE(out_cfg.engine.charset_filter.include_ext_a);
    EXPECT_EQ(out_cfg.ui.font_size_pt, 24);
    EXPECT_EQ(out_cfg.ui.theme_mode, ThemeMode::Dark);
    EXPECT_TRUE(out_cfg.ui.dark_theme);

    MacConfigStore::Reset(kTestSuite);
    const PersistedConfig after_reset = MacConfigStore::Load(kTestSuite);
    EXPECT_EQ(after_reset.engine.layout, KeyboardLayout::Standard);
    EXPECT_EQ(after_reset.ui.font_size_pt, 12);
    EXPECT_EQ(after_reset.ui.theme_mode, ThemeMode::System);
    EXPECT_FALSE(after_reset.ui.dark_theme);
}

TEST(MacBridgeNSEventAndEngineSession) {
    @autoreleasepool {
        NSEvent* key_5 = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                          location:NSZeroPoint
                                     modifierFlags:0
                                         timestamp:1.0
                                      windowNumber:0
                                           context:nil
                                        characters:@"5"
                       charactersIgnoringModifiers:@"5"
                                         isARepeat:NO
                                           keyCode:zzhuyin::macos::kvk::kAnsi5];
        EXPECT_TRUE(key_5 != nil);

        ZZhuyinEngineBridge* bridge = [[ZZhuyinEngineBridge alloc] initWithZDictPath:nil];
        EXPECT_FALSE(bridge.dictionaryLoaded);
        EXPECT_TRUE(bridge.nativeMode);

        EXPECT_TRUE([bridge willHandleEvent:key_5]);
        ZZhuyinBridgeOutput* out = [bridge processEvent:key_5];
        EXPECT_TRUE(out.handled);
        EXPECT_TRUE([out.composition isEqualToString:@"ㄓ"]);

        // Command+C should not be handled
        NSEvent* cmd_c = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                          location:NSZeroPoint
                                     modifierFlags:NSEventModifierFlagCommand
                                         timestamp:1.1
                                      windowNumber:0
                                           context:nil
                                        characters:@"c"
                       charactersIgnoringModifiers:@"c"
                                         isARepeat:NO
                                           keyCode:zzhuyin::macos::kvk::kAnsiC];
        EXPECT_FALSE([bridge willHandleEvent:cmd_c]);

        // Ctrl+Alt+, opens symbol keyboard
        NSEvent* sym_toggle = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                               location:NSZeroPoint
                                          modifierFlags:(NSEventModifierFlagControl | NSEventModifierFlagOption)
                                              timestamp:1.2
                                           windowNumber:0
                                                context:nil
                                             characters:@","
                            charactersIgnoringModifiers:@","
                                              isARepeat:NO
                                                keyCode:zzhuyin::macos::kvk::kAnsiComma];
        ZZhuyinBridgeOutput* sym_out = [bridge processEvent:sym_toggle];
        EXPECT_TRUE(sym_out.handled);
        EXPECT_TRUE(sym_out.symbolKeyboardActive);

        // On macOS, Shift short-press and Ctrl+Space must NOT toggle out of Chinese mode
        // (macOS uses the native ABC input source for English).
        [bridge reset];
        NSEvent* shift_down = [NSEvent keyEventWithType:NSEventTypeFlagsChanged
                                               location:NSZeroPoint
                                          modifierFlags:NSEventModifierFlagShift
                                              timestamp:2.0
                                           windowNumber:0
                                                context:nil
                                             characters:@""
                            charactersIgnoringModifiers:@""
                                              isARepeat:NO
                                                keyCode:zzhuyin::macos::kvk::kShift];
        NSEvent* shift_up = [NSEvent keyEventWithType:NSEventTypeFlagsChanged
                                             location:NSZeroPoint
                                        modifierFlags:0
                                            timestamp:2.1
                                         windowNumber:0
                                              context:nil
                                           characters:@""
                          charactersIgnoringModifiers:@""
                                            isARepeat:NO
                                              keyCode:zzhuyin::macos::kvk::kShift];
        EXPECT_FALSE([bridge processEvent:shift_down].handled);
        ZZhuyinBridgeOutput* after_shift = [bridge processEvent:shift_up];
        EXPECT_FALSE(after_shift.handled);
        EXPECT_FALSE(after_shift.modeChanged);
        EXPECT_TRUE(bridge.nativeMode);

        NSEvent* ctrl_space = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                               location:NSZeroPoint
                                          modifierFlags:NSEventModifierFlagControl
                                              timestamp:2.2
                                           windowNumber:0
                                                context:nil
                                             characters:@" "
                            charactersIgnoringModifiers:@" "
                                              isARepeat:NO
                                                keyCode:zzhuyin::macos::kvk::kSpace];
        EXPECT_FALSE([bridge willHandleEvent:ctrl_space]);
        EXPECT_FALSE([bridge processEvent:ctrl_space].handled);
        EXPECT_TRUE(bridge.nativeMode);

        // Symbol mouse commit closes symbol keyboard and commits text
        bridge.symbolKeyboardActive = YES;
        ZZhuyinBridgeOutput* commit_sym = [bridge commitSymbol:@"，"];
        EXPECT_TRUE(commit_sym.handled);
        EXPECT_FALSE(commit_sym.symbolKeyboardActive);
        EXPECT_TRUE([commit_sym.commitText isEqualToString:@"，"]);
    }
}

TEST(MacCandidatePanelPositioningNearCaret) {
    using zzhuyin::macos::ComputeCandidateFrameNearCaret;

    const NSRect screen = NSMakeRect(0, 40, 1440, 860); // 40pt Dock at bottom
    const NSSize panel = NSMakeSize(180, 220);

    // 1. Normal placement: below caret
    const NSRect caretMid = NSMakeRect(300, 500, 1, 20);
    const NSRect f1 = ComputeCandidateFrameNearCaret(caretMid, panel, screen);
    EXPECT_EQ(f1.origin.x, 300.0);
    EXPECT_EQ(f1.origin.y, 500.0 - 220.0 - 4.0);

    // 2. Near bottom edge (Dock): flips above caret
    const NSRect caretLow = NSMakeRect(300, 100, 1, 20);
    const NSRect f2 = ComputeCandidateFrameNearCaret(caretLow, panel, screen);
    EXPECT_EQ(f2.origin.x, 300.0);
    EXPECT_EQ(f2.origin.y, 120.0 + 4.0);

    // 3. Near right edge: clamps horizontally inside screen
    const NSRect caretRight = NSMakeRect(1350, 500, 1, 20);
    const NSRect f3 = ComputeCandidateFrameNearCaret(caretRight, panel, screen);
    EXPECT_EQ(f3.origin.x, 1440.0 - 180.0);
    EXPECT_EQ(f3.origin.y, 500.0 - 220.0 - 4.0);

    // 4. Secondary monitor with negative X origin
    const NSRect leftScreen = NSMakeRect(-1920, 0, 1920, 1080);
    const NSRect caretLeft = NSMakeRect(-1950, 600, 1, 20);
    const NSRect f4 = ComputeCandidateFrameNearCaret(caretLeft, panel, leftScreen);
    EXPECT_EQ(f4.origin.x, -1920.0);
}

TEST(MacModeIconRendering) {
    @autoreleasepool {
        NSImage* trad = zzhuyin::macos::RenderModeIcon(true, false, false);
        NSImage* simp = zzhuyin::macos::RenderModeIcon(true, true, true);
        NSImage* eng  = zzhuyin::macos::RenderModeIcon(false, false, false);

        EXPECT_TRUE(trad != nil && !trad.isTemplate);
        EXPECT_TRUE(simp != nil && !simp.isTemplate);
        EXPECT_TRUE(eng != nil && !eng.isTemplate);
        EXPECT_EQ(trad.size.width, 16.0);
        EXPECT_EQ(trad.size.height, 16.0);
    }
}
