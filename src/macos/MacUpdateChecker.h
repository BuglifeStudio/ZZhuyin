#pragma once

#include <string>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#endif

namespace zzhuyin::macos {

enum class MacUpdateCheckStatus {
    UpToDate,
    UpdateAvailable,
    NetworkError,
    ParseError,
};

struct MacUpdateCheckResult {
    MacUpdateCheckStatus status = MacUpdateCheckStatus::NetworkError;
    std::string current_version;
    std::string latest_version;
    std::string release_url;
};

// Returns the current app version string (e.g. "0.3.5").
std::string CurrentAppVersion();

// Opens the validated GitHub Release URL in the user's default browser.
bool OpenReleasePageInBrowser(const std::string& url);

// Automatically checks for updates once per macOS boot session when ZZhuyin is activated.
// Non-blocking; silent unless a newer version is found.
void MaybeAutoCheckUpdateOnStartup();

#ifdef __OBJC__
// Asynchronously queries GitHub Releases API for the latest ZZhuyin release.
// Invokes `completion` on the main dispatch queue.
void CheckForUpdatesAsync(
    const std::string& current_version,
    void (^completion)(const MacUpdateCheckResult& result));
#endif

} // namespace zzhuyin::macos
