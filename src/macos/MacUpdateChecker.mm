#include "macos/MacUpdateChecker.h"

#include "shared/update_checker.h"

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>

#include <cstdint>
#include <sys/sysctl.h>
#include <sys/time.h>

#ifndef ZZHUYIN_VERSION_STRING
#define ZZHUYIN_VERSION_STRING "1.0.0"
#endif

namespace zzhuyin::macos {

namespace {

NSString* const kDefaultsKeyLastBootCheck = @"ZZhuyinLastUpdateCheckBootTime";
constexpr double kRetryCooldownSec = 5.0 * 60.0; // 5 minutes if offline

int64_t QuerySystemBootTimestamp() {
    struct timeval boottime{};
    size_t sz = sizeof(boottime);
    if (sysctlbyname("kern.boottime", &boottime, &sz, nullptr, 0) == 0 && boottime.tv_sec > 0) {
        return static_cast<int64_t>(boottime.tv_sec);
    }
    return 0;
}

} // namespace

std::string CurrentAppVersion() {
    NSString* bundleVer =
        [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
    if ([bundleVer isKindOfClass:[NSString class]] && bundleVer.length > 0) {
        return std::string(bundleVer.UTF8String);
    }
    return std::string(ZZHUYIN_VERSION_STRING);
}

bool OpenReleasePageInBrowser(const std::string& url) {
    const std::string safe_url = zzhuyin::IsSafeReleaseUrl(url)
        ? url
        : std::string(zzhuyin::kGitHubReleasesPageUrl);
    NSString* nsUrlStr = [NSString stringWithUTF8String:safe_url.c_str()];
    if (!nsUrlStr) return false;
    NSURL* nsUrl = [NSURL URLWithString:nsUrlStr];
    if (!nsUrl) return false;
    return [[NSWorkspace sharedWorkspace] openURL:nsUrl] ? true : false;
}

void CheckForUpdatesAsync(
    const std::string& current_version,
    void (^completion)(const MacUpdateCheckResult& result)) {
    const std::string cur_ver = current_version.empty() ? CurrentAppVersion() : current_version;
    void (^copiedCompletion)(const MacUpdateCheckResult&) = [completion copy];

    const std::string api_url =
        "https://" + std::string(zzhuyin::kGitHubReleasesApiHost) +
        std::string(zzhuyin::kGitHubReleasesApiPath);
    NSURL* url = [NSURL URLWithString:[NSString stringWithUTF8String:api_url.c_str()]];
    if (!url) {
        MacUpdateCheckResult res{};
        res.status = MacUpdateCheckStatus::NetworkError;
        res.current_version = cur_ver;
        res.release_url = std::string(zzhuyin::kGitHubReleasesPageUrl);
        if (copiedCompletion) {
            dispatch_async(dispatch_get_main_queue(), ^{
                copiedCompletion(res);
            });
        }
        return;
    }

    NSMutableURLRequest* request = [NSMutableURLRequest requestWithURL:url];
    request.HTTPMethod = @"GET";
    request.timeoutInterval = 8.0;
    [request setValue:@"application/vnd.github+json" forHTTPHeaderField:@"Accept"];
    const std::string ua = "ZZhuyin/" + cur_ver;
    [request setValue:[NSString stringWithUTF8String:ua.c_str()]
        forHTTPHeaderField:@"User-Agent"];

    NSURLSessionConfiguration* cfg = [NSURLSessionConfiguration ephemeralSessionConfiguration];
    cfg.timeoutIntervalForRequest = 8.0;
    cfg.timeoutIntervalForResource = 12.0;
    NSURLSession* session = [NSURLSession sessionWithConfiguration:cfg];

    NSURLSessionDataTask* task = [session
        dataTaskWithRequest:request
          completionHandler:^(NSData* data, NSURLResponse* response, NSError* error) {
              MacUpdateCheckResult res{};
              res.current_version = cur_ver;
              res.release_url = std::string(zzhuyin::kGitHubReleasesPageUrl);

              NSHTTPURLResponse* httpResp =
                  [response isKindOfClass:[NSHTTPURLResponse class]]
                      ? static_cast<NSHTTPURLResponse*>(response)
                      : nil;
              if (error || !httpResp || httpResp.statusCode != 200 || !data || data.length == 0) {
                  res.status = MacUpdateCheckStatus::NetworkError;
              } else {
                  const std::string_view body(
                      static_cast<const char*>(data.bytes),
                      static_cast<size_t>(data.length));
                  const auto release = zzhuyin::ParseGitHubReleaseJson(body);
                  if (!release) {
                      res.status = MacUpdateCheckStatus::ParseError;
                  } else {
                      res.latest_version = release->tag_name;
                      res.release_url = zzhuyin::ResolveSafeReleaseUrl(*release);
                      if (!release->draft && zzhuyin::IsVersionNewer(cur_ver, release->tag_name)) {
                          res.status = MacUpdateCheckStatus::UpdateAvailable;
                      } else {
                          res.status = MacUpdateCheckStatus::UpToDate;
                      }
                  }
              }

              if (copiedCompletion) {
                  dispatch_async(dispatch_get_main_queue(), ^{
                      copiedCompletion(res);
                  });
              }
          }];
    [task resume];
    [session finishTasksAndInvalidate];
}

void MaybeAutoCheckUpdateOnStartup() {
    static bool s_checked_this_process = false;
    static bool s_in_flight = false;
    static double s_last_attempt_time = 0.0;

    if (s_checked_this_process || s_in_flight) {
        return;
    }

    const int64_t boot_ts = QuerySystemBootTimestamp();
    if (boot_ts > 0) {
        NSUserDefaults* defaults = [NSUserDefaults standardUserDefaults];
        const int64_t saved_boot_ts = static_cast<int64_t>(
            [defaults integerForKey:kDefaultsKeyLastBootCheck]);
        if (saved_boot_ts == boot_ts) {
            s_checked_this_process = true;
            return;
        }
    }

    const double now = CFAbsoluteTimeGetCurrent();
    if (s_last_attempt_time > 0.0 && (now - s_last_attempt_time) < kRetryCooldownSec) {
        return;
    }
    s_last_attempt_time = now;
    s_in_flight = true;

    const std::string cur_ver = CurrentAppVersion();
    CheckForUpdatesAsync(cur_ver, ^(const MacUpdateCheckResult& res) {
        s_in_flight = false;
        if (res.status == MacUpdateCheckStatus::UpToDate ||
            res.status == MacUpdateCheckStatus::UpdateAvailable) {
            s_checked_this_process = true;
            if (boot_ts > 0) {
                NSUserDefaults* defaults = [NSUserDefaults standardUserDefaults];
                [defaults setInteger:static_cast<NSInteger>(boot_ts)
                              forKey:kDefaultsKeyLastBootCheck];
            }
        }
        if (res.status == MacUpdateCheckStatus::UpdateAvailable) {
            const std::string latest_disp = zzhuyin::FormatDisplayVersion(res.latest_version);
            const std::string cur_disp = zzhuyin::FormatDisplayVersion(res.current_version);
            const std::string release_url = res.release_url;

            [NSApp activateIgnoringOtherApps:YES];
            NSAlert* alert = [[NSAlert alloc] init];
            alert.alertStyle = NSAlertStyleInformational;
            alert.messageText = @"Z注音 更新通知";
            alert.informativeText = [NSString stringWithFormat:
                @"發現 Z注音 新版本 %s（目前版本：%s）。\n\n是否立即開啟 GitHub Release 頁面下載更新？",
                latest_disp.c_str(), cur_disp.c_str()];
            [alert addButtonWithTitle:@"開啟下載頁面"];
            [alert addButtonWithTitle:@"稍後"];
            if ([alert runModal] == NSAlertFirstButtonReturn) {
                OpenReleasePageInBrowser(release_url);
            }
        }
    });
}

} // namespace zzhuyin::macos
