#include "linux/LinuxIpc.h"

#include "linux/LinuxTextConverter.h"

#include <cctype>
#include <string>

#if defined(__unix__) || defined(__APPLE__)
#include <cerrno>
#include <cstring>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace zzhuyin::linux_ibus {

namespace {

std::string SanitizeSingleLine(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        if (ch != '\r' && ch != '\n' && ch != '\0') {
            out.push_back(ch);
        }
    }
    return out;
}

std::string_view TrimLine(std::string_view s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) {
        s.remove_suffix(1);
    }
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) {
        s.remove_prefix(1);
    }
    return s;
}

bool ParseBoolToken(std::string_view tok, bool& out) {
    if (tok == "1" || tok == "true") {
        out = true;
        return true;
    }
    if (tok == "0" || tok == "false") {
        out = false;
        return true;
    }
    return false;
}

} // namespace

std::string EncodeIpcRequest(const IpcRequest& req) {
    switch (req.type) {
        case IpcCommandType::Ping:
            return "PING\n";
        case IpcCommandType::Status:
            return "STATUS\n";
        case IpcCommandType::CommitSymbol: {
            const std::string clean = SanitizeSingleLine(req.payload);
            if (clean.empty()) {
                return {};
            }
            return "COMMIT " + clean + "\n";
        }
        case IpcCommandType::SetSymbolKeyboard:
            return req.flag ? "SYMBOL_KBD 1\n" : "SYMBOL_KBD 0\n";
        case IpcCommandType::Invalid:
            return {};
    }
    return {};
}

IpcRequest ParseIpcRequest(std::string_view line) {
    const std::string_view trimmed = TrimLine(line);
    if (trimmed.empty()) {
        return {};
    }

    if (trimmed == "PING") {
        return {IpcCommandType::Ping, {}, false};
    }
    if (trimmed == "STATUS") {
        return {IpcCommandType::Status, {}, false};
    }

    constexpr std::string_view kCommitPrefix = "COMMIT ";
    if (trimmed.size() > kCommitPrefix.size() &&
        trimmed.substr(0, kCommitPrefix.size()) == kCommitPrefix) {
        std::string payload = SanitizeSingleLine(trimmed.substr(kCommitPrefix.size()));
        if (payload.empty()) {
            return {};
        }
        return {IpcCommandType::CommitSymbol, std::move(payload), false};
    }

    constexpr std::string_view kSymbolKbdPrefix = "SYMBOL_KBD ";
    if (trimmed.size() > kSymbolKbdPrefix.size() &&
        trimmed.substr(0, kSymbolKbdPrefix.size()) == kSymbolKbdPrefix) {
        bool flag = false;
        if (ParseBoolToken(trimmed.substr(kSymbolKbdPrefix.size()), flag)) {
            return {IpcCommandType::SetSymbolKeyboard, {}, flag};
        }
        return {};
    }

    return {};
}

std::string FormatIpcOk(std::string_view detail) {
    const std::string clean = SanitizeSingleLine(detail);
    if (clean.empty()) {
        return "OK\n";
    }
    return "OK " + clean + "\n";
}

std::string FormatIpcError(std::string_view reason) {
    const std::string clean = SanitizeSingleLine(reason);
    if (clean.empty()) {
        return "ERR unknown\n";
    }
    return "ERR " + clean + "\n";
}

std::string FormatIpcStatusResponse(const IpcStatusSnapshot& st) {
    std::string out = "OK STATUS";
    out += st.native_mode ? " native=1" : " native=0";
    out += st.full_shape ? " full_shape=1" : " full_shape=0";
    out += st.output_simplified ? " simplified=1" : " simplified=0";
    out += st.symbol_keyboard_active ? " symbol_kbd=1" : " symbol_kbd=0";
    out.push_back('\n');
    return out;
}

std::optional<IpcStatusSnapshot> ParseIpcStatusResponse(std::string_view line) {
    std::string_view s = TrimLine(line);
    constexpr std::string_view kPrefix = "OK STATUS ";
    if (s.size() <= kPrefix.size() || s.substr(0, kPrefix.size()) != kPrefix) {
        return std::nullopt;
    }
    s.remove_prefix(kPrefix.size());

    IpcStatusSnapshot st{};
    bool saw_native = false;
    bool saw_full_shape = false;
    bool saw_simplified = false;
    bool saw_symbol_kbd = false;

    while (!s.empty()) {
        while (!s.empty() && s.front() == ' ') {
            s.remove_prefix(1);
        }
        if (s.empty()) {
            break;
        }
        const size_t sp = s.find(' ');
        const std::string_view tok = (sp == std::string_view::npos) ? s : s.substr(0, sp);
        if (sp == std::string_view::npos) {
            s = {};
        } else {
            s.remove_prefix(sp + 1);
        }

        const size_t eq = tok.find('=');
        if (eq == std::string_view::npos) {
            return std::nullopt;
        }
        const std::string_view key = tok.substr(0, eq);
        const std::string_view val = tok.substr(eq + 1);
        bool b = false;
        if (!ParseBoolToken(val, b)) {
            return std::nullopt;
        }

        if (key == "native") {
            st.native_mode = b;
            saw_native = true;
        } else if (key == "full_shape") {
            st.full_shape = b;
            saw_full_shape = true;
        } else if (key == "simplified") {
            st.output_simplified = b;
            saw_simplified = true;
        } else if (key == "symbol_kbd") {
            st.symbol_keyboard_active = b;
            saw_symbol_kbd = true;
        }
    }

    if (!saw_native || !saw_full_shape || !saw_simplified || !saw_symbol_kbd) {
        return std::nullopt;
    }
    return st;
}

