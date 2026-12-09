#import "macos/MacSettingsWindow.h"

#include "core/key_mapper.h"
#include "core/types.h"
#import "macos/MacBridge.h"
#include "macos/MacConfigStore.h"
#import "macos/MacUpdateChecker.h"
#include "shared/update_checker.h"

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <algorithm>
#include <cmath>
#include <vector>

NSNotificationName const ZZhuyinConfigDidChangeNotification = @"ZZhuyinConfigDidChangeNotification";

namespace {

struct FontChoice {
    const char* title;
    int pt;
};

constexpr FontChoice kFontChoices[] = {
    {"系統預設 (100%)", 12},
    {"較大 (125%)",     15},
    {"大 (150%)",       18},
    {"超大 (200%)",     24},
};

NSInteger FontSizeToIndex(int pt) {
    NSInteger bestIdx = 0;
    int bestDiff = 1000;
    for (size_t i = 0; i < std::size(kFontChoices); ++i) {
        int diff = std::abs(kFontChoices[i].pt - pt);
        if (diff < bestDiff) {
            bestDiff = diff;
            bestIdx = static_cast<NSInteger>(i);
        }
    }
    return bestIdx;
}

NSTextField* MakeLabel(NSString* text, NSRect frame, BOOL bold = NO) {
    NSTextField* lbl = [[NSTextField alloc] initWithFrame:frame];
    lbl.stringValue = text;
    lbl.bezeled = NO;
    lbl.drawsBackground = NO;
    lbl.editable = NO;
    lbl.selectable = NO;
    lbl.font = bold
        ? [NSFont systemFontOfSize:12.5 weight:NSFontWeightSemibold]
        : [NSFont systemFontOfSize:12.5 weight:NSFontWeightRegular];
    return lbl;
}

NSColor* Rgba(int r, int g, int b, CGFloat a = 1.0) {
    return [NSColor colorWithSRGBRed:r / 255.0 green:g / 255.0 blue:b / 255.0 alpha:a];
}

NSColor* ColorFromRgbHex(uint32_t rgb) {
    return Rgba(
        static_cast<int>((rgb >> 16) & 0xFFu),
        static_cast<int>((rgb >> 8) & 0xFFu),
        static_cast<int>(rgb & 0xFFu));
}

uint32_t RgbHexFromColor(NSColor* color, uint32_t fallback) {
    if (!color) return fallback;
    NSColor* srgb = [color colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
    if (!srgb) return fallback;
    const uint32_t r = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(srgb.redComponent * 255.0)), 0, 255));
    const uint32_t g = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(srgb.greenComponent * 255.0)), 0, 255));
    const uint32_t b = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(srgb.blueComponent * 255.0)), 0, 255));
    return (r << 16) | (g << 8) | b;
}

NSString* BopomofoForKey(zzhuyin::KeyboardLayout layout, char ascii) {
    auto mapped = zzhuyin::KeyMapper::MapBopomofo(layout, static_cast<char16_t>(ascii));
    if (!mapped.has_value()) {
        return nil;
    }
    char16_t ch = 0;
    switch (mapped->slot) {
        case zzhuyin::BopomofoSlot::Initial:
            if (mapped->value < zzhuyin::kInitialChars.size()) ch = zzhuyin::kInitialChars[mapped->value];
            break;
        case zzhuyin::BopomofoSlot::Medial:
            if (mapped->value < zzhuyin::kMedialChars.size()) ch = zzhuyin::kMedialChars[mapped->value];
            break;
        case zzhuyin::BopomofoSlot::Final:
            if (mapped->value < zzhuyin::kFinalChars.size()) ch = zzhuyin::kFinalChars[mapped->value];
            break;
        case zzhuyin::BopomofoSlot::Tone:
            if (mapped->value == 1) return @"一聲";
            if (mapped->value < zzhuyin::kToneChars.size()) ch = zzhuyin::kToneChars[mapped->value];
            break;
    }
    if (ch == 0) return nil;
    return zzhuyin::macos::U16StringToNSString(std::u16string(1, ch));
}

} // namespace

// ============================================================================
// Live 5-Row Bopomofo Keyboard Preview View
// ============================================================================
@interface ZZhuyinKeyboardPreviewView : NSView
@property (nonatomic, assign) zzhuyin::KeyboardLayout layout;
@property (nonatomic, assign) BOOL darkTheme;
@end

@implementation ZZhuyinKeyboardPreviewView

- (BOOL)isFlipped {
    return YES;
}

- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    NSRect bounds = self.bounds;

    NSColor* bgCol     = _darkTheme ? Rgba(36, 36, 36)   : Rgba(242, 242, 242);
    NSColor* keyBg     = _darkTheme ? Rgba(56, 56, 56)   : Rgba(255, 255, 255);
    NSColor* keyMutBg  = _darkTheme ? Rgba(46, 46, 46)   : Rgba(236, 236, 236);
    NSColor* keyBrd    = _darkTheme ? Rgba(88, 88, 88)   : Rgba(184, 184, 184);
    NSColor* enCol     = _darkTheme ? Rgba(165, 165, 165): Rgba(110, 110, 110);
    NSColor* bpmCol    = _darkTheme ? Rgba(94, 234, 212) : Rgba(15, 118, 110);
    NSColor* toneCol   = _darkTheme ? Rgba(251, 191, 36) : Rgba(194, 65, 12);

    NSBezierPath* outer = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(bounds, 0.5, 0.5)
                                                          xRadius:6.0
                                                          yRadius:6.0];
    [bgCol setFill];
    [outer fill];
    [keyBrd setStroke];
    outer.lineWidth = 1.0;
    [outer stroke];

    struct KeySpec {
        const char* label;
        char mapChar;
        double units;
    };

    const std::vector<std::vector<KeySpec>> rows = {
        {
            {"`", 0, 1.0}, {"1", '1', 1.0}, {"2", '2', 1.0}, {"3", '3', 1.0}, {"4", '4', 1.0},
            {"5", '5', 1.0}, {"6", '6', 1.0}, {"7", '7', 1.0}, {"8", '8', 1.0}, {"9", '9', 1.0},
            {"0", '0', 1.0}, {"-", '-', 1.0}, {"=", '=', 1.0}, {"⌫", 0, 1.8},
        },
        {
            {"Tab", 0, 1.4}, {"Q", 'q', 1.0}, {"W", 'w', 1.0}, {"E", 'e', 1.0}, {"R", 'r', 1.0},
            {"T", 't', 1.0}, {"Y", 'y', 1.0}, {"U", 'u', 1.0}, {"I", 'i', 1.0}, {"O", 'o', 1.0},
            {"P", 'p', 1.0}, {"[", '[', 1.0}, {"]", ']', 1.0}, {"\\", 0, 1.4},
        },
        {
            {"Caps", 0, 1.7}, {"A", 'a', 1.0}, {"S", 's', 1.0}, {"D", 'd', 1.0}, {"F", 'f', 1.0},
            {"G", 'g', 1.0}, {"H", 'h', 1.0}, {"J", 'j', 1.0}, {"K", 'k', 1.0}, {"L", 'l', 1.0},
            {";", ';', 1.0}, {"'", '\'', 1.0}, {"Enter", 0, 2.1},
        },
        {
            {"Shift", 0, 2.2}, {"Z", 'z', 1.0}, {"X", 'x', 1.0}, {"C", 'c', 1.0}, {"V", 'v', 1.0},
            {"B", 'b', 1.0}, {"N", 'n', 1.0}, {"M", 'm', 1.0}, {",", ',', 1.0}, {".", '.', 1.0},
            {"/", '/', 1.0}, {"Shift", 0, 2.6},
        },
        {
            {"Ctrl", 0, 1.5}, {"Opt", 0, 1.3}, {"Cmd", 0, 1.5},
            {"Space", ' ', 6.2},
            {"Cmd", 0, 1.5}, {"Opt", 0, 1.3}, {"Ctrl", 0, 1.5},
        },
    };

    constexpr CGFloat kPad = 8.0;
    constexpr CGFloat kGap = 3.0;
    const CGFloat availW = bounds.size.width - kPad * 2.0;
    const CGFloat availH = bounds.size.height - kPad * 2.0;
    const CGFloat rowH = std::floor((availH - kGap * 4.0) / 5.0);

    NSFont* enFont  = [NSFont systemFontOfSize:8.5 weight:NSFontWeightMedium];
    NSFont* bpmFont = [NSFont systemFontOfSize:11.5 weight:NSFontWeightSemibold];
    NSFont* spFont  = [NSFont systemFontOfSize:9.5 weight:NSFontWeightMedium];

    for (size_t r = 0; r < rows.size(); ++r) {
        const auto& row = rows[r];
        double totalUnits = 0.0;
        for (const auto& k : row) totalUnits += k.units;
        const double unitW =
            (static_cast<double>(availW) - kGap * static_cast<double>(row.size() - 1)) / totalUnits;

        double x = static_cast<double>(kPad);
        const CGFloat y = kPad + static_cast<CGFloat>(r) * (rowH + kGap);

        for (size_t c = 0; c < row.size(); ++c) {
            const auto& k = row[c];
            const CGFloat x1 = std::floor(x);
            const CGFloat x2 = (c + 1 == row.size())
                ? (bounds.size.width - kPad)
                : std::floor(x + k.units * unitW);
            x += k.units * unitW + kGap;

            NSRect rc = NSMakeRect(x1, y, std::max<CGFloat>(1.0, x2 - x1), rowH);
            NSString* bpm = (k.mapChar != 0) ? BopomofoForKey(_layout, k.mapChar) : nil;
            auto mappedOpt = (k.mapChar != 0)
                ? zzhuyin::KeyMapper::MapBopomofo(_layout, static_cast<char16_t>(k.mapChar))
                : std::nullopt;
            const BOOL isTone = mappedOpt.has_value() && mappedOpt->slot == zzhuyin::BopomofoSlot::Tone;

            NSBezierPath* kp = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(rc, 0.5, 0.5)
                                                               xRadius:4.0
                                                               yRadius:4.0];
            [(bpm ? keyBg : keyMutBg) setFill];
            [kp fill];
            [keyBrd setStroke];
            kp.lineWidth = 0.75;
            [kp stroke];

            NSString* lbl = [NSString stringWithUTF8String:k.label];
            if (k.mapChar == ' ') {
                NSString* spText = @"Space (一聲)";
                NSDictionary* attrs = @{
                    NSFontAttributeName: spFont,
                    NSForegroundColorAttributeName: toneCol,
                };
                NSSize sz = [spText sizeWithAttributes:attrs];
                [spText drawAtPoint:NSMakePoint(
                    rc.origin.x + std::floor((rc.size.width - sz.width) * 0.5),
                    rc.origin.y + std::floor((rc.size.height - sz.height) * 0.5))
                    withAttributes:attrs];
            } else {
                NSDictionary* enAttrs = @{
                    NSFontAttributeName: enFont,
                    NSForegroundColorAttributeName: enCol,
                };
                if (bpm) {
                    [lbl drawAtPoint:NSMakePoint(rc.origin.x + 3.0, rc.origin.y + 1.5)
                      withAttributes:enAttrs];
                    NSDictionary* bpmAttrs = @{
                        NSFontAttributeName: bpmFont,
                        NSForegroundColorAttributeName: isTone ? toneCol : bpmCol,
                    };
                    NSSize bsz = [bpm sizeWithAttributes:bpmAttrs];
                    [bpm drawAtPoint:NSMakePoint(
                        NSMaxX(rc) - bsz.width - 3.0,
                        NSMaxY(rc) - bsz.height - 1.5)
                        withAttributes:bpmAttrs];
                } else {
                    NSSize esz = [lbl sizeWithAttributes:enAttrs];
                    [lbl drawAtPoint:NSMakePoint(
                        rc.origin.x + std::floor((rc.size.width - esz.width) * 0.5),
                        rc.origin.y + std::floor((rc.size.height - esz.height) * 0.5))
                        withAttributes:enAttrs];
                }
            }
        }
    }
}

@end

// ============================================================================
// Live Candidate Appearance Preview View (Light & Dark)
// ============================================================================
@interface ZZhuyinCandidatePreviewView : NSView
@property (nonatomic, copy, nullable) NSString* fontFamily;
@property (nonatomic, assign) uint32_t lightBgRgb;
@property (nonatomic, assign) uint32_t lightTextRgb;
@property (nonatomic, assign) uint32_t darkBgRgb;
@property (nonatomic, assign) uint32_t darkTextRgb;
@end

@implementation ZZhuyinCandidatePreviewView

- (BOOL)isFlipped {
    return YES;
}

- (NSFont*)previewFont {
    if (_fontFamily && _fontFamily.length > 0) {
        NSFont* f = [NSFont fontWithName:_fontFamily size:13.0];
        if (!f) {
            f = [[NSFontManager sharedFontManager] fontWithFamily:_fontFamily
                                                           traits:0
                                                           weight:5
                                                             size:13.0];
        }
        if (f) return f;
    }
    return [NSFont systemFontOfSize:13.0 weight:NSFontWeightRegular];
}

- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    NSRect b = self.bounds;
    const CGFloat gap = 12.0;
    const CGFloat halfW = std::floor((b.size.width - gap) * 0.5);
    const CGFloat capH = 18.0;
    NSFont* capFont = [NSFont systemFontOfSize:11.0 weight:NSFontWeightMedium];
    NSFont* itemFont = [self previewFont];

    auto drawCard = [&](CGFloat x, NSString* caption, uint32_t bgRgb, uint32_t textRgb, BOOL isDarkCard) {
        NSDictionary* capAttrs = @{
            NSFontAttributeName: capFont,
            NSForegroundColorAttributeName: [NSColor secondaryLabelColor],
        };
        [caption drawAtPoint:NSMakePoint(x, 0.0) withAttributes:capAttrs];

        NSRect card = NSMakeRect(x, capH + 2.0, halfW, b.size.height - capH - 4.0);
        NSBezierPath* path = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(card, 0.5, 0.5)
                                                             xRadius:6.0
                                                             yRadius:6.0];
        [ColorFromRgbHex(bgRgb) setFill];
        [path fill];
        [(isDarkCard ? Rgba(74, 74, 74) : Rgba(200, 200, 200)) setStroke];
        path.lineWidth = 1.0;
        [path stroke];

        NSArray<NSString*>* samples = @[@"1. 注", @"2. 音", @"3. 简", @"4. 体"];
        const CGFloat pad = 6.0;
        const CGFloat cellW = (card.size.width - pad * 2.0) * 0.5;
        const CGFloat cellH = (card.size.height - pad * 2.0) * 0.5;
        for (NSUInteger i = 0; i < samples.count; ++i) {
            const CGFloat col = static_cast<CGFloat>(i % 2);
            const CGFloat row = static_cast<CGFloat>(i / 2);
            NSRect cell = NSMakeRect(
                card.origin.x + pad + col * cellW,
                card.origin.y + pad + row * cellH,
                cellW - 2.0,
                cellH - 2.0);
            NSColor* fg = ColorFromRgbHex(textRgb);
            if (i == 0) {
                NSBezierPath* sel = [NSBezierPath bezierPathWithRoundedRect:cell xRadius:4.0 yRadius:4.0];
                [(isDarkCard ? Rgba(15, 118, 110) : Rgba(0, 120, 215)) setFill];
                [sel fill];
                fg = [NSColor whiteColor];
            }
            NSDictionary* attrs = @{
                NSFontAttributeName: itemFont,
                NSForegroundColorAttributeName: fg,
            };
            NSSize sz = [samples[i] sizeWithAttributes:attrs];
            [samples[i] drawAtPoint:NSMakePoint(
                cell.origin.x + 5.0,
                cell.origin.y + std::floor((cell.size.height - sz.height) * 0.5))
                     withAttributes:attrs];
        }
    };

    drawCard(0.0, @"淺色主題預覽", _lightBgRgb, _lightTextRgb, NO);
    drawCard(halfW + gap, @"深色主題預覽", _darkBgRgb, _darkTextRgb, YES);
}

