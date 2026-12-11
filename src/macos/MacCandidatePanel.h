#pragma once

#import <Cocoa/Cocoa.h>

#import "macos/MacBridge.h"
#include "core/types.h"
#include "shared/config.h"

NS_ASSUME_NONNULL_BEGIN

namespace zzhuyin::macos {

// Computes a non-clipped bottom-left Cocoa screen frame for the candidate panel near caretRect.
NSRect ComputeCandidateFrameNearCaret(NSRect caretRect, NSSize panelSize, NSRect visibleFrame);

} // namespace zzhuyin::macos

@interface MacCandidatePanel : NSObject

+ (instancetype)sharedPanel;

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

- (void)updateWithView:(ZZhuyinBridgeCandidateView*)view
             caretRect:(NSRect)caretRect
           windowLevel:(NSInteger)windowLevel;
- (void)hide;
- (BOOL)isVisible;

@end

NS_ASSUME_NONNULL_END
