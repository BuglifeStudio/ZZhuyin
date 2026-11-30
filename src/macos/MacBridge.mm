#import "macos/MacBridge.h"

#include "core/dictionary.h"
#include "core/engine.h"
#include "core/imechlex_dict.h"
#include "core/zdict.h"

#import <CoreFoundation/CoreFoundation.h>

#include <memory>
#include <mutex>
#include <vector>

namespace zzhuyin::macos {

namespace {

class EmptyDictionary final : public IDictionary {
public:
    std::vector<std::u16string> LookupReading(
        uint16_t, const CharsetFilterConfig&) const override {
        return {};
    }
    std::vector<std::u16string> LookupAssociate(char16_t) const override {
        return {};
    }
};

uint32_t ExtractMacModifiers(NSEventModifierFlags flags) {
    uint32_t m = 0;
    if ((flags & NSEventModifierFlagShift) != 0)    m |= mac_mod::kShift;
    if ((flags & NSEventModifierFlagControl) != 0)  m |= mac_mod::kControl;
    if ((flags & NSEventModifierFlagOption) != 0)   m |= mac_mod::kOption;
    if ((flags & NSEventModifierFlagCommand) != 0)  m |= mac_mod::kCommand;
    if ((flags & NSEventModifierFlagCapsLock) != 0) m |= mac_mod::kCapsLock;
    return m;
}

char16_t ExtractFirstU16Char(NSString* s) {
    if (!s || s.length == 0) {
        return 0;
    }
    return static_cast<char16_t>([s characterAtIndex:0]);
}

} // namespace

NSString* U16StringToNSString(const std::u16string& str) {
    if (str.empty()) {
        return @"";
    }
    static_assert(sizeof(unichar) == sizeof(char16_t), "unichar must be 16-bit");
    return [NSString stringWithCharacters:reinterpret_cast<const unichar*>(str.data())
                                   length:static_cast<NSUInteger>(str.size())];
}

std::u16string NSStringToU16String(NSString* str) {
    if (!str || str.length == 0) {
        return {};
    }
    static_assert(sizeof(unichar) == sizeof(char16_t), "unichar must be 16-bit");
    const NSUInteger len = str.length;
    std::u16string out(static_cast<size_t>(len), u'\0');
    [str getCharacters:reinterpret_cast<unichar*>(out.data()) range:NSMakeRange(0, len)];
    return out;
}

std::optional<KeyEvent> TranslateNSEvent(NSEvent* event) {
    if (!event) {
        return std::nullopt;
    }

    const NSEventType type = event.type;
    if (type != NSEventTypeKeyDown &&
        type != NSEventTypeKeyUp &&
        type != NSEventTypeFlagsChanged) {
        return std::nullopt;
    }

    MacKeyInput input{};
    input.mac_keycode = static_cast<uint16_t>(event.keyCode);
    input.modifiers = ExtractMacModifiers(event.modifierFlags);
    input.is_flags_changed = (type == NSEventTypeFlagsChanged);
    input.is_key_up = (type == NSEventTypeKeyUp);
    input.timestamp_ms = static_cast<uint64_t>(event.timestamp * 1000.0);

    if (!input.is_flags_changed && !input.is_key_up) {
        // When Control or Option is held, `characters` may emit control/dead-key glyphs;
        // prefer `charactersIgnoringModifiers` in that case, otherwise use `characters`
        // so shifted punctuation (e.g. '!', '?') is preserved.
        const bool has_ctrl_opt = (input.modifiers & (mac_mod::kControl | mac_mod::kOption)) != 0;
        NSString* chars = has_ctrl_opt ? event.charactersIgnoringModifiers : event.characters;
        if (!chars || chars.length == 0) {
            chars = event.charactersIgnoringModifiers;
        }
        input.unicode_char = ExtractFirstU16Char(chars);
    }

    return TranslateMacKeyInput(input);
}

NSString* ConvertToSimplifiedNSString(NSString* _Nullable text) {
    if (!text || text.length == 0) {
        return text ? text : @"";
    }
    NSMutableString* mutableStr = [text mutableCopy];
    CFStringTransform(
        (__bridge CFMutableStringRef)mutableStr,
        nullptr,
        CFSTR("Traditional-Simplified"),
        false);
    return [mutableStr copy];
}

namespace {

NSString* FirstExistingFileInDir(NSString* dir, NSArray<NSString*>* candidates) {
    NSFileManager* fm = [NSFileManager defaultManager];
    for (NSString* name in candidates) {
        NSString* path = [dir stringByAppendingPathComponent:name];
        if ([fm isReadableFileAtPath:path]) {
            return path;
        }
    }
    return nil;
}

} // namespace

NSString* _Nullable FindDefaultDictionaryPath(NSString* _Nullable* _Nullable outLcptrPath,
                                              NSString* _Nullable* _Nullable outLcphrasePath,
                                              BOOL* _Nullable outIsImechlex) {
    if (outLcptrPath) *outLcptrPath = nil;
    if (outLcphrasePath) *outLcphrasePath = nil;
    if (outIsImechlex) *outIsImechlex = NO;

    NSArray<NSString*>* appSupportDirs = NSSearchPathForDirectoriesInDomains(
        NSApplicationSupportDirectory, NSUserDomainMask, YES);
    if (appSupportDirs.count > 0) {
        NSString* zzDir = [appSupportDirs[0] stringByAppendingPathComponent:@"ZZhuyin"];
        NSString* imdPath = FirstExistingFileInDir(zzDir, @[@"IMTCPH.IMD", @"imtcph.imd"]);
        if (imdPath) {
            if (outLcptrPath) {
                *outLcptrPath = FirstExistingFileInDir(zzDir, @[@"LCPTR.TBL", @"lcptr.tbl"]);
            }
            if (outLcphrasePath) {
                *outLcphrasePath = FirstExistingFileInDir(zzDir, @[@"LCPHRASE.TBL", @"lcphrase.tbl"]);
            }
            if (outIsImechlex) *outIsImechlex = YES;
            return imdPath;
        }

        NSString* userZdict = [zzDir stringByAppendingPathComponent:@"zzhuyin.zdict"];
        if ([[NSFileManager defaultManager] isReadableFileAtPath:userZdict]) {
            return userZdict;
        }
    }

    NSString* bundleZdict = [[NSBundle mainBundle] pathForResource:@"zzhuyin" ofType:@"zdict"];
    if (bundleZdict && [[NSFileManager defaultManager] isReadableFileAtPath:bundleZdict]) {
        return bundleZdict;
    }

    return nil;
}

} // namespace zzhuyin::macos