@end

// ============================================================================
// MacSettingsWindowController
// ============================================================================
@implementation MacSettingsWindowController {
    zzhuyin::PersistedConfig _cfg;
    void (^_onSaved)(const zzhuyin::PersistedConfig&);

    // General tab controls
    NSPopUpButton* _cmbFontSize;
    NSPopUpButton* _cmbOrientation;
    NSPopUpButton* _cmbTheme;
    NSButton* _chkAssociate;
    NSTextField* _lblAssocPageKey;
    NSPopUpButton* _cmbAssocPageKey;
    NSButton* _chkIgnoreCapsLock;
    NSButton* _radTraditional;
    NSButton* _radSimplified;

    // Candidate appearance tab controls
    NSPopUpButton* _cmbCandFont;
    std::vector<std::string> _candFontValues;
    NSColorWell* _cwLightText;
    NSColorWell* _cwLightBg;
    NSColorWell* _cwDarkText;
    NSColorWell* _cwDarkBg;
    ZZhuyinCandidatePreviewView* _candPreview;

    // Advanced tab controls
    NSButton* _chkPunctuation;
    NSButton* _chkWarningBeep;

    // Keyboard tab controls
    NSPopUpButton* _cmbLayout;
    ZZhuyinKeyboardPreviewView* _kbdPreview;

    // Profile tab controls
    NSTextField* _lblDictStatus;

    // About tab controls
    NSButton* _btnCheckUpdate;
    NSTextField* _lblUpdateStatus;
    BOOL _checkingUpdate;

    // Charset sheet controls
    NSWindow* _charsetSheet;
    NSButton* _radBig5;
    NSButton* _radUnicode;
    NSButton* _chkExtA;
    NSButton* _chkExtB;
    NSButton* _chkHkscs;
    NSButton* _chkCns;
}

+ (instancetype)sharedController {
    static MacSettingsWindowController* s_instance = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        s_instance = [[MacSettingsWindowController alloc] init];
    });
    return s_instance;
}

- (instancetype)init {
    NSRect frame = NSMakeRect(0, 0, 540, 480);
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable;
    NSWindow* win = [[NSWindow alloc] initWithContentRect:frame
                                                styleMask:style
                                                  backing:NSBackingStoreBuffered
                                                    defer:NO];
    win.title = @"Z注音 設定";
    win.releasedWhenClosed = NO;
    [win center];

    self = [super initWithWindow:win];
    if (self) {
        [self buildUI];
    }
    return self;
}

- (void)buildUI {
    NSView* root = self.window.contentView;
    const CGFloat w = root.bounds.size.width;
    const CGFloat h = root.bounds.size.height;

    NSTabView* tabView = [[NSTabView alloc] initWithFrame:NSMakeRect(16, 56, w - 32, h - 72)];

    NSTabViewItem* tabGeneral = [[NSTabViewItem alloc] initWithIdentifier:@"general"];
    tabGeneral.label = @"一般";
    tabGeneral.view = [self buildGeneralTabWithSize:NSMakeSize(w - 48, h - 110)];
    [tabView addTabViewItem:tabGeneral];

    NSTabViewItem* tabCandidate = [[NSTabViewItem alloc] initWithIdentifier:@"candidate"];
    tabCandidate.label = @"候選字";
    tabCandidate.view = [self buildCandidateTabWithSize:NSMakeSize(w - 48, h - 110)];
    [tabView addTabViewItem:tabCandidate];

    NSTabViewItem* tabAdvanced = [[NSTabViewItem alloc] initWithIdentifier:@"advanced"];
    tabAdvanced.label = @"進階";
    tabAdvanced.view = [self buildAdvancedTabWithSize:NSMakeSize(w - 48, h - 110)];
    [tabView addTabViewItem:tabAdvanced];

    NSTabViewItem* tabKeyboard = [[NSTabViewItem alloc] initWithIdentifier:@"keyboard"];
    tabKeyboard.label = @"鍵盤";
    tabKeyboard.view = [self buildKeyboardTabWithSize:NSMakeSize(w - 48, h - 110)];
    [tabView addTabViewItem:tabKeyboard];

    NSTabViewItem* tabProfile = [[NSTabViewItem alloc] initWithIdentifier:@"profile"];
    tabProfile.label = @"設定檔";
    tabProfile.view = [self buildProfileTabWithSize:NSMakeSize(w - 48, h - 110)];
    [tabView addTabViewItem:tabProfile];

    NSTabViewItem* tabAbout = [[NSTabViewItem alloc] initWithIdentifier:@"about"];
    tabAbout.label = @"關於";
    tabAbout.view = [self buildAboutTabWithSize:NSMakeSize(w - 48, h - 110)];
    [tabView addTabViewItem:tabAbout];

    [root addSubview:tabView];

    NSButton* btnCancel = [NSButton buttonWithTitle:@"取消"
                                             target:self
                                             action:@selector(onCancelClicked:)];
    btnCancel.frame = NSMakeRect(w - 290, 14, 84, 30);
    btnCancel.keyEquivalent = @"\033";
    [root addSubview:btnCancel];

    NSButton* btnApply = [NSButton buttonWithTitle:@"套用"
                                            target:self
                                            action:@selector(onApplyClicked:)];
    btnApply.frame = NSMakeRect(w - 196, 14, 84, 30);
    [root addSubview:btnApply];

    NSButton* btnOk = [NSButton buttonWithTitle:@"確定"
                                         target:self
                                         action:@selector(onOkClicked:)];
    btnOk.frame = NSMakeRect(w - 102, 14, 86, 30);
    btnOk.keyEquivalent = @"\r";
    [root addSubview:btnOk];
}

