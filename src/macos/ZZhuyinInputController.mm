#import "macos/ZZhuyinInputController.h"

#import <Carbon/Carbon.h>

#import "macos/MacCandidatePanel.h"
#include "macos/MacConfigStore.h"
#include "macos/MacKeyMap.h"
#import "macos/MacModeIcon.h"
#import "macos/MacSettingsWindow.h"
#import "macos/MacSymbolPanel.h"

@implementation ZZhuyinInputController {
    ZZhuyinEngineBridge* _engineBridge;
    ZZhuyinBridgeOutput* _lastOutput;
    BOOL _hadMarkedText;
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

- (void)onConfigDidChangeNotification:(NSNotification*)note {
    (void)note;
    const zzhuyin::PersistedConfig cfg = zzhuyin::macos::MacConfigStore::Load();
    [_engineBridge applyPersistedConfig:cfg];
    [self syncPanelsWithConfig:cfg];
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
}

- (void)deactivateServer:(id)sender {
    id client = [self client] ? [self client] : sender;
    [self clearCompositionWithClient:client];
    [self hidePalettes];
    [super deactivateServer:sender];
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

    // Never intercept keys while macOS Secure Event Input (e.g., password fields) is active.
    if (IsSecureEventInputEnabled()) {
        [self clearCompositionWithClient:client];
        return NO;
    }

    const NSEventType type = event.type;
    if (type != NSEventTypeKeyDown) {
        return NO;
    }

    // Pass Command shortcuts straight through to macOS.
    if ((event.modifierFlags & NSEventModifierFlagCommand) != 0) {
        return NO;
    }

    ZZhuyinBridgeOutput* out = [_engineBridge processEvent:event];
    if (!out.handled) {
        // Still clear stale marked text if an unhandled key cleared composition (e.g. Numpad).
        if (_hadMarkedText && out.composition.length == 0 && out.commitText.length == 0) {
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

    NSMenuItem* scriptParent = [[NSMenuItem alloc] initWithTitle:@"輸出字種"
                                                          action:nil
                                                   keyEquivalent:@""];
    NSMenu* scriptSubmenu = [[NSMenu alloc] initWithTitle:@"輸出字種"];

    NSMenuItem* tradItem = [[NSMenuItem alloc] initWithTitle:@"繁體"
                                                      action:@selector(setTraditionalOutput:)
                                               keyEquivalent:@""];
    tradItem.state = !isSimp ? NSControlStateValueOn : NSControlStateValueOff;
    tradItem.image = zzhuyin::macos::RenderModeIcon(true, false, false);
    [scriptSubmenu addItem:tradItem];

    NSMenuItem* simpItem = [[NSMenuItem alloc] initWithTitle:@"簡體"
                                                      action:@selector(setSimplifiedOutput:)
                                               keyEquivalent:@""];
    simpItem.state = isSimp ? NSControlStateValueOn : NSControlStateValueOff;
    simpItem.image = zzhuyin::macos::RenderModeIcon(true, false, true);
    [scriptSubmenu addItem:simpItem];

    [menu setSubmenu:scriptSubmenu forItem:scriptParent];
    [menu addItem:scriptParent];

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

- (void)setTraditionalOutput:(id)sender {
    (void)sender;
    zzhuyin::PersistedConfig cfg = [_engineBridge persistedConfig];
    cfg.engine.output_simplified = false;
    [_engineBridge applyPersistedConfig:cfg];
    zzhuyin::macos::MacConfigStore::Save(cfg);
    [[NSNotificationCenter defaultCenter] postNotificationName:ZZhuyinConfigDidChangeNotification
                                                        object:nil];
}

- (void)setSimplifiedOutput:(id)sender {
    (void)sender;
    zzhuyin::PersistedConfig cfg = [_engineBridge persistedConfig];
    cfg.engine.output_simplified = true;
    [_engineBridge applyPersistedConfig:cfg];
    zzhuyin::macos::MacConfigStore::Save(cfg);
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
