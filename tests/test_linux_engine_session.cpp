#include "linux/LinuxEngineSession.h"
#include "linux/LinuxUtf8.h"
#include "test_runner.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

class StubSessionDict final : public zzhuyin::IDictionary {
public:
    std::vector<std::u16string> LookupReading(
        uint16_t reading_code, const zzhuyin::CharsetFilterConfig&) const override {
        // ㄓㄨˋ (15, 2, 0, 4) -> 12 homophones (2 pages: 9 + 3)
        if (reading_code == zzhuyin::EncodeReading(15, 2, 0, 4)) {
            return {
                u"住", u"注", u"助", u"祝", u"著", u"駐", u"築", u"柱", u"鑄",
                u"蛀", u"貯", u"佇"
            };
        }
        // ㄊㄧˇ (6, 1, 0, 3) -> 體
        if (reading_code == zzhuyin::EncodeReading(6, 1, 0, 3)) {
            return {u"體"};
        }
        // ㄊㄞˊ (6, 0, 5, 2) -> 臺
        if (reading_code == zzhuyin::EncodeReading(6, 0, 5, 2)) {
            return {u"臺", u"台"};
        }
        return {};
    }

    std::vector<std::u16string> LookupAssociate(char16_t ch) const override {
        if (ch == u'住') {
            return {u"宅", u"所"};
        }
        return {};
    }
};

zzhuyin::linux_ibus::LoadedDictionary MakeStubLoadedDict() {
    zzhuyin::linux_ibus::LoadedDictionary d{};
    d.dict = std::make_shared<StubSessionDict>();
    d.loaded = true;
    return d;
}

void AppendU16(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void AppendU32(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

void WriteSyntheticZDictFile(const std::filesystem::path& path) {
    constexpr uint16_t b_bai2 = zzhuyin::ReadingBucket(zzhuyin::EncodeReading(1, 0, 5, 2));

    std::vector<uint32_t> offsets(16385, 0);
    for (uint32_t b = b_bai2 + 1; b <= 16384; ++b) {
        offsets[b] = 1;
    }

    std::vector<uint8_t> buf;
    const char magic[8] = {'Z', 'Z', 'D', 'I', 'C', 'T', '0', '1'};
    buf.insert(buf.end(), magic, magic + 8);
    AppendU32(buf, 1); // version
    AppendU32(buf, 1); // entry_count
    AppendU32(buf, 0); // assoc_lead_count
    AppendU32(buf, 0); // assoc_pool_size
    AppendU32(buf, 0); // flags
    AppendU32(buf, 0); // reserved
    for (uint32_t o : offsets) {
        AppendU32(buf, o);
    }
    AppendU16(buf, static_cast<uint16_t>(u'白'));
    buf.push_back(0x02); // Big5
    buf.push_back(0);

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    ofs.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
}

} // namespace

TEST(LinuxEngineSessionTypingAndPagination) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    PersistedConfig cfg{};
    cfg.engine.prompt_associate_phrase = true;
    cfg.engine.orientation = CandidateOrientation::Horizontal;

    LinuxEngineSession session(MakeStubLoadedDict(), cfg);
    EXPECT_TRUE(session.DictionaryLoaded());

    // Compose ㄓㄨˋ -> '5', 'j', '4'
    auto o1 = session.ProcessKey({'5', 0, 0, 100});
    EXPECT_TRUE(o1.handled);
    EXPECT_EQ(o1.composition, U16ToUtf8(u"ㄓ"));

    auto o2 = session.ProcessKey({'j', 0, 0, 120});
    EXPECT_TRUE(o2.handled);
    EXPECT_EQ(o2.composition, U16ToUtf8(u"ㄓㄨ"));

    auto o3 = session.ProcessKey({'4', 0, 0, 140});
    EXPECT_TRUE(o3.handled);
    EXPECT_TRUE(o3.candidates.active);
    EXPECT_FALSE(o3.candidates.is_associate);
    EXPECT_TRUE(o3.candidates.has_selection);
    EXPECT_EQ(o3.candidates.total_count, static_cast<size_t>(12));
    EXPECT_EQ(o3.candidates.page_items.size(), static_cast<size_t>(9));
    EXPECT_EQ(o3.candidates.auxiliary_text, "1/2");
    EXPECT_EQ(o3.composition, U16ToUtf8(u"住"));

    // CursorDown moves selection to item index 1 ("注") even in Horizontal orientation
    auto cd = session.CursorDown();
    EXPECT_TRUE(cd.handled);
    EXPECT_EQ(cd.candidates.selected_index, static_cast<size_t>(1));
    EXPECT_EQ(cd.composition, U16ToUtf8(u"注"));

    // CursorUp returns to item index 0 ("住")
    auto cu = session.CursorUp();
    EXPECT_TRUE(cu.handled);
    EXPECT_EQ(cu.candidates.selected_index, static_cast<size_t>(0));

    // PageDown moves to page 2 (3 items: 蛀, 貯, 佇)
    auto pd = session.PageDown();
    EXPECT_TRUE(pd.handled);
    EXPECT_EQ(pd.candidates.page_start, static_cast<size_t>(9));
    EXPECT_EQ(pd.candidates.page_items.size(), static_cast<size_t>(3));
    EXPECT_EQ(pd.candidates.auxiliary_text, "2/2");

    // PageUp returns to page 1
    auto pu = session.PageUp();
    EXPECT_TRUE(pu.handled);
    EXPECT_EQ(pu.candidates.page_start, static_cast<size_t>(0));
    EXPECT_EQ(pu.candidates.auxiliary_text, "1/2");

    // Select #1 ("住") -> opens associate phrases ("宅", "所") with has_selection == false
    auto sel = session.SelectCandidateAtPageOffset(0);
    EXPECT_TRUE(sel.handled);
    EXPECT_EQ(sel.commit_text, U16ToUtf8(u"住"));
    EXPECT_TRUE(sel.candidates.active);
    EXPECT_TRUE(sel.candidates.is_associate);
    EXPECT_FALSE(sel.candidates.has_selection);
    EXPECT_EQ(sel.candidates.page_items.size(), static_cast<size_t>(2));
    EXPECT_FALSE(sel.candidates.auxiliary_text.empty());

    // Clicking associate item 1 ("所") commits "所"
    auto assoc_sel = session.SelectCandidateAtPageOffset(1);
    EXPECT_TRUE(assoc_sel.handled);
    EXPECT_EQ(assoc_sel.commit_text, U16ToUtf8(u"所"));
    EXPECT_FALSE(assoc_sel.candidates.active);
}

