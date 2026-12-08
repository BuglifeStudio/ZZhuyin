#include "tsf/tsf_debug_log.h"

#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <string>

namespace zzhuyin::tsf {

namespace {

constexpr ULONGLONG kRefreshIntervalMs = 2000;
constexpr ULONGLONG kMaxLogBytes = 4ULL * 1024ULL * 1024ULL; // 4 MB cap

bool FileExistsSafe(const std::wstring& path) {
    if (path.empty()) return false;
    const DWORD attrs = GetFileAttributesW(path.c_str());
    return (attrs != INVALID_FILE_ATTRIBUTES) && ((attrs & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

std::wstring GetEnvVarW(const wchar_t* name) {
    wchar_t buf[MAX_PATH] = {};
    const DWORD len = GetEnvironmentVariableW(name, buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return {};
    return std::wstring(buf, len);
}

std::wstring GetLocalAppDataDir() {
    const std::wstring local = GetEnvVarW(L"LOCALAPPDATA");
    if (local.empty()) return {};
    return local + L"\\ZZhuyin";
}

std::wstring GetTempDir() {
    wchar_t buf[MAX_PATH] = {};
    const DWORD len = GetTempPathW(MAX_PATH, buf);
    if (len == 0 || len >= MAX_PATH) return {};
    std::wstring dir(buf, len);
    while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/')) {
        dir.pop_back();
    }
    return dir;
}

bool CheckEnabledNow() {
    const std::wstring env = GetEnvVarW(L"ZZHUYIN_TSF_LOG");
    if (!env.empty() && env != L"0") {
        return true;
    }
    const std::wstring app_dir = GetLocalAppDataDir();
    if (!app_dir.empty() && FileExistsSafe(app_dir + L"\\debug_tsf.flag")) {
        return true;
    }
    const std::wstring temp_dir = GetTempDir();
    if (!temp_dir.empty() && FileExistsSafe(temp_dir + L"\\zzhuyin_tsf_debug.flag")) {
        return true;
    }
    return false;
}

std::string GetProcessBaseNameUtf8() {
    wchar_t path[MAX_PATH] = {};
    const DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return "unknown";
    const wchar_t* base = path;
    for (const wchar_t* p = path; *p; ++p) {
        if (*p == L'\\' || *p == L'/') {
            base = p + 1;
        }
    }
    char out[128] = {};
    WideCharToMultiByte(CP_UTF8, 0, base, -1, out, sizeof(out), nullptr, nullptr);
    return out[0] ? std::string(out) : std::string("unknown");
}

HANDLE OpenLogFileForAppend() {
    auto try_open = [](const std::wstring& dir, const wchar_t* filename) -> HANDLE {
        if (dir.empty()) return INVALID_HANDLE_VALUE;
        CreateDirectoryW(dir.c_str(), nullptr);
        const std::wstring full = dir + L"\\" + filename;
        HANDLE h = CreateFileW(
            full.c_str(),
            FILE_APPEND_DATA | FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr,
            OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER sz{};
            if (GetFileSizeEx(h, &sz) && static_cast<ULONGLONG>(sz.QuadPart) >= kMaxLogBytes) {
                CloseHandle(h);
                return INVALID_HANDLE_VALUE;
            }
        }
        return h;
    };

    HANDLE h = try_open(GetLocalAppDataDir(), L"tsf_debug.log");
    if (h != INVALID_HANDLE_VALUE) return h;
    return try_open(GetTempDir(), L"zzhuyin_tsf_debug.log");
}

} // namespace

bool TsfDebugLog::IsEnabled(bool force_refresh) {
    static bool cached_enabled = false;
    static ULONGLONG last_check_ms = 0;

    const ULONGLONG now = GetTickCount64();
    if (force_refresh || last_check_ms == 0 || (now - last_check_ms) >= kRefreshIntervalMs) {
        last_check_ms = now;
        try {
            cached_enabled = CheckEnabledNow();
        } catch (...) {
            cached_enabled = false;
        }
    }
    return cached_enabled;
}

void TsfDebugLog::Writef(const char* fmt, ...) {
    if (!IsEnabled(false) || !fmt) return;

    try {
        char msg[1024] = {};
        va_list args;
        va_start(args, fmt);
        std::vsnprintf(msg, sizeof(msg), fmt, args);
        va_end(args);

        SYSTEMTIME st{};
        GetLocalTime(&st);

        static const std::string proc_name = GetProcessBaseNameUtf8();
        char line[1280] = {};
        const int n = std::snprintf(
            line, sizeof(line),
            "[%04u-%02u-%02u %02u:%02u:%02u.%03u] [pid=%lu tid=%lu proc=%s] %s\r\n",
            st.wYear, st.wMonth, st.wDay,
            st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
            static_cast<unsigned long>(GetCurrentProcessId()),
            static_cast<unsigned long>(GetCurrentThreadId()),
            proc_name.c_str(),
            msg);
        if (n <= 0) return;

        HANDLE h = OpenLogFileForAppend();
        if (h == INVALID_HANDLE_VALUE) return;

        DWORD written = 0;
        const DWORD to_write = static_cast<DWORD>(
            (static_cast<size_t>(n) < sizeof(line)) ? n : (sizeof(line) - 1));
        WriteFile(h, line, to_write, &written, nullptr);
        CloseHandle(h);
    } catch (...) {
        // Never allow logging failures to disrupt TSF host processes
    }
}

} // namespace zzhuyin::tsf
