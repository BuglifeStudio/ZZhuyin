#include "tsf/update_checker_win.h"

#include "shared/update_checker.h"

#include <msctf.h>
#include <shellapi.h>
#include <winhttp.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#ifndef ZZHUYIN_VERSION_STRING
#define ZZHUYIN_VERSION_STRING "0.3.9"
#endif
#define ZZHUYIN_WIDEN_IMPL(x) L##x
#define ZZHUYIN_WIDEN(x) ZZHUYIN_WIDEN_IMPL(x)

namespace zzhuyin::tsf {

extern void DllAddRef();
extern void DllRelease();

namespace {

constexpr wchar_t kSessionStateSubKey[] = L"Software\\ZZhuyin\\SessionState";
constexpr wchar_t kAutoCheckMutexName[] = L"Local\\ZZhuyin_AutoUpdateCheck_Lock";
constexpr ULONGLONG kRetryCooldownMs    = 5ULL * 60ULL * 1000ULL; // 5 minutes if offline
constexpr size_t kMaxResponseBytes      = 512 * 1024;             // 512 KB cap

std::wstring Utf8ToWide(std::string_view s) {
    if (s.empty()) return {};
    const int needed = MultiByteToWideChar(
        CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

std::string WideToUtf8(std::wstring_view s) {
    if (s.empty()) return {};
    const int needed = WideCharToMultiByte(
        CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring FormatDisplayVersion(const std::wstring& ver) {
    if (ver.empty()) return L"v0.0.0";
    if (ver.front() == L'v' || ver.front() == L'V') return ver;
    return L"v" + ver;
}

bool IsProcessAppContainer() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }
    DWORD is_app_container = 0;
    DWORD ret_len = 0;
    const BOOL ok = GetTokenInformation(
        token, TokenIsAppContainer, &is_app_container, sizeof(is_app_container), &ret_len);
    CloseHandle(token);
    return ok && (is_app_container != 0);
}

bool OpenSessionStateKey(REGSAM access, HKEY* out_key) {
    if (!out_key) return false;
    *out_key = nullptr;

    // Always ensure the parent key HKCU\Software\ZZhuyin is created as NON-VOLATILE first.
    // Calling RegCreateKeyExW(..., L"Software\\ZZhuyin\\SessionState", ..., REG_OPTION_VOLATILE)
    // directly when the parent does not exist would mark HKCU\Software\ZZhuyin itself as volatile,
    // causing all saved user preferences to vanish on reboot.
    HKEY parent_key = nullptr;
    if (RegCreateKeyExW(
            HKEY_CURRENT_USER,
            L"Software\\ZZhuyin",
            0,
            nullptr,
            REG_OPTION_NON_VOLATILE,
            KEY_CREATE_SUB_KEY | KEY_WOW64_64KEY,
            nullptr,
            &parent_key,
            nullptr) != ERROR_SUCCESS || !parent_key) {
        return false;
    }

    const LSTATUS st = RegCreateKeyExW(
        parent_key,
        L"SessionState",
        0,
        nullptr,
        REG_OPTION_VOLATILE,
        access | KEY_WOW64_64KEY,
        nullptr,
        out_key,
        nullptr);
    RegCloseKey(parent_key);
    return st == ERROR_SUCCESS;
}

void MarkSessionUpdateChecked() {
    HKEY hKey = nullptr;
    if (!OpenSessionStateKey(KEY_WRITE, &hKey)) return;
    const DWORD checked = 1;
    RegSetValueExW(
        hKey, L"UpdateChecked", 0, REG_DWORD,
        reinterpret_cast<const BYTE*>(&checked), sizeof(checked));
    RegCloseKey(hKey);
}

bool ShouldStartAutoCheckNow() {
    HANDLE mutex = CreateMutexW(nullptr, FALSE, kAutoCheckMutexName);
    if (!mutex) return false;

    const DWORD wait_res = WaitForSingleObject(mutex, 0);
    if (wait_res != WAIT_OBJECT_0 && wait_res != WAIT_ABANDONED) {
        CloseHandle(mutex);
        return false;
    }

    bool should_check = false;
    HKEY hKey = nullptr;
    if (OpenSessionStateKey(KEY_READ | KEY_WRITE, &hKey)) {
        DWORD checked = 0;
        DWORD type = 0;
        DWORD size = sizeof(checked);
        const bool already_checked =
            (RegQueryValueExW(
                 hKey, L"UpdateChecked", nullptr, &type,
                 reinterpret_cast<LPBYTE>(&checked), &size) == ERROR_SUCCESS &&
             type == REG_DWORD && checked != 0);

        if (!already_checked) {
            ULONGLONG last_tick = 0;
            DWORD tick_type = 0;
            DWORD tick_size = sizeof(last_tick);
            const bool has_last_tick =
                (RegQueryValueExW(
                     hKey, L"LastAttemptTick", nullptr, &tick_type,
                     reinterpret_cast<LPBYTE>(&last_tick), &tick_size) == ERROR_SUCCESS &&
                 tick_type == REG_QWORD);

            const ULONGLONG now = GetTickCount64();
            if (!has_last_tick || now < last_tick || (now - last_tick) >= kRetryCooldownMs) {
                RegSetValueExW(
                    hKey, L"LastAttemptTick", 0, REG_QWORD,
                    reinterpret_cast<const BYTE*>(&now), sizeof(now));
                should_check = true;
            }
        }
        RegCloseKey(hKey);
    }

    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return should_check;
}

} // namespace

UpdateCheckResult CheckForUpdatesSync(const std::wstring& current_version) {
    UpdateCheckResult result{};
    result.current_version = current_version;
    result.release_url = Utf8ToWide(zzhuyin::kGitHubReleasesPageUrl);

    const std::wstring user_agent = L"ZZhuyin/" + current_version;
    HINTERNET hSession = WinHttpOpen(
        user_agent.c_str(),
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!hSession) {
        // Fallback for Windows 7 / 8 where AUTOMATIC_PROXY is unsupported
        hSession = WinHttpOpen(
            user_agent.c_str(),
            WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS,
            0);
    }
    if (!hSession) {
        result.status = UpdateCheckStatus::NetworkError;
        return result;
    }

    WinHttpSetTimeouts(hSession, 5000, 5000, 5000, 8000);

    const std::wstring host = Utf8ToWide(zzhuyin::kGitHubReleasesApiHost);
    const std::wstring path = Utf8ToWide(zzhuyin::kGitHubReleasesApiPath);

    HINTERNET hConnect = WinHttpConnect(
        hSession, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        result.status = UpdateCheckStatus::NetworkError;
        return result;
    }

    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"GET",
        path.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        result.status = UpdateCheckStatus::NetworkError;
        return result;
    }

    constexpr wchar_t kHeaders[] = L"Accept: application/vnd.github+json\r\n";
    BOOL sent = WinHttpSendRequest(
        hRequest,
        kHeaders,
        static_cast<DWORD>(-1),
        WINHTTP_NO_REQUEST_DATA,
        0,
        0,
        0);
    BOOL received = sent ? WinHttpReceiveResponse(hRequest, nullptr) : FALSE;

    DWORD status_code = 0;
    DWORD status_size = sizeof(status_code);
    if (received) {
        WinHttpQueryHeaders(
            hRequest,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &status_code,
            &status_size,
            WINHTTP_NO_HEADER_INDEX);
    }

    std::string body;
    if (received && status_code == 200) {
        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
            if (body.size() >= kMaxResponseBytes) {
                break;
            }
            const DWORD to_read = static_cast<DWORD>(
                (std::min)(static_cast<size_t>(avail), kMaxResponseBytes - body.size()));
            std::vector<char> chunk(to_read);
            DWORD read_bytes = 0;
            if (!WinHttpReadData(hRequest, chunk.data(), to_read, &read_bytes) || read_bytes == 0) {
                break;
            }
            body.append(chunk.data(), read_bytes);
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (!received || status_code != 200 || body.empty()) {
        result.status = UpdateCheckStatus::NetworkError;
        return result;
    }

    const auto release = zzhuyin::ParseGitHubReleaseJson(body);
    if (!release) {
        result.status = UpdateCheckStatus::ParseError;
        return result;
    }

    result.latest_version = Utf8ToWide(release->tag_name);
    result.release_url = Utf8ToWide(zzhuyin::ResolveSafeReleaseUrl(*release));

    const std::string cur_utf8 = WideToUtf8(current_version);
    if (!release->draft && zzhuyin::IsVersionNewer(cur_utf8, release->tag_name)) {
        result.status = UpdateCheckStatus::UpdateAvailable;
    } else {
        result.status = UpdateCheckStatus::UpToDate;
    }
    return result;
}

bool OpenReleasePageInBrowser(const std::wstring& url) {
    const std::string utf8 = WideToUtf8(url);
    const std::wstring safe_url = zzhuyin::IsSafeReleaseUrl(utf8)
        ? url
        : Utf8ToWide(zzhuyin::kGitHubReleasesPageUrl);
    const HINSTANCE res = ShellExecuteW(
        nullptr, L"open", safe_url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(res) > 32;
}

void MaybeAutoCheckUpdateOnStartup(DWORD activate_flags) {
    if ((activate_flags & TF_TMAE_SECUREMODE) != 0) {
        return;
    }
    if (IsProcessAppContainer()) {
        return;
    }
    if (!ShouldStartAutoCheckNow()) {
        return;
    }

    DllAddRef();
    std::thread([]() {
        const std::wstring cur_ver = ZZHUYIN_WIDEN(ZZHUYIN_VERSION_STRING);
        const UpdateCheckResult res = CheckForUpdatesSync(cur_ver);
        if (res.status == UpdateCheckStatus::UpToDate ||
            res.status == UpdateCheckStatus::UpdateAvailable) {
            MarkSessionUpdateChecked();
        }
        if (res.status == UpdateCheckStatus::UpdateAvailable) {
            const std::wstring msg =
                L"發現 Z注音 新版本 " + FormatDisplayVersion(res.latest_version) +
                L"（目前版本：" + FormatDisplayVersion(res.current_version) + L"）。\r\n\r\n"
                L"是否立即開啟 GitHub Release 頁面下載更新？";
            const int choice = MessageBoxW(
                nullptr,
                msg.c_str(),
                L"Z注音 更新通知",
                MB_YESNO | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
            if (choice == IDYES) {
                OpenReleasePageInBrowser(res.release_url);
            }
        }
        DllRelease();
    }).detach();
}

} // namespace zzhuyin::tsf
