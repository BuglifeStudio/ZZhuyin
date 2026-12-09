#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace zzhuyin {

inline constexpr std::string_view kGitHubReleasesApiHost = "api.github.com";
inline constexpr std::string_view kGitHubReleasesApiPath = "/repos/BuglifeStudio/ZZhuyin/releases/latest";
inline constexpr std::string_view kGitHubReleasesPageUrl = "https://github.com/BuglifeStudio/ZZhuyin/releases";
inline constexpr std::string_view kGitHubRepoUrlPrefix   = "https://github.com/BuglifeStudio/ZZhuyin/";

struct SemanticVersion {
    int major = 0;
    int minor = 0;
    int patch = 0;
    bool has_prerelease = false;
};

struct GitHubReleaseInfo {
    std::string tag_name;
    std::string html_url;
    bool draft = false;
    bool prerelease = false;
};

// Parses versions like "0.3.2", "v0.3.2", "V1.2.3-beta.1", "1.2".
std::optional<SemanticVersion> ParseVersion(std::string_view text);

// Returns true iff `latest` is strictly newer than `current`.
bool IsVersionNewer(std::string_view current, std::string_view latest);

// Parses top-level fields (tag_name, html_url, draft, prerelease) from GitHub Releases API JSON.
std::optional<GitHubReleaseInfo> ParseGitHubReleaseJson(std::string_view json_body);

// Ensures the URL points to the official ZZhuyin GitHub repository over HTTPS.
bool IsSafeReleaseUrl(std::string_view url);

// Returns `info.html_url` if safe, otherwise falls back to `kGitHubReleasesPageUrl`.
std::string ResolveSafeReleaseUrl(const GitHubReleaseInfo& info);

// Formats a version string with a single leading 'v' (e.g. "0.3.5" -> "v0.3.5", "v0.3.5" -> "v0.3.5").
std::string FormatDisplayVersion(std::string_view version);

// Extracts the HTTP status code and decoded body (handling Transfer-Encoding: chunked)
// from a raw HTTP/1.x response buffer.
bool ExtractHttpResponseBody(std::string_view raw_response, int& out_status_code, std::string& out_body);

} // namespace zzhuyin
