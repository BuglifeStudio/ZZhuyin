#pragma once

#import <Cocoa/Cocoa.h>

NS_ASSUME_NONNULL_BEGIN

@interface MacSymbolPanel : NSObject

+ (instancetype)sharedPanel;

@property (nonatomic, assign) BOOL darkTheme;
@property (nonatomic, copy, nullable) void (^onSymbol)(NSString* symbol);
@property (nonatomic, copy, nullable) void (^onClose)(void);

- (void)showWithWindowLevel:(NSInteger)windowLevel;
- (void)hide;
- (BOOL)isVisible;

@end

NS_ASSUME_NONNULL_END
