#include "shared/config.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace zzhuyin {

namespace {

std::string_view Trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.remove_prefix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.remove_suffix(1);
    }
    return s;
}

std::string ToLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::string_view StripQuotes(std::string_view s) {
    s = Trim(s);
    if (s.size() >= 2 &&
        ((s.front() == '"' && s.back() == '"') ||
         (s.front() == '\'' && s.back() == '\''))) {
        s.remove_prefix(1);
        s.remove_suffix(1);
    }
    return Trim(s);
}

bool ParseBool(std::string_view raw, bool& out) {
    const std::string v = ToLowerAscii(StripQuotes(raw));
    if (v == "true" || v == "1" || v == "yes" || v == "on") {
        out = true;
        return true;
    }
    if (v == "false" || v == "0" || v == "no" || v == "off") {
        out = false;
        return true;
    }
    return false;
}

bool ParseInt(std::string_view raw, int& out) {
    const std::string s(StripQuotes(raw));
    if (s.empty()) return false;
    try {
        size_t pos = 0;
        const int v = std::stoi(s, &pos);
        if (pos != s.size()) return false;
        out = v;
        return true;
    } catch (...) {
        return false;
    }
}

const char* LayoutToYamlName(KeyboardLayout layout) {
    switch (layout) {
        case KeyboardLayout::Standard: return "standard";
        case KeyboardLayout::Eten:     return "eten";
        case KeyboardLayout::Ibm:      return "ibm";
        case KeyboardLayout::GinYieh:  return "gin_yieh";
    }
    return "standard";
}

bool ParseLayout(std::string_view raw, KeyboardLayout& out) {
    const std::string v = ToLowerAscii(StripQuotes(raw));
    if (v == "standard" || v == "1") {
        out = KeyboardLayout::Standard;
        return true;
    }
    if (v == "eten" || v == "2") {
        out = KeyboardLayout::Eten;
        return true;
    }
    if (v == "ibm" || v == "3") {
        out = KeyboardLayout::Ibm;
        return true;
    }
    if (v == "gin_yieh" || v == "ginyieh" || v == "4") {
        out = KeyboardLayout::GinYieh;
        return true;
    }
    return false;
}

const char* OrientationToYamlName(CandidateOrientation o) {
    return (o == CandidateOrientation::Horizontal) ? "horizontal" : "vertical";
}

bool ParseOrientation(std::string_view raw, CandidateOrientation& out) {
    const std::string v = ToLowerAscii(StripQuotes(raw));
    if (v == "horizontal" || v == "0") {
        out = CandidateOrientation::Horizontal;
        return true;
    }
    if (v == "vertical" || v == "1") {
        out = CandidateOrientation::Vertical;
        return true;
    }
    return false;
}

const char* AssociatePageKeyToYamlName(AssociatePageKey key) {
    switch (key) {
        case AssociatePageKey::Enter:      return "enter";
        case AssociatePageKey::Tab:   return "tab";
        case AssociatePageKey::Space:
        default:                           return "space";
    }
}

bool ParseAssociatePageKey(std::string_view raw, AssociatePageKey& out) {
    const std::string v = ToLowerAscii(StripQuotes(raw));
    if (v == "space" || v == "0") {
        out = AssociatePageKey::Space;
        return true;
    }
    if (v == "enter" || v == "return" || v == "1") {
        out = AssociatePageKey::Enter;
        return true;
    }
    if (v == "tab" || v == "2") {
        out = AssociatePageKey::Tab;
        return true;
    }
    return false;
}

const char* AppearanceStyleToYamlName(AppearanceStyle style) {
    switch (style) {
        case AppearanceStyle::Windows:     return "windows";
        case AppearanceStyle::YahooKeyKey: return "yahoo_keykey";
        case AppearanceStyle::Custom:      return "custom";
        case AppearanceStyle::ZZhuyin:
        default:                           return "zzhuyin";
    }
}

bool ParseAppearanceStyle(std::string_view raw, AppearanceStyle& out) {
    const std::string v = ToLowerAscii(StripQuotes(raw));
    if (v == "zzhuyin" || v == "0") {
        out = AppearanceStyle::ZZhuyin;
        return true;
    }
    if (v == "windows" || v == "1") {
        out = AppearanceStyle::Windows;
        return true;
    }
    if (v == "yahoo_keykey" || v == "yahoo" || v == "2") {
        out = AppearanceStyle::YahooKeyKey;
        return true;
    }
    if (v == "custom" || v == "3") {
        out = AppearanceStyle::Custom;
        return true;
    }
    return false;
}

