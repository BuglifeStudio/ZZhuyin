#import "macos/ZZhuyinInputController.h"

#import <Carbon/Carbon.h>

#import "macos/MacCandidatePanel.h"
#include "macos/MacConfigStore.h"
#include "macos/MacKeyMap.h"
#import "macos/MacModeIcon.h"
#import "macos/MacSettingsWindow.h"
#import "macos/MacSymbolPanel.h"
#import "macos/MacUpdateChecker.h"

namespace {

bool IsRestrictedToAsciiInputMode(NSString* mode) {
    if (!mode || mode.length == 0) {
        return false;
    }
    NSString* passwordMode = (__bridge NSString*)kTextServiceInputModePassword;
    NSString* romanMode = (__bridge NSString*)kTextServiceInputModeRoman;
    if ([mode isEqualToString:passwordMode] || [mode isEqualToString:romanMode]) {
        return true;
    }
    return ([mode rangeOfString:@"Password" options:NSCaseInsensitiveSearch].location != NSNotFound) ||
           ([mode rangeOfString:@"Roman" options:NSCaseInsensitiveSearch].location != NSNotFound);
}

} // namespace

@implementation ZZhuyinInputController {
    ZZhuyinEngineBridge* _engineBridge;
    ZZhuyinBridgeOutput* _lastOutput;
    BOOL _hadMarkedText;
    BOOL _restrictedAsciiMode;
}

- (instancetype)initWithServer:(IMKServer*)server delegate:(id)delegate client:(id)inputClient {
    self = [super initWithServer:server delegate:delegate client:inputClient];
    if (self) {
        _engineBridge = [[ZZhuyinEngineBridge alloc] initWithDefaultDictionary];
        [_engineBridge applyPersistedConfig:zzhuyin::macos::MacConfigStore::Load()];
        _hadMarkedText = NO;

        [[NSNotificationCenter defaultCenter] addObserver:self
                                                 selector:@selector(onConfigDidChangeNotification:)
                                                     name:ZZhuyinConfigDidChangeNotification
                                                   object:nil];
        [[NSDistributedNotificationCenter defaultCenter] addObserver:self
                                                            selector:@selector(onSystemThemeChanged:)
                                                                name:@"AppleInterfaceThemeChangedNotification"
                                                              object:nil];
    }
    return self;
}

- (void)dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [[NSDistributedNotificationCenter defaultCenter] removeObserver:self];
}

- (void)onSystemThemeChanged:(NSNotification*)note {
    (void)note;
    [self syncPanelsWithConfig:[_engineBridge persistedConfig]];
}

- (void)syncMenuBarInputModeForClient:(id)client simplified:(BOOL)simplified {
    NSString* targetSuffix = simplified ? @".Simplified" : @".Zhuyin";
    NSString* modeKey = simplified
        ? @"com.buglife.inputmethod.ZZhuyin.Simplified"
        : @"com.buglife.inputmethod.ZZhuyin.Zhuyin";

    // Avoid redundant switches (prevents activateServer: recursion).
    TISInputSourceRef current = TISCopyCurrentKeyboardInputSource();
    if (current) {
        CFStringRef curIdRef = static_cast<CFStringRef>(
            TISGetInputSourceProperty(current, kTISPropertyInputSourceID));
        NSString* curId = curIdRef ? (__bridge NSString*)curIdRef : nil;
        const BOOL alreadyActive = (curId != nil && [curId hasSuffix:targetSuffix]);
        const BOOL isZZhuyinActive = (curId != nil && [curId rangeOfString:@"ZZhuyin"].location != NSNotFound);
        CFRelease(current);
        if (alreadyActive || !isZZhuyinActive) {
            return;
        }
    }

    // Ensure the target input mode is enabled in TIS and select it so macOS updates the Menu Bar icon.
    NSString* bundleId = [[NSBundle mainBundle] bundleIdentifier];
    if (!bundleId) {
        bundleId = @"com.buglife.inputmethod.ZZhuyin";
    }
    NSDictionary* filter = @{ (__bridge NSString*)kTISPropertyBundleID: bundleId };
    CFArrayRef cfList = TISCreateInputSourceList((__bridge CFDictionaryRef)filter, true);
    if (cfList) {
        NSArray* sources = (__bridge_transfer NSArray*)cfList;
        for (id item in sources) {
            TISInputSourceRef src = (__bridge TISInputSourceRef)item;
            CFStringRef idRef = static_cast<CFStringRef>(
                TISGetInputSourceProperty(src, kTISPropertyInputSourceID));
            NSString* srcId = idRef ? (__bridge NSString*)idRef : nil;
            if (srcId && [srcId hasSuffix:targetSuffix]) {
                CFBooleanRef enabled = static_cast<CFBooleanRef>(
                    TISGetInputSourceProperty(src, kTISPropertyInputSourceIsEnabled));
                if (enabled != kCFBooleanTrue) {
                    TISEnableInputSource(src);
                }
                TISSelectInputSource(src);
                break;
            }
        }
    }

    id targetClient = client ? client : [self client];
    if ([targetClient respondsToSelector:@selector(selectInputMode:)]) {
        [targetClient selectInputMode:modeKey];
    }
}