@implementation ZZhuyinBridgeCandidateView
- (instancetype)init {
    self = [super init];
    if (self) {
        _pageItems = @[];
    }
    return self;
}
@end

@implementation ZZhuyinBridgeOutput
- (instancetype)init {
    self = [super init];
    if (self) {
        _commitText = @"";
        _composition = @"";
        _candidates = [[ZZhuyinBridgeCandidateView alloc] init];
    }
    return self;
}
@end

namespace {

std::pair<std::shared_ptr<const zzhuyin::IDictionary>, BOOL> LoadSharedDefaultDictionary() {
    static std::mutex s_mutex;
    static std::shared_ptr<const zzhuyin::IDictionary> s_cached_dict;
    static BOOL s_cached_loaded = NO;

    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_cached_dict && s_cached_loaded) {
        return {s_cached_dict, YES};
    }

    NSString* lcptrPath = nil;
    NSString* lcphrasePath = nil;
    BOOL isImechlex = NO;
    NSString* path = zzhuyin::macos::FindDefaultDictionaryPath(&lcptrPath, &lcphrasePath, &isImechlex);

    if (path) {
        if (isImechlex) {
            auto imechlex = std::make_shared<zzhuyin::ImechlexDictionary>();
            if (imechlex->LoadImechlex(std::filesystem::path([path fileSystemRepresentation]))) {
                if (lcptrPath.length > 0 && lcphrasePath.length > 0) {
                    imechlex->LoadAssociateTables(
                        std::filesystem::path([lcptrPath fileSystemRepresentation]),
                        std::filesystem::path([lcphrasePath fileSystemRepresentation]));
                }
                s_cached_dict = imechlex;
                s_cached_loaded = YES;
                return {s_cached_dict, YES};
            }
        } else {
            auto zdict = std::make_shared<zzhuyin::ZDictDictionary>();
            if (zdict->Load(std::filesystem::path([path fileSystemRepresentation]))) {
                s_cached_dict = zdict;
                s_cached_loaded = YES;
                return {s_cached_dict, YES};
            }
        }
    }

    return {std::make_shared<zzhuyin::macos::EmptyDictionary>(), NO};
}

} // namespace

