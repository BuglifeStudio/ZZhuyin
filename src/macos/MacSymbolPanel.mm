#import "macos/MacSymbolPanel.h"

#include "core/key_mapper.h"
#include "core/types.h"
#import "macos/MacBridge.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

constexpr CGFloat kPanelWidth  = 476.0;
constexpr CGFloat kPanelHeight = 186.0;
constexpr CGFloat kTitleBarH   = 22.0;
constexpr CGFloat kCornerRad   = 8.0;

NSColor* RgbaColor(int r, int g, int b, CGFloat a = 1.0) {
    return [NSColor colorWithSRGBRed:r / 255.0 green:g / 255.0 blue:b / 255.0 alpha:a];
}

struct SymbolKeyCell {
    NSRect rect;
    const char* top_label = nullptr;
    const char* fixed_label = nullptr;
    char16_t symbol = 0;
    bool is_esc = false;
};

NSScreen* ScreenForPoint(NSPoint pt) {
    for (NSScreen* screen in [NSScreen screens]) {
        if (NSPointInRect(pt, screen.frame)) {
            return screen;
        }
    }
    return [NSScreen mainScreen];
}

} // namespace

@interface ZZhuyinSymbolFloatingPanel : NSPanel
@end

@implementation ZZhuyinSymbolFloatingPanel
- (BOOL)canBecomeKeyWindow { return NO; }
- (BOOL)canBecomeMainWindow { return NO; }
@end

@interface ZZhuyinSymbolContentView : NSView
@property (nonatomic, assign) BOOL darkTheme;
@property (nonatomic, copy, nullable) void (^onSymbol)(NSString* symbol);
@property (nonatomic, copy, nullable) void (^onClose)(void);
@end

@implementation ZZhuyinSymbolContentView {
    NSRect _closeRect;
    NSRect _dragBarRect;
    std::vector<SymbolKeyCell> _cells;
    NSInteger _hoverCell;
    BOOL _hoverClose;
    BOOL _dragging;
    NSPoint _dragStartMouse;
    NSPoint _dragStartOrigin;
    NSTrackingArea* _trackingArea;
}

