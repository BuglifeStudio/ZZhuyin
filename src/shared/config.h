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

struct UiConfig {
    static constexpr int kMinFontSizePt = 9;
    static constexpr int kMaxFontSizePt = 28;

    static constexpr uint32_t kDefaultLightBgRgb   = 0xFCFCFCu;
    static constexpr uint32_t kDefaultLightTextRgb = 0x202020u;
    static constexpr uint32_t kDefaultDarkBgRgb    = 0x202020u;
    static constexpr uint32_t kDefaultDarkTextRgb  = 0xF0F0F0u;

    int font_size_pt = 12;
    std::string font_family; // Empty = platform default font
    uint32_t light_bg_rgb   = kDefaultLightBgRgb;   // 0xRRGGBB
    uint32_t light_text_rgb = kDefaultLightTextRgb; // 0xRRGGBB
    uint32_t dark_bg_rgb    = kDefaultDarkBgRgb;    // 0xRRGGBB
    uint32_t dark_text_rgb  = kDefaultDarkTextRgb;  // 0xRRGGBB
    ThemeMode theme_mode = ThemeMode::System;
    bool dark_theme = false;

    void ResetCandidateAppearance() {
        font_family.clear();
        light_bg_rgb   = kDefaultLightBgRgb;
        light_text_rgb = kDefaultLightTextRgb;
        dark_bg_rgb    = kDefaultDarkBgRgb;
        dark_text_rgb  = kDefaultDarkTextRgb;
    }
};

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