@implementation ZZhuyinEngineBridge {
    std::shared_ptr<const zzhuyin::IDictionary> _dict;
    std::unique_ptr<zzhuyin::ZhuyinEngine> _engine;
    zzhuyin::PersistedConfig _config;
    BOOL _dictionaryLoaded;
}

- (instancetype)initWithDictionary:(std::shared_ptr<const zzhuyin::IDictionary>)dict
                            loaded:(BOOL)loaded {
    self = [super init];
    if (self) {
        _dictionaryLoaded = loaded;
        _dict = std::move(dict);
        if (!_dict) {
            _dict = std::make_shared<zzhuyin::macos::EmptyDictionary>();
        }
        _config = zzhuyin::PersistedConfig{};
        // macOS uses the system ABC input source for English; keep ZZhuyin always in Chinese mode.
        _config.engine.default_native_mode = true;
        _config.engine.left_shift_toggle_mode = false;
        _config.engine.right_shift_toggle_mode = false;
        _engine = std::make_unique<zzhuyin::ZhuyinEngine>(*_dict, _config.engine);
    }
    return self;
}

- (instancetype)initWithDefaultDictionary {
    auto [dict, loaded] = LoadSharedDefaultDictionary();
    return [self initWithDictionary:std::move(dict) loaded:loaded];
}

- (instancetype)initWithZDictPath:(NSString*)zdictPath {
    auto zdict = std::make_shared<zzhuyin::ZDictDictionary>();
    BOOL loaded = NO;
    if (zdictPath.length > 0) {
        loaded = zdict->Load(std::filesystem::path([zdictPath fileSystemRepresentation])) ? YES : NO;
    }
    return [self initWithDictionary:std::move(zdict) loaded:loaded];
}

- (instancetype)initWithImechlexPath:(NSString*)imdPath
                           lcptrPath:(NSString*)lcptrPath
                        lcphrasePath:(NSString*)lcphrasePath {
    auto imechlex = std::make_shared<zzhuyin::ImechlexDictionary>();
    BOOL loaded = NO;
    if (imdPath.length > 0) {
        loaded = imechlex->LoadImechlex(std::filesystem::path([imdPath fileSystemRepresentation]))
            ? YES : NO;
        if (loaded && lcptrPath.length > 0 && lcphrasePath.length > 0) {
            imechlex->LoadAssociateTables(
                std::filesystem::path([lcptrPath fileSystemRepresentation]),
                std::filesystem::path([lcphrasePath fileSystemRepresentation]));
        }
    }
    return [self initWithDictionary:std::move(imechlex) loaded:loaded];
}

- (BOOL)dictionaryLoaded {
    return _dictionaryLoaded;
}

- (BOOL)nativeMode {
    return _engine && _engine->IsNativeMode();
}

- (void)setNativeMode:(BOOL)nativeMode {
    if (_engine) {
        _engine->SetNativeMode(nativeMode != NO);
    }
}

- (BOOL)fullShapeMode {
    return _engine && _engine->IsFullShapeMode();
}

- (void)setFullShapeMode:(BOOL)fullShapeMode {
    if (_engine) {
        _engine->SetFullShapeMode(fullShapeMode != NO);
    }
}

- (BOOL)symbolKeyboardActive {
    return _engine && _engine->IsSymbolKeyboardActive();
}

- (void)setSymbolKeyboardActive:(BOOL)symbolKeyboardActive {
    if (_engine) {
        _engine->SetSymbolKeyboardActive(symbolKeyboardActive != NO);
    }
}

- (void)applyPersistedConfig:(const zzhuyin::PersistedConfig&)config {
    _config = config;
    // macOS relies on the system ABC input source for English; disable internal mode switching.
    _config.engine.default_native_mode = true;
    _config.engine.left_shift_toggle_mode = false;
    _config.engine.right_shift_toggle_mode = false;
    if (_engine) {
        _engine->SetConfig(_config.engine);
        _engine->SetNativeMode(true);
    }
}

- (zzhuyin::PersistedConfig)persistedConfig {
    return _config;
}

- (BOOL)willHandleEvent:(NSEvent*)event {
    if (!_engine) {
        return NO;
    }
    const auto kev = zzhuyin::macos::TranslateNSEvent(event);
    if (!kev.has_value()) {
        return NO;
    }
    // Let macOS handle Ctrl+Space for system input source switching (ABC <-> ZZhuyin).
    if (kev->vk_code == zzhuyin::vk::kSpace &&
        (kev->modifiers & (zzhuyin::mod::kShift | zzhuyin::mod::kControl | zzhuyin::mod::kAlt)) ==
            zzhuyin::mod::kControl) {
        return NO;
    }
    return _engine->WillHandleKey(*kev) ? YES : NO;
}