- (NSView*)buildGeneralTabWithSize:(NSSize)sz {
    NSView* v = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, sz.width, sz.height)];
    CGFloat y = sz.height - 42;

    [v addSubview:MakeLabel(@"候選字窗字型大小：", NSMakeRect(20, y, 140, 22))];
    _cmbFontSize = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(168, y - 2, 180, 26) pullsDown:NO];
    for (const auto& fc : kFontChoices) {
        [_cmbFontSize addItemWithTitle:[NSString stringWithUTF8String:fc.title]];
    }
    [v addSubview:_cmbFontSize];
    y -= 38;

    [v addSubview:MakeLabel(@"候選字窗方向：", NSMakeRect(20, y, 140, 22))];
    _cmbOrientation = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(168, y - 2, 180, 26) pullsDown:NO];
    [_cmbOrientation addItemsWithTitles:@[@"橫排", @"直排"]];
    [v addSubview:_cmbOrientation];
    y -= 38;

    [v addSubview:MakeLabel(@"外觀主題：", NSMakeRect(20, y, 140, 22))];
    _cmbTheme = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(168, y - 2, 180, 26) pullsDown:NO];
    [_cmbTheme addItemsWithTitles:@[@"跟隨系統 (System)", @"淺色 (Light)", @"深色 (Dark)"]];
    _cmbTheme.target = self;
    _cmbTheme.action = @selector(onThemeSelectionChanged:);
    [v addSubview:_cmbTheme];
    y -= 42;

    _chkAssociate = [NSButton checkboxWithTitle:@"提示相關字詞（使用 Shift + 1~9 選詞）"
                                         target:self
                                         action:@selector(onAssociateCheckboxChanged:)];
    _chkAssociate.frame = NSMakeRect(20, y, 360, 22);
    [v addSubview:_chkAssociate];
    y -= 32;

    _lblAssocPageKey = MakeLabel(@"相關字詞換頁鍵：", NSMakeRect(38, y, 122, 22));
    [v addSubview:_lblAssocPageKey];
    _cmbAssocPageKey = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(168, y - 2, 180, 26) pullsDown:NO];
    [_cmbAssocPageKey addItemsWithTitles:@[@"Space", @"Enter", @"Tab"]];
    [v addSubview:_cmbAssocPageKey];
    y -= 34;

    _chkIgnoreCapsLock = [NSButton checkboxWithTitle:@"忽略 Caps Lock 狀態（中文模式不受影響）"
                                              target:nil
                                              action:nil];
    _chkIgnoreCapsLock.frame = NSMakeRect(20, y, 360, 22);
    [v addSubview:_chkIgnoreCapsLock];
    y -= 34;

    [v addSubview:MakeLabel(@"輸出字種：", NSMakeRect(20, y, 90, 22))];
    _radTraditional = [NSButton radioButtonWithTitle:@"繁體字"
                                              target:self
                                              action:@selector(onScriptRadioChanged:)];
    _radTraditional.frame = NSMakeRect(118, y, 90, 22);
    [v addSubview:_radTraditional];

    _radSimplified = [NSButton radioButtonWithTitle:@"簡體字"
                                             target:self
                                             action:@selector(onScriptRadioChanged:)];
    _radSimplified.frame = NSMakeRect(216, y, 90, 22);
    [v addSubview:_radSimplified];
    y -= 38;

    NSButton* btnCharset = [NSButton buttonWithTitle:@"字元集設定..."
                                              target:self
                                              action:@selector(onOpenCharsetSheet:)];
    btnCharset.frame = NSMakeRect(20, std::max<CGFloat>(10.0, y), 130, 28);
    [v addSubview:btnCharset];

    return v;
}

- (NSView*)buildCandidateTabWithSize:(NSSize)sz {
    NSView* v = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, sz.width, sz.height)];
    CGFloat y = sz.height - 38;

    [v addSubview:MakeLabel(@"候選字字型：", NSMakeRect(20, y, 100, 22), YES)];
    _cmbCandFont = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(126, y - 2, 240, 26) pullsDown:NO];
    _candFontValues.clear();
    _candFontValues.emplace_back("");
    [_cmbCandFont addItemWithTitle:@"系統預設"];
    NSArray<NSString*>* macFamilies =
        [[[NSFontManager sharedFontManager] availableFontFamilies]
            sortedArrayUsingSelector:@selector(localizedCaseInsensitiveCompare:)];
    for (NSString* fam in macFamilies) {
        if (fam.length == 0 || [fam hasPrefix:@"."]) continue;
        const char* utf8 = fam.UTF8String;
        if (!utf8) continue;
        _candFontValues.emplace_back(utf8);
        [_cmbCandFont addItemWithTitle:fam];
    }
    _cmbCandFont.target = self;
    _cmbCandFont.action = @selector(onCandidateAppearanceChanged:);
    [v addSubview:_cmbCandFont];
    y -= 44;

    [v addSubview:MakeLabel(@"淺色主題：", NSMakeRect(20, y, 80, 22), YES)];
    [v addSubview:MakeLabel(@"文字顏色", NSMakeRect(108, y, 60, 22))];
    _cwLightText = [[NSColorWell alloc] initWithFrame:NSMakeRect(172, y - 2, 52, 24)];
    _cwLightText.target = self;
    _cwLightText.action = @selector(onCandidateAppearanceChanged:);
    [v addSubview:_cwLightText];

    [v addSubview:MakeLabel(@"背景顏色", NSMakeRect(256, y, 60, 22))];
    _cwLightBg = [[NSColorWell alloc] initWithFrame:NSMakeRect(320, y - 2, 52, 24)];
    _cwLightBg.target = self;
    _cwLightBg.action = @selector(onCandidateAppearanceChanged:);
    [v addSubview:_cwLightBg];
    y -= 36;

    [v addSubview:MakeLabel(@"深色主題：", NSMakeRect(20, y, 80, 22), YES)];
    [v addSubview:MakeLabel(@"文字顏色", NSMakeRect(108, y, 60, 22))];
    _cwDarkText = [[NSColorWell alloc] initWithFrame:NSMakeRect(172, y - 2, 52, 24)];
    _cwDarkText.target = self;
    _cwDarkText.action = @selector(onCandidateAppearanceChanged:);
    [v addSubview:_cwDarkText];

    [v addSubview:MakeLabel(@"背景顏色", NSMakeRect(256, y, 60, 22))];
    _cwDarkBg = [[NSColorWell alloc] initWithFrame:NSMakeRect(320, y - 2, 52, 24)];
    _cwDarkBg.target = self;
    _cwDarkBg.action = @selector(onCandidateAppearanceChanged:);
    [v addSubview:_cwDarkBg];
    y -= 130;

    _candPreview = [[ZZhuyinCandidatePreviewView alloc] initWithFrame:NSMakeRect(20, y, sz.width - 40, 114)];
    [v addSubview:_candPreview];
    y -= 42;

    NSButton* btnResetCand = [NSButton buttonWithTitle:@"還原預設"
                                                target:self
                                                action:@selector(onResetCandidateAppearanceClicked:)];
    btnResetCand.frame = NSMakeRect(20, std::max<CGFloat>(12.0, y), 116, 28);
    [v addSubview:btnResetCand];

    return v;
}

- (NSView*)buildAdvancedTabWithSize:(NSSize)sz {
    NSView* v = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, sz.width, sz.height)];
    CGFloat y = sz.height - 46;

    _chkPunctuation = [NSButton checkboxWithTitle:@"啟用標點符號快捷鍵（Ctrl+標點 與全形標點）"
                                           target:nil
                                           action:nil];
    _chkPunctuation.frame = NSMakeRect(20, y, 420, 22);
    [v addSubview:_chkPunctuation];
    y -= 38;

    _chkWarningBeep = [NSButton checkboxWithTitle:@"輸入不合法注音組合時發出系統警告提示音"
                                           target:nil
                                           action:nil];
    _chkWarningBeep.frame = NSMakeRect(20, y, 420, 22);
    [v addSubview:_chkWarningBeep];
    y -= 56;

    NSButton* btnReset = [NSButton buttonWithTitle:@"還原所有設定為預設值"
                                            target:self
                                            action:@selector(onResetDefaultsClicked:)];
    btnReset.frame = NSMakeRect(20, y, 180, 28);
    [v addSubview:btnReset];

    return v;
}

