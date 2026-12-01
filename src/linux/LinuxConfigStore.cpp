#include "linux/LinuxConfigStore.h"

#include <atomic>
#include <fstream>
#include <string>
#include <system_error>

namespace zzhuyin::linux_ibus {

namespace {

std::atomic<uint64_t> g_tmp_seq{0};

} // namespace

PersistedConfig LoadConfig(const std::filesystem::path& path) {
    PersistedConfig cfg{};
    if (path.empty()) {
        return cfg;
    }
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        return cfg;
    }
    PersistedConfig loaded{};
    if (ConfigSerializer::ImportYamlFile(path, loaded)) {
        return loaded;
    }
    return cfg;
}

bool SaveConfigAtomic(const PersistedConfig& cfg, const std::filesystem::path& path) {
    if (path.empty()) {
        return false;
    }

    std::error_code ec;
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, ec);
        if (ec) {
            return false;
        }
    }

    const uint64_t seq = g_tmp_seq.fetch_add(1, std::memory_order_relaxed);
    std::filesystem::path tmp_path = path;
    tmp_path += ".tmp." + std::to_string(seq);

    const std::string yaml = ConfigSerializer::ToYaml(cfg);
    {
        std::ofstream out(tmp_path, std::ios::binary | std::ios::trunc);
        if (!out) {
            return false;
        }
        out.write(yaml.data(), static_cast<std::streamsize>(yaml.size()));
        out.flush();
        if (!out.good()) {
            out.close();
            std::filesystem::remove(tmp_path, ec);
            return false;
        }
    }

    std::filesystem::rename(tmp_path, path, ec);
    if (ec) {
        std::filesystem::remove(tmp_path, ec);
        return false;
    }
    return true;
}

PersistedConfig LoadDefaultConfig(const LinuxEnv& env) {
    return LoadConfig(ResolveConfigFilePath(env));
}

bool SaveDefaultConfig(const PersistedConfig& cfg, const LinuxEnv& env) {
    return SaveConfigAtomic(cfg, ResolveConfigFilePath(env));
}

} // namespace zzhuyin::linux_ibus
