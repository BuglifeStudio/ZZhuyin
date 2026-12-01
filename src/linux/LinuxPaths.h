#pragma once

#include <filesystem>
#include <string>

namespace zzhuyin::linux_ibus {

struct LinuxEnv {
    std::string home;
    std::string xdg_config_home;
    std::string xdg_data_home;
    std::string xdg_runtime_dir;
    std::string system_data_dir;
};

struct DictionaryResolution {
    bool found = false;
    bool is_imechlex = false;
    std::filesystem::path main_path;
    std::filesystem::path lcptr_path;
    std::filesystem::path lcphrase_path;
};

// Captures current process XDG / HOME environment variables and default system datadir.
LinuxEnv CurrentLinuxEnv();

// Resolves ~/.config/zzhuyin (or $XDG_CONFIG_HOME/zzhuyin).
std::filesystem::path ResolveConfigDir(const LinuxEnv& env);

// Resolves config.yaml path inside the resolved config directory.
std::filesystem::path ResolveConfigFilePath(const LinuxEnv& env);

// Resolves ~/.local/share/zzhuyin (or $XDG_DATA_HOME/zzhuyin).
std::filesystem::path ResolveUserDataDir(const LinuxEnv& env);

// Resolves <system_data_dir>/zzhuyin (defaults to /usr/share/zzhuyin).
std::filesystem::path ResolveSystemDataDir(const LinuxEnv& env);

// Resolves local IPC socket path under $XDG_RUNTIME_DIR or temp directory fallback.
std::filesystem::path ResolveRuntimeSocketPath(const LinuxEnv& env);

// Resolves dictionary files using Linux priority order:
// 1. $XDG_DATA_HOME/zzhuyin/IMTCPH.IMD (+ lcptr.tbl / lcphrase.tbl)
// 2. $XDG_DATA_HOME/zzhuyin/zzhuyin.zdict
// 3. <system_data_dir>/zzhuyin/zzhuyin.zdict
DictionaryResolution ResolveDictionary(const LinuxEnv& env);

} // namespace zzhuyin::linux_ibus