const char* ThemeModeToYamlName(ThemeMode mode) {
    switch (mode) {
        case ThemeMode::Light:  return "light";
        case ThemeMode::Dark:   return "dark";
        case ThemeMode::System:
        default:                return "system";
    }
}

bool ParseThemeMode(std::string_view raw, ThemeMode& out) {
    const std::string v = ToLowerAscii(StripQuotes(raw));
    if (v == "system" || v == "auto" || v == "0") {
        out = ThemeMode::System;
        return true;
    }
    if (v == "light" || v == "1") {
        out = ThemeMode::Light;
        return true;
    }
    if (v == "dark" || v == "2") {
        out = ThemeMode::Dark;
        return true;
    }
    return false;
}

std::string EscapeYamlString(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    for (char ch : s) {
        if (ch == '\\' || ch == '"') {
            out.push_back('\\');
            out.push_back(ch);
        } else if (ch != '\r' && ch != '\n') {
            out.push_back(ch);
        }
    }
    out.push_back('"');
    return out;
}

std::string UnescapeYamlString(std::string_view raw) {
    raw = Trim(raw);
    if (raw.size() >= 2 && raw.front() == '"' && raw.back() == '"') {
        raw.remove_prefix(1);
        raw.remove_suffix(1);
        std::string out;
        out.reserve(raw.size());
        for (size_t i = 0; i < raw.size(); ++i) {
            if (raw[i] == '\\' && i + 1 < raw.size()) {
                ++i;
                out.push_back(raw[i]);
            } else {
                out.push_back(raw[i]);
            }
        }
        return out;
    }
    if (raw.size() >= 2 && raw.front() == '\'' && raw.back() == '\'') {
        raw.remove_prefix(1);
        raw.remove_suffix(1);
        return std::string(raw);
    }
    return std::string(raw);
}

std::string FormatHexRgb(uint32_t rgb) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    const uint32_t v = rgb & 0xFFFFFFu;
    std::string out = "\"#000000\"";
    out[2] = kHex[(v >> 20) & 0xFu];
    out[3] = kHex[(v >> 16) & 0xFu];
    out[4] = kHex[(v >> 12) & 0xFu];
    out[5] = kHex[(v >> 8) & 0xFu];
    out[6] = kHex[(v >> 4) & 0xFu];
    out[7] = kHex[v & 0xFu];
    return out;
}

bool ParseHexRgb(std::string_view raw, uint32_t& out_rgb) {
    std::string_view s = StripQuotes(raw);
    if (!s.empty() && s.front() == '#') {
        s.remove_prefix(1);
    } else if (s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s.remove_prefix(2);
    }
    if (s.size() != 6) {
        return false;
    }
    uint32_t val = 0;
    for (char ch : s) {
        val <<= 4;
        if (ch >= '0' && ch <= '9') val |= static_cast<uint32_t>(ch - '0');
        else if (ch >= 'a' && ch <= 'f') val |= static_cast<uint32_t>(ch - 'a' + 10);
        else if (ch >= 'A' && ch <= 'F') val |= static_cast<uint32_t>(ch - 'A' + 10);
        else return false;
    }
    out_rgb = val & 0xFFFFFFu;
    return true;
}

} // namespace