- (NSView*)buildKeyboardTabWithSize:(NSSize)sz {
    NSView* v = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, sz.width, sz.height)];

    [v addSubview:MakeLabel(@"鍵盤配置：", NSMakeRect(20, sz.height - 40, 90, 22))];
    _cmbLayout = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(112, sz.height - 42, 210, 26) pullsDown:NO];
    [_cmbLayout addItemsWithTitles:@[@"標準大千（預設）", @"倚天（ETen）", @"IBM", @"精業（Gin-Yieh）"]];
    _cmbLayout.target = self;
    _cmbLayout.action = @selector(onLayoutChanged:);
    [v addSubview:_cmbLayout];

    _kbdPreview = [[ZZhuyinKeyboardPreviewView alloc] initWithFrame:NSMakeRect(14, 24, sz.width - 28, 226)];
    [v addSubview:_kbdPreview];

    return v;
}

- (NSView*)buildProfileTabWithSize:(NSSize)sz {
    NSView* v = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, sz.width, sz.height)];
    CGFloat y = sz.height - 46;

    [v addSubview:MakeLabel(@"YAML 設定檔備份與還原（與 Windows 版 Z注音 相容）：", NSMakeRect(20, y, sz.width - 40, 22), YES)];
    y -= 42;

    NSButton* btnExport = [NSButton buttonWithTitle:@"匯出設定檔 (.yaml)..."
                                             target:self
                                             action:@selector(onExportYamlClicked:)];
    btnExport.frame = NSMakeRect(20, y, 170, 30);
    [v addSubview:btnExport];

    NSButton* btnImport = [NSButton buttonWithTitle:@"匯入設定檔 (.yaml)..."
                                             target:self
                                             action:@selector(onImportYamlClicked:)];
    btnImport.frame = NSMakeRect(204, y, 170, 30);
    [v addSubview:btnImport];
    y -= 56;

    [v addSubview:MakeLabel(@"字表來源狀態：", NSMakeRect(20, y, sz.width - 40, 22), YES)];
    y -= 54;

    _lblDictStatus = MakeLabel(@"", NSMakeRect(20, y, sz.width - 40, 48));
    _lblDictStatus.textColor = [NSColor secondaryLabelColor];
    _lblDictStatus.font = [NSFont systemFontOfSize:11.5];
    [v addSubview:_lblDictStatus];

    return v;
}

- (NSView*)buildAboutTabWithSize:(NSSize)sz {
    NSView* v = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, sz.width, sz.height)];

    NSImageView* iconView = [[NSImageView alloc] initWithFrame:NSMakeRect(20, sz.height - 66, 48, 48)];
    iconView.imageScaling = NSImageScaleProportionallyUpOrDown;
    NSImage* appIcon = [NSApp applicationIconImage];
    if (!appIcon) {
        appIcon = [NSImage imageNamed:NSImageNameApplicationIcon];
    }
    iconView.image = appIcon;
    [v addSubview:iconView];

    NSTextField* lblTitle = MakeLabel(@"Z注音 (ZZhuyin)", NSMakeRect(80, sz.height - 38, sz.width - 100, 24), YES);
    lblTitle.font = [NSFont systemFontOfSize:16.0 weight:NSFontWeightBold];
    [v addSubview:lblTitle];

    const std::string verDisp = zzhuyin::FormatDisplayVersion(zzhuyin::macos::CurrentAppVersion());
    NSString* verText = [NSString stringWithFormat:@"目前版本：%s", verDisp.c_str()];
    [v addSubview:MakeLabel(verText, NSMakeRect(80, sz.height - 58, sz.width - 100, 18))];
    [v addSubview:MakeLabel(@"經典 Windows 7 風格傳統注音輸入法", NSMakeRect(80, sz.height - 78, sz.width - 100, 18))];

    [v addSubview:MakeLabel(@"版權宣告:", NSMakeRect(20, sz.height - 108, 74, 18), YES)];
    NSBox* sep1 = [[NSBox alloc] initWithFrame:NSMakeRect(96, sz.height - 100, sz.width - 116, 1)];
    sep1.boxType = NSBoxSeparator;
    [v addSubview:sep1];

    [v addSubview:MakeLabel(@"Copyright © 2026 zack709 / Buglife Corporation",
                            NSMakeRect(28, sz.height - 132, sz.width - 48, 18))];
    [v addSubview:MakeLabel(@"授權條款：Apache License 2.0 + Commons Clause v1.0",
                            NSMakeRect(28, sz.height - 154, sz.width - 48, 18))];

    NSTextField* lblLicense = MakeLabel(
        @"本軟體依 Apache License 2.0 授權條款，並附加 Commons Clause License Condition v1.0 條款釋出。\n"
        @"您可以自由使用、修改與散佈本軟體，但未經授權不得進行商業販售（Sell）。",
        NSMakeRect(28, sz.height - 216, sz.width - 48, 54));
    lblLicense.font = [NSFont systemFontOfSize:11.5];
    lblLicense.textColor = [NSColor secondaryLabelColor];
    lblLicense.lineBreakMode = NSLineBreakByWordWrapping;
    lblLicense.maximumNumberOfLines = 4;
    [v addSubview:lblLicense];

    [v addSubview:MakeLabel(@"專案資訊:", NSMakeRect(20, sz.height - 244, 74, 18), YES)];
    NSBox* sep2 = [[NSBox alloc] initWithFrame:NSMakeRect(96, sz.height - 236, sz.width - 116, 1)];
    sep2.boxType = NSBoxSeparator;
    [v addSubview:sep2];

    [v addSubview:MakeLabel(@"專案首頁：https://github.com/BuglifeStudio/ZZhuyin",
                            NSMakeRect(28, sz.height - 268, sz.width - 48, 18))];
    [v addSubview:MakeLabel(@"支援平台：Windows (TSF) / macOS (IMK) / Linux (IBus)",
                            NSMakeRect(28, sz.height - 290, sz.width - 48, 18))];

    _btnCheckUpdate = [NSButton buttonWithTitle:@"檢查更新"
                                         target:self
                                         action:@selector(onCheckUpdateClicked:)];
    _btnCheckUpdate.frame = NSMakeRect(28, sz.height - 336, 116, 28);
    [v addSubview:_btnCheckUpdate];

    _lblUpdateStatus = MakeLabel(@"", NSMakeRect(156, sz.height - 331, sz.width - 176, 20));
    _lblUpdateStatus.font = [NSFont systemFontOfSize:11.5];
    _lblUpdateStatus.textColor = [NSColor secondaryLabelColor];
    [v addSubview:_lblUpdateStatus];

    return v;
}

- (void)applyThemeModeToWindow:(zzhuyin::ThemeMode)mode {
    switch (mode) {
        case zzhuyin::ThemeMode::Light:
            self.window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
            break;
        case zzhuyin::ThemeMode::Dark:
            self.window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
            break;
        case zzhuyin::ThemeMode::System:
        default:
            self.window.appearance = nil; // Follow macOS system Light/Dark theme
            break;
    }
    _kbdPreview.darkTheme = zzhuyin::macos::MacConfigStore::ResolveEffectiveDarkTheme(mode) ? YES : NO;
    [_kbdPreview setNeedsDisplay:YES];
}