TEST(LinuxEngineSessionPasswordAndSystemShortcuts) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    LinuxEngineSession session(MakeStubLoadedDict(), PersistedConfig{});

    // Start composing, then enter password field -> resets and passes through keys
    EXPECT_TRUE(session.ProcessKey({'5', 0, 0, 100}).handled);
    session.SetPasswordMode(true);
    EXPECT_TRUE(session.IsPasswordMode());
    EXPECT_FALSE(session.ProcessKey({'j', 0, 0, 120}).handled);

    // Leaving password field restores normal Chinese input
    session.SetPasswordMode(false);
    EXPECT_EQ(session.ProcessKey({'5', 0, 0, 140}).composition, U16ToUtf8(u"ㄓ"));
    session.Reset();

    // Left Shift press interrupted by Super+Space must NOT toggle mode on Shift release
    EXPECT_TRUE(session.IsNativeMode());
    session.ProcessKey({xkb::kShiftL, 50, 0, 200});
    auto super_out = session.ProcessKey({' ', 65, ibus_mod::kMod4Mask, 240});
    EXPECT_FALSE(super_out.handled);
    auto shift_up = session.ProcessKey(
        {xkb::kShiftL, 50, ibus_mod::kShiftMask | ibus_mod::kReleaseMask, 280});
    EXPECT_FALSE(shift_up.handled);
    EXPECT_FALSE(shift_up.mode_changed);
    EXPECT_TRUE(session.IsNativeMode());
}

