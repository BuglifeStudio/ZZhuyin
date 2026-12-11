#pragma once

#include "core/types.h"

#include <filesystem>
#include <string>

namespace zzhuyin {

enum class ThemeMode : uint8_t {
    System = 0,
    Light  = 1,
    Dark   = 2,
};

enum class AppearanceStyle : uint8_t {
    ZZhuyin     = 0,
    Windows     = 1,
    YahooKeyKey = 2,
    Custom      = 3,
};

struct UiConfig {
    static constexpr int kMinFontSizePt = 9;
    static constexpr int kMaxFontSizePt = 28;

    static constexpr uint32_t kDefaultLightBgRgb   = 0xFCFCFCu;
    static constexpr uint32_t kDefaultLightTextRgb = 0x202020u;
    static constexpr uint32_t kDefaultDarkBgRgb    = 0x202020u;
    static constexpr uint32_t kDefaultDarkTextRgb  = 0xF0F0F0u;
    static constexpr uint32_t kDefaultCustomBgRgb    = 0xFFFFFFu;
    static constexpr uint32_t kDefaultCustomTextRgb  = 0x202020u;
    static constexpr uint32_t kDefaultCustomSelBgRgb = 0x0078D7u;

    int font_size_pt = 12;
    std::string font_family; // Empty = platform default font
    uint32_t light_bg_rgb   = kDefaultLightBgRgb;   // 0xRRGGBB
    uint32_t light_text_rgb = kDefaultLightTextRgb; // 0xRRGGBB
    uint32_t dark_bg_rgb    = kDefaultDarkBgRgb;    // 0xRRGGBB
    uint32_t dark_text_rgb  = kDefaultDarkTextRgb;  // 0xRRGGBB
    AppearanceStyle appearance_style = AppearanceStyle::ZZhuyin;
    uint32_t custom_bg_rgb     = kDefaultCustomBgRgb;    // 0xRRGGBB
    uint32_t custom_text_rgb   = kDefaultCustomTextRgb;  // 0xRRGGBB
    uint32_t custom_sel_bg_rgb = kDefaultCustomSelBgRgb; // 0xRRGGBB
    ThemeMode theme_mode = ThemeMode::System;
    bool dark_theme = false;

