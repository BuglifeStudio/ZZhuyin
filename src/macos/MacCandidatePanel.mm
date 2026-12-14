#import "macos/MacCandidatePanel.h"

#include <algorithm>
#include <vector>

namespace zzhuyin::macos {

NSRect ComputeCandidateFrameNearCaret(NSRect caretRect, NSSize panelSize, NSRect visibleFrame) {
    constexpr CGFloat kGap = 4.0;

    // Default: directly below the caret line rect (macOS Y increases upward).
    CGFloat x = caretRect.origin.x;
    CGFloat y = caretRect.origin.y - panelSize.height - kGap;

    // Flip above the caret if placing below would clip past the bottom of visibleFrame.
    if (y < NSMinY(visibleFrame)) {
        y = NSMaxY(caretRect) + kGap;
    }

    // Clamp horizontally within visibleFrame.
    if (x + panelSize.width > NSMaxX(visibleFrame)) {
        x = NSMaxX(visibleFrame) - panelSize.width;
    }
    if (x < NSMinX(visibleFrame)) {
        x = NSMinX(visibleFrame);
    }

    // Clamp vertically within visibleFrame.
    if (y + panelSize.height > NSMaxY(visibleFrame)) {
        y = NSMaxY(visibleFrame) - panelSize.height;
    }
    if (y < NSMinY(visibleFrame)) {
        y = NSMinY(visibleFrame);
    }

    return NSMakeRect(std::floor(x), std::floor(y), std::ceil(panelSize.width), std::ceil(panelSize.height));
}

} // namespace zzhuyin::macos

namespace {

constexpr CGFloat kPadX       = 10.0;
constexpr CGFloat kPadY       = 6.0;
constexpr CGFloat kItemGap    = 4.0;
constexpr CGFloat kMinWidth   = 140.0;
constexpr CGFloat kCornerRad  = 8.0;

NSColor* RgbaColor(int r, int g, int b, CGFloat a = 1.0) {
    return [NSColor colorWithSRGBRed:r / 255.0 green:g / 255.0 blue:b / 255.0 alpha:a];
}

NSColor* RgbHexColor(uint32_t rgb) {
    return RgbaColor(
        static_cast<int>((rgb >> 16) & 0xFFu),
        static_cast<int>((rgb >> 8) & 0xFFu),
        static_cast<int>(rgb & 0xFFu));
}

NSScreen* ScreenForRect(NSRect rect) {
    NSPoint center = NSMakePoint(NSMidX(rect), NSMidY(rect));
    for (NSScreen* screen in [NSScreen screens]) {
        if (NSPointInRect(center, screen.frame)) {
            return screen;
        }
    }
    return [NSScreen mainScreen];
}

} // namespace

@interface ZZhuyinNonActivatingPanel : NSPanel
@end

@implementation ZZhuyinNonActivatingPanel
- (BOOL)canBecomeKeyWindow { return NO; }
- (BOOL)canBecomeMainWindow { return NO; }
@end

@interface ZZhuyinCandidateContentView : NSView
@property (nonatomic, strong, nullable) ZZhuyinBridgeCandidateView* candidateView;
@property (nonatomic, assign) zzhuyin::CandidateOrientation orientation;
@property (nonatomic, assign) NSInteger fontSizePt;
@property (nonatomic, copy, nullable) NSString* fontFamily;
@property (nonatomic, assign) uint32_t lightBgRgb;
@property (nonatomic, assign) uint32_t lightTextRgb;
@property (nonatomic, assign) uint32_t darkBgRgb;
@property (nonatomic, assign) uint32_t darkTextRgb;
@property (nonatomic, assign) zzhuyin::AppearanceStyle appearanceStyle;
@property (nonatomic, assign) uint32_t customBgRgb;
@property (nonatomic, assign) uint32_t customTextRgb;
@property (nonatomic, assign) uint32_t customSelBgRgb;
@property (nonatomic, assign) BOOL darkTheme;
@property (nonatomic, copy, nullable) void (^onSelect)(NSUInteger pageOffset);

