#pragma once

#ifdef __OBJC__

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>

#include "core/types.h"
#include "macos/MacKeyMap.h"
#include "shared/config.h"

#include <optional>
#include <string>

NS_ASSUME_NONNULL_BEGIN

namespace zzhuyin::macos {

// Lossless UTF-16 conversion between std::u16string and NSString.
NSString* U16StringToNSString(const std::u16string& str);
std::u16string NSStringToU16String(NSString* _Nullable str);

// Converts an AppKit NSEvent (keyDown / keyUp / flagsChanged) into a zzhuyin::KeyEvent.
std::optional<KeyEvent> TranslateNSEvent(NSEvent* _Nullable event);

// Converts Traditional Chinese text to Simplified Chinese using CoreFoundation ICU transform.
NSString* ConvertToSimplifiedNSString(NSString* _Nullable text);

// Resolves dictionary file paths using macOS priority order:
// 1. ~/Library/Application Support/ZZhuyin/IMTCPH.IMD (+ lcptr.tbl / lcphrase.tbl)
// 2. ~/Library/Application Support/ZZhuyin/zzhuyin.zdict
// 3. <Bundle>/Contents/Resources/zzhuyin.zdict
NSString* _Nullable FindDefaultDictionaryPath(NSString* _Nullable* _Nullable outLcptrPath,
                                              NSString* _Nullable* _Nullable outLcphrasePath,
                                              BOOL* _Nullable outIsImechlex);

} // namespace zzhuyin::macos

@interface ZZhuyinBridgeCandidateView : NSObject
@property (nonatomic, assign) BOOL active;
@property (nonatomic, assign) BOOL isAssociate;
@property (nonatomic, assign) BOOL hasSelection;
@property (nonatomic, assign) NSUInteger totalCount;
@property (nonatomic, assign) NSUInteger selectedIndex;
@property (nonatomic, assign) NSUInteger pageStart;
@property (nonatomic, copy) NSArray<NSString*>* pageItems;
@end

@interface ZZhuyinBridgeOutput : NSObject
@property (nonatomic, assign) BOOL handled;
@property (nonatomic, assign) BOOL beep;
@property (nonatomic, assign) BOOL modeChanged;
@property (nonatomic, assign) BOOL symbolKeyboardActive;
@property (nonatomic, copy) NSString* commitText;
@property (nonatomic, copy) NSString* composition;
@property (nonatomic, strong) ZZhuyinBridgeCandidateView* candidates;
@end

// Objective-C++ bridge wrapping ZhuyinEngine and dictionary loading for IMKInputController.
@interface ZZhuyinEngineBridge : NSObject

@property (nonatomic, assign, readonly) BOOL dictionaryLoaded;
@property (nonatomic, assign) BOOL nativeMode;
@property (nonatomic, assign) BOOL fullShapeMode;
@property (nonatomic, assign) BOOL symbolKeyboardActive;

- (instancetype)initWithDefaultDictionary;
- (instancetype)initWithZDictPath:(nullable NSString*)zdictPath;
- (instancetype)initWithImechlexPath:(nullable NSString*)imdPath
                           lcptrPath:(nullable NSString*)lcptrPath
                        lcphrasePath:(nullable NSString*)lcphrasePath;

- (void)applyPersistedConfig:(const zzhuyin::PersistedConfig&)config;
- (zzhuyin::PersistedConfig)persistedConfig;

- (BOOL)willHandleEvent:(NSEvent*)event;
- (ZZhuyinBridgeOutput*)processEvent:(NSEvent*)event;
- (ZZhuyinBridgeOutput*)selectCandidateAtPageOffset:(NSUInteger)pageOffset;
- (ZZhuyinBridgeOutput*)commitSymbol:(NSString*)symbol;
- (void)interruptPendingShift;
- (void)reset;

@end

NS_ASSUME_NONNULL_END

#endif // __OBJC__
