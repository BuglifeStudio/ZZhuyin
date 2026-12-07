#include "linux/LinuxUpdateState.h"

#include <cctype>
#include <charconv>
#include <system_error>

namespace zzhuyin::linux_ibus {

namespace {

std::string_view TrimWs(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.remove_prefix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.remove_suffix(1);
    }
    return s;
}

} // namespace

std::filesystem::path ResolveUpdateStatePath(const LinuxEnv& env) {
    if (!env.xdg_runtime_dir.empty()) {
        return std::filesystem::path(env.xdg_runtime_dir) / "zzhuyin-update-check.state";
    }
    std::error_code ec;
    const auto tmp = std::filesystem::temp_directory_path(ec);
    if (!ec && !tmp.empty()) {
        return tmp / "zzhuyin-update-check.state";
    }
    return std::filesystem::path("/tmp/zzhuyin-update-check.state");
}

LinuxUpdateSessionState ParseUpdateSessionState(std::string_view text) {
    LinuxUpdateSessionState st{};
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string_view::npos) {
            nl = text.size();
        }
        const std::string_view line = TrimWs(text.substr(pos, nl - pos));
        pos = (nl < text.size()) ? (nl + 1) : text.size();
        if (line.empty() || line.front() == '#') {
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) {
            continue;
        }
        const std::string_view key = TrimWs(line.substr(0, eq));
        const std::string_view val = TrimWs(line.substr(eq + 1));
        if (key == "boot_id") {
            st.boot_id = std::string(val);
        } else if (key == "checked") {
            st.checked = (val == "1" || val == "true");
        } else if (key == "last_attempt_sec") {
            int64_t v = 0;
            const auto res = std::from_chars(val.data(), val.data() + val.size(), v);
            if (res.ec == std::errc() && res.ptr == val.data() + val.size() && v >= 0) {
                st.last_attempt_sec = v;
            }
        }
    }
    return st;
}

std::string SerializeUpdateSessionState(const LinuxUpdateSessionState& state) {
    std::string out;
    out += "boot_id=" + state.boot_id + "\n";
    out += std::string("checked=") + (state.checked ? "1\n" : "0\n");
    out += "last_attempt_sec=" + std::to_string(state.last_attempt_sec) + "\n";
    return out;
}

bool ShouldAutoCheckNow(
    const LinuxUpdateSessionState& state,
    std::string_view current_boot_id,
    int64_t now_sec,
    int64_t cooldown_sec) {
    const bool same_boot = current_boot_id.empty() || (state.boot_id == current_boot_id);
    if (!same_boot) {
        return true;
    }
    if (state.checked) {
        return false;
    }
    if (state.last_attempt_sec > 0 && now_sec >= state.last_attempt_sec &&
        (now_sec - state.last_attempt_sec) < cooldown_sec) {
        return false;
    }
    return true;
}

} // namespace zzhuyin::linux_ibus
