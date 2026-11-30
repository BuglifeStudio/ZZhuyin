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

    int font_size_pt = 12;
    ThemeMode theme_mode = ThemeMode::System;
    bool dark_theme = false;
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