- (void)syncCandidatePreview {
    if (!_candPreview) return;
    _candPreview.fontFamily = _cfg.ui.font_family.empty()
        ? nil
        : [NSString stringWithUTF8String:_cfg.ui.font_family.c_str()];
    _candPreview.lightBgRgb = _cfg.ui.light_bg_rgb;
    _candPreview.lightTextRgb = _cfg.ui.light_text_rgb;
    _candPreview.darkBgRgb = _cfg.ui.dark_bg_rgb;
    _candPreview.darkTextRgb = _cfg.ui.dark_text_rgb;
    [_candPreview setNeedsDisplay:YES];
}

- (void)populateControlsFromConfig {
    [_cmbFontSize selectItemAtIndex:FontSizeToIndex(_cfg.ui.font_size_pt)];

    NSInteger candFontIdx = 0;
    if (!_cfg.ui.font_family.empty()) {
        bool found = false;
        for (size_t i = 1; i < _candFontValues.size(); ++i) {
            if (_candFontValues[i] == _cfg.ui.font_family) {
                candFontIdx = static_cast<NSInteger>(i);
                found = true;
                break;
            }
        }
        if (!found) {
            NSString* customTitle = [NSString stringWithUTF8String:_cfg.ui.font_family.c_str()];
            if (customTitle.length > 0) {
                _candFontValues.push_back(_cfg.ui.font_family);
                [_cmbCandFont addItemWithTitle:customTitle];
                candFontIdx = static_cast<NSInteger>(_candFontValues.size() - 1);
            }
        }
    }
    [_cmbCandFont selectItemAtIndex:candFontIdx];
    _cwLightText.color = ColorFromRgbHex(_cfg.ui.light_text_rgb);
    _cwLightBg.color = ColorFromRgbHex(_cfg.ui.light_bg_rgb);
    _cwDarkText.color = ColorFromRgbHex(_cfg.ui.dark_text_rgb);
    _cwDarkBg.color = ColorFromRgbHex(_cfg.ui.dark_bg_rgb);
    [self syncCandidatePreview];
    [_cmbOrientation selectItemAtIndex:(_cfg.engine.orientation == zzhuyin::CandidateOrientation::Vertical) ? 1 : 0];
    const NSInteger themeIdx = std::clamp<NSInteger>(static_cast<NSInteger>(_cfg.ui.theme_mode), 0, 2);
    [_cmbTheme selectItemAtIndex:themeIdx];
    _chkAssociate.state = _cfg.engine.prompt_associate_phrase ? NSControlStateValueOn : NSControlStateValueOff;
    const NSInteger assocKeyIdx = std::clamp<NSInteger>(static_cast<NSInteger>(_cfg.engine.associate_page_key), 0, 2);
    [_cmbAssocPageKey selectItemAtIndex:assocKeyIdx];
    const BOOL hideAssocKey = !_cfg.engine.prompt_associate_phrase;
    _lblAssocPageKey.hidden = hideAssocKey;
    _cmbAssocPageKey.hidden = hideAssocKey;
    _chkIgnoreCapsLock.state = _cfg.engine.ignore_capslock ? NSControlStateValueOn : NSControlStateValueOff;
    _radTraditional.state = !_cfg.engine.output_simplified ? NSControlStateValueOn : NSControlStateValueOff;
    _radSimplified.state = _cfg.engine.output_simplified ? NSControlStateValueOn : NSControlStateValueOff;

    _chkPunctuation.state = _cfg.engine.enable_punctuation_input ? NSControlStateValueOn : NSControlStateValueOff;
    _chkWarningBeep.state = _cfg.engine.enable_warning_beep ? NSControlStateValueOn : NSControlStateValueOff;

    const NSInteger layoutIdx = std::clamp<NSInteger>(static_cast<NSInteger>(_cfg.engine.layout) - 1, 0, 3);
    [_cmbLayout selectItemAtIndex:layoutIdx];
    _kbdPreview.layout = _cfg.engine.layout;
    [_kbdPreview setNeedsDisplay:YES];

    [self applyThemeModeToWindow:_cfg.ui.theme_mode];

    BOOL isImechlex = NO;
    NSString* dictPath = zzhuyin::macos::FindDefaultDictionaryPath(nullptr, nullptr, &isImechlex);
    if (dictPath.length > 0) {
        _lblDictStatus.stringValue = [NSString stringWithFormat:@"目前載入：%@ (%@)\n自訂字表目錄：~/Library/Application Support/ZZhuyin/",
                                      dictPath, isImechlex ? @"IMECHLEX" : @"ZDict"];
    } else {
        _lblDictStatus.stringValue = @"未找到內建或使用者字表。\n請將 zzhuyin.zdict 或 IMTCPH.IMD 放置於 ~/Library/Application Support/ZZhuyin/";
    }
}

- (void)readControlsIntoConfig {
    _cfg.engine.default_native_mode = true;
    const NSInteger fontIdx = std::clamp<NSInteger>(_cmbFontSize.indexOfSelectedItem, 0, 3);
    _cfg.ui.font_size_pt = kFontChoices[fontIdx].pt;
    const NSInteger candFontIdx = _cmbCandFont.indexOfSelectedItem;
    if (candFontIdx >= 0 && static_cast<size_t>(candFontIdx) < _candFontValues.size()) {
        _cfg.ui.font_family = _candFontValues[static_cast<size_t>(candFontIdx)];
    } else {
        _cfg.ui.font_family.clear();
    }
    _cfg.ui.light_text_rgb = RgbHexFromColor(_cwLightText.color, zzhuyin::UiConfig::kDefaultLightTextRgb);
    _cfg.ui.light_bg_rgb   = RgbHexFromColor(_cwLightBg.color, zzhuyin::UiConfig::kDefaultLightBgRgb);
    _cfg.ui.dark_text_rgb  = RgbHexFromColor(_cwDarkText.color, zzhuyin::UiConfig::kDefaultDarkTextRgb);
    _cfg.ui.dark_bg_rgb    = RgbHexFromColor(_cwDarkBg.color, zzhuyin::UiConfig::kDefaultDarkBgRgb);
    _cfg.engine.orientation = (_cmbOrientation.indexOfSelectedItem == 1)
        ? zzhuyin::CandidateOrientation::Vertical
        : zzhuyin::CandidateOrientation::Horizontal;
    const NSInteger themeIdx = std::clamp<NSInteger>(_cmbTheme.indexOfSelectedItem, 0, 2);
    _cfg.ui.theme_mode = static_cast<zzhuyin::ThemeMode>(themeIdx);
    _cfg.ui.dark_theme = (_cfg.ui.theme_mode == zzhuyin::ThemeMode::Dark);
    _cfg.engine.prompt_associate_phrase = (_chkAssociate.state == NSControlStateValueOn);
    const NSInteger assocKeyIdx = std::clamp<NSInteger>(_cmbAssocPageKey.indexOfSelectedItem, 0, 2);
    _cfg.engine.associate_page_key = static_cast<zzhuyin::AssociatePageKey>(assocKeyIdx);
    _cfg.engine.ignore_capslock = (_chkIgnoreCapsLock.state == NSControlStateValueOn);
    _cfg.engine.output_simplified = (_radSimplified.state == NSControlStateValueOn);

    _cfg.engine.left_shift_toggle_mode = false;
    _cfg.engine.right_shift_toggle_mode = false;
    _cfg.engine.enable_punctuation_input = (_chkPunctuation.state == NSControlStateValueOn);
    _cfg.engine.enable_warning_beep = (_chkWarningBeep.state == NSControlStateValueOn);

    const NSInteger layoutIdx = std::clamp<NSInteger>(_cmbLayout.indexOfSelectedItem, 0, 3);
    _cfg.engine.layout = static_cast<zzhuyin::KeyboardLayout>(layoutIdx + 1);
}

