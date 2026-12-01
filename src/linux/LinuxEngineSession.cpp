#include "linux/LinuxEngineSession.h"

#include "core/imechlex_dict.h"
#include "core/zdict.h"
#include "linux/LinuxConfigStore.h"
#include "linux/LinuxUtf8.h"

#include <algorithm>
#include <mutex>
#include <utility>

namespace zzhuyin::linux_ibus {

namespace {

class EmptyDictionary final : public IDictionary {
public:
    std::vector<std::u16string> LookupReading(
        uint16_t, const CharsetFilterConfig&) const override {
        return {};
    }

    std::vector<std::u16string> LookupAssociate(char16_t) const override {
        return {};
    }
};

std::shared_ptr<const IDictionary> MakeEmptyDictionary() {
    static const auto kEmpty = std::make_shared<EmptyDictionary>();
    return kEmpty;
}

} // namespace

LoadedDictionary LoadDictionaryFromEnv(const LinuxEnv& env) {
    LoadedDictionary result{};
    result.dict = MakeEmptyDictionary();

    const DictionaryResolution res = ResolveDictionary(env);
    if (!res.found) {
        return result;
    }

    if (res.is_imechlex) {
        auto imechlex = std::make_shared<ImechlexDictionary>();
        if (imechlex->LoadImechlex(res.main_path)) {
            if (!res.lcptr_path.empty() && !res.lcphrase_path.empty()) {
                imechlex->LoadAssociateTables(res.lcptr_path, res.lcphrase_path);
            }
            result.dict = std::move(imechlex);
            result.loaded = true;
            result.is_imechlex = true;
            result.main_path = res.main_path;
            return result;
        }
    } else {
        auto zdict = std::make_shared<ZDictDictionary>();
        if (zdict->Load(res.main_path)) {
            result.dict = std::move(zdict);
            result.loaded = true;
            result.is_imechlex = false;
            result.main_path = res.main_path;
            return result;
        }
    }

    return result;
}

LoadedDictionary LoadSharedDefaultDictionary() {
    static std::mutex s_mutex;
    static LoadedDictionary s_cached{};
    static bool s_attempted = false;

    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_attempted && s_cached.loaded && s_cached.dict) {
        return s_cached;
    }

    s_attempted = true;
    s_cached = LoadDictionaryFromEnv(CurrentLinuxEnv());
    return s_cached;
}

LinuxEngineSession::LinuxEngineSession(LoadedDictionary dict,
                                           PersistedConfig cfg,
                                           SimplifiedConverterFn custom_converter)
    : dict_(std::move(dict)),
      cfg_(cfg),
      custom_converter_(std::move(custom_converter)) {
    if (!dict_.dict) {
        dict_.dict = MakeEmptyDictionary();
        dict_.loaded = false;
    }
    engine_ = std::make_unique<ZhuyinEngine>(*dict_.dict, cfg_.engine);
}

std::unique_ptr<LinuxEngineSession> LinuxEngineSession::CreateDefault() {
    return std::make_unique<LinuxEngineSession>(
        LoadSharedDefaultDictionary(),
        LoadDefaultConfig());
}

void LinuxEngineSession::ApplyConfig(const PersistedConfig& cfg) {
    cfg_ = cfg;
    if (engine_) {
        engine_->SetConfig(cfg_.engine);
    }
}

void LinuxEngineSession::SetPasswordMode(bool is_password) {
    password_mode_ = is_password;
    if (password_mode_ && engine_) {
        engine_->Reset();
        engine_->SetSymbolKeyboardActive(false);
    }
}

void LinuxEngineSession::SetNativeMode(bool native) {
    if (engine_) {
        engine_->SetNativeMode(native);
    }
}

bool LinuxEngineSession::IsNativeMode() const {
    return engine_ && engine_->IsNativeMode();
}

void LinuxEngineSession::SetFullShapeMode(bool full_shape) {
    if (engine_) {
        engine_->SetFullShapeMode(full_shape);
    }
}

bool LinuxEngineSession::IsFullShapeMode() const {
    return engine_ && engine_->IsFullShapeMode();
}

void LinuxEngineSession::SetSymbolKeyboardActive(bool active) {
    if (engine_) {
        engine_->SetSymbolKeyboardActive(active);
    }
}

bool LinuxEngineSession::IsSymbolKeyboardActive() const {
    return engine_ && engine_->IsSymbolKeyboardActive();
}

void LinuxEngineSession::Reset() {
    if (engine_) {
        engine_->Reset();
        engine_->SetSymbolKeyboardActive(false);
    }
}

LinuxEngineOutput LinuxEngineSession::ProcessKey(const LinuxKeyInput& input) {
    if (!engine_ || password_mode_) {
        return {};
    }

    const bool is_release = (input.state & ibus_mod::kReleaseMask) != 0;
    if (IsSystemShortcutEvent(input)) {
        if (!is_release) {
            engine_->InterruptShiftToggle();
        }
        return {};
    }

    const auto kev = TranslateLinuxKeyInput(input);
    if (!kev.has_value()) {
        if (!is_release) {
            engine_->InterruptShiftToggle();
        }
        return {};
    }

    return BuildOutput(engine_->ProcessKey(*kev));
}

