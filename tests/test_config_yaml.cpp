#include "shared/config.h"
#include "test_runner.h"

#include <filesystem>
#include <string>

TEST(ConfigYamlRoundTrip) {
    zzhuyin::PersistedConfig in_cfg{};
    in_cfg.engine.layout = zzhuyin::KeyboardLayout::Eten;
    in_cfg.engine.default_native_mode = false;
    in_cfg.engine.orientation = zzhuyin::CandidateOrientation::Horizontal;
    in_cfg.engine.prompt_associate_phrase = true;
    in_cfg.engine.associate_page_key = zzhuyin::AssociatePageKey::Tab;
    in_cfg.engine.output_simplified = true;
    in_cfg.engine.enable_punctuation_input = false;
    in_cfg.engine.enable_warning_beep = false;
    in_cfg.engine.left_shift_toggle_mode = false;
    in_cfg.engine.right_shift_toggle_mode = true;
    in_cfg.engine.ignore_capslock = true;
    in_cfg.engine.charset_filter.output_big5_only = true;
    in_cfg.engine.charset_filter.include_ext_a = true;
    in_cfg.engine.charset_filter.include_ext_b = true;
    in_cfg.engine.charset_filter.allow_cns = true;
    in_cfg.engine.charset_filter.include_hkscs = true;
    in_cfg.ui.font_size_pt = 18;
    in_cfg.ui.font_family = "Microsoft JhengHei";
    in_cfg.ui.light_bg_rgb = 0xFFF8E7u;
    in_cfg.ui.light_text_rgb = 0x112233u;
    in_cfg.ui.dark_bg_rgb = 0x101820u;
    in_cfg.ui.dark_text_rgb = 0xFFEEDDu;
    in_cfg.ui.appearance_style = zzhuyin::AppearanceStyle::YahooKeyKey;
    in_cfg.ui.custom_bg_rgb = 0x224466u;
    in_cfg.ui.theme_mode = zzhuyin::ThemeMode::Dark;
    in_cfg.ui.dark_theme = true;

    const std::string yaml = zzhuyin::ConfigSerializer::ToYaml(in_cfg);
    zzhuyin::PersistedConfig parsed{};
    EXPECT_TRUE(zzhuyin::ConfigSerializer::FromYaml(yaml, parsed));

    EXPECT_EQ(parsed.engine.layout, in_cfg.engine.layout);
    EXPECT_EQ(parsed.engine.default_native_mode, in_cfg.engine.default_native_mode);
    EXPECT_EQ(parsed.engine.orientation, in_cfg.engine.orientation);
    EXPECT_EQ(parsed.engine.prompt_associate_phrase, in_cfg.engine.prompt_associate_phrase);
    EXPECT_EQ(parsed.engine.associate_page_key, in_cfg.engine.associate_page_key);
    EXPECT_EQ(parsed.engine.output_simplified, in_cfg.engine.output_simplified);
    EXPECT_EQ(parsed.engine.enable_punctuation_input, in_cfg.engine.enable_punctuation_input);
    EXPECT_EQ(parsed.engine.enable_warning_beep, in_cfg.engine.enable_warning_beep);
    EXPECT_EQ(parsed.engine.left_shift_toggle_mode, in_cfg.engine.left_shift_toggle_mode);
    EXPECT_EQ(parsed.engine.right_shift_toggle_mode, in_cfg.engine.right_shift_toggle_mode);
    EXPECT_EQ(parsed.engine.ignore_capslock, in_cfg.engine.ignore_capslock);
    EXPECT_EQ(parsed.engine.charset_filter.output_big5_only, in_cfg.engine.charset_filter.output_big5_only);
    EXPECT_EQ(parsed.engine.charset_filter.include_ext_a, in_cfg.engine.charset_filter.include_ext_a);
    EXPECT_EQ(parsed.engine.charset_filter.include_ext_b, in_cfg.engine.charset_filter.include_ext_b);
    EXPECT_EQ(parsed.engine.charset_filter.allow_cns, in_cfg.engine.charset_filter.allow_cns);
    EXPECT_EQ(parsed.engine.charset_filter.include_hkscs, in_cfg.engine.charset_filter.include_hkscs);
    EXPECT_EQ(parsed.ui.font_size_pt, 18);
    EXPECT_EQ(parsed.ui.font_family, "Microsoft JhengHei");
    EXPECT_EQ(parsed.ui.light_bg_rgb, 0xFFF8E7u);
    EXPECT_EQ(parsed.ui.light_text_rgb, 0x112233u);
    EXPECT_EQ(parsed.ui.dark_bg_rgb, 0x101820u);
    EXPECT_EQ(parsed.ui.dark_text_rgb, 0xFFEEDDu);
    EXPECT_EQ(parsed.ui.appearance_style, zzhuyin::AppearanceStyle::YahooKeyKey);
    EXPECT_EQ(parsed.ui.custom_bg_rgb, 0x224466u);
    EXPECT_EQ(parsed.ui.dark_theme, true);

    parsed.ui.ResetCandidateAppearance();
    EXPECT_EQ(parsed.ui.font_family, "");
    EXPECT_EQ(parsed.ui.light_bg_rgb, zzhuyin::UiConfig::kDefaultLightBgRgb);
    EXPECT_EQ(parsed.ui.light_text_rgb, zzhuyin::UiConfig::kDefaultLightTextRgb);
    EXPECT_EQ(parsed.ui.dark_bg_rgb, zzhuyin::UiConfig::kDefaultDarkBgRgb);
    EXPECT_EQ(parsed.ui.dark_text_rgb, zzhuyin::UiConfig::kDefaultDarkTextRgb);
    EXPECT_EQ(parsed.ui.custom_bg_rgb, zzhuyin::UiConfig::kDefaultCustomBgRgb);
}

