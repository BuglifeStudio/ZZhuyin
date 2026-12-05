#pragma once

#include <windows.h>

#include <string>

namespace zzhuyin::tsf {

enum class UpdateCheckStatus {
    UpToDate,
    UpdateAvailable,
    NetworkError,
    ParseError,
};

struct UpdateCheckResult {
    UpdateCheckStatus status = UpdateCheckStatus::NetworkError;
    std::wstring current_version;
    std::wstring latest_version;
    std::wstring release_url;
};

// Synchronously queries GitHub Releases API for the latest ZZhuyin release.
// Always call from a background thread so UI threads are never blocked.
UpdateCheckResult CheckForUpdatesSync(const std::wstring& current_version);

// Opens the validated GitHub Release URL in the user's default browser.
bool OpenReleasePageInBrowser(const std::wstring& url);

// Automatically checks for updates once per Windows boot session when ZZhuyin is activated
// in a normal interactive desktop process. Non-blocking; silent unless an update is found.
void MaybeAutoCheckUpdateOnStartup(DWORD activate_flags);

} // namespace zzhuyin::tsf