std::string DispatchIpcRequest(const IpcRequest& req,
                               LinuxEngineSession* session,
                               LinuxEngineOutput* out_engine_output) {
    if (out_engine_output) {
        *out_engine_output = LinuxEngineOutput{};
    }

    if (req.type == IpcCommandType::Invalid) {
        return FormatIpcError("invalid_command");
    }
    if (req.type == IpcCommandType::Ping) {
        return FormatIpcOk("PONG");
    }
    if (!session) {
        return FormatIpcError("no_active_engine");
    }

    switch (req.type) {
        case IpcCommandType::Status: {
            IpcStatusSnapshot st{};
            st.native_mode = session->IsNativeMode();
            st.full_shape = session->IsFullShapeMode();
            st.output_simplified = session->Config().engine.output_simplified;
            st.symbol_keyboard_active = session->IsSymbolKeyboardActive();
            return FormatIpcStatusResponse(st);
        }

        case IpcCommandType::CommitSymbol: {
            if (session->IsPasswordMode()) {
                return FormatIpcError("password_mode");
            }
            const LinuxEngineOutput out = session->CommitSymbolUtf8(req.payload);
            if (!out.handled) {
                return FormatIpcError("empty_symbol");
            }
            if (out_engine_output) {
                *out_engine_output = out;
            }
            return FormatIpcOk();
        }

        case IpcCommandType::SetSymbolKeyboard: {
            if (session->IsPasswordMode()) {
                return FormatIpcError("password_mode");
            }
            session->SetSymbolKeyboardActive(req.flag);
            if (out_engine_output) {
                out_engine_output->handled = true;
                out_engine_output->symbol_keyboard_active = session->IsSymbolKeyboardActive();
                if (out_engine_output->symbol_keyboard_active) {
                    constexpr std::string_view kBanner =
                        "符號鍵盤模式：按對應鍵輸入，Esc 關閉";
                    if (session->Config().engine.output_simplified) {
                        LinuxTextConverter conv;
                        out_engine_output->candidates.auxiliary_text =
                            conv.ToSimplifiedUtf8(kBanner);
                    } else {
                        out_engine_output->candidates.auxiliary_text = std::string(kBanner);
                    }
                }
            }
            return FormatIpcOk();
        }

        case IpcCommandType::Invalid:
        case IpcCommandType::Ping:
            break;
    }

    return FormatIpcError("invalid_command");
}

std::optional<std::string> SendIpcCommand(const std::filesystem::path& socket_path,
                                          std::string_view request_line,
                                          int timeout_ms) {
#if defined(__unix__) || defined(__APPLE__)
    const std::string sock_str = socket_path.string();
    if (sock_str.empty() || sock_str.size() >= sizeof(sockaddr_un::sun_path)) {
        return std::nullopt;
    }

    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        return std::nullopt;
    }

    if (timeout_ms > 0) {
        timeval tv{};
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;
        ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    }

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::memcpy(addr.sun_path, sock_str.c_str(), sock_str.size() + 1);

    if (::connect(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0) {
        ::close(fd);
        return std::nullopt;
    }

    std::string payload(request_line);
    if (payload.empty() || payload.back() != '\n') {
        payload.push_back('\n');
    }

    size_t sent = 0;
    while (sent < payload.size()) {
        const ssize_t n = ::send(fd, payload.data() + sent, payload.size() - sent, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) {
                continue;
            }
            ::close(fd);
            return std::nullopt;
        }
        sent += static_cast<size_t>(n);
    }

    std::string response;
    char buf[512];
    constexpr size_t kMaxResponseBytes = 4096;
    while (response.size() < kMaxResponseBytes) {
        const ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            ::close(fd);
            return std::nullopt;
        }
        if (n == 0) {
            break;
        }
        response.append(buf, static_cast<size_t>(n));
        if (response.find('\n') != std::string::npos) {
            break;
        }
    }

    ::close(fd);
    return response;
#else
    (void)socket_path;
    (void)request_line;
    (void)timeout_ms;
    return std::nullopt;
#endif
}

} // namespace zzhuyin::linux_ibus