std::string ConfigSerializer::ToYaml(const PersistedConfig& cfg) {
    std::ostringstream oss;
    oss << "# ZZhuyin (Z注音) Settings\n"
        << "keyboard_layout: " << LayoutToYamlName(cfg.engine.layout) << "\n"
        << "default_native_mode: " << (cfg.engine.default_native_mode ? "true" : "false") << "\n"
        << "candidate_orientation: " << OrientationToYamlName(cfg.engine.orientation) << "\n"
        << "font_size_pt: " << std::clamp(cfg.ui.font_size_pt, UiConfig::kMinFontSizePt, UiConfig::kMaxFontSizePt) << "\n"
        << "font_family: " << EscapeYamlString(cfg.ui.font_family) << "\n"
        << "candidate_light_bg_color: " << FormatHexRgb(cfg.ui.light_bg_rgb) << "\n"
        << "candidate_light_text_color: " << FormatHexRgb(cfg.ui.light_text_rgb) << "\n"
        << "candidate_dark_bg_color: " << FormatHexRgb(cfg.ui.dark_bg_rgb) << "\n"
        << "candidate_dark_text_color: " << FormatHexRgb(cfg.ui.dark_text_rgb) << "\n"
        << "appearance_style: " << AppearanceStyleToYamlName(cfg.ui.appearance_style) << "\n"
        << "custom_bg_color: " << FormatHexRgb(cfg.ui.custom_bg_rgb) << "\n"
        << "custom_text_color: " << FormatHexRgb(cfg.ui.custom_text_rgb) << "\n"
        << "custom_sel_bg_color: " << FormatHexRgb(cfg.ui.custom_sel_bg_rgb) << "\n"
        << "theme_mode: " << ThemeModeToYamlName(cfg.ui.theme_mode) << "\n"
        << "dark_theme: " << ((cfg.ui.theme_mode == ThemeMode::Dark || cfg.ui.dark_theme) ? "true" : "false") << "\n"
        << "prompt_associate_phrase: " << (cfg.engine.prompt_associate_phrase ? "true" : "false") << "\n"
        << "associate_page_key: " << AssociatePageKeyToYamlName(cfg.engine.associate_page_key) << "\n"
        << "output_simplified: " << (cfg.engine.output_simplified ? "true" : "false") << "\n"
        << "enable_punctuation_input: " << (cfg.engine.enable_punctuation_input ? "true" : "false") << "\n"
        << "enable_warning_beep: " << (cfg.engine.enable_warning_beep ? "true" : "false") << "\n"
        << "left_shift_toggle_mode: " << (cfg.engine.left_shift_toggle_mode ? "true" : "false") << "\n"
        << "right_shift_toggle_mode: " << (cfg.engine.right_shift_toggle_mode ? "true" : "false") << "\n"
        << "ignore_capslock: " << (cfg.engine.ignore_capslock ? "true" : "false") << "\n"
        << "charset_filter:\n"
        << "  output_big5_only: " << (cfg.engine.charset_filter.output_big5_only ? "true" : "false") << "\n"
        << "  include_ext_a: " << (cfg.engine.charset_filter.include_ext_a ? "true" : "false") << "\n"
        << "  include_ext_b: " << (cfg.engine.charset_filter.include_ext_b ? "true" : "false") << "\n"
        << "  allow_cns: " << (cfg.engine.charset_filter.allow_cns ? "true" : "false") << "\n"
        << "  include_hkscs: " << (cfg.engine.charset_filter.include_hkscs ? "true" : "false") << "\n";
    return oss.str();
}