- (instancetype)initWithFrame:(NSRect)frameRect {
    self = [super initWithFrame:frameRect];
    if (self) {
        _hoverCell = -1;
        _hoverClose = NO;
        _dragging = NO;
        [self computeLayout];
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

- (void)computeLayout {
    _cells.clear();
    const CGFloat w = self.bounds.size.width > 0 ? self.bounds.size.width : kPanelWidth;
    const CGFloat h = self.bounds.size.height > 0 ? self.bounds.size.height : kPanelHeight;
    constexpr CGFloat kPad = 4.0;
    constexpr CGFloat kGap = 2.0;

    _closeRect = NSMakeRect(w - kPad - 20.0, 2.0, 20.0, kTitleBarH - 4.0);
    _dragBarRect = NSMakeRect(0.0, 0.0, _closeRect.origin.x - 2.0, kTitleBarH);

    struct Spec {
        const char* top_label;
        const char* fixed_label;
        uint16_t vk;
        double units;
        bool is_esc;
    };

    const std::vector<std::vector<Spec>> rows = {
        {
            {"`",  nullptr, zzhuyin::vk::kOem3,      1.0, false},
            {"1",  nullptr, '1',                     1.0, false},
            {"2",  nullptr, '2',                     1.0, false},
            {"3",  nullptr, '3',                     1.0, false},
            {"4",  nullptr, '4',                     1.0, false},
            {"5",  nullptr, '5',                     1.0, false},
            {"6",  nullptr, '6',                     1.0, false},
            {"7",  nullptr, '7',                     1.0, false},
            {"8",  nullptr, '8',                     1.0, false},
            {"9",  nullptr, '9',                     1.0, false},
            {"0",  nullptr, '0',                     1.0, false},
            {"-",  nullptr, zzhuyin::vk::kOemMinus,  1.0, false},
            {"=",  nullptr, zzhuyin::vk::kOemPlus,   1.0, false},
            {"\\", nullptr, zzhuyin::vk::kOem5,      1.0, false},
            {nullptr, "←",  0,                       1.1, false},
        },
        {
            {nullptr, "Tab", 0,                      1.5, false},
            {"Q",  nullptr, 'Q',                     1.0, false},
            {"W",  nullptr, 'W',                     1.0, false},
            {"E",  nullptr, 'E',                     1.0, false},
            {"R",  nullptr, 'R',                     1.0, false},
            {"T",  nullptr, 'T',                     1.0, false},
            {"Y",  nullptr, 'Y',                     1.0, false},
            {"U",  nullptr, 'U',                     1.0, false},
            {"I",  nullptr, 'I',                     1.0, false},
            {"O",  nullptr, 'O',                     1.0, false},
            {"P",  nullptr, 'P',                     1.0, false},
            {"[",  nullptr, zzhuyin::vk::kOem4,      1.0, false},
            {"]",  nullptr, zzhuyin::vk::kOem6,      1.0, false},
            {nullptr, "Enter", 0,                    1.6, false},
        },
        {
            {nullptr, "Caps", 0,                     1.8, false},
            {"A",  nullptr, 'A',                     1.0, false},
            {"S",  nullptr, 'S',                     1.0, false},
            {"D",  nullptr, 'D',                     1.0, false},
            {"F",  nullptr, 'F',                     1.0, false},
            {"G",  nullptr, 'G',                     1.0, false},
            {"H",  nullptr, 'H',                     1.0, false},
            {"J",  nullptr, 'J',                     1.0, false},
            {"K",  nullptr, 'K',                     1.0, false},
            {"L",  nullptr, 'L',                     1.0, false},
            {";",  nullptr, zzhuyin::vk::kOem1,      1.0, false},
            {"'",  nullptr, zzhuyin::vk::kOem7,      1.0, false},
            {nullptr, "",   0,                       2.3, false}, // occupied by tall Enter
        },
        {
            {nullptr, "Shift", 0,                    2.3, false},
            {"Z",  nullptr, 'Z',                     1.0, false},
            {"X",  nullptr, 'X',                     1.0, false},
            {"C",  nullptr, 'C',                     1.0, false},
            {"V",  nullptr, 'V',                     1.0, false},
            {"B",  nullptr, 'B',                     1.0, false},
            {"N",  nullptr, 'N',                     1.0, false},
            {"M",  nullptr, 'M',                     1.0, false},
            {",",  nullptr, zzhuyin::vk::kOemComma,  1.0, false},
            {".",  nullptr, zzhuyin::vk::kOemPeriod, 1.0, false},
            {"/",  nullptr, zzhuyin::vk::kOem2,      1.0, false},
            {nullptr, "Shift", 0,                    2.8, false},
        },
        {
            {nullptr, "Ctrl", 0,                     1.5, false},
            {nullptr, "Esc",  0,                     1.5, true},
            {nullptr, "Opt",  0,                     1.5, false},
            {nullptr, "",     0,                     6.1, false},
            {nullptr, "Opt",  0,                     1.5, false},
            {nullptr, "",     0,                     1.5, false}, // gap
            {nullptr, "Ctrl", 0,                     1.5, false},
        },
    };

    const CGFloat availW = w - kPad * 2.0;
    const CGFloat availH = h - kTitleBarH - kPad;
    const CGFloat rowH = std::floor((availH - kGap * 4.0) / 5.0);

    for (size_t r = 0; r < rows.size(); ++r) {
        const auto& row = rows[r];
        double totalUnits = 0.0;
        for (const auto& s : row) totalUnits += s.units;
        const double unitW =
            (static_cast<double>(availW) - kGap * static_cast<double>(row.size() - 1)) / totalUnits;

        double x = static_cast<double>(kPad);
        const CGFloat y = kTitleBarH + static_cast<CGFloat>(r) * (rowH + kGap);

        for (size_t c = 0; c < row.size(); ++c) {
            const auto& s = row[c];
            const CGFloat x1 = std::floor(x);
            const CGFloat x2 = (c + 1 == row.size())
                ? (w - kPad)
                : std::floor(x + s.units * unitW);
            x += s.units * unitW + kGap;

            if (r == 2 && c == row.size() - 1) continue;
            if (r == 4 && c == 5) continue;

            CGFloat cellH = rowH;
            if (r == 1 && c == row.size() - 1) {
                cellH = rowH * 2.0 + kGap;
            }

            SymbolKeyCell cell{};
            cell.rect = NSMakeRect(x1, y, std::max<CGFloat>(1.0, x2 - x1), cellH);
            cell.top_label = s.top_label;
            cell.fixed_label = s.fixed_label;
            cell.is_esc = s.is_esc;
            if (s.vk != 0) {
                if (auto sym = zzhuyin::KeyMapper::MapSymbolKeyboard(s.vk)) {
                    cell.symbol = *sym;
                }
            }
            _cells.push_back(cell);
        }
    }
}

- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    NSRect bounds = self.bounds;

    NSColor* bgCol      = _darkTheme ? RgbaColor(32, 32, 32)   : RgbaColor(240, 240, 240);
    NSColor* borderCol  = _darkTheme ? RgbaColor(72, 72, 72)   : RgbaColor(196, 196, 196);
    NSColor* keyBgCol   = _darkTheme ? RgbaColor(50, 50, 50)   : RgbaColor(255, 255, 255);
    NSColor* keyHovCol  = _darkTheme ? RgbaColor(64, 88, 86)   : RgbaColor(224, 242, 241);
    NSColor* keyMutCol  = _darkTheme ? RgbaColor(42, 42, 42)   : RgbaColor(244, 244, 244);
    NSColor* keyBrdCol  = _darkTheme ? RgbaColor(82, 82, 82)   : RgbaColor(188, 188, 188);
    NSColor* lblCol     = _darkTheme ? RgbaColor(94, 234, 212) : RgbaColor(15, 118, 110);
    NSColor* symCol     = _darkTheme ? RgbaColor(243, 244, 246): RgbaColor(24, 24, 24);
    NSColor* fixedCol   = _darkTheme ? RgbaColor(175, 175, 175): RgbaColor(90, 90, 90);
    NSColor* closeHov   = RgbaColor(196, 43, 28);

    NSBezierPath* bgPath = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(bounds, 0.5, 0.5)
                                                           xRadius:kCornerRad
                                                           yRadius:kCornerRad];
    [bgCol setFill];
    [bgPath fill];
    [borderCol setStroke];
    bgPath.lineWidth = 1.0;
    [bgPath stroke];

    // Title bar divider & caption
    [borderCol setStroke];
    NSBezierPath* divider = [NSBezierPath bezierPath];
    [divider moveToPoint:NSMakePoint(0.0, kTitleBarH - 0.5)];
    [divider lineToPoint:NSMakePoint(bounds.size.width, kTitleBarH - 0.5)];
    divider.lineWidth = 1.0;
    [divider stroke];

    NSFont* titleFont = [NSFont systemFontOfSize:10.0 weight:NSFontWeightMedium];
    NSDictionary* titleAttrs = @{
        NSFontAttributeName: titleFont,
        NSForegroundColorAttributeName: fixedCol,
    };
    [@"標點符號鍵盤  (Ctrl+Option+,)" drawAtPoint:NSMakePoint(8.0, 4.0) withAttributes:titleAttrs];

    // Close button (✕)
    if (_hoverClose) {
        NSBezierPath* closePath = [NSBezierPath bezierPathWithRoundedRect:_closeRect xRadius:4.0 yRadius:4.0];
        [closeHov setFill];
        [closePath fill];
    }
    NSDictionary* closeAttrs = @{
        NSFontAttributeName: [NSFont systemFontOfSize:11.0 weight:NSFontWeightMedium],
        NSForegroundColorAttributeName: _hoverClose ? [NSColor whiteColor] : fixedCol,
    };
    NSSize closeSz = [@"✕" sizeWithAttributes:closeAttrs];
    [@"✕" drawAtPoint:NSMakePoint(
        _closeRect.origin.x + std::floor((_closeRect.size.width - closeSz.width) * 0.5),
        _closeRect.origin.y + std::floor((_closeRect.size.height - closeSz.height) * 0.5))
        withAttributes:closeAttrs];

    NSFont* labelFont  = [NSFont systemFontOfSize:8.5 weight:NSFontWeightSemibold];
    NSFont* symbolFont = [NSFont systemFontOfSize:12.0 weight:NSFontWeightRegular];
    NSFont* fixedFont  = [NSFont systemFontOfSize:9.0 weight:NSFontWeightRegular];

    for (size_t i = 0; i < _cells.size(); ++i) {
        const SymbolKeyCell& cell = _cells[i];
        const BOOL interactive = (cell.symbol != 0 || cell.is_esc);
        const BOOL hovered = interactive && (static_cast<NSInteger>(i) == _hoverCell);

        NSColor* fillCol = hovered ? keyHovCol : (interactive ? keyBgCol : keyMutCol);
        NSBezierPath* keyPath = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(cell.rect, 0.5, 0.5)
                                                                xRadius:3.5
                                                                yRadius:3.5];
        [fillCol setFill];
        [keyPath fill];
        [keyBrdCol setStroke];
        keyPath.lineWidth = 0.75;
        [keyPath stroke];

        if (cell.top_label) {
            NSString* lbl = [NSString stringWithUTF8String:cell.top_label];
            NSDictionary* attrs = @{
                NSFontAttributeName: labelFont,
                NSForegroundColorAttributeName: lblCol,
            };
            [lbl drawAtPoint:NSMakePoint(cell.rect.origin.x + 3.0, cell.rect.origin.y + 1.0)
              withAttributes:attrs];
        }

        if (cell.symbol != 0) {
            NSString* sym = zzhuyin::macos::U16StringToNSString(std::u16string(1, cell.symbol));
            NSDictionary* attrs = @{
                NSFontAttributeName: symbolFont,
                NSForegroundColorAttributeName: symCol,
            };
            NSSize sz = [sym sizeWithAttributes:attrs];
            const CGFloat sx = NSMaxX(cell.rect) - sz.width - 3.0;
            const CGFloat sy = NSMaxY(cell.rect) - sz.height - 1.0;
            [sym drawAtPoint:NSMakePoint(sx, sy) withAttributes:attrs];
        } else if (cell.fixed_label && cell.fixed_label[0] != '\0') {
            NSString* fl = [NSString stringWithUTF8String:cell.fixed_label];
            NSDictionary* attrs = @{
                NSFontAttributeName: fixedFont,
                NSForegroundColorAttributeName: cell.is_esc ? lblCol : fixedCol,
            };
            NSSize sz = [fl sizeWithAttributes:attrs];
            const CGFloat fx = cell.rect.origin.x + std::floor((cell.rect.size.width - sz.width) * 0.5);
            const CGFloat fy = cell.rect.origin.y + std::floor((cell.rect.size.height - sz.height) * 0.5);
            [fl drawAtPoint:NSMakePoint(fx, fy) withAttributes:attrs];
        }
    }
}

