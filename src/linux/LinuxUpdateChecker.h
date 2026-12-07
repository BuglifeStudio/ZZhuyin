#pragma once

#include <string>

namespace zzhuyin::linux_ibus {

enum class LinuxUpdateCheckStatus {
    UpToDate,
    UpdateAvailable,
    NetworkError,
    ParseError,
};

struct LinuxUpdateCheckResult {
    LinuxUpdateCheckStatus status = LinuxUpdateCheckStatus::NetworkError;
    std::string current_version;
    std::string latest_version;
    std::string release_url;
};

// Synchronously queries GitHub Releases API over HTTPS (GIO TLS with curl fallback).
// Always call from a background thread so UI/IBus main loops are never blocked.
LinuxUpdateCheckResult CheckForUpdatesSync(const std::string& current_version);

// Opens the validated GitHub Release URL in the user's default browser.
bool OpenReleasePageInBrowser(const std::string& url);

// Automatically checks for updates once per Linux boot session when ZZhuyin is enabled.
// Non-blocking; launches `setup_exec_path --notify-update <ver> <url>` if a newer version is found.
void MaybeAutoCheckUpdateOnStartup(
    const std::string& current_version,
    const std::string& setup_exec_path);

} // namespace zzhuyin::linux_ibus
