#pragma once

#include "shared/config.h"

#include <windows.h>
#include <string>

namespace zzhuyin::tsf {

using UiConfig = zzhuyin::UiConfig;
using PersistedConfig = zzhuyin::PersistedConfig;

class ConfigStore {
public:
    static constexpr wchar_t kDefaultSubKey[] = L"Software\\ZZhuyin";

    static PersistedConfig Load(const wchar_t* sub_key = kDefaultSubKey);
    static bool Save(const PersistedConfig& cfg, const wchar_t* sub_key = kDefaultSubKey);

    static bool IsSystemDarkTheme();
    static bool ResolveDarkTheme(const UiConfig& ui);

    static std::string ToYaml(const PersistedConfig& cfg);
    static bool FromYaml(const std::string& yaml_text, PersistedConfig& out_cfg);

    static bool ExportYamlFile(const PersistedConfig& cfg, const wchar_t* file_path);
    static bool ImportYamlFile(const wchar_t* file_path, PersistedConfig& out_cfg);
};

} // namespace zzhuyin::tsf
