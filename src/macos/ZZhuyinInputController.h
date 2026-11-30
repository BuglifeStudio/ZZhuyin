#pragma once

#import <Cocoa/Cocoa.h>
#import <InputMethodKit/InputMethodKit.h>

#import "macos/MacBridge.h"

NS_ASSUME_NONNULL_BEGIN

@interface ZZhuyinInputController : IMKInputController

@property (nonatomic, strong, readonly) ZZhuyinEngineBridge* engineBridge;
@property (nonatomic, strong, readonly, nullable) ZZhuyinBridgeOutput* lastOutput;

// Extension hooks for Phase 3 floating candidate & symbol keyboard panels.
- (void)updateCandidateDisplay:(ZZhuyinBridgeOutput*)output client:(nullable id<IMKTextInput>)client;
- (void)updateSymbolKeyboardDisplay:(ZZhuyinBridgeOutput*)output;

@end

NS_ASSUME_NONNULL_END
