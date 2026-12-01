#pragma once

#include "core/dictionary.h"
#include "core/engine.h"
#include "linux/LinuxKeyMap.h"
#include "linux/LinuxPaths.h"
#include "linux/LinuxTextConverter.h"
#include "shared/config.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace zzhuyin::linux_ibus {

struct LoadedDictionary {
    std::shared_ptr<const IDictionary> dict;
    bool loaded = false;
    bool is_imechlex = false;
    std::filesystem::path main_path;
};

// Loads the highest-priority available dictionary under env, falling back to an empty dictionary.
LoadedDictionary LoadDictionaryFromEnv(const LinuxEnv& env);

// Thread-safe cached loader for the current process environment.
LoadedDictionary LoadSharedDefaultDictionary();

struct LinuxCandidateView {
    bool active = false;
    bool is_associate = false;
    bool has_selection = false;
    size_t total_count = 0;
    size_t selected_index = 0;
    size_t page_start = 0;
    std::vector<std::string> page_items;
    std::string auxiliary_text;
};

struct LinuxEngineOutput {
    bool handled = false;
    bool beep = false;
    bool mode_changed = false;
    bool symbol_keyboard_active = false;
    std::string commit_text;
    std::string composition;
    LinuxCandidateView candidates;
};

// Platform-independent Linux IBus engine session wrapping ZhuyinEngine,
// UTF-8 conversion, Traditional->Simplified output conversion, and password gating.
class LinuxEngineSession {
public:
    using SimplifiedConverterFn = std::function<std::string(std::string_view)>;

    explicit LinuxEngineSession(LoadedDictionary dict,
                                PersistedConfig cfg = {},
                                SimplifiedConverterFn custom_converter = {});

    static std::unique_ptr<LinuxEngineSession> CreateDefault();

    bool DictionaryLoaded() const { return dict_.loaded; }
    const std::filesystem::path& DictionaryPath() const { return dict_.main_path; }
    const PersistedConfig& Config() const { return cfg_; }

    void ApplyConfig(const PersistedConfig& cfg);

    void SetPasswordMode(bool is_password);
    bool IsPasswordMode() const { return password_mode_; }

    void SetNativeMode(bool native);
    bool IsNativeMode() const;

    void SetFullShapeMode(bool full_shape);
    bool IsFullShapeMode() const;

    void SetSymbolKeyboardActive(bool active);
    bool IsSymbolKeyboardActive() const;

    void Reset();

    LinuxEngineOutput ProcessKey(const LinuxKeyInput& input);
    LinuxEngineOutput SelectCandidateAtPageOffset(size_t page_offset);
    LinuxEngineOutput PageUp();
    LinuxEngineOutput PageDown();
    LinuxEngineOutput CursorUp();
    LinuxEngineOutput CursorDown();
    LinuxEngineOutput CommitSymbolUtf8(std::string_view symbol_utf8);

private:
    LinuxEngineOutput BuildOutput(const EngineOutput& out) const;
    std::string ConvertUtf8IfSimplified(std::string_view utf8) const;
    std::string U16ToOutputUtf8(const std::u16string& u16) const;

    LoadedDictionary dict_;
    PersistedConfig cfg_{};
    SimplifiedConverterFn custom_converter_;
    LinuxTextConverter converter_;
    std::unique_ptr<ZhuyinEngine> engine_;
    bool password_mode_ = false;
};

} // namespace zzhuyin::linux_ibus
