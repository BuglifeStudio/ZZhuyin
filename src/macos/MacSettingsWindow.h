#pragma once

#import <Cocoa/Cocoa.h>

#include "shared/config.h"

NS_ASSUME_NONNULL_BEGIN

extern NSNotificationName const ZZhuyinConfigDidChangeNotification;

@interface MacSettingsWindowController : NSWindowController

+ (instancetype)sharedController;

- (void)showWithOnSaved:(nullable void (^)(const zzhuyin::PersistedConfig& config))onSaved;

@end

NS_ASSUME_NONNULL_END
