#pragma once

#include <windows.h>

namespace zzhuyin::tsf {

// Lightweight opt-in diagnostic logger for troubleshooting Windows TSF / RDP issues.
// Zero file I/O unless enabled by creating %LOCALAPPDATA%\ZZhuyin\debug_tsf.flag
// (or %TEMP%\zzhuyin_tsf_debug.flag) or setting environment variable ZZHUYIN_TSF_LOG=1.
class TsfDebugLog {
public:
    static bool IsEnabled(bool force_refresh = false);
    static void Writef(const char* fmt, ...);
};

} // namespace zzhuyin::tsf