- (NSSize)computeLayout;
@end

@implementation ZZhuyinCandidateContentView {
    std::vector<NSRect> _itemRects;
    NSRect _footerRect;
    CGFloat _prefixColumnWidth;
    CGFloat _prefixGap;
    NSInteger _hoverIndex;
    NSTrackingArea* _trackingArea;
}

- (instancetype)initWithFrame:(NSRect)frameRect {
    self = [super initWithFrame:frameRect];
    if (self) {
        _fontSizePt = 12;
        _lightBgRgb = zzhuyin::UiConfig::kDefaultLightBgRgb;
        _lightTextRgb = zzhuyin::UiConfig::kDefaultLightTextRgb;
        _darkBgRgb = zzhuyin::UiConfig::kDefaultDarkBgRgb;
        _darkTextRgb = zzhuyin::UiConfig::kDefaultDarkTextRgb;
        _appearanceStyle = zzhuyin::AppearanceStyle::ZZhuyin;
        _customBgRgb = zzhuyin::UiConfig::kDefaultCustomBgRgb;
        _customTextRgb = zzhuyin::UiConfig::kDefaultCustomTextRgb;
        _customSelBgRgb = zzhuyin::UiConfig::kDefaultCustomSelBgRgb;
        _orientation = zzhuyin::CandidateOrientation::Vertical;
        _hoverIndex = -1;
    }
    return self;
}

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event {
    (void)event;
    return YES;
}

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (_trackingArea) {
        [self removeTrackingArea:_trackingArea];
        _trackingArea = nil;
    }
    NSTrackingAreaOptions opts =
        NSTrackingMouseEnteredAndExited |
        NSTrackingMouseMoved |
        NSTrackingActiveAlways |
        NSTrackingInVisibleRect;
    _trackingArea = [[NSTrackingArea alloc] initWithRect:self.bounds
                                                 options:opts
                                                   owner:self
                                                userInfo:nil];
    [self addTrackingArea:_trackingArea];
}

- (NSFont*)resolveFontWithSize:(CGFloat)pt {
    if (_fontFamily && _fontFamily.length > 0) {
        NSFont* f = [NSFont fontWithName:_fontFamily size:pt];
        if (!f) {
            f = [[NSFontManager sharedFontManager] fontWithFamily:_fontFamily
                                                           traits:0
                                                           weight:5
                                                             size:pt];
        }
        if (f) {
            return f;
        }
    }
    return [NSFont monospacedDigitSystemFontOfSize:pt weight:NSFontWeightRegular];
}

- (NSFont*)itemFont {
    return [self resolveFontWithSize:static_cast<CGFloat>(_fontSizePt)];
}

- (NSFont*)footerFont {
    CGFloat pt = std::max(10.0, static_cast<CGFloat>(_fontSizePt) * 0.85);
    return [self resolveFontWithSize:pt];
}

- (NSString*)formatPrefixAtIndex:(NSUInteger)index {
    if (!_candidateView || index >= _candidateView.pageItems.count) {
        return @"";
    }
    if (_candidateView.isAssociate) {
        return [NSString stringWithFormat:@"S+%lu.", (unsigned long)(index + 1)];
    }
    return [NSString stringWithFormat:@"%lu.", (unsigned long)(index + 1)];
}

- (NSString*)formatWordAtIndex:(NSUInteger)index {
    if (!_candidateView || index >= _candidateView.pageItems.count) {
        return @"";
    }
    return _candidateView.pageItems[index];
}

- (NSString*)formatFooter {
    if (!_candidateView) {
        return @"";
    }
    const NSUInteger curPage = (_candidateView.pageStart / 9) + 1;
    const NSUInteger totalPages = (_candidateView.totalCount + 8) / 9;
    if (_candidateView.isAssociate) {
        return [NSString stringWithFormat:@"相關 %lu/%lu",
                (unsigned long)curPage, (unsigned long)totalPages];
    }
    return [NSString stringWithFormat:@"%lu/%lu",
            (unsigned long)curPage, (unsigned long)totalPages];
}