- (NSInteger)hitTestCellAtPoint:(NSPoint)pt {
    for (size_t i = 0; i < _cells.size(); ++i) {
        if (NSPointInRect(pt, _cells[i].rect)) {
            return static_cast<NSInteger>(i);
        }
    }
    return -1;
}

- (void)mouseMoved:(NSEvent*)event {
    NSPoint pt = [self convertPoint:event.locationInWindow fromView:nil];
    const BOOL newHoverClose = NSPointInRect(pt, _closeRect);
    const NSInteger newHoverCell = newHoverClose ? -1 : [self hitTestCellAtPoint:pt];
    if (newHoverClose != _hoverClose || newHoverCell != _hoverCell) {
        _hoverClose = newHoverClose;
        _hoverCell = newHoverCell;
        [self setNeedsDisplay:YES];
    }
}

- (void)mouseExited:(NSEvent*)event {
    (void)event;
    if (_hoverClose || _hoverCell != -1) {
        _hoverClose = NO;
        _hoverCell = -1;
        [self setNeedsDisplay:YES];
    }
}

- (void)mouseDown:(NSEvent*)event {
    NSPoint pt = [self convertPoint:event.locationInWindow fromView:nil];
    if (NSPointInRect(pt, _closeRect)) {
        if (self.onClose) {
            self.onClose();
        }
        return;
    }
    if (NSPointInRect(pt, _dragBarRect)) {
        _dragging = YES;
        _dragStartMouse = [NSEvent mouseLocation];
        _dragStartOrigin = self.window.frame.origin;
        return;
    }

    const NSInteger hit = [self hitTestCellAtPoint:pt];
    if (hit >= 0 && static_cast<size_t>(hit) < _cells.size()) {
        const SymbolKeyCell& cell = _cells[static_cast<size_t>(hit)];
        if (cell.is_esc) {
            if (self.onClose) {
                self.onClose();
            }
        } else if (cell.symbol != 0 && self.onSymbol) {
            NSString* sym = zzhuyin::macos::U16StringToNSString(std::u16string(1, cell.symbol));
            self.onSymbol(sym);
        }
    }
}