- (void)onConfigDidChangeNotification:(NSNotification*)note {
    (void)note;
    const zzhuyin::PersistedConfig cfg = zzhuyin::macos::MacConfigStore::Load();
    [_engineBridge applyPersistedConfig:cfg];
    [self syncPanelsWithConfig:cfg];
    [self syncMenuBarInputModeForClient:[self client] simplified:(cfg.engine.output_simplified ? YES : NO)];
}

- (ZZhuyinEngineBridge*)engineBridge {
    return _engineBridge;
}

- (ZZhuyinBridgeOutput*)lastOutput {
    return _lastOutput;
}

- (NSUInteger)recognizedEvents:(id)sender {
    (void)sender;
    return NSEventMaskKeyDown;
}

- (void)syncPanelsWithConfig:(const zzhuyin::PersistedConfig&)cfg {
    const BOOL isDark = zzhuyin::macos::MacConfigStore::ResolveEffectiveDarkTheme(cfg.ui.theme_mode) ? YES : NO;

    MacCandidatePanel* candPanel = [MacCandidatePanel sharedPanel];
    candPanel.orientation = cfg.engine.orientation;
    candPanel.fontSizePt = cfg.ui.font_size_pt;
    candPanel.fontFamily = cfg.ui.font_family.empty()
        ? nil
        : [NSString stringWithUTF8String:cfg.ui.font_family.c_str()];
    candPanel.lightBgRgb = cfg.ui.light_bg_rgb;
    candPanel.lightTextRgb = cfg.ui.light_text_rgb;
    candPanel.darkBgRgb = cfg.ui.dark_bg_rgb;
    candPanel.darkTextRgb = cfg.ui.dark_text_rgb;
    candPanel.darkTheme = isDark;

    MacSymbolPanel* symPanel = [MacSymbolPanel sharedPanel];
    symPanel.darkTheme = isDark;
}

- (void)bindPanelCallbacks {
    __weak ZZhuyinInputController* weakSelf = self;

    [MacCandidatePanel sharedPanel].onSelect = ^(NSUInteger pageOffset) {
        ZZhuyinInputController* strongSelf = weakSelf;
        if (!strongSelf) return;
        ZZhuyinBridgeOutput* out = [strongSelf.engineBridge selectCandidateAtPageOffset:pageOffset];
        [strongSelf applyBridgeOutput:out client:[strongSelf client]];
    };

    [MacSymbolPanel sharedPanel].onSymbol = ^(NSString* symbol) {
        ZZhuyinInputController* strongSelf = weakSelf;
        if (!strongSelf) return;
        ZZhuyinBridgeOutput* out = [strongSelf.engineBridge commitSymbol:symbol];
        [strongSelf applyBridgeOutput:out client:[strongSelf client]];
    };

    [MacSymbolPanel sharedPanel].onClose = ^{
        ZZhuyinInputController* strongSelf = weakSelf;
        if (!strongSelf) return;
        strongSelf.engineBridge.symbolKeyboardActive = NO;
        [[MacSymbolPanel sharedPanel] hide];
        [strongSelf clearMarkedTextIfNeededWithClient:[strongSelf client]];
    };
}