- (NSSize)computeLayout {
    _itemRects.clear();
    _footerRect = NSZeroRect;
    _prefixColumnWidth = 0.0;
    _prefixGap = 0.0;
    _hoverIndex = -1;

    if (!_candidateView || !_candidateView.active || _candidateView.pageItems.count == 0) {
        return NSZeroSize;
    }

    NSFont* font = [self itemFont];
    NSFont* fFont = [self footerFont];
    NSDictionary* itemAttrs = @{ NSFontAttributeName: font };
    NSDictionary* footerAttrs = @{ NSFontAttributeName: fFont };

    const CGFloat lineH = std::ceil(font.ascender - font.descender + font.leading) + 8.0;
    const CGFloat spaceW = std::ceil([@" " sizeWithAttributes:itemAttrs].width);
    const NSUInteger count = _candidateView.pageItems.count;
    std::vector<CGFloat> prefixWidths(count, 0.0);
    std::vector<CGFloat> wordWidths(count, 0.0);
    CGFloat maxPrefixW = 0.0;
    for (NSUInteger i = 0; i < count; ++i) {
        NSString* prefix = [self formatPrefixAtIndex:i];
        NSString* word = [self formatWordAtIndex:i];
        prefixWidths[i] = [prefix sizeWithAttributes:itemAttrs].width;
        wordWidths[i] = [word sizeWithAttributes:itemAttrs].width;
        maxPrefixW = std::max(maxPrefixW, prefixWidths[i]);
    }
    maxPrefixW = std::ceil(maxPrefixW);

    _prefixGap = spaceW;
    _prefixColumnWidth = (_orientation == zzhuyin::CandidateOrientation::Vertical) ? maxPrefixW : 0.0;

    std::vector<CGFloat> itemWidths(count, 48.0);
    for (NSUInteger i = 0; i < count; ++i) {
        const CGFloat pW = (_orientation == zzhuyin::CandidateOrientation::Vertical)
            ? maxPrefixW
            : std::ceil(prefixWidths[i]);
        itemWidths[i] = std::ceil(pW + _prefixGap + wordWidths[i]) + 14.0;
    }

    NSString* footerText = [self formatFooter];
    const CGFloat footerW = std::ceil([footerText sizeWithAttributes:footerAttrs].width) + 12.0;

    if (_orientation == zzhuyin::CandidateOrientation::Horizontal) {
        CGFloat x = kPadX;
        const CGFloat y = kPadY;
        _itemRects.reserve(count);
        for (NSUInteger i = 0; i < count; ++i) {
            _itemRects.push_back(NSMakeRect(x, y, itemWidths[i], lineH));
            x += itemWidths[i] + kItemGap;
        }
        _footerRect = NSMakeRect(x, y, footerW, lineH);
        const CGFloat totalW = x + footerW + kPadX;
        const CGFloat totalH = kPadY * 2.0 + lineH;
        return NSMakeSize(totalW, totalH);
    }

    // Vertical orientation
    CGFloat maxW = std::max(kMinWidth, footerW + kPadX * 2.0);
    for (CGFloat w : itemWidths) {
        maxW = std::max(maxW, w + kPadX * 2.0);
    }

    CGFloat y = kPadY;
    _itemRects.reserve(count);
    for (NSUInteger i = 0; i < count; ++i) {
        _itemRects.push_back(NSMakeRect(4.0, y, maxW - 8.0, lineH));
        y += lineH;
    }
    const CGFloat footerH = std::max(18.0, lineH - 4.0);
    _footerRect = NSMakeRect(kPadX, y + 2.0, maxW - kPadX * 2.0, footerH);
    return NSMakeSize(maxW, y + footerH + kPadY);
}

- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    if (!_candidateView || !_candidateView.active) {
        return;
    }

    NSRect bounds = self.bounds;
    zzhuyin::UiConfig ui{};
    ui.light_bg_rgb = _lightBgRgb;
    ui.light_text_rgb = _lightTextRgb;
    ui.dark_bg_rgb = _darkBgRgb;
    ui.dark_text_rgb = _darkTextRgb;
    ui.appearance_style = _appearanceStyle;
    ui.custom_bg_rgb = _customBgRgb;
    ui.custom_text_rgb = _customTextRgb;
    ui.custom_sel_bg_rgb = _customSelBgRgb;
    const auto rcColors = zzhuyin::ResolveCandidateColors(
        ui, _darkTheme != NO, _candidateView.isAssociate != NO);

    NSColor* bgCol       = RgbHexColor(rcColors.bg_rgb);
    NSColor* borderCol   = RgbHexColor(rcColors.border_rgb);
    NSColor* selBgCol    = RgbHexColor(rcColors.sel_bg_rgb);
    NSColor* hovBgCol    = RgbHexColor(rcColors.hov_bg_rgb);
    NSColor* textCol     = RgbHexColor(rcColors.text_rgb);
    NSColor* hovTextCol  = textCol;
    NSColor* footerCol   = RgbHexColor(rcColors.footer_rgb);

    NSBezierPath* bgPath = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(bounds, 0.5, 0.5)
                                                           xRadius:kCornerRad
                                                           yRadius:kCornerRad];
    [bgCol setFill];
    [bgPath fill];
    [borderCol setStroke];
    bgPath.lineWidth = 1.0;
    [bgPath stroke];

    NSFont* font = [self itemFont];
    const NSUInteger localSel = (_candidateView.selectedIndex >= _candidateView.pageStart)
                              ? (_candidateView.selectedIndex - _candidateView.pageStart)
                              : 0;

    for (NSUInteger i = 0; i < _candidateView.pageItems.count && i < _itemRects.size(); ++i) {
        const NSRect itemRc = _itemRects[i];
        const BOOL selected = _candidateView.hasSelection && (i == localSel);
        const BOOL hovered = (!selected && static_cast<NSInteger>(i) == _hoverIndex);

        NSColor* fg = textCol;
        if (selected) {
            NSBezierPath* pill = [NSBezierPath bezierPathWithRoundedRect:itemRc xRadius:4.0 yRadius:4.0];
            [selBgCol setFill];
            [pill fill];
            fg = [NSColor whiteColor];
        } else if (hovered) {
            NSBezierPath* pill = [NSBezierPath bezierPathWithRoundedRect:itemRc xRadius:4.0 yRadius:4.0];
            [hovBgCol setFill];
            [pill fill];
            fg = hovTextCol;
        }

        NSString* prefix = [self formatPrefixAtIndex:i];
        NSString* word = [self formatWordAtIndex:i];
        NSDictionary* attrs = @{
            NSFontAttributeName: font,
            NSForegroundColorAttributeName: fg,
        };
        const NSSize prefixSz = [prefix sizeWithAttributes:attrs];
        const NSSize wordSz = [word sizeWithAttributes:attrs];
        const CGFloat x0 = itemRc.origin.x + 6.0;
        const CGFloat tyPrefix = itemRc.origin.y + std::floor((itemRc.size.height - prefixSz.height) * 0.5);
        const CGFloat tyWord = itemRc.origin.y + std::floor((itemRc.size.height - wordSz.height) * 0.5);

        if (_orientation == zzhuyin::CandidateOrientation::Vertical) {
            const CGFloat prefixX = x0 + (_prefixColumnWidth - prefixSz.width);
            const CGFloat wordX = x0 + _prefixColumnWidth + _prefixGap;
            [prefix drawAtPoint:NSMakePoint(prefixX, tyPrefix) withAttributes:attrs];
            [word drawAtPoint:NSMakePoint(wordX, tyWord) withAttributes:attrs];
        } else {
            const CGFloat wordX = x0 + prefixSz.width + _prefixGap;
            [prefix drawAtPoint:NSMakePoint(x0, tyPrefix) withAttributes:attrs];
            [word drawAtPoint:NSMakePoint(wordX, tyWord) withAttributes:attrs];
        }
    }

    NSString* footerText = [self formatFooter];
    if (footerText.length > 0 && !NSIsEmptyRect(_footerRect)) {
        NSDictionary* fAttrs = @{
            NSFontAttributeName: [self footerFont],
            NSForegroundColorAttributeName: footerCol,
        };
        NSSize fsz = [footerText sizeWithAttributes:fAttrs];
        const CGFloat fx = (_orientation == zzhuyin::CandidateOrientation::Vertical)
            ? (NSMaxX(_footerRect) - fsz.width)
            : (_footerRect.origin.x + 4.0);
        const CGFloat fy = _footerRect.origin.y + std::floor((_footerRect.size.height - fsz.height) * 0.5);
        [footerText drawAtPoint:NSMakePoint(fx, fy) withAttributes:fAttrs];
    }
}

