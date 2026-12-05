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
        "url": "https://api.github.com/repos/zack709/ZZhuyin/releases/12345",
        "author": {
            "login": "zack709",
            "html_url": "https://github.com/zack709"
        },
        "assets": [
            {
                "name": "ZZhuyin-Setup-0.3.3-x64.exe",
                "html_url": "https://github.com/zack709/ZZhuyin/releases/download/v0.3.3/ZZhuyin-Setup-0.3.3-x64.exe"
            }
        ],
        "html_url": "https:\/\/github.com\/zack709\/ZZhuyin\/releases\/tag\/v0.3.3",
        "tag_name": "v0.3.3",
        "draft": false,
        "prerelease": false,
        "body": "Release notes with \"quotes\" and {braces}"
    })";

    const auto info = zzhuyin::ParseGitHubReleaseJson(json);
    EXPECT_TRUE(info.has_value());
    EXPECT_EQ(info->tag_name, "v0.3.3");
    EXPECT_EQ(info->html_url, "https://github.com/zack709/ZZhuyin/releases/tag/v0.3.3");
    EXPECT_FALSE(info->draft);
    EXPECT_FALSE(info->prerelease);
    EXPECT_EQ(
        zzhuyin::ResolveSafeReleaseUrl(*info),
        "https://github.com/zack709/ZZhuyin/releases/tag/v0.3.3");
}

TEST(UpdateCheckerSafeUrlValidation) {
    EXPECT_TRUE(zzhuyin::IsSafeReleaseUrl("https://github.com/zack709/ZZhuyin/releases/tag/v0.3.3"));
    EXPECT_FALSE(zzhuyin::IsSafeReleaseUrl("http://github.com/zack709/ZZhuyin/releases"));
    EXPECT_FALSE(zzhuyin::IsSafeReleaseUrl("https://evil.example.com/zack709/ZZhuyin/releases"));
    EXPECT_FALSE(zzhuyin::IsSafeReleaseUrl("https://github.com/zack709/ZZhuyin/releases \"bad\""));

    zzhuyin::GitHubReleaseInfo untrusted{};
    untrusted.tag_name = "v0.3.3";
    untrusted.html_url = "https://evil.example.com/malware.exe";
    EXPECT_EQ(zzhuyin::ResolveSafeReleaseUrl(untrusted), std::string(zzhuyin::kGitHubReleasesPageUrl));
}
