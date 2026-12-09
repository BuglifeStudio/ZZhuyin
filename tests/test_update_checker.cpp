#include "linux/LinuxUpdateState.h"
#include "shared/update_checker.h"
#include "test_runner.h"

#include <string>

TEST(UpdateCheckerParseVersion) {
    const auto v1 = zzhuyin::ParseVersion("v0.3.2");
    EXPECT_TRUE(v1.has_value());
    EXPECT_EQ(v1->major, 0);
    EXPECT_EQ(v1->minor, 3);
    EXPECT_EQ(v1->patch, 2);
    EXPECT_FALSE(v1->has_prerelease);

    const auto v2 = zzhuyin::ParseVersion("V1.10.25-rc.1");
    EXPECT_TRUE(v2.has_value());
    EXPECT_EQ(v2->major, 1);
    EXPECT_EQ(v2->minor, 10);
    EXPECT_EQ(v2->patch, 25);
    EXPECT_TRUE(v2->has_prerelease);

    const auto v3 = zzhuyin::ParseVersion(" 2.4 ");
    EXPECT_TRUE(v3.has_value());
    EXPECT_EQ(v3->major, 2);
    EXPECT_EQ(v3->minor, 4);
    EXPECT_EQ(v3->patch, 0);

    EXPECT_FALSE(zzhuyin::ParseVersion("").has_value());
    EXPECT_FALSE(zzhuyin::ParseVersion("v").has_value());
    EXPECT_FALSE(zzhuyin::ParseVersion("abc").has_value());
    EXPECT_FALSE(zzhuyin::ParseVersion("1.2.3foo").has_value());
}

TEST(UpdateCheckerVersionComparison) {
    EXPECT_TRUE(zzhuyin::IsVersionNewer("0.3.2", "v0.3.3"));
    EXPECT_TRUE(zzhuyin::IsVersionNewer("v0.3.2", "v0.10.0"));
    EXPECT_TRUE(zzhuyin::IsVersionNewer("0.3.2", "1.0.0"));
    EXPECT_TRUE(zzhuyin::IsVersionNewer("0.3.3-beta.1", "0.3.3"));

    EXPECT_FALSE(zzhuyin::IsVersionNewer("0.3.2", "v0.3.2"));
    EXPECT_FALSE(zzhuyin::IsVersionNewer("0.3.2", "0.3.1"));
    EXPECT_FALSE(zzhuyin::IsVersionNewer("1.0.0", "0.9.9"));
    EXPECT_FALSE(zzhuyin::IsVersionNewer("0.3.2", "invalid"));
}

TEST(UpdateCheckerParseGitHubReleaseJson) {
    // Includes nested objects with their own "html_url" fields to ensure only top-level fields are read.
    const std::string json = R"({
        "url": "https://api.github.com/repos/BuglifeStudio/ZZhuyin/releases/12345",
        "author": {
            "login": "zack709",
            "html_url": "https://github.com/zack709"
        },
        "assets": [
            {
                "name": "ZZhuyin-Setup-0.3.3-x64.exe",
                "html_url": "https://github.com/BuglifeStudio/ZZhuyin/releases/download/v0.3.3/ZZhuyin-Setup-0.3.3-x64.exe"
            }
        ],
        "html_url": "https:\/\/github.com\/BuglifeStudio\/ZZhuyin\/releases\/tag\/v0.3.3",
        "tag_name": "v0.3.3",
        "draft": false,
        "prerelease": false,
        "body": "Release notes with \"quotes\" and {braces}"
    })";

    const auto info = zzhuyin::ParseGitHubReleaseJson(json);
    EXPECT_TRUE(info.has_value());
    EXPECT_EQ(info->tag_name, "v0.3.3");
    EXPECT_EQ(info->html_url, "https://github.com/BuglifeStudio/ZZhuyin/releases/tag/v0.3.3");
    EXPECT_FALSE(info->draft);
    EXPECT_FALSE(info->prerelease);
    EXPECT_EQ(
        zzhuyin::ResolveSafeReleaseUrl(*info),
        "https://github.com/BuglifeStudio/ZZhuyin/releases/tag/v0.3.3");
}