bool ConfigSerializer::FromYaml(const std::string& yaml_text, PersistedConfig& out_cfg) {
    PersistedConfig parsed{};
    std::string_view text(yaml_text);
    // Strip UTF-8 BOM if present
    if (text.size() >= 3 &&
        static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text.remove_prefix(3);
    }

    int recognized_keys = 0;
    bool has_explicit_theme_mode = false;
    std::string current_section;

    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        std::string_view line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        start = (end == text.size()) ? text.size() + 1 : end + 1;

        // Strip '#' comments (not inside quotes)
        bool in_single = false;
        bool in_double = false;
        for (size_t i = 0; i < line.size(); ++i) {
            if (line[i] == '\'' && !in_double) in_single = !in_single;
            else if (line[i] == '"' && !in_single) in_double = !in_double;
            else if (line[i] == '#' && !in_single && !in_double) {
                line = line.substr(0, i);
                break;
            }
        }

        const size_t indent = line.find_first_not_of(" \t");
        if (indent == std::string_view::npos) {
            continue;
        }
        std::string_view trimmed = Trim(line);
        if (trimmed.empty()) continue;

        const size_t colon = trimmed.find(':');
        if (colon == std::string_view::npos) continue;

        const std::string key = ToLowerAscii(Trim(trimmed.substr(0, colon)));
        const std::string_view val = Trim(trimmed.substr(colon + 1));

        if (indent == 0) {
            if (val.empty()) {
                current_section = key;
                continue;
            }
            current_section.clear();
        }

        const std::string full_key =
            (indent > 0 && !current_section.empty()) ? (current_section + "." + key) : key;

        bool bval = false;
        int ival = 0;

        if (full_key == "keyboard_layout") {
            if (ParseLayout(val, parsed.engine.layout)) ++recognized_keys;
        } else if (full_key == "default_native_mode") {
            if (ParseBool(val, bval)) { parsed.engine.default_native_mode = bval; ++recognized_keys; }
        } else if (full_key == "candidate_orientation") {
            if (ParseOrientation(val, parsed.engine.orientation)) ++recognized_keys;
        } else if (full_key == "font_size_pt") {
            if (ParseInt(val, ival)) {
                parsed.ui.font_size_pt = std::clamp(ival, UiConfig::kMinFontSizePt, UiConfig::kMaxFontSizePt);
                ++recognized_keys;
            }
        } else if (full_key == "font_family") {
            parsed.ui.font_family = UnescapeYamlString(val);
            ++recognized_keys;
        } else if (full_key == "candidate_light_bg_color") {
            uint32_t rgb = 0;
            if (ParseHexRgb(val, rgb)) { parsed.ui.light_bg_rgb = rgb; ++recognized_keys; }
        } else if (full_key == "candidate_light_text_color") {
            uint32_t rgb = 0;
            if (ParseHexRgb(val, rgb)) { parsed.ui.light_text_rgb = rgb; ++recognized_keys; }
        } else if (full_key == "candidate_dark_bg_color") {
            uint32_t rgb = 0;
            if (ParseHexRgb(val, rgb)) { parsed.ui.dark_bg_rgb = rgb; ++recognized_keys; }
        } else if (full_key == "candidate_dark_text_color") {
            uint32_t rgb = 0;
            if (ParseHexRgb(val, rgb)) { parsed.ui.dark_text_rgb = rgb; ++recognized_keys; }
        } else if (full_key == "appearance_style") {
            AppearanceStyle st = AppearanceStyle::ZZhuyin;
            if (ParseAppearanceStyle(val, st)) { parsed.ui.appearance_style = st; ++recognized_keys; }
        } else if (full_key == "custom_bg_color") {
            uint32_t rgb = 0;
            if (ParseHexRgb(val, rgb)) { parsed.ui.custom_bg_rgb = rgb; ++recognized_keys; }
        } else if (full_key == "custom_text_color") {
            uint32_t rgb = 0;
            if (ParseHexRgb(val, rgb)) { parsed.ui.custom_text_rgb = rgb; ++recognized_keys; }
        } else if (full_key == "custom_sel_bg_color") {
            uint32_t rgb = 0;
            if (ParseHexRgb(val, rgb)) { parsed.ui.custom_sel_bg_rgb = rgb; ++recognized_keys; }
        } else if (full_key == "theme_mode") {
            ThemeMode tm = ThemeMode::System;
            if (ParseThemeMode(val, tm)) {
                parsed.ui.theme_mode = tm;
                parsed.ui.dark_theme = (tm == ThemeMode::Dark);
                has_explicit_theme_mode = true;
                ++recognized_keys;
            }
        } else if (full_key == "dark_theme") {
            if (ParseBool(val, bval)) {
                parsed.ui.dark_theme = bval;
                if (!has_explicit_theme_mode) {
                    parsed.ui.theme_mode = bval ? ThemeMode::Dark : ThemeMode::Light;
                }
                ++recognized_keys;
            }
        } else if (full_key == "prompt_associate_phrase") {
            if (ParseBool(val, bval)) { parsed.engine.prompt_associate_phrase = bval; ++recognized_keys; }
        } else if (full_key == "associate_page_key") {
            if (ParseAssociatePageKey(val, parsed.engine.associate_page_key)) ++recognized_keys;
        } else if (full_key == "output_simplified") {
            if (ParseBool(val, bval)) { parsed.engine.output_simplified = bval; ++recognized_keys; }
        } else if (full_key == "enable_punctuation_input") {
            if (ParseBool(val, bval)) { parsed.engine.enable_punctuation_input = bval; ++recognized_keys; }
        } else if (full_key == "enable_warning_beep") {
            if (ParseBool(val, bval)) { parsed.engine.enable_warning_beep = bval; ++recognized_keys; }
        } else if (full_key == "left_shift_toggle_mode") {
            if (ParseBool(val, bval)) { parsed.engine.left_shift_toggle_mode = bval; ++recognized_keys; }
        } else if (full_key == "right_shift_toggle_mode") {
            if (ParseBool(val, bval)) { parsed.engine.right_shift_toggle_mode = bval; ++recognized_keys; }
        } else if (full_key == "ignore_capslock") {
            if (ParseBool(val, bval)) { parsed.engine.ignore_capslock = bval; ++recognized_keys; }
        } else if (full_key == "charset_filter.output_big5_only" || full_key == "output_big5_only") {
            if (ParseBool(val, bval)) { parsed.engine.charset_filter.output_big5_only = bval; ++recognized_keys; }
        } else if (full_key == "charset_filter.include_ext_a" || full_key == "include_ext_a") {
            if (ParseBool(val, bval)) { parsed.engine.charset_filter.include_ext_a = bval; ++recognized_keys; }
        } else if (full_key == "charset_filter.include_ext_b" || full_key == "include_ext_b") {
            if (ParseBool(val, bval)) { parsed.engine.charset_filter.include_ext_b = bval; ++recognized_keys; }
        } else if (full_key == "charset_filter.allow_cns" || full_key == "allow_cns") {
            if (ParseBool(val, bval)) { parsed.engine.charset_filter.allow_cns = bval; ++recognized_keys; }
        } else if (full_key == "charset_filter.include_hkscs" || full_key == "include_hkscs") {
            if (ParseBool(val, bval)) { parsed.engine.charset_filter.include_hkscs = bval; ++recognized_keys; }
        }
    }

    if (recognized_keys == 0) {
        return false;
    }
    out_cfg = parsed;
    return true;
}