- (NSInteger)hitTestItemAtPoint:(NSPoint)pt {
    for (size_t i = 0; i < _itemRects.size(); ++i) {
        if (NSPointInRect(pt, _itemRects[i])) {
            return static_cast<NSInteger>(i);
        }
    }
    return -1;
}

- (void)mouseMoved:(NSEvent*)event {
    NSPoint pt = [self convertPoint:event.locationInWindow fromView:nil];
    const NSInteger hit = [self hitTestItemAtPoint:pt];
    if (hit != _hoverIndex) {
        _hoverIndex = hit;
        [self setNeedsDisplay:YES];
    }
}

- (void)mouseExited:(NSEvent*)event {
    (void)event;
    if (_hoverIndex != -1) {
        _hoverIndex = -1;
        [self setNeedsDisplay:YES];
    }
}

- (void)mouseDown:(NSEvent*)event {
    NSPoint pt = [self convertPoint:event.locationInWindow fromView:nil];
    const NSInteger hit = [self hitTestItemAtPoint:pt];
    if (hit >= 0 && self.onSelect) {
        self.onSelect(static_cast<NSUInteger>(hit));
    }
}

@end

@implementation MacCandidatePanel {
    ZZhuyinNonActivatingPanel* _panel;
    ZZhuyinCandidateContentView* _contentView;
    zzhuyin::CandidateOrientation _orientation;
    NSInteger _fontSizePt;
    NSString* _fontFamily;
    uint32_t _lightBgRgb;
    uint32_t _lightTextRgb;
    uint32_t _darkBgRgb;
    uint32_t _darkTextRgb;
    zzhuyin::AppearanceStyle _appearanceStyle;
    uint32_t _customBgRgb;
    uint32_t _customTextRgb;
    uint32_t _customSelBgRgb;
    BOOL _darkTheme;
}

+ (instancetype)sharedPanel {
    static MacCandidatePanel* s_instance = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        s_instance = [[MacCandidatePanel alloc] init];
    });
    return s_instance;
}

- (instancetype)init {
    self = [super init];
    if (self) {
        _orientation = zzhuyin::CandidateOrientation::Vertical;
        _fontSizePt = 12;
        _lightBgRgb = zzhuyin::UiConfig::kDefaultLightBgRgb;
        _lightTextRgb = zzhuyin::UiConfig::kDefaultLightTextRgb;
        _darkBgRgb = zzhuyin::UiConfig::kDefaultDarkBgRgb;
        _darkTextRgb = zzhuyin::UiConfig::kDefaultDarkTextRgb;
        _appearanceStyle = zzhuyin::AppearanceStyle::ZZhuyin;
        _customBgRgb = zzhuyin::UiConfig::kDefaultCustomBgRgb;
        _customTextRgb = zzhuyin::UiConfig::kDefaultCustomTextRgb;
        _customSelBgRgb = zzhuyin::UiConfig::kDefaultCustomSelBgRgb;
        _darkTheme = NO;
    }
    return self;
}

