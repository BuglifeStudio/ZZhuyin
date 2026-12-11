#include "macos/MacConfigStore.h"

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>

#include <algorithm>

namespace zzhuyin::macos {

namespace {

NSString* const kKeyKeyboardLayout          = @"KeyboardLayout";
NSString* const kKeyOutputBig5Only          = @"OutputBig5Only";
NSString* const kKeyIncludeExtA             = @"IncludeExtA";
NSString* const kKeyIncludeExtB             = @"IncludeExtB";
NSString* const kKeyAllowCns                = @"AllowCns";
NSString* const kKeyIncludeHkscs            = @"IncludeHkscs";
NSString* const kKeyPromptAssociatePhrase   = @"PromptAssociatePhrase";
NSString* const kKeyAssociatePageKey        = @"AssociatePageKey";
NSString* const kKeyDefaultNativeMode       = @"DefaultNativeMode";
NSString* const kKeyEnablePunctuationInput  = @"EnablePunctuationInput";
NSString* const kKeyEnableWarningBeep       = @"EnableWarningBeep";
NSString* const kKeyLeftShiftToggleMode     = @"LeftShiftToggleMode";
NSString* const kKeyRightShiftToggleMode    = @"RightShiftToggleMode";
NSString* const kKeyIgnoreCapsLock          = @"IgnoreCapsLock";
NSString* const kKeyOutputSimplified        = @"OutputSimplified";
NSString* const kKeyCandidateOrientation    = @"CandidateOrientation";
NSString* const kKeyFontSizePt              = @"FontSizePt";
NSString* const kKeyFontFamily              = @"FontFamily";
NSString* const kKeyCandLightBgRgb          = @"CandidateLightBgRgb";
NSString* const kKeyCandLightTextRgb        = @"CandidateLightTextRgb";
NSString* const kKeyCandDarkBgRgb           = @"CandidateDarkBgRgb";
NSString* const kKeyCandDarkTextRgb         = @"CandidateDarkTextRgb";
NSString* const kKeyAppearanceStyle         = @"AppearanceStyle";
NSString* const kKeyCustomBgRgb             = @"CustomBgRgb";
NSString* const kKeyCustomTextRgb           = @"CustomTextRgb";
NSString* const kKeyCustomSelBgRgb          = @"CustomSelBgRgb";
NSString* const kKeyThemeMode               = @"ThemeMode";
NSString* const kKeyDarkTheme               = @"DarkTheme";

NSUserDefaults* OpenDefaults(const char* suite_name) {
    if (suite_name && suite_name[0] != '\0') {
        NSString* name = [NSString stringWithUTF8String:suite_name];
        if (name) {
            return [[NSUserDefaults alloc] initWithSuiteName:name];
        }
    }
    return [NSUserDefaults standardUserDefaults];
}

bool ReadBool(NSUserDefaults* defaults, NSString* key, bool fallback) {
    id obj = [defaults objectForKey:key];
    if ([obj isKindOfClass:[NSNumber class]]) {
        return [(NSNumber*)obj boolValue] != NO;
    }
    return fallback;
}

int ReadInt(NSUserDefaults* defaults, NSString* key, int fallback) {
    id obj = [defaults objectForKey:key];
    if ([obj isKindOfClass:[NSNumber class]]) {
        return [(NSNumber*)obj intValue];
    }
    return fallback;
}

} // namespace

PersistedConfig MacConfigStore::Load(const char* suite_name) {
    @autoreleasepool {
        PersistedConfig cfg{};
        NSUserDefaults* defaults = OpenDefaults(suite_name);
        if (!defaults) {
            return cfg;
        }

        const int layout_val = ReadInt(defaults, kKeyKeyboardLayout, static_cast<int>(cfg.engine.layout));
        if (layout_val >= 1 && layout_val <= 4) {
            cfg.engine.layout = static_cast<KeyboardLayout>(layout_val);
        }

        cfg.engine.charset_filter.output_big5_only =
            ReadBool(defaults, kKeyOutputBig5Only, cfg.engine.charset_filter.output_big5_only);
        cfg.engine.charset_filter.include_ext_a =
            ReadBool(defaults, kKeyIncludeExtA, cfg.engine.charset_filter.include_ext_a);
        cfg.engine.charset_filter.include_ext_b =
            ReadBool(defaults, kKeyIncludeExtB, cfg.engine.charset_filter.include_ext_b);
        cfg.engine.charset_filter.allow_cns =
            ReadBool(defaults, kKeyAllowCns, cfg.engine.charset_filter.allow_cns);
        cfg.engine.charset_filter.include_hkscs =
            ReadBool(defaults, kKeyIncludeHkscs, cfg.engine.charset_filter.include_hkscs);

        cfg.engine.prompt_associate_phrase =
            ReadBool(defaults, kKeyPromptAssociatePhrase, cfg.engine.prompt_associate_phrase);
        const int assoc_key_val =
            ReadInt(defaults, kKeyAssociatePageKey, static_cast<int>(cfg.engine.associate_page_key));
        if (assoc_key_val >= 0 && assoc_key_val <= 2) {
            cfg.engine.associate_page_key = static_cast<AssociatePageKey>(assoc_key_val);
        }
        cfg.engine.default_native_mode =
            ReadBool(defaults, kKeyDefaultNativeMode, cfg.engine.default_native_mode);
        cfg.engine.enable_punctuation_input =
            ReadBool(defaults, kKeyEnablePunctuationInput, cfg.engine.enable_punctuation_input);
        cfg.engine.enable_warning_beep =
            ReadBool(defaults, kKeyEnableWarningBeep, cfg.engine.enable_warning_beep);
        cfg.engine.left_shift_toggle_mode =
            ReadBool(defaults, kKeyLeftShiftToggleMode, cfg.engine.left_shift_toggle_mode);
        cfg.engine.right_shift_toggle_mode =
            ReadBool(defaults, kKeyRightShiftToggleMode, cfg.engine.right_shift_toggle_mode);
        cfg.engine.ignore_capslock =
            ReadBool(defaults, kKeyIgnoreCapsLock, cfg.engine.ignore_capslock);
        cfg.engine.output_simplified =
            ReadBool(defaults, kKeyOutputSimplified, cfg.engine.output_simplified);

        const int orient_val =
            ReadInt(defaults, kKeyCandidateOrientation, static_cast<int>(cfg.engine.orientation));
        if (orient_val >= 0 && orient_val <= 1) {
            cfg.engine.orientation = static_cast<CandidateOrientation>(orient_val);
        }

        const int font_pt = ReadInt(defaults, kKeyFontSizePt, cfg.ui.font_size_pt);
        cfg.ui.font_size_pt = std::clamp(font_pt, UiConfig::kMinFontSizePt, UiConfig::kMaxFontSizePt);

        id fontFamilyObj = [defaults objectForKey:kKeyFontFamily];
        if ([fontFamilyObj isKindOfClass:[NSString class]]) {
            const char* utf8 = [(NSString*)fontFamilyObj UTF8String];
            if (utf8) {
                cfg.ui.font_family = utf8;
            }
        }
        if ([defaults objectForKey:kKeyCandLightBgRgb] != nil) {
            cfg.ui.light_bg_rgb = static_cast<uint32_t>(ReadInt(defaults, kKeyCandLightBgRgb, static_cast<int>(cfg.ui.light_bg_rgb))) & 0xFFFFFFu;
        }
        if ([defaults objectForKey:kKeyCandLightTextRgb] != nil) {
            cfg.ui.light_text_rgb = static_cast<uint32_t>(ReadInt(defaults, kKeyCandLightTextRgb, static_cast<int>(cfg.ui.light_text_rgb))) & 0xFFFFFFu;
        }
        if ([defaults objectForKey:kKeyCandDarkBgRgb] != nil) {
            cfg.ui.dark_bg_rgb = static_cast<uint32_t>(ReadInt(defaults, kKeyCandDarkBgRgb, static_cast<int>(cfg.ui.dark_bg_rgb))) & 0xFFFFFFu;
        }
        if ([defaults objectForKey:kKeyCandDarkTextRgb] != nil) {
            cfg.ui.dark_text_rgb = static_cast<uint32_t>(ReadInt(defaults, kKeyCandDarkTextRgb, static_cast<int>(cfg.ui.dark_text_rgb))) & 0xFFFFFFu;
        }
        if ([defaults objectForKey:kKeyAppearanceStyle] != nil) {
            const int styleVal = ReadInt(defaults, kKeyAppearanceStyle, 0);
            if (styleVal >= 0 && styleVal <= 3) {
                cfg.ui.appearance_style = static_cast<AppearanceStyle>(styleVal);
            }
        }
        if ([defaults objectForKey:kKeyCustomBgRgb] != nil) {
            cfg.ui.custom_bg_rgb = static_cast<uint32_t>(ReadInt(defaults, kKeyCustomBgRgb, static_cast<int>(cfg.ui.custom_bg_rgb))) & 0xFFFFFFu;
        }
        if ([defaults objectForKey:kKeyCustomTextRgb] != nil) {
            cfg.ui.custom_text_rgb = static_cast<uint32_t>(ReadInt(defaults, kKeyCustomTextRgb, static_cast<int>(cfg.ui.custom_text_rgb))) & 0xFFFFFFu;
        }
        if ([defaults objectForKey:kKeyCustomSelBgRgb] != nil) {
            cfg.ui.custom_sel_bg_rgb = static_cast<uint32_t>(ReadInt(defaults, kKeyCustomSelBgRgb, static_cast<int>(cfg.ui.custom_sel_bg_rgb))) & 0xFFFFFFu;
        }

        id themeObj = [defaults objectForKey:kKeyThemeMode];
        if ([themeObj isKindOfClass:[NSNumber class]]) {
            const int tm = [(NSNumber*)themeObj intValue];
            if (tm >= 0 && tm <= 2) {
                cfg.ui.theme_mode = static_cast<ThemeMode>(tm);
                cfg.ui.dark_theme = (cfg.ui.theme_mode == ThemeMode::Dark);
            }
        } else if ([defaults objectForKey:kKeyDarkTheme] != nil) {
            cfg.ui.dark_theme = ReadBool(defaults, kKeyDarkTheme, false);
            cfg.ui.theme_mode = cfg.ui.dark_theme ? ThemeMode::Dark : ThemeMode::Light;
        } else {
            cfg.ui.theme_mode = ThemeMode::System;
            cfg.ui.dark_theme = false;
        }

        return cfg;
    }
}

bool MacConfigStore::Save(const PersistedConfig& cfg, const char* suite_name) {
    @autoreleasepool {
        NSUserDefaults* defaults = OpenDefaults(suite_name);
        if (!defaults) {
            return false;
        }

        [defaults setInteger:static_cast<NSInteger>(cfg.engine.layout) forKey:kKeyKeyboardLayout];
        [defaults setBool:(cfg.engine.charset_filter.output_big5_only ? YES : NO) forKey:kKeyOutputBig5Only];
        [defaults setBool:(cfg.engine.charset_filter.include_ext_a ? YES : NO) forKey:kKeyIncludeExtA];
        [defaults setBool:(cfg.engine.charset_filter.include_ext_b ? YES : NO) forKey:kKeyIncludeExtB];
        [defaults setBool:(cfg.engine.charset_filter.allow_cns ? YES : NO) forKey:kKeyAllowCns];
        [defaults setBool:(cfg.engine.charset_filter.include_hkscs ? YES : NO) forKey:kKeyIncludeHkscs];
        [defaults setBool:(cfg.engine.prompt_associate_phrase ? YES : NO) forKey:kKeyPromptAssociatePhrase];
        [defaults setInteger:static_cast<NSInteger>(cfg.engine.associate_page_key) forKey:kKeyAssociatePageKey];
        [defaults setBool:(cfg.engine.default_native_mode ? YES : NO) forKey:kKeyDefaultNativeMode];
        [defaults setBool:(cfg.engine.enable_punctuation_input ? YES : NO) forKey:kKeyEnablePunctuationInput];
        [defaults setBool:(cfg.engine.enable_warning_beep ? YES : NO) forKey:kKeyEnableWarningBeep];
        [defaults setBool:(cfg.engine.left_shift_toggle_mode ? YES : NO) forKey:kKeyLeftShiftToggleMode];
        [defaults setBool:(cfg.engine.right_shift_toggle_mode ? YES : NO) forKey:kKeyRightShiftToggleMode];
        [defaults setBool:(cfg.engine.ignore_capslock ? YES : NO) forKey:kKeyIgnoreCapsLock];
        [defaults setBool:(cfg.engine.output_simplified ? YES : NO) forKey:kKeyOutputSimplified];
        [defaults setInteger:static_cast<NSInteger>(cfg.engine.orientation) forKey:kKeyCandidateOrientation];
        [defaults setInteger:std::clamp(cfg.ui.font_size_pt, UiConfig::kMinFontSizePt, UiConfig::kMaxFontSizePt)
                      forKey:kKeyFontSizePt];
        NSString* fontFamilyStr = [NSString stringWithUTF8String:cfg.ui.font_family.c_str()];
        [defaults setObject:(fontFamilyStr ? fontFamilyStr : @"") forKey:kKeyFontFamily];
        [defaults setInteger:static_cast<NSInteger>(cfg.ui.light_bg_rgb & 0xFFFFFFu) forKey:kKeyCandLightBgRgb];
        [defaults setInteger:static_cast<NSInteger>(cfg.ui.light_text_rgb & 0xFFFFFFu) forKey:kKeyCandLightTextRgb];
        [defaults setInteger:static_cast<NSInteger>(cfg.ui.dark_bg_rgb & 0xFFFFFFu) forKey:kKeyCandDarkBgRgb];
        [defaults setInteger:static_cast<NSInteger>(cfg.ui.dark_text_rgb & 0xFFFFFFu) forKey:kKeyCandDarkTextRgb];
        [defaults setInteger:static_cast<NSInteger>(cfg.ui.appearance_style) forKey:kKeyAppearanceStyle];
        [defaults setInteger:static_cast<NSInteger>(cfg.ui.custom_bg_rgb & 0xFFFFFFu) forKey:kKeyCustomBgRgb];
        [defaults setInteger:static_cast<NSInteger>(cfg.ui.custom_text_rgb & 0xFFFFFFu) forKey:kKeyCustomTextRgb];
        [defaults setInteger:static_cast<NSInteger>(cfg.ui.custom_sel_bg_rgb & 0xFFFFFFu) forKey:kKeyCustomSelBgRgb];
        [defaults setInteger:static_cast<NSInteger>(cfg.ui.theme_mode) forKey:kKeyThemeMode];
        [defaults setBool:((cfg.ui.theme_mode == ThemeMode::Dark || cfg.ui.dark_theme) ? YES : NO)
                   forKey:kKeyDarkTheme];

        return [defaults synchronize] != NO;
    }
}

void MacConfigStore::Reset(const char* suite_name) {
    @autoreleasepool {
        if (suite_name && suite_name[0] != '\0') {
            NSString* name = [NSString stringWithUTF8String:suite_name];
            if (name) {
                [[NSUserDefaults standardUserDefaults] removePersistentDomainForName:name];
            }
            return;
        }
        NSString* bundle_id = [[NSBundle mainBundle] bundleIdentifier];
        if (bundle_id) {
            [[NSUserDefaults standardUserDefaults] removePersistentDomainForName:bundle_id];
        }
    }
}

std::string MacConfigStore::ToYaml(const PersistedConfig& cfg) {
    return ConfigSerializer::ToYaml(cfg);
}

bool MacConfigStore::FromYaml(const std::string& yaml_text, PersistedConfig& out_cfg) {
    return ConfigSerializer::FromYaml(yaml_text, out_cfg);
}

bool MacConfigStore::ExportYamlFile(
    const PersistedConfig& cfg, const std::filesystem::path& file_path) {
    return ConfigSerializer::ExportYamlFile(cfg, file_path);
}

bool MacConfigStore::ImportYamlFile(
    const std::filesystem::path& file_path, PersistedConfig& out_cfg) {
    return ConfigSerializer::ImportYamlFile(file_path, out_cfg);
}

bool MacConfigStore::ResolveEffectiveDarkTheme(ThemeMode mode) {
    if (mode == ThemeMode::Dark) return true;
    if (mode == ThemeMode::Light) return false;
    @autoreleasepool {
        if (NSApp) {
            NSAppearance* appearance = [NSApp effectiveAppearance];
            if (appearance) {
                NSAppearanceName match = [appearance bestMatchFromAppearancesWithNames:@[
                    NSAppearanceNameAqua,
                    NSAppearanceNameDarkAqua,
                ]];
                if ([match isEqualToString:NSAppearanceNameDarkAqua]) {
                    return true;
                }
                if ([match isEqualToString:NSAppearanceNameAqua]) {
                    return false;
                }
            }
        }
        NSString* style = [[NSUserDefaults standardUserDefaults] stringForKey:@"AppleInterfaceStyle"];
        return style != nil && [style caseInsensitiveCompare:@"Dark"] == NSOrderedSame;
    }
}

} // namespace zzhuyin::macos