- (void)clearMarkedTextIfNeededWithClient:(id)client {
    if (_hadMarkedText && [client respondsToSelector:@selector(setMarkedText:selectionRange:replacementRange:)]) {
        [client setMarkedText:@""
               selectionRange:NSMakeRange(0, 0)
             replacementRange:NSMakeRange(NSNotFound, 0)];
    }
    _hadMarkedText = NO;
}

- (void)activateServer:(id)sender {
    [super activateServer:sender];

    const zzhuyin::PersistedConfig cfg = zzhuyin::macos::MacConfigStore::Load();
    [_engineBridge applyPersistedConfig:cfg];
    [self syncPanelsWithConfig:cfg];
    [self bindPanelCallbacks];

    id client = [self client] ? [self client] : sender;
    if ([client respondsToSelector:@selector(overrideKeyboardWithKeyboardNamed:)]) {
        [client overrideKeyboardWithKeyboardNamed:@"com.apple.keylayout.US"];
    }
    [self syncMenuBarInputModeForClient:client simplified:(cfg.engine.output_simplified ? YES : NO)];
    zzhuyin::macos::MaybeAutoCheckUpdateOnStartup();
}

- (void)deactivateServer:(id)sender {
    id client = [self client] ? [self client] : sender;
    _restrictedAsciiMode = NO;
    [self clearCompositionWithClient:client];
    [self hidePalettes];
    [super deactivateServer:sender];
}

- (void)setValue:(id)value forTag:(long)tag client:(id)sender {
    [super setValue:value forTag:tag client:sender];
    if (tag == kTextServiceInputModePropertyTag && [value isKindOfClass:[NSString class]]) {
        const BOOL restricted = IsRestrictedToAsciiInputMode(static_cast<NSString*>(value)) ? YES : NO;
        _restrictedAsciiMode = restricted;
        if (restricted) {
            id client = [self client] ? [self client] : sender;
            [self clearCompositionWithClient:client];
        }
    }
}

- (void)commitComposition:(id)sender {
    id client = [self client] ? [self client] : sender;
    [self clearCompositionWithClient:client];
}

- (void)hidePalettes {
    [[MacCandidatePanel sharedPanel] hide];
    [[MacSymbolPanel sharedPanel] hide];
    [super hidePalettes];
}

- (void)clearCompositionWithClient:(id)client {
    [_engineBridge reset];
    _lastOutput = nil;
    [[MacCandidatePanel sharedPanel] hide];
    [[MacSymbolPanel sharedPanel] hide];
    if (_hadMarkedText && [client respondsToSelector:@selector(setMarkedText:selectionRange:replacementRange:)]) {
        [client setMarkedText:@""
               selectionRange:NSMakeRange(0, 0)
             replacementRange:NSMakeRange(NSNotFound, 0)];
    }
    _hadMarkedText = NO;
}

- (void)applyBridgeOutput:(ZZhuyinBridgeOutput*)out client:(id)client {
    if (out.beep) {
        NSBeep();
    }

    if (out.commitText.length > 0 &&
        [client respondsToSelector:@selector(insertText:replacementRange:)]) {
        [client insertText:out.commitText replacementRange:NSMakeRange(NSNotFound, 0)];
    }

    if (out.composition.length > 0) {
        if ([client respondsToSelector:@selector(setMarkedText:selectionRange:replacementRange:)]) {
            NSDictionary* attrs = [self markForStyle:kTSMHiliteSelectedRawText
                                             atRange:NSMakeRange(0, out.composition.length)];
            NSAttributedString* marked = [[NSAttributedString alloc] initWithString:out.composition
                                                                         attributes:attrs];
            [client setMarkedText:marked
                   selectionRange:NSMakeRange(out.composition.length, 0)
                 replacementRange:NSMakeRange(NSNotFound, 0)];
            _hadMarkedText = YES;
        }
    } else if (out.symbolKeyboardActive && out.commitText.length == 0) {
        // Hold an invisible zero-width marked text while the symbol keyboard is open.
        // Non-empty setMarkedText forces Chromium/Electron/WebKit NSTextInputClient into
        // active IME composition state so the triggering Ctrl+Option+, never leaks a raw ','.
        if ([client respondsToSelector:@selector(setMarkedText:selectionRange:replacementRange:)]) {
            NSAttributedString* invisible = [[NSAttributedString alloc] initWithString:@"\u200B"
                                                                            attributes:@{}];
            [client setMarkedText:invisible
                   selectionRange:NSMakeRange(1, 0)
                 replacementRange:NSMakeRange(NSNotFound, 0)];
            _hadMarkedText = YES;
        }
    } else {
        if (_hadMarkedText && out.commitText.length == 0 &&
            [client respondsToSelector:@selector(setMarkedText:selectionRange:replacementRange:)]) {
            [client setMarkedText:@""
                   selectionRange:NSMakeRange(0, 0)
                 replacementRange:NSMakeRange(NSNotFound, 0)];
        }
        _hadMarkedText = NO;
    }

    _lastOutput = out;
    [self updateCandidateDisplay:out client:client];
    [self updateSymbolKeyboardDisplay:out];
}