- (void)ensurePanelCreated {
    if (_panel) {
        return;
    }
    NSWindowStyleMask style = NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel;
    _panel = [[ZZhuyinNonActivatingPanel alloc] initWithContentRect:NSMakeRect(0, 0, 140, 100)
                                                          styleMask:style
                                                            backing:NSBackingStoreBuffered
                                                              defer:NO];
    _panel.backgroundColor = [NSColor clearColor];
    _panel.opaque = NO;
    _panel.hasShadow = YES;
    _panel.hidesOnDeactivate = NO;
    _panel.ignoresMouseEvents = NO;
    _panel.level = NSPopUpMenuWindowLevel;
    _panel.collectionBehavior =
        NSWindowCollectionBehaviorCanJoinAllSpaces |
        NSWindowCollectionBehaviorFullScreenAuxiliary |
        NSWindowCollectionBehaviorIgnoresCycle;

    _contentView = [[ZZhuyinCandidateContentView alloc] initWithFrame:NSMakeRect(0, 0, 140, 100)];
    _contentView.orientation = _orientation;
    _contentView.fontSizePt = _fontSizePt;
    _contentView.fontFamily = _fontFamily;
    _contentView.lightBgRgb = _lightBgRgb;
    _contentView.lightTextRgb = _lightTextRgb;
    _contentView.darkBgRgb = _darkBgRgb;
    _contentView.darkTextRgb = _darkTextRgb;
    _contentView.appearanceStyle = _appearanceStyle;
    _contentView.customBgRgb = _customBgRgb;
    _contentView.customTextRgb = _customTextRgb;
    _contentView.customSelBgRgb = _customSelBgRgb;
    _contentView.darkTheme = _darkTheme;
    __weak MacCandidatePanel* weakSelf = self;
    _contentView.onSelect = ^(NSUInteger pageOffset) {
        MacCandidatePanel* strongSelf = weakSelf;
        if (strongSelf && strongSelf.onSelect) {
            strongSelf.onSelect(pageOffset);
        }
    };
    _panel.contentView = _contentView;
}

- (zzhuyin::CandidateOrientation)orientation {
    return _orientation;
}

- (void)setOrientation:(zzhuyin::CandidateOrientation)orientation {
    _orientation = orientation;
    if (_contentView) {
        _contentView.orientation = orientation;
    }
}

- (NSInteger)fontSizePt {
    return _fontSizePt;
}

- (void)setFontSizePt:(NSInteger)fontSizePt {
    _fontSizePt = std::clamp<NSInteger>(fontSizePt, zzhuyin::UiConfig::kMinFontSizePt, zzhuyin::UiConfig::kMaxFontSizePt);
    if (_contentView) {
        _contentView.fontSizePt = _fontSizePt;
    }
}

- (NSString*)fontFamily {
    return _fontFamily;
}

- (void)setFontFamily:(NSString*)fontFamily {
    _fontFamily = [fontFamily copy];
    if (_contentView) {
        _contentView.fontFamily = _fontFamily;
        if (_panel.isVisible) {
            [_contentView setNeedsDisplay:YES];
        }
    }
}

- (void)setLightBgRgb:(uint32_t)lightBgRgb {
    _lightBgRgb = lightBgRgb & 0xFFFFFFu;
    if (_contentView) {
        _contentView.lightBgRgb = _lightBgRgb;
        if (_panel.isVisible) [_contentView setNeedsDisplay:YES];
    }
}

- (void)setLightTextRgb:(uint32_t)lightTextRgb {
    _lightTextRgb = lightTextRgb & 0xFFFFFFu;
    if (_contentView) {
        _contentView.lightTextRgb = _lightTextRgb;
        if (_panel.isVisible) [_contentView setNeedsDisplay:YES];
    }
}

- (void)setDarkBgRgb:(uint32_t)darkBgRgb {
    _darkBgRgb = darkBgRgb & 0xFFFFFFu;
    if (_contentView) {
        _contentView.darkBgRgb = _darkBgRgb;
        if (_panel.isVisible) [_contentView setNeedsDisplay:YES];
    }
}

- (void)setDarkTextRgb:(uint32_t)darkTextRgb {
    _darkTextRgb = darkTextRgb & 0xFFFFFFu;
    if (_contentView) {
        _contentView.darkTextRgb = _darkTextRgb;
        if (_panel.isVisible) [_contentView setNeedsDisplay:YES];
    }
}

- (zzhuyin::AppearanceStyle)appearanceStyle {
    return _appearanceStyle;
}