LinuxEngineOutput LinuxEngineSession::SelectCandidateAtPageOffset(size_t page_offset) {
    if (!engine_ || password_mode_ || page_offset >= 9) {
        return {};
    }

    KeyEvent ev{};
    ev.vk_code = static_cast<uint16_t>('1' + page_offset);
    ev.unicode_char = static_cast<char16_t>('1' + page_offset);
    if (engine_->State() == EngineState::CandidateAssociate) {
        ev.modifiers = mod::kShift;
    }

    return BuildOutput(engine_->ProcessKey(ev));
}

LinuxEngineOutput LinuxEngineSession::PageUp() {
    if (!engine_ || password_mode_) {
        return {};
    }
    KeyEvent ev{};
    ev.vk_code = vk::kPageUp;
    return BuildOutput(engine_->ProcessKey(ev));
}

LinuxEngineOutput LinuxEngineSession::PageDown() {
    if (!engine_ || password_mode_) {
        return {};
    }
    KeyEvent ev{};
    ev.vk_code = vk::kPageDown;
    return BuildOutput(engine_->ProcessKey(ev));
}

LinuxEngineOutput LinuxEngineSession::CursorUp() {
    if (!engine_ || password_mode_) {
        return {};
    }
    KeyEvent ev{};
    ev.vk_code = (cfg_.engine.orientation == CandidateOrientation::Horizontal)
        ? vk::kLeft
        : vk::kUp;
    return BuildOutput(engine_->ProcessKey(ev));
}

LinuxEngineOutput LinuxEngineSession::CursorDown() {
    if (!engine_ || password_mode_) {
        return {};
    }
    KeyEvent ev{};
    ev.vk_code = (cfg_.engine.orientation == CandidateOrientation::Horizontal)
        ? vk::kRight
        : vk::kDown;
    return BuildOutput(engine_->ProcessKey(ev));
}

LinuxEngineOutput LinuxEngineSession::CommitSymbolUtf8(std::string_view symbol_utf8) {
    if (!engine_ || password_mode_ || symbol_utf8.empty()) {
        return {};
    }

    engine_->SetSymbolKeyboardActive(false);
    EngineOutput out{};
    out.handled = true;
    out.commit_text = Utf8ToU16(symbol_utf8);
    out.symbol_keyboard_active = false;
    return BuildOutput(out);
}

std::string LinuxEngineSession::ConvertUtf8IfSimplified(std::string_view utf8) const {
    if (utf8.empty() || !cfg_.engine.output_simplified) {
        return std::string(utf8);
    }
    if (custom_converter_) {
        return custom_converter_(utf8);
    }
    return converter_.ToSimplifiedUtf8(utf8);
}

std::string LinuxEngineSession::U16ToOutputUtf8(const std::u16string& u16) const {
    if (u16.empty()) {
        return {};
    }
    return ConvertUtf8IfSimplified(U16ToUtf8(u16));
}

LinuxEngineOutput LinuxEngineSession::BuildOutput(const EngineOutput& out) const {
    LinuxEngineOutput result{};
    result.handled = out.handled;
    result.beep = out.beep;
    result.mode_changed = out.mode_changed;
    result.symbol_keyboard_active = out.symbol_keyboard_active;
    result.commit_text = U16ToOutputUtf8(out.commit_text);
    result.composition = U16ToOutputUtf8(out.composition);

    result.candidates.active = out.candidates.active;
    result.candidates.is_associate = out.candidates.is_associate;
    result.candidates.has_selection = out.candidates.has_selection;
    result.candidates.total_count = out.candidates.total_count;
    result.candidates.selected_index = out.candidates.selected_index;
    result.candidates.page_start = out.candidates.page_start;
    result.candidates.page_items.reserve(out.candidates.page_items.size());
    for (const auto& item : out.candidates.page_items) {
        result.candidates.page_items.push_back(U16ToOutputUtf8(item));
    }

    if (out.symbol_keyboard_active) {
        result.candidates.auxiliary_text =
            ConvertUtf8IfSimplified("符號鍵盤模式：按對應鍵輸入，Esc 關閉");
    } else if (out.candidates.active) {
        const size_t current_page = (out.candidates.page_start / 9) + 1;
        const size_t total_pages = std::max<size_t>(1, (out.candidates.total_count + 8) / 9);
        const std::string page_str =
            std::to_string(current_page) + "/" + std::to_string(total_pages);
        if (out.candidates.is_associate) {
            result.candidates.auxiliary_text =
                ConvertUtf8IfSimplified("相關字詞（Shift+1~9） ") + page_str;
        } else if (total_pages > 1) {
            result.candidates.auxiliary_text = page_str;
        }
    }

    return result;
}

} // namespace zzhuyin::linux_ibus