TEST(UpdateCheckerSafeUrlValidation) {
    EXPECT_TRUE(zzhuyin::IsSafeReleaseUrl("https://github.com/BuglifeStudio/ZZhuyin/releases/tag/v0.3.3"));
    EXPECT_FALSE(zzhuyin::IsSafeReleaseUrl("http://github.com/BuglifeStudio/ZZhuyin/releases"));
    EXPECT_FALSE(zzhuyin::IsSafeReleaseUrl("https://evil.example.com/BuglifeStudio/ZZhuyin/releases"));
    EXPECT_FALSE(zzhuyin::IsSafeReleaseUrl("https://github.com/BuglifeStudio/ZZhuyin/releases \"bad\""));

    zzhuyin::GitHubReleaseInfo untrusted{};
    untrusted.tag_name = "v0.3.3";
    untrusted.html_url = "https://evil.example.com/malware.exe";
    EXPECT_EQ(zzhuyin::ResolveSafeReleaseUrl(untrusted), std::string(zzhuyin::kGitHubReleasesPageUrl));
}

TEST(UpdateCheckerFormatDisplayVersion) {
    EXPECT_EQ(zzhuyin::FormatDisplayVersion("0.3.5"), "v0.3.5");
    EXPECT_EQ(zzhuyin::FormatDisplayVersion("v0.3.5"), "v0.3.5");
    EXPECT_EQ(zzhuyin::FormatDisplayVersion("V1.0.0"), "V1.0.0");
    EXPECT_EQ(zzhuyin::FormatDisplayVersion(" 0.4.0 "), "v0.4.0");
    EXPECT_EQ(zzhuyin::FormatDisplayVersion(""), "v0.0.0");
}

TEST(UpdateCheckerExtractHttpResponseBody) {
    int status = 0;
    std::string body;

    // Plain HTTP/1.1 response
    const std::string plain =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json\r\n"
        "\r\n"
        "{\"tag_name\":\"v0.3.6\"}";
    EXPECT_TRUE(zzhuyin::ExtractHttpResponseBody(plain, status, body));
    EXPECT_EQ(status, 200);
    EXPECT_EQ(body, "{\"tag_name\":\"v0.3.6\"}");

    // Chunked HTTP/1.1 response
    const std::string chunked =
        "HTTP/1.1 200 OK\r\n"
        "Transfer-Encoding: chunked\r\n"
        "\r\n"
        "c\r\n"
        "{\"tag_name\":\r\n"
        "9\r\n"
        "\"v0.3.6\"}\r\n"
        "0\r\n"
        "\r\n";
    EXPECT_TRUE(zzhuyin::ExtractHttpResponseBody(chunked, status, body));
    EXPECT_EQ(status, 200);
    EXPECT_EQ(body, "{\"tag_name\":\"v0.3.6\"}");

    // Non-200 status
    const std::string not_found = "HTTP/1.1 404 Not Found\r\n\r\n{}";
    EXPECT_TRUE(zzhuyin::ExtractHttpResponseBody(not_found, status, body));
    EXPECT_EQ(status, 404);
}

TEST(LinuxUpdateSessionStateRoundTripAndPolicy) {
    using namespace zzhuyin::linux_ibus;

    LinuxEnv env{};
    env.xdg_runtime_dir = "/run/user/1000";
    EXPECT_EQ(ResolveUpdateStatePath(env).generic_string(), "/run/user/1000/zzhuyin-update-check.state");

    LinuxUpdateSessionState st{};
    st.boot_id = "boot-uuid-123";
    st.checked = true;
    st.last_attempt_sec = 1700000000;

    const std::string serialized = SerializeUpdateSessionState(st);
    const LinuxUpdateSessionState parsed = ParseUpdateSessionState(serialized);
    EXPECT_EQ(parsed.boot_id, "boot-uuid-123");
    EXPECT_TRUE(parsed.checked);
    EXPECT_EQ(parsed.last_attempt_sec, 1700000000);

    // Already checked in same boot -> skip
    EXPECT_FALSE(ShouldAutoCheckNow(parsed, "boot-uuid-123", 1700001000, 300));
    // New boot -> allow
    EXPECT_TRUE(ShouldAutoCheckNow(parsed, "boot-uuid-999", 1700001000, 300));

    // Unchecked (e.g. offline), within cooldown -> skip; after cooldown -> retry
    LinuxUpdateSessionState offline = parsed;
    offline.checked = false;
    EXPECT_FALSE(ShouldAutoCheckNow(offline, "boot-uuid-123", 1700000100, 300));
    EXPECT_TRUE(ShouldAutoCheckNow(offline, "boot-uuid-123", 1700000300, 300));
}
