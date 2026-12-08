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
    const bool english_full_shape = !is_native && is_full_shape;

    NSColor* outerBorder = english_full_shape
        ? HexColor(0x92400E)
        : (!is_native
            ? HexColor(0x334155)
            : (simplified_native ? HexColor(0x7C2D12) : HexColor(0x134E4A)));
    NSColor* innerRim = english_full_shape
        ? HexColor(0xF59E0B)
        : (!is_native
            ? HexColor(0xCBD5E1)
            : (simplified_native ? HexColor(0xFED7AA) : HexColor(0x99F6E4)));
    NSColor* faceTop = english_full_shape
        ? HexColor(0x334155)
        : (!is_native
            ? HexColor(0xF8FAFC)
            : (simplified_native ? HexColor(0xFFFBF5) : HexColor(0xF7FFFD)));
    NSColor* faceBottom = english_full_shape
        ? HexColor(0x0F172A)
        : (!is_native
            ? HexColor(0xE2E8F0)
            : (simplified_native ? HexColor(0xFFEDD5) : HexColor(0xCCFBF1)));
    NSColor* glyphColor = english_full_shape
        ? HexColor(0xFEF3C7)
        : (!is_native
            ? HexColor(0x1E293B)
            : (simplified_native ? HexColor(0x9A3412) : HexColor(0x0D5E58)));
    NSColor* dotColor = simplified_native ? HexColor(0x0D9488) : HexColor(0xF59E0B);
    NSColor* dotRing = english_full_shape ? HexColor(0x0F172A) : faceTop;
    NSString* glyph = !is_native ? @"英" : (simplified_native ? @"簡" : @"ㄅ");

    NSImage* img = [NSImage imageWithSize:NSMakeSize(kPtSize, kPtSize)
                                  flipped:YES
                           drawingHandler:^BOOL(NSRect dstRect) {
        (void)dstRect;
        NSBezierPath* outer = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(0.25, 0.25, kPtSize - 0.5, kPtSize - 0.5)
                                                              xRadius:3.0
                                                              yRadius:3.0];
        [outerBorder setFill];
        [outer fill];

        NSBezierPath* rim = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(1.0, 1.0, kPtSize - 2.0, kPtSize - 2.0)
                                                            xRadius:2.4
                                                            yRadius:2.4];
        [innerRim setFill];
        [rim fill];

        const CGFloat faceInset = english_full_shape ? 1.85 : 1.65;
        NSBezierPath* inner = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(faceInset, faceInset, kPtSize - faceInset * 2.0, kPtSize - faceInset * 2.0)
                                                              xRadius:1.8
                                                              yRadius:1.8];
        NSGradient* grad = [[NSGradient alloc] initWithStartingColor:faceTop endingColor:faceBottom];
        [grad drawInBezierPath:inner angle:90.0];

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
            NSBezierPath* ring = [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(kPtSize - 5.4, kPtSize - 5.4, 3.8, 3.8)];
            [dotRing setFill];
            [ring fill];
            NSBezierPath* dot = [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(kPtSize - 5.0, kPtSize - 5.0, 3.0, 3.0)];
            [dotColor setFill];
            [dot fill];
        }
        return YES;
    }];

    [img setTemplate:NO];
    return img;
}

} // namespace zzhuyin::macos
