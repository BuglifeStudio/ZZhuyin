#include "tsf/config_reg.h"

#include <aclapi.h>
#include <sddl.h>
#include <algorithm>
#include <filesystem>
#include <string>

namespace zzhuyin::tsf {

namespace {

bool ReadDword(HKEY hKey, const wchar_t* name, DWORD& out_val) {
    DWORD type = 0;
    DWORD size = sizeof(DWORD);
    const LSTATUS st = RegQueryValueExW(
        hKey, name, nullptr, &type, reinterpret_cast<LPBYTE>(&out_val), &size);
    return (st == ERROR_SUCCESS && type == REG_DWORD);
}

bool WriteDword(HKEY hKey, const wchar_t* name, DWORD val) {
    return RegSetValueExW(
        hKey, name, 0, REG_DWORD,
        reinterpret_cast<const BYTE*>(&val), sizeof(DWORD)) == ERROR_SUCCESS;
}

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int needed = WideCharToMultiByte(
        CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    const int needed = MultiByteToWideChar(
        CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

bool ReadString(HKEY hKey, const wchar_t* name, std::string& out_utf8) {
    DWORD type = 0;
    DWORD bytes = 0;
    if (RegQueryValueExW(hKey, name, nullptr, &type, nullptr, &bytes) != ERROR_SUCCESS ||
        type != REG_SZ) {
        return false;
    }
    if (bytes < sizeof(wchar_t)) {
        out_utf8.clear();
        return true;
    }
    std::wstring buf(bytes / sizeof(wchar_t), L'\0');
    if (RegQueryValueExW(
            hKey, name, nullptr, &type, reinterpret_cast<LPBYTE>(buf.data()), &bytes) != ERROR_SUCCESS) {
        return false;
    }
    while (!buf.empty() && buf.back() == L'\0') {
        buf.pop_back();
    }
    out_utf8 = WideToUtf8(buf);
    return true;
}

bool WriteString(HKEY hKey, const wchar_t* name, const std::string& utf8) {
    const std::wstring wide = Utf8ToWide(utf8);
    return RegSetValueExW(
        hKey, name, 0, REG_SZ,
        reinterpret_cast<const BYTE*>(wide.c_str()),
        static_cast<DWORD>((wide.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

void GrantAppContainerReadAccess(HKEY hKey) {
    if (!hKey) return;
    PSID app_pkg_sid = nullptr;
    if (!ConvertStringSidToSidW(L"S-1-15-2-1", &app_pkg_sid) || !app_pkg_sid) {
        return;
    }
    PACL old_dacl = nullptr;
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (GetSecurityInfo(
            hKey, SE_REGISTRY_KEY, DACL_SECURITY_INFORMATION,
            nullptr, nullptr, &old_dacl, nullptr, &sd) == ERROR_SUCCESS) {
        EXPLICIT_ACCESSW ea{};
        ea.grfAccessPermissions = KEY_READ;
        ea.grfAccessMode = GRANT_ACCESS;
        ea.grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
        ea.Trustee.TrusteeForm = TRUSTEE_IS_SID;
        ea.Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
        ea.Trustee.ptstrName = static_cast<LPWSTR>(app_pkg_sid);

        PACL new_dacl = nullptr;
        if (SetEntriesInAclW(1, &ea, old_dacl, &new_dacl) == ERROR_SUCCESS && new_dacl) {
            SetSecurityInfo(
                hKey, SE_REGISTRY_KEY, DACL_SECURITY_INFORMATION,
                nullptr, nullptr, new_dacl, nullptr);
            LocalFree(new_dacl);
        }
        if (sd) LocalFree(sd);
    }
    LocalFree(app_pkg_sid);
}

bool IsKeyVolatile(HKEY hKey) {
    HKEY probe = nullptr;
    const LSTATUS st = RegCreateKeyExW(
        hKey, L"_PersistProbe", 0, nullptr,
        REG_OPTION_NON_VOLATILE, KEY_WRITE | KEY_WOW64_64KEY, nullptr, &probe, nullptr);
    if (st == ERROR_SUCCESS && probe) {
        RegCloseKey(probe);
        RegDeleteKeyExW(hKey, L"_PersistProbe", KEY_WOW64_64KEY, 0);
        return false;
    }
    return st == ERROR_CHILD_MUST_BE_VOLATILE;
}

bool OpenOrCreatePersistentKey(const wchar_t* sub_key, HKEY* out_key) {
    if (!out_key) return false;
    *out_key = nullptr;

    const REGSAM full_access = KEY_READ | KEY_WRITE | READ_CONTROL | WRITE_DAC | KEY_WOW64_64KEY;
    const REGSAM basic_access = KEY_WRITE | KEY_WOW64_64KEY;

    HKEY hKey = nullptr;
    LSTATUS st = RegCreateKeyExW(
        HKEY_CURRENT_USER, sub_key, 0, nullptr,
        REG_OPTION_NON_VOLATILE, full_access, nullptr, &hKey, nullptr);
    if (st != ERROR_SUCCESS) {
        st = RegCreateKeyExW(
            HKEY_CURRENT_USER, sub_key, 0, nullptr,
            REG_OPTION_NON_VOLATILE, basic_access, nullptr, &hKey, nullptr);
    }
    if (st != ERROR_SUCCESS || !hKey) {
        return false;
    }

    // Self-heal if an earlier version created HKCU\Software\ZZhuyin as a volatile key:
    // delete the volatile key and recreate it as non-volatile so settings survive reboot.
    if (IsKeyVolatile(hKey)) {
        RegCloseKey(hKey);
        hKey = nullptr;
        RegDeleteTreeW(HKEY_CURRENT_USER, sub_key);

        st = RegCreateKeyExW(
            HKEY_CURRENT_USER, sub_key, 0, nullptr,
            REG_OPTION_NON_VOLATILE, full_access, nullptr, &hKey, nullptr);
        if (st != ERROR_SUCCESS) {
            st = RegCreateKeyExW(
                HKEY_CURRENT_USER, sub_key, 0, nullptr,
                REG_OPTION_NON_VOLATILE, basic_access, nullptr, &hKey, nullptr);
        }
        if (st != ERROR_SUCCESS || !hKey) {
            return false;
        }
    }

    *out_key = hKey;
    return true;
}

} // namespace

bool ConfigStore::IsSystemDarkTheme() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            0,
            KEY_READ | KEY_WOW64_64KEY,
            &hKey) != ERROR_SUCCESS || !hKey) {
        return false;
    }
    DWORD apps_use_light = 1;
    const bool has_val = ReadDword(hKey, L"AppsUseLightTheme", apps_use_light);
    RegCloseKey(hKey);
    return has_val && (apps_use_light == 0);
}

bool ConfigStore::ResolveDarkTheme(const UiConfig& ui) {
    switch (ui.theme_mode) {
        case ThemeMode::Light:  return false;
        case ThemeMode::Dark:   return true;
        case ThemeMode::System:
        default:                return IsSystemDarkTheme();
    }
}

PersistedConfig ConfigStore::Load(const wchar_t* sub_key) {
    PersistedConfig cfg{};
    cfg.ui.theme_mode = ThemeMode::System;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, sub_key, 0, KEY_READ | KEY_WOW64_64KEY, &hKey) != ERROR_SUCCESS) {
        cfg.ui.dark_theme = ResolveDarkTheme(cfg.ui);
        return cfg;
    }

    DWORD v = 0;
    if (ReadDword(hKey, L"KeyboardLayout", v) && v >= 1 && v <= 4) {
        cfg.engine.layout = static_cast<zzhuyin::KeyboardLayout>(v);
    }
    if (ReadDword(hKey, L"OutputBig5Only", v)) {
        cfg.engine.charset_filter.output_big5_only = (v != 0);
    }
    if (ReadDword(hKey, L"IncludeExtA", v)) {
        cfg.engine.charset_filter.include_ext_a = (v != 0);
    }
    if (ReadDword(hKey, L"IncludeExtB", v)) {
        cfg.engine.charset_filter.include_ext_b = (v != 0);
    }
    if (ReadDword(hKey, L"AllowCns", v)) {
        cfg.engine.charset_filter.allow_cns = (v != 0);
    }
    if (ReadDword(hKey, L"IncludeHkscs", v)) {
        cfg.engine.charset_filter.include_hkscs = (v != 0);
    }
    if (ReadDword(hKey, L"PromptAssociatePhrase", v)) {
        cfg.engine.prompt_associate_phrase = (v != 0);
    }
    if (ReadDword(hKey, L"AssociatePageKey", v) && v <= 2) {
        cfg.engine.associate_page_key = static_cast<zzhuyin::AssociatePageKey>(v);
    }
    if (ReadDword(hKey, L"DefaultNativeMode", v)) {
        cfg.engine.default_native_mode = (v != 0);
    }
    if (ReadDword(hKey, L"EnablePunctuationInput", v)) {
        cfg.engine.enable_punctuation_input = (v != 0);
    }
    if (ReadDword(hKey, L"EnableWarningBeep", v)) {
        cfg.engine.enable_warning_beep = (v != 0);
    }
    if (ReadDword(hKey, L"LeftShiftToggleMode", v)) {
        cfg.engine.left_shift_toggle_mode = (v != 0);
    }
    if (ReadDword(hKey, L"RightShiftToggleMode", v)) {
        cfg.engine.right_shift_toggle_mode = (v != 0);
    }
    if (ReadDword(hKey, L"IgnoreCapsLock", v)) {
        cfg.engine.ignore_capslock = (v != 0);
    }
    if (ReadDword(hKey, L"OutputSimplified", v)) {
        cfg.engine.output_simplified = (v != 0);
    }
    if (ReadDword(hKey, L"CandidateOrientation", v) && v <= 1) {
        cfg.engine.orientation = static_cast<zzhuyin::CandidateOrientation>(v);
    }
    if (ReadDword(hKey, L"FontSizePt", v)) {
        cfg.ui.font_size_pt = std::clamp(
            static_cast<int>(v), UiConfig::kMinFontSizePt, UiConfig::kMaxFontSizePt);
    }
    ReadString(hKey, L"FontFamily", cfg.ui.font_family);
    if (ReadDword(hKey, L"CandidateLightBgRgb", v)) {
        cfg.ui.light_bg_rgb = v & 0xFFFFFFu;
    }
    if (ReadDword(hKey, L"CandidateLightTextRgb", v)) {
        cfg.ui.light_text_rgb = v & 0xFFFFFFu;
    }
    if (ReadDword(hKey, L"CandidateDarkBgRgb", v)) {
        cfg.ui.dark_bg_rgb = v & 0xFFFFFFu;
    }
    if (ReadDword(hKey, L"CandidateDarkTextRgb", v)) {
        cfg.ui.dark_text_rgb = v & 0xFFFFFFu;
    }
    if (ReadDword(hKey, L"AppearanceStyle", v) && v <= 3) {
        cfg.ui.appearance_style = static_cast<zzhuyin::AppearanceStyle>(v);
    }
    if (ReadDword(hKey, L"CustomBgRgb", v)) {
        cfg.ui.custom_bg_rgb = v & 0xFFFFFFu;
    }
    if (ReadDword(hKey, L"CustomTextRgb", v)) {
        cfg.ui.custom_text_rgb = v & 0xFFFFFFu;
    }
    if (ReadDword(hKey, L"CustomSelBgRgb", v)) {
        cfg.ui.custom_sel_bg_rgb = v & 0xFFFFFFu;
    }
    if (ReadDword(hKey, L"ThemeMode", v) && v <= 2) {
        cfg.ui.theme_mode = static_cast<zzhuyin::ThemeMode>(v);
    } else if (ReadDword(hKey, L"DarkTheme", v)) {
        cfg.ui.theme_mode = (v != 0) ? zzhuyin::ThemeMode::Dark : zzhuyin::ThemeMode::Light;
    }
    cfg.ui.dark_theme = ResolveDarkTheme(cfg.ui);

    RegCloseKey(hKey);
    return cfg;
}

bool ConfigStore::Save(const PersistedConfig& cfg, const wchar_t* sub_key) {
    HKEY hKey = nullptr;
    if (!OpenOrCreatePersistentKey(sub_key, &hKey)) {
        return false;
    }

    bool ok = true;
    ok &= WriteDword(hKey, L"KeyboardLayout", static_cast<DWORD>(cfg.engine.layout));
    ok &= WriteDword(hKey, L"OutputBig5Only", cfg.engine.charset_filter.output_big5_only ? 1u : 0u);
    ok &= WriteDword(hKey, L"IncludeExtA", cfg.engine.charset_filter.include_ext_a ? 1u : 0u);
    ok &= WriteDword(hKey, L"IncludeExtB", cfg.engine.charset_filter.include_ext_b ? 1u : 0u);
    ok &= WriteDword(hKey, L"AllowCns", cfg.engine.charset_filter.allow_cns ? 1u : 0u);
    ok &= WriteDword(hKey, L"IncludeHkscs", cfg.engine.charset_filter.include_hkscs ? 1u : 0u);
    ok &= WriteDword(hKey, L"PromptAssociatePhrase", cfg.engine.prompt_associate_phrase ? 1u : 0u);
    ok &= WriteDword(hKey, L"AssociatePageKey", static_cast<DWORD>(cfg.engine.associate_page_key));
    ok &= WriteDword(hKey, L"DefaultNativeMode", cfg.engine.default_native_mode ? 1u : 0u);
    ok &= WriteDword(hKey, L"EnablePunctuationInput", cfg.engine.enable_punctuation_input ? 1u : 0u);
    ok &= WriteDword(hKey, L"EnableWarningBeep", cfg.engine.enable_warning_beep ? 1u : 0u);
    ok &= WriteDword(hKey, L"LeftShiftToggleMode", cfg.engine.left_shift_toggle_mode ? 1u : 0u);
    ok &= WriteDword(hKey, L"RightShiftToggleMode", cfg.engine.right_shift_toggle_mode ? 1u : 0u);
    ok &= WriteDword(hKey, L"IgnoreCapsLock", cfg.engine.ignore_capslock ? 1u : 0u);
    ok &= WriteDword(hKey, L"OutputSimplified", cfg.engine.output_simplified ? 1u : 0u);
    ok &= WriteDword(hKey, L"CandidateOrientation", static_cast<DWORD>(cfg.engine.orientation));
    ok &= WriteDword(
        hKey, L"FontSizePt",
        static_cast<DWORD>(std::clamp(
            cfg.ui.font_size_pt, UiConfig::kMinFontSizePt, UiConfig::kMaxFontSizePt)));
    ok &= WriteString(hKey, L"FontFamily", cfg.ui.font_family);
    ok &= WriteDword(hKey, L"CandidateLightBgRgb", cfg.ui.light_bg_rgb & 0xFFFFFFu);
    ok &= WriteDword(hKey, L"CandidateLightTextRgb", cfg.ui.light_text_rgb & 0xFFFFFFu);
    ok &= WriteDword(hKey, L"CandidateDarkBgRgb", cfg.ui.dark_bg_rgb & 0xFFFFFFu);
    ok &= WriteDword(hKey, L"CandidateDarkTextRgb", cfg.ui.dark_text_rgb & 0xFFFFFFu);
    ok &= WriteDword(hKey, L"AppearanceStyle", static_cast<DWORD>(cfg.ui.appearance_style));
    ok &= WriteDword(hKey, L"CustomBgRgb", cfg.ui.custom_bg_rgb & 0xFFFFFFu);
    ok &= WriteDword(hKey, L"CustomTextRgb", cfg.ui.custom_text_rgb & 0xFFFFFFu);
    ok &= WriteDword(hKey, L"CustomSelBgRgb", cfg.ui.custom_sel_bg_rgb & 0xFFFFFFu);
    ok &= WriteDword(hKey, L"ThemeMode", static_cast<DWORD>(cfg.ui.theme_mode));
    ok &= WriteDword(hKey, L"DarkTheme", ResolveDarkTheme(cfg.ui) ? 1u : 0u);

    GrantAppContainerReadAccess(hKey);
    RegCloseKey(hKey);
    return ok;
}

std::string ConfigStore::ToYaml(const PersistedConfig& cfg) {
    return zzhuyin::ConfigSerializer::ToYaml(cfg);
}

bool ConfigStore::FromYaml(const std::string& yaml_text, PersistedConfig& out_cfg) {
    return zzhuyin::ConfigSerializer::FromYaml(yaml_text, out_cfg);
}

bool ConfigStore::ExportYamlFile(const PersistedConfig& cfg, const wchar_t* file_path) {
    if (!file_path || !*file_path) return false;
    return zzhuyin::ConfigSerializer::ExportYamlFile(cfg, std::filesystem::path(file_path));
}

bool ConfigStore::ImportYamlFile(const wchar_t* file_path, PersistedConfig& out_cfg) {
    if (!file_path || !*file_path) return false;
    return zzhuyin::ConfigSerializer::ImportYamlFile(std::filesystem::path(file_path), out_cfg);
}

} // namespace zzhuyin::tsf
