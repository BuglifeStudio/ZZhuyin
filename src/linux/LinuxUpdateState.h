#pragma once

#include "linux/LinuxPaths.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace zzhuyin::linux_ibus {

struct LinuxUpdateSessionState {
    std::string boot_id;
    bool checked = false;
    int64_t last_attempt_sec = 0;
};

std::filesystem::path ResolveUpdateStatePath(const LinuxEnv& env);

LinuxUpdateSessionState ParseUpdateSessionState(std::string_view text);
std::string SerializeUpdateSessionState(const LinuxUpdateSessionState& state);

// Returns true if an auto-check should be attempted right now for the given boot session.
bool ShouldAutoCheckNow(
    const LinuxUpdateSessionState& state,
    std::string_view current_boot_id,
    int64_t now_sec,
    int64_t cooldown_sec = 300);

} // namespace zzhuyin::linux_ibus