- (BOOL)handleEvent:(NSEvent*)event client:(id)sender {
    if (!event) {
        return NO;
    }

    id client = [self client] ? [self client] : sender;

    // Never intercept keys in password / Roman-restricted fields so raw ASCII/numbers pass through.
    if (_restrictedAsciiMode || IsSecureEventInputEnabled()) {
        [self clearCompositionWithClient:client];
        return NO;
    }

    const NSEventType type = event.type;
    if (type != NSEventTypeKeyDown) {
        return NO;
    }

    // Pass Command shortcuts straight through to macOS; dismiss associate panel if open.
    if ((event.modifierFlags & NSEventModifierFlagCommand) != 0) {
        if ([[MacCandidatePanel sharedPanel] isVisible] && !_hadMarkedText) {
            [_engineBridge reset];
            [[MacCandidatePanel sharedPanel] hide];
        }
        return NO;
    }

    ZZhuyinBridgeOutput* out = [_engineBridge processEvent:event];
    if (!out.handled) {
        // Still sync UI if an unhandled key cleared composition or closed the associate window
        // (e.g. Backspace, Enter without selection, Numpad, or uppercase English).
        if (_hadMarkedText ||
            [[MacCandidatePanel sharedPanel] isVisible] ||
            [[MacSymbolPanel sharedPanel] isVisible]) {
            [self applyBridgeOutput:out client:client];
        }
        return NO;
    }

    [self applyBridgeOutput:out client:client];
    return YES;
}

- (NSInteger)queryWindowLevelForClient:(id)client {
    if ([client respondsToSelector:@selector(windowLevel)]) {
        id<IMKTextInput> textInput = static_cast<id<IMKTextInput>>(client);
        return static_cast<NSInteger>([textInput windowLevel]);
    }
    return NSPopUpMenuWindowLevel;
}

- (void)updateCandidateDisplay:(ZZhuyinBridgeOutput*)output client:(nullable id<IMKTextInput>)client {
    MacCandidatePanel* panel = [MacCandidatePanel sharedPanel];
    if (!output.candidates.active || output.candidates.pageItems.count == 0) {
        [panel hide];
        return;
    }

    const zzhuyin::PersistedConfig cfg = [_engineBridge persistedConfig];
    [self syncPanelsWithConfig:cfg];
    [self bindPanelCallbacks];

    NSRect lineRect = NSZeroRect;
    id activeClient = client ? client : [self client];
    if ([activeClient respondsToSelector:@selector(attributesForCharacterIndex:lineHeightRectangle:)]) {
        [activeClient attributesForCharacterIndex:0 lineHeightRectangle:&lineRect];
    }
    if (NSEqualRects(lineRect, NSZeroRect)) {
        NSPoint mouse = [NSEvent mouseLocation];
        lineRect = NSMakeRect(mouse.x, mouse.y, 1.0, 20.0);
    }

    const NSInteger winLevel = [self queryWindowLevelForClient:activeClient];
    [panel updateWithView:output.candidates caretRect:lineRect windowLevel:winLevel];
}

- (void)updateSymbolKeyboardDisplay:(ZZhuyinBridgeOutput*)output {
    MacSymbolPanel* panel = [MacSymbolPanel sharedPanel];
    if (!output.symbolKeyboardActive) {
        [panel hide];
        return;
    }

    const zzhuyin::PersistedConfig cfg = [_engineBridge persistedConfig];
    [self syncPanelsWithConfig:cfg];
    [self bindPanelCallbacks];

    const NSInteger winLevel = [self queryWindowLevelForClient:[self client]];
    [panel showWithWindowLevel:winLevel];
}