- (ZZhuyinBridgeOutput*)buildOutputFromEngineOutput:(const zzhuyin::EngineOutput&)out {
    ZZhuyinBridgeOutput* result = [[ZZhuyinBridgeOutput alloc] init];
    const bool to_simplified = _config.engine.output_simplified;

    auto convert_u16 = [to_simplified](const std::u16string& s) -> NSString* {
        NSString* ns = zzhuyin::macos::U16StringToNSString(s);
        return to_simplified ? zzhuyin::macos::ConvertToSimplifiedNSString(ns) : ns;
    };

    result.handled = out.handled ? YES : NO;
    result.beep = out.beep ? YES : NO;
    result.modeChanged = out.mode_changed ? YES : NO;
    result.symbolKeyboardActive = out.symbol_keyboard_active ? YES : NO;
    result.commitText = convert_u16(out.commit_text);
    result.composition = convert_u16(out.composition);

    ZZhuyinBridgeCandidateView* cand = result.candidates;
    cand.active = out.candidates.active ? YES : NO;
    cand.isAssociate = out.candidates.is_associate ? YES : NO;
    cand.hasSelection = out.candidates.has_selection ? YES : NO;
    cand.totalCount = static_cast<NSUInteger>(out.candidates.total_count);
    cand.selectedIndex = static_cast<NSUInteger>(out.candidates.selected_index);
    cand.pageStart = static_cast<NSUInteger>(out.candidates.page_start);

    NSMutableArray<NSString*>* items =
        [NSMutableArray arrayWithCapacity:out.candidates.page_items.size()];
    for (const auto& item : out.candidates.page_items) {
        [items addObject:convert_u16(item)];
    }
    cand.pageItems = [items copy];

    return result;
}

- (ZZhuyinBridgeOutput*)processEvent:(NSEvent*)event {
    if (!_engine) {
        return [[ZZhuyinBridgeOutput alloc] init];
    }

    const auto kev = zzhuyin::macos::TranslateNSEvent(event);
    if (!kev.has_value()) {
        return [[ZZhuyinBridgeOutput alloc] init];
    }
    // Let macOS handle Ctrl+Space for system input source switching (ABC <-> ZZhuyin).
    if (kev->vk_code == zzhuyin::vk::kSpace &&
        (kev->modifiers & (zzhuyin::mod::kShift | zzhuyin::mod::kControl | zzhuyin::mod::kAlt)) ==
            zzhuyin::mod::kControl) {
        return [[ZZhuyinBridgeOutput alloc] init];
    }

    const zzhuyin::EngineOutput out = _engine->ProcessKey(*kev);
    return [self buildOutputFromEngineOutput:out];
}

- (ZZhuyinBridgeOutput*)selectCandidateAtPageOffset:(NSUInteger)pageOffset {
    if (!_engine || pageOffset >= 9) {
        return [[ZZhuyinBridgeOutput alloc] init];
    }

    zzhuyin::KeyEvent ev{};
    ev.vk_code = static_cast<uint16_t>('1' + pageOffset);
    ev.unicode_char = static_cast<char16_t>('1' + pageOffset);
    if (_engine->State() == zzhuyin::EngineState::CandidateAssociate) {
        ev.modifiers = zzhuyin::mod::kShift;
    }

    const zzhuyin::EngineOutput out = _engine->ProcessKey(ev);
    return [self buildOutputFromEngineOutput:out];
}

- (ZZhuyinBridgeOutput*)commitSymbol:(NSString*)symbol {
    if (!_engine || symbol.length == 0) {
        return [[ZZhuyinBridgeOutput alloc] init];
    }

    _engine->SetSymbolKeyboardActive(false);
    zzhuyin::EngineOutput out{};
    out.handled = true;
    out.commit_text = zzhuyin::macos::NSStringToU16String(symbol);
    out.symbol_keyboard_active = false;
    return [self buildOutputFromEngineOutput:out];
}

- (void)interruptPendingShift {
    if (_engine) {
        _engine->InterruptShiftToggle();
    }
}

- (void)reset {
    if (_engine) {
        _engine->Reset();
        _engine->SetSymbolKeyboardActive(false);
    }
}

@end
