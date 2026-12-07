#include "linux/LinuxUpdateChecker.h"

#include "linux/LinuxPaths.h"
#include "linux/LinuxUpdateState.h"
#include "shared/update_checker.h"

#include <gio/gio.h>
#include <glib.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <mutex>
#include <sstream>
#include <system_error>
#include <thread>
#include <vector>

namespace zzhuyin::linux_ibus {

namespace {

constexpr size_t kMaxResponseBytes = 512 * 1024;
constexpr int64_t kRetryCooldownSec = 300; // 5 minutes if offline

std::mutex g_auto_check_mu;
bool g_auto_check_in_flight = false;

std::string ReadSystemBootId() {
    std::ifstream in("/proc/sys/kernel/random/boot_id");
    std::string line;
    if (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) {
            line.pop_back();
        }
        return line;
    }
    return {};
}

int64_t CurrentEpochSeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

LinuxUpdateSessionState LoadSessionState(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return {};
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ParseUpdateSessionState(ss.str());
}

void SaveSessionState(const std::filesystem::path& path, const LinuxUpdateSessionState& st) {
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::trunc);
    if (out.is_open()) {
        out << SerializeUpdateSessionState(st);
    }
}

bool FetchLatestReleaseViaGioTls(const std::string& user_agent, std::string& out_body) {
    out_body.clear();
    GSocketClient* client = g_socket_client_new();
    if (!client) {
        return false;
    }
    g_socket_client_set_tls(client, TRUE);
    g_socket_client_set_timeout(client, 8);

    GError* err = nullptr;
    GSocketConnection* conn = g_socket_client_connect_to_host(
        client,
        std::string(zzhuyin::kGitHubReleasesApiHost).c_str(),
        443,
        nullptr,
        &err);
    g_object_unref(client);

    if (!conn) {
        if (err) g_error_free(err);
        return false;
    }

    const std::string req =
        "GET " + std::string(zzhuyin::kGitHubReleasesApiPath) + " HTTP/1.1\r\n"
        "Host: " + std::string(zzhuyin::kGitHubReleasesApiHost) + "\r\n"
        "Accept: application/vnd.github+json\r\n"
        "User-Agent: " + user_agent + "\r\n"
        "Connection: close\r\n\r\n";

    GOutputStream* os = g_io_stream_get_output_stream(G_IO_STREAM(conn));
    GInputStream* is = g_io_stream_get_input_stream(G_IO_STREAM(conn));

    gsize written = 0;
    const gboolean wrote = g_output_stream_write_all(
        os, req.data(), req.size(), &written, nullptr, &err);
    if (!wrote) {
        if (err) g_error_free(err);
        g_io_stream_close(G_IO_STREAM(conn), nullptr, nullptr);
        g_object_unref(conn);
        return false;
    }

    std::string raw;
    char buf[4096];
    while (raw.size() < kMaxResponseBytes) {
        const gsize want = (std::min)(sizeof(buf), kMaxResponseBytes - raw.size());
        const gssize n = g_input_stream_read(is, buf, want, nullptr, &err);
        if (n <= 0) {
            if (err) {
                g_error_free(err);
                err = nullptr;
            }
            break;
        }
        raw.append(buf, static_cast<size_t>(n));
    }

    g_io_stream_close(G_IO_STREAM(conn), nullptr, nullptr);
    g_object_unref(conn);

    int status_code = 0;
    if (!zzhuyin::ExtractHttpResponseBody(raw, status_code, out_body)) {
        out_body.clear();
        return false;
    }
    if (status_code != 200 || out_body.empty()) {
        out_body.clear();
        return false;
    }
    return true;
}

bool FetchLatestReleaseViaCurl(const std::string& user_agent, std::string& out_body) {
    out_body.clear();
    const std::string url =
        "https://" + std::string(zzhuyin::kGitHubReleasesApiHost) +
        std::string(zzhuyin::kGitHubReleasesApiPath);

    const char* argv[] = {
        "curl",
        "-fsSL",
        "--max-time",
        "8",
        "-H",
        "Accept: application/vnd.github+json",
        "-A",
        user_agent.c_str(),
        url.c_str(),
        nullptr,
    };

    gchar* stdout_buf = nullptr;
    gint exit_status = 0;
    GError* err = nullptr;
    const gboolean ok = g_spawn_sync(
        nullptr,
        const_cast<gchar**>(argv),
        nullptr,
        static_cast<GSpawnFlags>(G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL),
        nullptr,
        nullptr,
        &stdout_buf,
        nullptr,
        &exit_status,
        &err);
    if (err) {
        g_error_free(err);
    }
    if (!ok || !stdout_buf) {
        if (stdout_buf) g_free(stdout_buf);
        return false;
    }

    const bool success = g_spawn_check_wait_status(exit_status, nullptr) != FALSE;
    if (success) {
        out_body.assign(stdout_buf);
        if (out_body.size() > kMaxResponseBytes) {
            out_body.resize(kMaxResponseBytes);
        }
    }
    g_free(stdout_buf);
    return success && !out_body.empty();
}