TEST(LinuxEngineSessionSimplifiedAndSymbolCommit) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    PersistedConfig cfg{};
    cfg.engine.output_simplified = true;

    auto mock_t2s = [](std::string_view utf8) -> std::string {
        std::string s(utf8);
        const std::string trad_ti = U16ToUtf8(u"體");
        const std::string simp_ti = U16ToUtf8(u"体");
        const std::string trad_tai = U16ToUtf8(u"臺");
        const std::string simp_tai = U16ToUtf8(u"台");
        auto replace_all = [](std::string& target, const std::string& from, const std::string& to) {
            size_t pos = 0;
            while ((pos = target.find(from, pos)) != std::string::npos) {
                target.replace(pos, from.size(), to);
                pos += to.size();
            }
        };
        replace_all(s, trad_ti, simp_ti);
        replace_all(s, trad_tai, simp_tai);
        return s;
    };

    LinuxEngineSession session(MakeStubLoadedDict(), cfg, mock_t2s);

    // Compose ㄊㄧˇ ('w', 'u', '3') -> single candidate 體 -> simplified commit 体
    session.ProcessKey({'w', 0, 0, 100});
    session.ProcessKey({'u', 0, 0, 120});
    auto out_ti = session.ProcessKey({'3', 0, 0, 140});
    EXPECT_EQ(out_ti.commit_text, U16ToUtf8(u"体"));

    // Compose ㄊㄞˊ ('w', '9', '6') -> candidates 臺/台 -> preview & item[0] become 台
    session.ProcessKey({'w', 0, 0, 200});
    session.ProcessKey({'9', 0, 0, 220});
    auto out_tai = session.ProcessKey({'6', 0, 0, 240});
    EXPECT_TRUE(out_tai.candidates.active);
    EXPECT_EQ(out_tai.composition, U16ToUtf8(u"台"));
    EXPECT_EQ(out_tai.candidates.page_items[0], U16ToUtf8(u"台"));
    session.Reset();

    // Symbol keyboard toggle and direct CommitSymbolUtf8
    auto sym_on = session.ProcessKey({',', 59, ibus_mod::kControlMask | ibus_mod::kMod1Mask, 300});
    EXPECT_TRUE(sym_on.symbol_keyboard_active);
    EXPECT_FALSE(sym_on.candidates.auxiliary_text.empty());

    const std::string comma_u8 = U16ToUtf8(u"，");
    auto sym_commit = session.CommitSymbolUtf8(comma_u8);
    EXPECT_TRUE(sym_commit.handled);
    EXPECT_FALSE(sym_commit.symbol_keyboard_active);
    EXPECT_EQ(sym_commit.commit_text, comma_u8);

    // ApplyConfig turns off simplified output dynamically
    cfg.engine.output_simplified = false;
    session.ApplyConfig(cfg);
    EXPECT_FALSE(session.Config().engine.output_simplified);
    session.ProcessKey({'w', 0, 0, 400});
    session.ProcessKey({'u', 0, 0, 420});
    auto out_trad = session.ProcessKey({'3', 0, 0, 440});
    EXPECT_EQ(out_trad.commit_text, U16ToUtf8(u"體"));
}

TEST(LinuxEngineSessionSyntheticZDictLoading) {
    using namespace zzhuyin::linux_ibus;

    const auto root = std::filesystem::temp_directory_path() / "zzhuyin_test_linux_session_zdict";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);

    LinuxEnv env{};
    env.xdg_data_home = (root / "data").string();
    env.system_data_dir = (root / "sys").string();

    // Missing dictionary gracefully falls back without crashing
    LoadedDictionary empty_loaded = LoadDictionaryFromEnv(env);
    EXPECT_FALSE(empty_loaded.loaded);
    LinuxEngineSession empty_session(empty_loaded);
    EXPECT_FALSE(empty_session.DictionaryLoaded());

    // Write synthetic ZDict with 白 (ㄅㄞˊ -> '1', '9', '6') and load via env
    const auto zdict_path = ResolveUserDataDir(env) / "zzhuyin.zdict";
    WriteSyntheticZDictFile(zdict_path);

    LoadedDictionary loaded = LoadDictionaryFromEnv(env);
    EXPECT_TRUE(loaded.loaded);
    EXPECT_FALSE(loaded.is_imechlex);
    EXPECT_EQ(loaded.main_path, zdict_path);

    LinuxEngineSession session(loaded);
    EXPECT_TRUE(session.DictionaryLoaded());
    session.ProcessKey({'1', 0, 0, 100});
    session.ProcessKey({'9', 0, 0, 120});
    auto out = session.ProcessKey({'6', 0, 0, 140});
    EXPECT_EQ(out.commit_text, U16ToUtf8(u"白"));

    std::filesystem::remove_all(root, ec);
}
