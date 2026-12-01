#include "linux/LinuxConfigStore.h"
#include "linux/LinuxPaths.h"
#include "test_runner.h"

#include <filesystem>
#include <fstream>

namespace {

std::filesystem::path MakeTempRoot(const char* suffix) {
    auto root = std::filesystem::temp_directory_path() / suffix;
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    return root;
}

void TouchEmptyFile(const std::filesystem::path& p) {
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    std::ofstream out(p, std::ios::binary);
    out << "stub";
}

} // namespace

TEST(LinuxPathsResolutionAndDictionaryPriority) {
    using namespace zzhuyin::linux_ibus;

    const auto root = MakeTempRoot("zzhuyin_test_linux_paths");

    // Fallback to HOME when XDG vars are empty
    LinuxEnv home_env{};
    home_env.home = (root / "home_user").string();
    home_env.system_data_dir = (root / "sys_share").string();
    EXPECT_EQ(ResolveConfigDir(home_env), std::filesystem::path(home_env.home) / ".config" / "zzhuyin");
    EXPECT_EQ(ResolveConfigFilePath(home_env),
              std::filesystem::path(home_env.home) / ".config" / "zzhuyin" / "config.yaml");
    EXPECT_EQ(ResolveUserDataDir(home_env),
              std::filesystem::path(home_env.home) / ".local" / "share" / "zzhuyin");
    EXPECT_EQ(ResolveSystemDataDir(home_env), std::filesystem::path(home_env.system_data_dir) / "zzhuyin");

    // Explicit XDG overrides HOME
    LinuxEnv xdg_env = home_env;
    xdg_env.xdg_config_home = (root / "xdg_cfg").string();
    xdg_env.xdg_data_home = (root / "xdg_data").string();
    xdg_env.xdg_runtime_dir = (root / "xdg_run").string();
    EXPECT_EQ(ResolveConfigDir(xdg_env), std::filesystem::path(xdg_env.xdg_config_home) / "zzhuyin");
    EXPECT_EQ(ResolveUserDataDir(xdg_env), std::filesystem::path(xdg_env.xdg_data_home) / "zzhuyin");
    EXPECT_EQ(ResolveRuntimeSocketPath(xdg_env),
              std::filesystem::path(xdg_env.xdg_runtime_dir) / "zzhuyin-ibus.sock");

    // 0) No dictionaries exist
    EXPECT_FALSE(ResolveDictionary(xdg_env).found);

    // 1) System zdict only
    const auto sys_zdict = ResolveSystemDataDir(xdg_env) / "zzhuyin.zdict";
    TouchEmptyFile(sys_zdict);
    auto r1 = ResolveDictionary(xdg_env);
    EXPECT_TRUE(r1.found);
    EXPECT_FALSE(r1.is_imechlex);
    EXPECT_EQ(r1.main_path, sys_zdict);

    // 2) User zdict overrides system zdict
    const auto user_zdict = ResolveUserDataDir(xdg_env) / "zzhuyin.zdict";
    TouchEmptyFile(user_zdict);
    auto r2 = ResolveDictionary(xdg_env);
    EXPECT_TRUE(r2.found);
    EXPECT_FALSE(r2.is_imechlex);
    EXPECT_EQ(r2.main_path, user_zdict);

    // 3) User IMTCPH.IMD overrides user zdict and resolves tbl companions
    const auto user_imd = ResolveUserDataDir(xdg_env) / "IMTCPH.IMD";
    const auto user_ptr = ResolveUserDataDir(xdg_env) / "lcptr.tbl";
    const auto user_phrase = ResolveUserDataDir(xdg_env) / "lcphrase.tbl";
    TouchEmptyFile(user_imd);
    TouchEmptyFile(user_ptr);
    TouchEmptyFile(user_phrase);
    auto r3 = ResolveDictionary(xdg_env);
    EXPECT_TRUE(r3.found);
    EXPECT_TRUE(r3.is_imechlex);
    EXPECT_EQ(r3.main_path, user_imd);
    EXPECT_EQ(r3.lcptr_path, user_ptr);
    EXPECT_EQ(r3.lcphrase_path, user_phrase);

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}

TEST(LinuxConfigStoreAtomicSaveAndLoad) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    const auto root = MakeTempRoot("zzhuyin_test_linux_cfg");
    const auto cfg_path = root / "nested" / "zzhuyin" / "config.yaml";

    // Missing file returns default PersistedConfig
    const PersistedConfig missing = LoadConfig(cfg_path);
    EXPECT_EQ(missing.engine.layout, KeyboardLayout::Standard);
    EXPECT_TRUE(missing.engine.left_shift_toggle_mode);

    PersistedConfig in_cfg{};
    in_cfg.engine.layout = KeyboardLayout::Ibm;
    in_cfg.engine.output_simplified = true;
    in_cfg.engine.ignore_capslock = true;
    in_cfg.engine.prompt_associate_phrase = true;
    in_cfg.engine.charset_filter.include_ext_b = true;
    in_cfg.ui.font_size_pt = 16;
    in_cfg.ui.theme_mode = ThemeMode::Dark;
    in_cfg.ui.dark_theme = true;

    EXPECT_TRUE(SaveConfigAtomic(in_cfg, cfg_path));
    EXPECT_TRUE(std::filesystem::is_regular_file(cfg_path));

    // Overwrite existing config cleanly
    in_cfg.engine.layout = KeyboardLayout::GinYieh;
    EXPECT_TRUE(SaveConfigAtomic(in_cfg, cfg_path));

    const PersistedConfig loaded = LoadConfig(cfg_path);
    EXPECT_EQ(loaded.engine.layout, KeyboardLayout::GinYieh);
    EXPECT_TRUE(loaded.engine.output_simplified);
    EXPECT_TRUE(loaded.engine.ignore_capslock);
    EXPECT_TRUE(loaded.engine.prompt_associate_phrase);
    EXPECT_TRUE(loaded.engine.charset_filter.include_ext_b);
    EXPECT_EQ(loaded.ui.font_size_pt, 16);
    EXPECT_EQ(loaded.ui.theme_mode, ThemeMode::Dark);
    EXPECT_TRUE(loaded.ui.dark_theme);

    // Ensure no stray .tmp files remain
    size_t file_count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(cfg_path.parent_path())) {
        (void)entry;
        ++file_count;
    }
    EXPECT_EQ(file_count, static_cast<size_t>(1));

    // Empty path safely fails
    EXPECT_FALSE(SaveConfigAtomic(in_cfg, {}));

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}
