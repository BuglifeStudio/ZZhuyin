#pragma once

#include "shared/config.h"

#include <filesystem>
#include <string>

namespace zzhuyin::macos {

// NSUserDefaults-backed configuration persistence for macOS, plus YAML import/export.
class MacConfigStore {
public:
    static constexpr const char* kDefaultSuiteName = "com.buglife.inputmethod.ZZhuyin";

    static PersistedConfig Load(const char* suite_name = nullptr);
    static bool Save(const PersistedConfig& cfg, const char* suite_name = nullptr);
    static void Reset(const char* suite_name = nullptr);

    static std::string ToYaml(const PersistedConfig& cfg);
    static bool FromYaml(const std::string& yaml_text, PersistedConfig& out_cfg);

    static bool ExportYamlFile(const PersistedConfig& cfg, const std::filesystem::path& file_path);
    static bool ImportYamlFile(const std::filesystem::path& file_path, PersistedConfig& out_cfg);

    // Resolves whether Dark UI should be used given ThemeMode (System checks macOS appearance).
    static bool ResolveEffectiveDarkTheme(ThemeMode mode);
};

} // namespace zzhuyin::macos