TEST(AppearanceStyleColorResolution) {
    zzhuyin::UiConfig ui{};

    // 1. ZZhuyin (default)
    ui.appearance_style = zzhuyin::AppearanceStyle::ZZhuyin;
    auto light_zz = zzhuyin::ResolveCandidateColors(ui, false);
    EXPECT_EQ(light_zz.bg_rgb, zzhuyin::UiConfig::kDefaultLightBgRgb);
    EXPECT_FALSE(light_zz.is_dark);
    auto dark_zz = zzhuyin::ResolveCandidateColors(ui, true);
    EXPECT_EQ(dark_zz.bg_rgb, zzhuyin::UiConfig::kDefaultDarkBgRgb);
    EXPECT_TRUE(dark_zz.is_dark);

    // 2. Windows (classic Windows IME style, ignores dark flag, green text for associate)
    ui.appearance_style = zzhuyin::AppearanceStyle::Windows;
    auto win_c = zzhuyin::ResolveCandidateColors(ui, true, false);
    EXPECT_EQ(win_c.bg_rgb, 0xD4D0C8u);
    EXPECT_EQ(win_c.text_rgb, 0x000000u);
    EXPECT_EQ(win_c.sel_bg_rgb, 0x0A246Au);
    EXPECT_FALSE(win_c.is_dark);
    auto win_assoc = zzhuyin::ResolveCandidateColors(ui, false, true);
    EXPECT_EQ(win_assoc.bg_rgb, 0xD4D0C8u);
    EXPECT_EQ(win_assoc.text_rgb, 0x008000u);
    EXPECT_FALSE(win_assoc.is_dark);

    // 3. Yahoo Key Key (light & dark)
    ui.appearance_style = zzhuyin::AppearanceStyle::YahooKeyKey;
    auto yh_light = zzhuyin::ResolveCandidateColors(ui, false);
    EXPECT_EQ(yh_light.bg_rgb, 0xE6E6E6u);
    EXPECT_EQ(yh_light.sel_bg_rgb, 0x800080u);
    EXPECT_FALSE(yh_light.is_dark);
    auto yh_dark = zzhuyin::ResolveCandidateColors(ui, true);
    EXPECT_EQ(yh_dark.bg_rgb, 0x000000u);
    EXPECT_EQ(yh_dark.text_rgb, 0xFFFFFFu);
    EXPECT_EQ(yh_dark.sel_bg_rgb, 0x800080u);
    EXPECT_TRUE(yh_dark.is_dark);

    // 4. Custom background, text, and selection colors
    ui.appearance_style = zzhuyin::AppearanceStyle::Custom;
    ui.custom_bg_rgb = 0x102030u;
    ui.custom_text_rgb = 0xE0E0E0u;
    ui.custom_sel_bg_rgb = 0xFF8800u;
    auto custom_dark = zzhuyin::ResolveCandidateColors(ui, false);
    EXPECT_EQ(custom_dark.bg_rgb, 0x102030u);
    EXPECT_EQ(custom_dark.text_rgb, 0xE0E0E0u);
    EXPECT_EQ(custom_dark.sel_bg_rgb, 0xFF8800u);
    EXPECT_TRUE(custom_dark.is_dark);
}

TEST(ConfigYamlBomCommentsAndClamp) {
    const std::string yaml =
        "\xEF\xBB\xBF# comment\r\n"
        "keyboard_layout: \"gin_yieh\" # inline comment\r\n"
        "font_size_pt: 99\r\n"
        "dark_theme: yes\r\n";

    zzhuyin::PersistedConfig parsed{};
    EXPECT_TRUE(zzhuyin::ConfigSerializer::FromYaml(yaml, parsed));
    EXPECT_EQ(parsed.engine.layout, zzhuyin::KeyboardLayout::GinYieh);
    EXPECT_EQ(parsed.ui.font_size_pt, zzhuyin::UiConfig::kMaxFontSizePt);
    EXPECT_TRUE(parsed.ui.dark_theme);

    zzhuyin::PersistedConfig bad{};
    EXPECT_FALSE(zzhuyin::ConfigSerializer::FromYaml("unknown_key: true\n", bad));
}

TEST(ConfigYamlFileExportImport) {
    const auto temp_path =
        std::filesystem::temp_directory_path() / "zzhuyin_test_config_roundtrip.yaml";

    zzhuyin::PersistedConfig in_cfg{};
    in_cfg.engine.layout = zzhuyin::KeyboardLayout::Ibm;
    in_cfg.engine.ignore_capslock = true;
    in_cfg.ui.font_size_pt = 15;
    in_cfg.ui.dark_theme = true;

    EXPECT_TRUE(zzhuyin::ConfigSerializer::ExportYamlFile(in_cfg, temp_path));

    zzhuyin::PersistedConfig out_cfg{};
    EXPECT_TRUE(zzhuyin::ConfigSerializer::ImportYamlFile(temp_path, out_cfg));
    EXPECT_EQ(out_cfg.engine.layout, zzhuyin::KeyboardLayout::Ibm);
    EXPECT_TRUE(out_cfg.engine.ignore_capslock);
    EXPECT_EQ(out_cfg.ui.font_size_pt, 15);
    EXPECT_TRUE(out_cfg.ui.dark_theme);

    std::error_code ec;
    std::filesystem::remove(temp_path, ec);
}