- (NSMenu*)menu {
    NSMenu* menu = [[NSMenu alloc] initWithTitle:@"Z注音"];
    const zzhuyin::PersistedConfig cfg = [_engineBridge persistedConfig];
    const bool isFull = _engineBridge.fullShapeMode != NO;
    const bool isSimp = cfg.engine.output_simplified;

    NSMenuItem* fullShapeItem = [[NSMenuItem alloc] initWithTitle:@"全形標點／英數"
                                                           action:@selector(toggleFullShapeMode:)
                                                    keyEquivalent:@""];
    fullShapeItem.state = isFull ? NSControlStateValueOn : NSControlStateValueOff;
    [menu addItem:fullShapeItem];

    NSMenuItem* symbolItem = [[NSMenuItem alloc] initWithTitle:@"標點符號小鍵盤"
                                                        action:@selector(toggleSymbolKeyboard:)
                                                 keyEquivalent:@""];
    symbolItem.state = _engineBridge.symbolKeyboardActive ? NSControlStateValueOn : NSControlStateValueOff;
    [menu addItem:symbolItem];

    [menu addItem:[NSMenuItem separatorItem]];

    // Use direct top-level menu item instead of a nested submenu because macOS TextInputMenuAgent
    // does not reliably dispatch selectors inside nested submenus.
    NSMenuItem* simplifiedItem = [[NSMenuItem alloc] initWithTitle:@"輸出簡體中文"
                                                            action:@selector(toggleSimplifiedOutput:)
                                                     keyEquivalent:@""];
    simplifiedItem.state = isSimp ? NSControlStateValueOn : NSControlStateValueOff;
    simplifiedItem.image = zzhuyin::macos::RenderModeIcon(true, false, isSimp);
    [menu addItem:simplifiedItem];

    [menu addItem:[NSMenuItem separatorItem]];

    NSMenuItem* prefsItem = [[NSMenuItem alloc] initWithTitle:@"Z注音 設定..."
                                                       action:@selector(showPreferences:)
                                                keyEquivalent:@""];
    [menu addItem:prefsItem];

    return menu;
}

- (void)toggleFullShapeMode:(id)sender {
    (void)sender;
    _engineBridge.fullShapeMode = !_engineBridge.fullShapeMode;
}

- (void)toggleSymbolKeyboard:(id)sender {
    (void)sender;
    const BOOL next = !_engineBridge.symbolKeyboardActive;
    _engineBridge.symbolKeyboardActive = next;
    if (next) {
        [[MacCandidatePanel sharedPanel] hide];
        const zzhuyin::PersistedConfig cfg = [_engineBridge persistedConfig];
        [self syncPanelsWithConfig:cfg];
        [self bindPanelCallbacks];
        [[MacSymbolPanel sharedPanel] showWithWindowLevel:[self queryWindowLevelForClient:[self client]]];
    } else {
        [[MacSymbolPanel sharedPanel] hide];
    }
}

- (void)toggleSimplifiedOutput:(id)sender {
    (void)sender;
    zzhuyin::PersistedConfig cfg = [_engineBridge persistedConfig];
    cfg.engine.output_simplified = !cfg.engine.output_simplified;
    [_engineBridge applyPersistedConfig:cfg];
    zzhuyin::macos::MacConfigStore::Save(cfg);
    [self syncMenuBarInputModeForClient:[self client] simplified:(cfg.engine.output_simplified ? YES : NO)];
    [[NSNotificationCenter defaultCenter] postNotificationName:ZZhuyinConfigDidChangeNotification
                                                        object:nil];
}

- (void)showPreferences:(id)sender {
    (void)sender;
    __weak ZZhuyinInputController* weakSelf = self;
    [[MacSettingsWindowController sharedController] showWithOnSaved:^(const zzhuyin::PersistedConfig& cfg) {
        ZZhuyinInputController* strongSelf = weakSelf;
        if (strongSelf) {
            [strongSelf.engineBridge applyPersistedConfig:cfg];
            [strongSelf syncPanelsWithConfig:cfg];
        }
    }];
}

@end