- (void)showWithOnSaved:(nullable void (^)(const zzhuyin::PersistedConfig&))onSaved {
    _onSaved = [onSaved copy];
    _cfg = zzhuyin::macos::MacConfigStore::Load();
    [self populateControlsFromConfig];

    [NSApp activateIgnoringOtherApps:YES];
    [self showWindow:nil];
    [self.window makeKeyAndOrderFront:nil];
}

// ============================================================================
// Actions
// ============================================================================
- (void)onAssociateCheckboxChanged:(id)sender {
    (void)sender;
    const BOOL hide = (_chkAssociate.state != NSControlStateValueOn);
    _lblAssocPageKey.hidden = hide;
    _cmbAssocPageKey.hidden = hide;
}

- (void)onThemeSelectionChanged:(id)sender {
    (void)sender;
    const NSInteger themeIdx = std::clamp<NSInteger>(_cmbTheme.indexOfSelectedItem, 0, 2);
    [self applyThemeModeToWindow:static_cast<zzhuyin::ThemeMode>(themeIdx)];
}

- (void)onScriptRadioChanged:(id)sender {
    if (sender == _radTraditional) {
        _radTraditional.state = NSControlStateValueOn;
        _radSimplified.state = NSControlStateValueOff;
    } else {
        _radTraditional.state = NSControlStateValueOff;
        _radSimplified.state = NSControlStateValueOn;
    }
}

- (void)onLayoutChanged:(id)sender {
    (void)sender;
    const NSInteger layoutIdx = std::clamp<NSInteger>(_cmbLayout.indexOfSelectedItem, 0, 3);
    _kbdPreview.layout = static_cast<zzhuyin::KeyboardLayout>(layoutIdx + 1);
    [_kbdPreview setNeedsDisplay:YES];
}

- (void)onCandidateAppearanceChanged:(id)sender {
    (void)sender;
    const NSInteger candFontIdx = _cmbCandFont.indexOfSelectedItem;
    if (candFontIdx >= 0 && static_cast<size_t>(candFontIdx) < _candFontValues.size()) {
        _cfg.ui.font_family = _candFontValues[static_cast<size_t>(candFontIdx)];
    } else {
        _cfg.ui.font_family.clear();
    }
    _cfg.ui.light_text_rgb = RgbHexFromColor(_cwLightText.color, zzhuyin::UiConfig::kDefaultLightTextRgb);
    _cfg.ui.light_bg_rgb   = RgbHexFromColor(_cwLightBg.color, zzhuyin::UiConfig::kDefaultLightBgRgb);
    _cfg.ui.dark_text_rgb  = RgbHexFromColor(_cwDarkText.color, zzhuyin::UiConfig::kDefaultDarkTextRgb);
    _cfg.ui.dark_bg_rgb    = RgbHexFromColor(_cwDarkBg.color, zzhuyin::UiConfig::kDefaultDarkBgRgb);
    [self syncCandidatePreview];
}

- (void)onResetCandidateAppearanceClicked:(id)sender {
    (void)sender;
    _cfg.ui.ResetCandidateAppearance();
    [_cmbCandFont selectItemAtIndex:0];
    _cwLightText.color = ColorFromRgbHex(_cfg.ui.light_text_rgb);
    _cwLightBg.color = ColorFromRgbHex(_cfg.ui.light_bg_rgb);
    _cwDarkText.color = ColorFromRgbHex(_cfg.ui.dark_text_rgb);
    _cwDarkBg.color = ColorFromRgbHex(_cfg.ui.dark_bg_rgb);
    [self syncCandidatePreview];
}

- (void)onResetDefaultsClicked:(id)sender {
    (void)sender;
    _cfg = zzhuyin::PersistedConfig{};
    [self populateControlsFromConfig];
}

- (void)onOpenCharsetSheet:(id)sender {
    (void)sender;
    [self readControlsIntoConfig];

    NSWindow* sheet = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 340, 236)
                                                  styleMask:NSWindowStyleMaskTitled
                                                    backing:NSBackingStoreBuffered
                                                      defer:NO];
    sheet.title = @"字元集設定";
    sheet.appearance = self.window.appearance;
    _charsetSheet = sheet;

    NSView* v = sheet.contentView;
    _radBig5 = [NSButton radioButtonWithTitle:@"BIG5 字元（常用繁體）"
                                       target:self
                                       action:@selector(onCharsetRadioChanged:)];
    _radBig5.frame = NSMakeRect(20, 192, 260, 22);
    [v addSubview:_radBig5];

    _radUnicode = [NSButton radioButtonWithTitle:@"Unicode 字元"
                                          target:self
                                          action:@selector(onCharsetRadioChanged:)];
    _radUnicode.frame = NSMakeRect(20, 164, 260, 22);
    [v addSubview:_radUnicode];

    _chkExtA = [NSButton checkboxWithTitle:@"包含 CJK 擴充 A 區" target:nil action:nil];
    _chkExtA.frame = NSMakeRect(40, 134, 240, 22);
    [v addSubview:_chkExtA];

    _chkExtB = [NSButton checkboxWithTitle:@"包含 CJK 擴充 B 區" target:nil action:nil];
    _chkExtB.frame = NSMakeRect(40, 108, 240, 22);
    [v addSubview:_chkExtB];

    _chkHkscs = [NSButton checkboxWithTitle:@"包含香港增補字符集 (HKSCS)" target:nil action:nil];
    _chkHkscs.frame = NSMakeRect(20, 78, 280, 22);
    [v addSubview:_chkHkscs];

    _chkCns = [NSButton checkboxWithTitle:@"包含 CNS 11643 擴展字" target:nil action:nil];
    _chkCns.frame = NSMakeRect(20, 52, 280, 22);
    [v addSubview:_chkCns];

    NSButton* btnCancel = [NSButton buttonWithTitle:@"取消"
                                             target:self
                                             action:@selector(onCharsetCancel:)];
    btnCancel.frame = NSMakeRect(156, 12, 78, 28);
    [v addSubview:btnCancel];

    NSButton* btnOk = [NSButton buttonWithTitle:@"確定"
                                         target:self
                                         action:@selector(onCharsetOk:)];
    btnOk.frame = NSMakeRect(242, 12, 78, 28);
    btnOk.keyEquivalent = @"\r";
    [v addSubview:btnOk];

    const auto& cf = _cfg.engine.charset_filter;
    _radBig5.state = cf.output_big5_only ? NSControlStateValueOn : NSControlStateValueOff;
    _radUnicode.state = !cf.output_big5_only ? NSControlStateValueOn : NSControlStateValueOff;
    _chkExtA.state = cf.include_ext_a ? NSControlStateValueOn : NSControlStateValueOff;
    _chkExtB.state = cf.include_ext_b ? NSControlStateValueOn : NSControlStateValueOff;
    _chkHkscs.state = cf.include_hkscs ? NSControlStateValueOn : NSControlStateValueOff;
    _chkCns.state = cf.allow_cns ? NSControlStateValueOn : NSControlStateValueOff;
    [self syncCharsetExtEnabled];

    [self.window beginSheet:sheet completionHandler:nil];
}

