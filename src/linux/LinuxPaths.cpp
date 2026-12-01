#include "linux/LinuxPaths.h"

#include <cstdlib>
#include <system_error>

#ifndef ZZHUYIN_LINUX_DATADIR
#define ZZHUYIN_LINUX_DATADIR "/usr/share"
#endif

namespace zzhuyin::linux_ibus {

namespace {

std::string ReadEnvVar(const char* name) {
#ifdef _MSC_VER
    char* raw = nullptr;
    size_t len = 0;
    if (_dupenv_s(&raw, &len, name) != 0 || raw == nullptr) {
        return {};
    }
    std::string value(raw);
    std::free(raw);
    return value;
#else
    const char* raw = std::getenv(name);
    return raw ? std::string(raw) : std::string{};
#endif
}

bool IsRegularFile(const std::filesystem::path& p) {
    std::error_code ec;
    return !p.empty() && std::filesystem::is_regular_file(p, ec);
}

std::filesystem::path FindExistingFile(const std::filesystem::path& dir,
                                       const char* primary_name,
                                       const char* alt_name) {
    if (dir.empty()) {
        return {};
    }
    const auto primary = dir / primary_name;
    if (IsRegularFile(primary)) {
        return primary;
    }
    if (alt_name != nullptr) {
        const auto alt = dir / alt_name;
        if (IsRegularFile(alt)) {
            return alt;
        }
    }
    return {};
}

} // namespace

LinuxEnv CurrentLinuxEnv() {
    LinuxEnv env{};
    env.home = ReadEnvVar("HOME");
    env.xdg_config_home = ReadEnvVar("XDG_CONFIG_HOME");
    env.xdg_data_home = ReadEnvVar("XDG_DATA_HOME");
    env.xdg_runtime_dir = ReadEnvVar("XDG_RUNTIME_DIR");
    env.system_data_dir = ZZHUYIN_LINUX_DATADIR;
    return env;
}

std::filesystem::path ResolveConfigDir(const LinuxEnv& env) {
    if (!env.xdg_config_home.empty()) {
        return std::filesystem::path(env.xdg_config_home) / "zzhuyin";
    }
    if (!env.home.empty()) {
        return std::filesystem::path(env.home) / ".config" / "zzhuyin";
    }
    return {};
}

std::filesystem::path ResolveConfigFilePath(const LinuxEnv& env) {
    const auto dir = ResolveConfigDir(env);
    if (dir.empty()) {
        return {};
    }
    return dir / "config.yaml";
}

std::filesystem::path ResolveUserDataDir(const LinuxEnv& env) {
    if (!env.xdg_data_home.empty()) {
        return std::filesystem::path(env.xdg_data_home) / "zzhuyin";
    }
    if (!env.home.empty()) {
        return std::filesystem::path(env.home) / ".local" / "share" / "zzhuyin";
    }
    return {};
}

std::filesystem::path ResolveSystemDataDir(const LinuxEnv& env) {
    const std::string base = env.system_data_dir.empty() ? "/usr/share" : env.system_data_dir;
    return std::filesystem::path(base) / "zzhuyin";
}

std::filesystem::path ResolveRuntimeSocketPath(const LinuxEnv& env) {
    if (!env.xdg_runtime_dir.empty()) {
        return std::filesystem::path(env.xdg_runtime_dir) / "zzhuyin-ibus.sock";
    }
    std::error_code ec;
    const auto tmp = std::filesystem::temp_directory_path(ec);
    if (ec || tmp.empty()) {
        return std::filesystem::path("/tmp") / "zzhuyin-ibus.sock";
    }
    return tmp / "zzhuyin-ibus.sock";
}

DictionaryResolution ResolveDictionary(const LinuxEnv& env) {
    DictionaryResolution res{};

    const auto user_dir = ResolveUserDataDir(env);
    if (!user_dir.empty()) {
        if (auto imd = FindExistingFile(user_dir, "IMTCPH.IMD", "imtcph.imd"); !imd.empty()) {
            res.found = true;
            res.is_imechlex = true;
            res.main_path = std::move(imd);
            res.lcptr_path = FindExistingFile(user_dir, "lcptr.tbl", "LCPTR.TBL");
            res.lcphrase_path = FindExistingFile(user_dir, "lcphrase.tbl", "LCPHRASE.TBL");
            return res;
        }

        if (auto user_zdict = FindExistingFile(user_dir, "zzhuyin.zdict", nullptr); !user_zdict.empty()) {
            res.found = true;
            res.is_imechlex = false;
            res.main_path = std::move(user_zdict);
            return res;
        }
    }

    const auto sys_dir = ResolveSystemDataDir(env);
    if (auto sys_zdict = FindExistingFile(sys_dir, "zzhuyin.zdict", nullptr); !sys_zdict.empty()) {
        res.found = true;
        res.is_imechlex = false;
        res.main_path = std::move(sys_zdict);
        return res;
    }

    return res;
}

} // namespace zzhuyin::linux_ibus