bool ConfigSerializer::ExportYamlFile(
    const PersistedConfig& cfg, const std::filesystem::path& file_path) {
    if (file_path.empty()) return false;
    std::ofstream ofs(file_path, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    const std::string yaml = ToYaml(cfg);
    ofs.write(yaml.data(), static_cast<std::streamsize>(yaml.size()));
    return ofs.good();
}

bool ConfigSerializer::ImportYamlFile(
    const std::filesystem::path& file_path, PersistedConfig& out_cfg) {
    if (file_path.empty()) return false;
    std::ifstream ifs(file_path, std::ios::binary);
    if (!ifs) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    if (!ifs.good() && !ifs.eof()) return false;
    return FromYaml(oss.str(), out_cfg);
}

std::string EscapeYamlString(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    for (char ch : s) {
        if (ch == '\\' || ch == '"') {
            out.push_back('\\');
            out.push_back(ch);
        } else if (ch != '\r' && ch != '\n') {
            out.push_back(ch);
        }
    }
    out.push_back('"');
    return out;
}

std::string UnescapeYamlString(std::string_view raw) {
    raw = Trim(raw);
    if (raw.size() >= 2 && raw.front() == '"' && raw.back() == '"') {
        raw.remove_prefix(1);
        raw.remove_suffix(1);
        std::string out;
        out.reserve(raw.size());
        for (size_t i = 0; i < raw.size(); ++i) {
            if (raw[i] == '\\' && i + 1 < raw.size()) {
                ++i;
                out.push_back(raw[i]);
            } else {
                out.push_back(raw[i]);
            }
        }
        return out;
    }
    if (raw.size() >= 2 && raw.front() == '\'' && raw.back() == '\'') {
        raw.remove_prefix(1);
        raw.remove_suffix(1);
        return std::string(raw);
    }
    return std::string(raw);
}

std::string FormatHexRgb(uint32_t rgb) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    const uint32_t v = rgb & 0xFFFFFFu;
    std::string out = "\"#000000\"";
    out[2] = kHex[(v >> 20) & 0xFu];
    out[3] = kHex[(v >> 16) & 0xFu];
    out[4] = kHex[(v >> 12) & 0xFu];
    out[5] = kHex[(v >> 8) & 0xFu];
    out[6] = kHex[(v >> 4) & 0xFu];
    out[7] = kHex[v & 0xFu];
    return out;
}

bool ParseHexRgb(std::string_view raw, uint32_t& out_rgb) {
    std::string_view s = StripQuotes(raw);
    if (!s.empty() && s.front() == '#') {
        s.remove_prefix(1);
    } else if (s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s.remove_prefix(2);
    }
    if (s.size() != 6) {
        return false;
    }
    uint32_t val = 0;
    for (char ch : s) {
        val <<= 4;
        if (ch >= '0' && ch <= '9') val |= static_cast<uint32_t>(ch - '0');
        else if (ch >= 'a' && ch <= 'f') val |= static_cast<uint32_t>(ch - 'a' + 10);
        else if (ch >= 'A' && ch <= 'F') val |= static_cast<uint32_t>(ch - 'A' + 10);
        else return false;
    }
    out_rgb = val & 0xFFFFFFu;
    return true;
}

} // namespace zzhuyin