void SpawnUpdatePromptUi(
    const std::string& setup_exec_path,
    const std::string& latest_version,
    const std::string& release_url) {
    auto try_spawn = [&](const std::string& exe) -> bool {
        if (exe.empty()) return false;
        const char* argv[] = {
            exe.c_str(),
            "--notify-update",
            latest_version.c_str(),
            release_url.c_str(),
            nullptr,
        };
        GError* err = nullptr;
        const gboolean ok = g_spawn_async(
            nullptr,
            const_cast<gchar**>(argv),
            nullptr,
            G_SPAWN_SEARCH_PATH,
            nullptr,
            nullptr,
            nullptr,
            &err);
        if (err) g_error_free(err);
        return ok != FALSE;
    };

    if (!try_spawn(setup_exec_path)) {
        try_spawn("ibus-setup-zzhuyin");
    }
}

} // namespace

LinuxUpdateCheckResult CheckForUpdatesSync(const std::string& current_version) {
    LinuxUpdateCheckResult res{};
    res.current_version = current_version;
    res.release_url = std::string(zzhuyin::kGitHubReleasesPageUrl);

    const std::string user_agent = "ZZhuyin/" + current_version;
    std::string body;
    if (!FetchLatestReleaseViaGioTls(user_agent, body) &&
        !FetchLatestReleaseViaCurl(user_agent, body)) {
        res.status = LinuxUpdateCheckStatus::NetworkError;
        return res;
    }

    const auto release = zzhuyin::ParseGitHubReleaseJson(body);
    if (!release) {
        res.status = LinuxUpdateCheckStatus::ParseError;
        return res;
    }

    res.latest_version = release->tag_name;
    res.release_url = zzhuyin::ResolveSafeReleaseUrl(*release);
    if (!release->draft && zzhuyin::IsVersionNewer(current_version, release->tag_name)) {
        res.status = LinuxUpdateCheckStatus::UpdateAvailable;
    } else {
        res.status = LinuxUpdateCheckStatus::UpToDate;
    }
    return res;
}

bool OpenReleasePageInBrowser(const std::string& url) {
    const std::string safe_url = zzhuyin::IsSafeReleaseUrl(url)
        ? url
        : std::string(zzhuyin::kGitHubReleasesPageUrl);

    GError* err = nullptr;
    if (g_app_info_launch_default_for_uri(safe_url.c_str(), nullptr, &err)) {
        return true;
    }
    if (err) {
        g_error_free(err);
        err = nullptr;
    }

    const char* argv[] = {"xdg-open", safe_url.c_str(), nullptr};
    const gboolean spawned = g_spawn_async(
        nullptr,
        const_cast<gchar**>(argv),
        nullptr,
        G_SPAWN_SEARCH_PATH,
        nullptr,
        nullptr,
        nullptr,
        &err);
    if (err) {
        g_error_free(err);
    }
    return spawned != FALSE;
}

void MaybeAutoCheckUpdateOnStartup(
    const std::string& current_version,
    const std::string& setup_exec_path) {
    const std::filesystem::path state_path = ResolveUpdateStatePath(CurrentLinuxEnv());
    const std::string boot_id = ReadSystemBootId();
    const int64_t now_sec = CurrentEpochSeconds();

    {
        std::lock_guard<std::mutex> lock(g_auto_check_mu);
        if (g_auto_check_in_flight) {
            return;
        }
        LinuxUpdateSessionState st = LoadSessionState(state_path);
        if (!ShouldAutoCheckNow(st, boot_id, now_sec, kRetryCooldownSec)) {
            return;
        }
        st.boot_id = boot_id;
        st.checked = false;
        st.last_attempt_sec = now_sec;
        SaveSessionState(state_path, st);
        g_auto_check_in_flight = true;
    }

    std::thread([current_version, setup_exec_path, state_path, boot_id]() {
        const LinuxUpdateCheckResult res = CheckForUpdatesSync(current_version);
        {
            std::lock_guard<std::mutex> lock(g_auto_check_mu);
            if (res.status == LinuxUpdateCheckStatus::UpToDate ||
                res.status == LinuxUpdateCheckStatus::UpdateAvailable) {
                LinuxUpdateSessionState st = LoadSessionState(state_path);
                st.boot_id = boot_id;
                st.checked = true;
                st.last_attempt_sec = CurrentEpochSeconds();
                SaveSessionState(state_path, st);
            }
            g_auto_check_in_flight = false;
        }
        if (res.status == LinuxUpdateCheckStatus::UpdateAvailable) {
            SpawnUpdatePromptUi(setup_exec_path, res.latest_version, res.release_url);
        }
    }).detach();
}

} // namespace zzhuyin::linux_ibus
