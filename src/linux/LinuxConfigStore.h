#pragma once

#include "linux/LinuxPaths.h"
#include "shared/config.h"

#include <filesystem>

namespace zzhuyin::linux_ibus {

// Loads persisted configuration from YAML; returns default PersistedConfig if missing or invalid.
PersistedConfig LoadConfig(const std::filesystem::path& path);

// Atomically writes configuration to path via a sibling temporary file + rename.
bool SaveConfigAtomic(const PersistedConfig& cfg, const std::filesystem::path& path);

// Convenience helpers targeting ResolveConfigFilePath(env).
PersistedConfig LoadDefaultConfig(const LinuxEnv& env = CurrentLinuxEnv());
bool SaveDefaultConfig(const PersistedConfig& cfg, const LinuxEnv& env = CurrentLinuxEnv());

} // namespace zzhuyin::linux_ibus
