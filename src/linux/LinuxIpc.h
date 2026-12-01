#pragma once

#include "linux/LinuxEngineSession.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace zzhuyin::linux_ibus {

enum class IpcCommandType {
    Invalid = 0,
    Ping,
    Status,
    CommitSymbol,
    SetSymbolKeyboard,
};

struct IpcRequest {
    IpcCommandType type = IpcCommandType::Invalid;
    std::string payload;
    bool flag = false;
};

struct IpcStatusSnapshot {
    bool native_mode = true;
    bool full_shape = false;
    bool output_simplified = false;
    bool symbol_keyboard_active = false;
};

// Encodes an IPC request into a single newline-terminated UTF-8 line.
std::string EncodeIpcRequest(const IpcRequest& req);

// Parses a single IPC request line (with or without trailing CR/LF).
IpcRequest ParseIpcRequest(std::string_view line);

std::string FormatIpcOk(std::string_view detail = {});
std::string FormatIpcError(std::string_view reason);
std::string FormatIpcStatusResponse(const IpcStatusSnapshot& st);
std::optional<IpcStatusSnapshot> ParseIpcStatusResponse(std::string_view line);

// Dispatches a parsed IPC request against an active LinuxEngineSession.
std::string DispatchIpcRequest(const IpcRequest& req,
                               LinuxEngineSession* session,
                               LinuxEngineOutput* out_engine_output = nullptr);

// Sends a single-line request to the Unix domain socket and reads one response line.
// Always returns std::nullopt on non-POSIX hosts.
std::optional<std::string> SendIpcCommand(const std::filesystem::path& socket_path,
                                          std::string_view request_line,
                                          int timeout_ms = 1000);

} // namespace zzhuyin::linux_ibus