- (void)syncCharsetExtEnabled {
    const BOOL isUnicode = (_radUnicode.state == NSControlStateValueOn);
    _chkExtA.enabled = isUnicode;
    _chkExtB.enabled = isUnicode;
}

- (void)onCharsetRadioChanged:(id)sender {
    if (sender == _radBig5) {
        _radBig5.state = NSControlStateValueOn;
        _radUnicode.state = NSControlStateValueOff;
    } else {
        _radBig5.state = NSControlStateValueOff;
        _radUnicode.state = NSControlStateValueOn;
    }
    [self syncCharsetExtEnabled];
}

- (void)onCharsetCancel:(id)sender {
    (void)sender;
    if (_charsetSheet) {
        [self.window endSheet:_charsetSheet returnCode:NSModalResponseCancel];
        _charsetSheet = nil;
    }
}

- (void)onCharsetOk:(id)sender {
    (void)sender;
    _cfg.engine.charset_filter.output_big5_only = (_radBig5.state == NSControlStateValueOn);
    _cfg.engine.charset_filter.include_ext_a = (_chkExtA.state == NSControlStateValueOn);
    _cfg.engine.charset_filter.include_ext_b = (_chkExtB.state == NSControlStateValueOn);
    _cfg.engine.charset_filter.include_hkscs = (_chkHkscs.state == NSControlStateValueOn);
    _cfg.engine.charset_filter.allow_cns = (_chkCns.state == NSControlStateValueOn);
    if (_charsetSheet) {
        [self.window endSheet:_charsetSheet returnCode:NSModalResponseOK];
        _charsetSheet = nil;
    }
}

- (void)onExportYamlClicked:(id)sender {
    (void)sender;
    [self readControlsIntoConfig];

    NSSavePanel* panel = [NSSavePanel savePanel];
    panel.nameFieldStringValue = @"zzhuyin-config.yaml";
    if (@available(macOS 12.0, *)) {
        UTType* yamlType = [UTType typeWithFilenameExtension:@"yaml"];
        if (yamlType) {
            panel.allowedContentTypes = @[yamlType];
        }
    }
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response == NSModalResponseOK && panel.URL.isFileURL) {
            const std::filesystem::path p([panel.URL.path fileSystemRepresentation]);
            const bool ok = zzhuyin::macos::MacConfigStore::ExportYamlFile(self->_cfg, p);
            NSAlert* alert = [[NSAlert alloc] init];
            alert.messageText = ok ? @"已匯出設定檔" : @"匯出設定檔失敗";
            alert.informativeText = panel.URL.path;
            [alert beginSheetModalForWindow:self.window completionHandler:nil];
        }
    }];
}

- (void)onImportYamlClicked:(id)sender {
    (void)sender;
    NSOpenPanel* panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = YES;
    panel.canChooseDirectories = NO;
    panel.allowsMultipleSelection = NO;
    if (@available(macOS 12.0, *)) {
        NSMutableArray<UTType*>* types = [NSMutableArray array];
        UTType* yamlType = [UTType typeWithFilenameExtension:@"yaml"];
        UTType* ymlType = [UTType typeWithFilenameExtension:@"yml"];
        if (yamlType) [types addObject:yamlType];
        if (ymlType) [types addObject:ymlType];
        if (types.count > 0) {
            panel.allowedContentTypes = types;
        }
    }
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response == NSModalResponseOK && panel.URL.isFileURL) {
            const std::filesystem::path p([panel.URL.path fileSystemRepresentation]);
            zzhuyin::PersistedConfig imported{};
            if (zzhuyin::macos::MacConfigStore::ImportYamlFile(p, imported)) {
                self->_cfg = imported;
                [self populateControlsFromConfig];
            } else {
                NSAlert* alert = [[NSAlert alloc] init];
                alert.messageText = @"匯入設定檔失敗";
                alert.informativeText = @"檔案格式不正確或無可辨識的 Z注音 設定項目。";
                [alert beginSheetModalForWindow:self.window completionHandler:nil];
            }
        }
    }];
}

- (void)onCheckUpdateClicked:(id)sender {
    (void)sender;
    if (_checkingUpdate) return;
    _checkingUpdate = YES;
    _btnCheckUpdate.enabled = NO;
    _lblUpdateStatus.stringValue = @"正在檢查更新...";

    __weak MacSettingsWindowController* weakSelf = self;
    const std::string curVer = zzhuyin::macos::CurrentAppVersion();
    zzhuyin::macos::CheckForUpdatesAsync(curVer, ^(const zzhuyin::macos::MacUpdateCheckResult& res) {
        MacSettingsWindowController* strongSelf = weakSelf;
        if (!strongSelf) return;
        strongSelf->_checkingUpdate = NO;
        strongSelf->_btnCheckUpdate.enabled = YES;

        if (res.status == zzhuyin::macos::MacUpdateCheckStatus::UpdateAvailable) {
            const std::string latestDisp = zzhuyin::FormatDisplayVersion(res.latest_version);
            strongSelf->_lblUpdateStatus.stringValue =
                [NSString stringWithFormat:@"發現新版本：%s，已開啟更新頁面", latestDisp.c_str()];
            zzhuyin::macos::OpenReleasePageInBrowser(res.release_url);
        } else if (res.status == zzhuyin::macos::MacUpdateCheckStatus::UpToDate) {
            const std::string curDisp = zzhuyin::FormatDisplayVersion(res.current_version);
            strongSelf->_lblUpdateStatus.stringValue =
                [NSString stringWithFormat:@"目前已是最新版本 (%s)", curDisp.c_str()];
            NSAlert* alert = [[NSAlert alloc] init];
            alert.alertStyle = NSAlertStyleInformational;
            alert.messageText = @"Z注音 檢查更新";
            alert.informativeText =
                [NSString stringWithFormat:@"目前已是最新版本 (%s)。", curDisp.c_str()];
            [alert beginSheetModalForWindow:strongSelf.window completionHandler:nil];
        } else {
            strongSelf->_lblUpdateStatus.stringValue = @"檢查更新失敗，請稍後再試";
            NSAlert* alert = [[NSAlert alloc] init];
            alert.alertStyle = NSAlertStyleWarning;
            alert.messageText = @"Z注音 檢查更新";
            alert.informativeText = @"無法檢查更新，請確認網路連線或稍後再試。";
            [alert beginSheetModalForWindow:strongSelf.window completionHandler:nil];
        }
    });
}

- (void)onApplyClicked:(id)sender {
    (void)sender;
    [self readControlsIntoConfig];
    zzhuyin::macos::MacConfigStore::Save(_cfg);

    if (_onSaved) {
        _onSaved(_cfg);
    }
    [[NSNotificationCenter defaultCenter] postNotificationName:ZZhuyinConfigDidChangeNotification
                                                        object:nil];
}

- (void)onCancelClicked:(id)sender {
    (void)sender;
    [self.window orderOut:nil];
}

- (void)onOkClicked:(id)sender {
    (void)sender;
    [self readControlsIntoConfig];
    zzhuyin::macos::MacConfigStore::Save(_cfg);

    if (_onSaved) {
        _onSaved(_cfg);
    }
    [[NSNotificationCenter defaultCenter] postNotificationName:ZZhuyinConfigDidChangeNotification
                                                        object:nil];
    [self.window orderOut:nil];
}

@end