- (void)mouseDragged:(NSEvent*)event {
    (void)event;
    if (!_dragging || !self.window) {
        return;
    }
    NSPoint cur = [NSEvent mouseLocation];
    NSPoint newOrigin = NSMakePoint(
        _dragStartOrigin.x + (cur.x - _dragStartMouse.x),
        _dragStartOrigin.y + (cur.y - _dragStartMouse.y));
    [self.window setFrameOrigin:newOrigin];
}

- (void)mouseUp:(NSEvent*)event {
    (void)event;
    _dragging = NO;
}

@end

@implementation MacSymbolPanel {
    ZZhuyinSymbolFloatingPanel* _panel;
    ZZhuyinSymbolContentView* _contentView;
    BOOL _darkTheme;
    BOOL _positioned;
}

+ (instancetype)sharedPanel {
    static MacSymbolPanel* s_instance = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        s_instance = [[MacSymbolPanel alloc] init];
    });
    return s_instance;
}

- (instancetype)init {
    self = [super init];
    if (self) {
        _darkTheme = NO;
        _positioned = NO;
    }
    return self;
}

- (void)ensurePanelCreated {
    if (_panel) {
        return;
    }
    NSWindowStyleMask style = NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel;
    _panel = [[ZZhuyinSymbolFloatingPanel alloc] initWithContentRect:NSMakeRect(0, 0, kPanelWidth, kPanelHeight)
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

    _contentView = [[ZZhuyinSymbolContentView alloc] initWithFrame:NSMakeRect(0, 0, kPanelWidth, kPanelHeight)];
    _contentView.darkTheme = _darkTheme;
    __weak MacSymbolPanel* weakSelf = self;
    _contentView.onSymbol = ^(NSString* symbol) {
        MacSymbolPanel* strongSelf = weakSelf;
        if (strongSelf && strongSelf.onSymbol) {
            strongSelf.onSymbol(symbol);
        }
    };
    _contentView.onClose = ^{
        MacSymbolPanel* strongSelf = weakSelf;
        if (strongSelf && strongSelf.onClose) {
            strongSelf.onClose();
        }
    };
    _panel.contentView = _contentView;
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

- (void)showWithWindowLevel:(NSInteger)windowLevel {
    [self ensurePanelCreated];
    _contentView.darkTheme = _darkTheme;

    if (!_positioned) {
        NSPoint mouseLoc = [NSEvent mouseLocation];
        NSScreen* screen = ScreenForPoint(mouseLoc);
        NSRect vis = screen ? screen.visibleFrame : NSMakeRect(0, 0, 1440, 900);
        const CGFloat x = NSMaxX(vis) - kPanelWidth - 16.0;
        const CGFloat y = NSMinY(vis) + 16.0;
        [_panel setFrame:NSMakeRect(std::floor(x), std::floor(y), kPanelWidth, kPanelHeight) display:YES];
        _positioned = YES;
    }

    _panel.level = std::max<NSInteger>(NSPopUpMenuWindowLevel, windowLevel + 1);
    [_contentView setNeedsDisplay:YES];
    [_panel orderFrontRegardless];
}

- (void)hide {
    if (_panel) {
        [_panel orderOut:nil];
    }
}

- (BOOL)isVisible {
    return _panel != nil && _panel.isVisible;
}

@end