- (void)setAppearanceStyle:(zzhuyin::AppearanceStyle)appearanceStyle {
    _appearanceStyle = appearanceStyle;
    if (_contentView) {
        _contentView.appearanceStyle = appearanceStyle;
        if (_panel.isVisible) [_contentView setNeedsDisplay:YES];
    }
}

- (uint32_t)customBgRgb {
    return _customBgRgb;
}

- (void)setCustomBgRgb:(uint32_t)customBgRgb {
    _customBgRgb = customBgRgb & 0xFFFFFFu;
    if (_contentView) {
        _contentView.customBgRgb = _customBgRgb;
        if (_panel.isVisible) [_contentView setNeedsDisplay:YES];
    }
}

- (uint32_t)customTextRgb {
    return _customTextRgb;
}

- (void)setCustomTextRgb:(uint32_t)customTextRgb {
    _customTextRgb = customTextRgb & 0xFFFFFFu;
    if (_contentView) {
        _contentView.customTextRgb = _customTextRgb;
        if (_panel.isVisible) [_contentView setNeedsDisplay:YES];
    }
}

- (uint32_t)customSelBgRgb {
    return _customSelBgRgb;
}

- (void)setCustomSelBgRgb:(uint32_t)customSelBgRgb {
    _customSelBgRgb = customSelBgRgb & 0xFFFFFFu;
    if (_contentView) {
        _contentView.customSelBgRgb = _customSelBgRgb;
        if (_panel.isVisible) [_contentView setNeedsDisplay:YES];
    }
}

- (BOOL)darkTheme {
    return _darkTheme;
}

- (void)setDarkTheme:(BOOL)darkTheme {
    _darkTheme = darkTheme;
    if (_contentView) {
        _contentView.darkTheme = darkTheme;
        if (_panel.isVisible) {
            [_contentView setNeedsDisplay:YES];
        }
    }
}

- (void)updateWithView:(ZZhuyinBridgeCandidateView*)view
             caretRect:(NSRect)caretRect
           windowLevel:(NSInteger)windowLevel {
    if (!view || !view.active || view.pageItems.count == 0) {
        [self hide];
        return;
    }

    [self ensurePanelCreated];
    _contentView.candidateView = view;
    _contentView.orientation = _orientation;
    _contentView.fontSizePt = _fontSizePt;
    _contentView.fontFamily = _fontFamily;
    _contentView.lightBgRgb = _lightBgRgb;
    _contentView.lightTextRgb = _lightTextRgb;
    _contentView.darkBgRgb = _darkBgRgb;
    _contentView.darkTextRgb = _darkTextRgb;
    _contentView.appearanceStyle = _appearanceStyle;
    _contentView.customBgRgb = _customBgRgb;
    _contentView.customTextRgb = _customTextRgb;
    _contentView.customSelBgRgb = _customSelBgRgb;
    _contentView.darkTheme = _darkTheme;

    const NSSize panelSize = [_contentView computeLayout];
    if (panelSize.width <= 0 || panelSize.height <= 0) {
        [self hide];
        return;
    }

    NSScreen* screen = ScreenForRect(caretRect);
    NSRect visible = screen ? screen.visibleFrame : NSMakeRect(0, 0, 1440, 900);
    NSRect frame = zzhuyin::macos::ComputeCandidateFrameNearCaret(caretRect, panelSize, visible);

    const NSInteger targetLevel = std::max<NSInteger>(NSPopUpMenuWindowLevel, windowLevel + 1);
    _panel.level = targetLevel;
    [_panel setFrame:frame display:YES];
    _contentView.frame = NSMakeRect(0, 0, frame.size.width, frame.size.height);
    [_contentView setNeedsDisplay:YES];
    [_panel orderFrontRegardless];
}

- (void)hide {
    if (_panel) {
        [_panel orderOut:nil];
    }
    if (_contentView) {
        _contentView.candidateView = nil;
    }
}

- (BOOL)isVisible {
    return _panel != nil && _panel.isVisible;
}

@end