    void ResetCandidateAppearance() {
        font_family.clear();
        light_bg_rgb      = kDefaultLightBgRgb;
        light_text_rgb    = kDefaultLightTextRgb;
        dark_bg_rgb       = kDefaultDarkBgRgb;
        dark_text_rgb     = kDefaultDarkTextRgb;
        custom_bg_rgb     = kDefaultCustomBgRgb;
        custom_text_rgb   = kDefaultCustomTextRgb;
        custom_sel_bg_rgb = kDefaultCustomSelBgRgb;
    }
};

struct ResolvedCandidateColors {
    uint32_t bg_rgb = UiConfig::kDefaultLightBgRgb;
    uint32_t text_rgb = UiConfig::kDefaultLightTextRgb;
    uint32_t sel_bg_rgb = 0x0078D7u;
    uint32_t sel_text_rgb = 0xFFFFFFu;
    uint32_t hov_bg_rgb = 0xE5F1FBu;
    uint32_t border_rgb = 0xC8C8C8u;
    uint32_t footer_rgb = 0x6E6E6Eu;
    bool is_dark = false;
};

inline bool IsRgbColorDark(uint32_t rgb) {
    const uint32_t r = (rgb >> 16) & 0xFFu;
    const uint32_t g = (rgb >> 8) & 0xFFu;
    const uint32_t b = rgb & 0xFFu;
    return (r * 299u + g * 587u + b * 114u) < 128000u;
}

inline ResolvedCandidateColors ResolveCandidateColors(
    const UiConfig& ui,
    bool effective_dark,
    bool is_associate = false) {
    ResolvedCandidateColors out{};
    switch (ui.appearance_style) {
        case AppearanceStyle::Windows:
            out.bg_rgb       = 0xD4D0C8u;
            out.text_rgb     = is_associate ? 0x008000u : 0x000000u;
            out.sel_bg_rgb   = is_associate ? 0x008000u : 0x0A246Au;
            out.sel_text_rgb = 0xFFFFFFu;
            out.hov_bg_rgb   = 0xB6BDD2u;
            out.border_rgb   = 0x808080u;
            out.footer_rgb   = 0x404040u;
            out.is_dark      = false;
            return out;

        case AppearanceStyle::YahooKeyKey:
            if (effective_dark) {
                out.bg_rgb       = 0x000000u;
                out.text_rgb     = 0xFFFFFFu;
                out.sel_bg_rgb   = 0x800080u;
                out.sel_text_rgb = 0xFFFFFFu;
                out.hov_bg_rgb   = 0x2A002Au;
                out.border_rgb   = 0xCCCCCCu;
                out.footer_rgb   = 0xCCCCCCu;
                out.is_dark      = true;
            } else {
                out.bg_rgb       = 0xE6E6E6u;
                out.text_rgb     = 0x000000u;
                out.sel_bg_rgb   = 0x800080u;
                out.sel_text_rgb = 0xFFFFFFu;
                out.hov_bg_rgb   = 0xD8BFD8u;
                out.border_rgb   = 0x707070u;
                out.footer_rgb   = 0x444444u;
                out.is_dark      = false;
            }
            return out;

        case AppearanceStyle::Custom: {
            const bool dark_bg = IsRgbColorDark(ui.custom_bg_rgb);
            const bool dark_sel = IsRgbColorDark(ui.custom_sel_bg_rgb);
            out.bg_rgb       = ui.custom_bg_rgb & 0xFFFFFFu;
            out.text_rgb     = ui.custom_text_rgb & 0xFFFFFFu;
            out.sel_bg_rgb   = ui.custom_sel_bg_rgb & 0xFFFFFFu;
            out.sel_text_rgb = dark_sel ? 0xFFFFFFu : 0x000000u;
            out.hov_bg_rgb   = dark_bg ? 0x343434u : 0xE5F1FBu;
            out.border_rgb   = dark_bg ? 0x4A4A4Au : 0xC8C8C8u;
            out.footer_rgb   = dark_bg ? 0xA5A5A5u : 0x6E6E6Eu;
            out.is_dark      = dark_bg;
            return out;
        }

        case AppearanceStyle::ZZhuyin:
        default:
            if (effective_dark) {
                out.bg_rgb       = ui.dark_bg_rgb;
                out.text_rgb     = ui.dark_text_rgb;
                out.sel_bg_rgb   = 0x0F766Eu;
                out.sel_text_rgb = 0xFFFFFFu;
                out.hov_bg_rgb   = 0x343434u;
                out.border_rgb   = 0x4A4A4Au;
                out.footer_rgb   = 0xA5A5A5u;
                out.is_dark      = true;
            } else {
                out.bg_rgb       = ui.light_bg_rgb;
                out.text_rgb     = ui.light_text_rgb;
                out.sel_bg_rgb   = 0x0078D7u;
                out.sel_text_rgb = 0xFFFFFFu;
                out.hov_bg_rgb   = 0xE5F1FBu;
                out.border_rgb   = 0xC8C8C8u;
                out.footer_rgb   = 0x6E6E6Eu;
                out.is_dark      = false;
            }
            return out;
    }
}

struct PersistedConfig {
    EngineConfig engine{};
    UiConfig ui{};
};

// Platform-independent YAML config serializer/deserializer shared across Windows and macOS.
class ConfigSerializer {
public:
    static std::string ToYaml(const PersistedConfig& cfg);
    static bool FromYaml(const std::string& yaml_text, PersistedConfig& out_cfg);

    static bool ExportYamlFile(const PersistedConfig& cfg, const std::filesystem::path& file_path);
    static bool ImportYamlFile(const std::filesystem::path& file_path, PersistedConfig& out_cfg);
};

} // namespace zzhuyin
