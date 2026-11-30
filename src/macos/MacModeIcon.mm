#import "macos/MacModeIcon.h"

#include <cmath>

namespace zzhuyin::macos {

namespace {

NSColor* HexColor(uint32_t rgb) {
    return [NSColor colorWithSRGBRed:((rgb >> 16) & 0xFF) / 255.0
                               green:((rgb >> 8) & 0xFF) / 255.0
                                blue:(rgb & 0xFF) / 255.0
                               alpha:1.0];
}

} // namespace

NSImage* RenderModeIcon(bool is_native, bool is_full_shape, bool is_simplified) {
    constexpr CGFloat kPtSize = 16.0;
    const bool simplified_native = is_native && is_simplified;

    NSColor* outerBorder = !is_native
        ? HexColor(0x334155)
        : (simplified_native ? HexColor(0x7C2D12) : HexColor(0x134E4A));
    NSColor* innerRim = !is_native
        ? HexColor(0xCBD5E1)
        : (simplified_native ? HexColor(0xFED7AA) : HexColor(0x99F6E4));
    NSColor* innerBg = !is_native
        ? HexColor(0xF1F5F9)
        : (simplified_native ? HexColor(0xFFF7ED) : HexColor(0xF0FDFA));
    NSColor* glyphColor = !is_native
        ? HexColor(0x334155)
        : (simplified_native ? HexColor(0xC2410C) : HexColor(0x0F766E));
    NSColor* dotColor = simplified_native ? HexColor(0x0D9488) : HexColor(0xF59E0B);
    NSString* glyph = !is_native ? @"英" : (simplified_native ? @"简" : @"ㄅ");

    NSImage* img = [NSImage imageWithSize:NSMakeSize(kPtSize, kPtSize)
                                  flipped:YES
                           drawingHandler:^BOOL(NSRect dstRect) {
        (void)dstRect;
        NSBezierPath* outer = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(0.5, 0.5, kPtSize - 1.0, kPtSize - 1.0)
                                                              xRadius:2.5
                                                              yRadius:2.5];
        [outerBorder setFill];
        [outer fill];

        NSBezierPath* rim = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(1.5, 1.5, kPtSize - 3.0, kPtSize - 3.0)
                                                            xRadius:1.8
                                                            yRadius:1.8];
        [innerRim setFill];
        [rim fill];

        NSBezierPath* inner = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(2.25, 2.25, kPtSize - 4.5, kPtSize - 4.5)
                                                              xRadius:1.2
                                                              yRadius:1.2];
        [innerBg setFill];
        [inner fill];

        NSFont* font = [NSFont systemFontOfSize:10.5 weight:NSFontWeightHeavy];
        NSDictionary* attrs = @{
            NSFontAttributeName: font,
            NSForegroundColorAttributeName: glyphColor,
        };
        NSSize sz = [glyph sizeWithAttributes:attrs];
        const CGFloat gx = std::floor((kPtSize - sz.width) * 0.5);
        const CGFloat gy = std::floor((kPtSize - sz.height) * 0.5) - 0.5;
        [glyph drawAtPoint:NSMakePoint(gx, gy) withAttributes:attrs];

        if (is_full_shape) {
            NSBezierPath* dot = [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(kPtSize - 5.0, kPtSize - 5.0, 2.8, 2.8)];
            [dotColor setFill];
            [dot fill];
        }
        return YES;
    }];

    [img setTemplate:NO];
    return img;
}

} // namespace zzhuyin::macos
