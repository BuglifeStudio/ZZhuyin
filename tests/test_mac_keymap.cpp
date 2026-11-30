#include "core/dictionary.h"
#include "core/engine.h"
#include "macos/MacKeyMap.h"
#include "test_runner.h"

#include <vector>

namespace {

class StubMacDict final : public zzhuyin::IDictionary {
public:
    std::vector<std::u16string> LookupReading(
        uint16_t reading_code, const zzhuyin::CharsetFilterConfig&) const override {
        // ㄓㄨˋ (15, 2, 0, 4) -> 住
        if (reading_code == zzhuyin::EncodeReading(15, 2, 0, 4)) {
            return {u"住"};
        }
        // ㄇㄚ (3, 0, 1, 1) -> 媽
        if (reading_code == zzhuyin::EncodeReading(3, 0, 1, 1)) {
            return {u"媽"};
        }
        return {};
    }

    std::vector<std::u16string> LookupAssociate(char16_t) const override {
        return {};
    }
};

} // namespace

TEST(MacKeyMapCoreMappings) {
    using namespace zzhuyin;
    using namespace zzhuyin::macos;

    EXPECT_EQ(MapMacKeyCodeToVk(kvk::kAnsiA), static_cast<uint16_t>('A'));
    EXPECT_EQ(MapMacKeyCodeToVk(kvk::kAnsi5), static_cast<uint16_t>('5'));
    EXPECT_EQ(MapMacKeyCodeToVk(kvk::kDelete), vk::kBackspace);
    EXPECT_EQ(MapMacKeyCodeToVk(kvk::kForwardDelete), vk::kDelete);
    EXPECT_EQ(MapMacKeyCodeToVk(kvk::kKeypadEnter), vk::kReturn);
    EXPECT_EQ(MapMacKeyCodeToVk(kvk::kKeypad0), vk::kNumpad0);
    EXPECT_EQ(MapMacKeyCodeToVk(kvk::kKeypadDivide), vk::kDivide);
    EXPECT_EQ(MapMacKeyCodeToVk(kvk::kShift), vk::kLShift);
    EXPECT_EQ(MapMacKeyCodeToVk(kvk::kRightShift), vk::kRShift);
    EXPECT_EQ(MapMacKeyCodeToVk(kvk::kAnsiComma), vk::kOemComma);
}

TEST(MacKeyMapCommandBypassAndFlagsChanged) {
    using namespace zzhuyin;
    using namespace zzhuyin::macos;

    // Command+C must be bypassed immediately
    MacKeyInput cmd_c{};
    cmd_c.mac_keycode = kvk::kAnsiC;
    cmd_c.modifiers = mac_mod::kCommand;
    cmd_c.unicode_char = u'c';
    EXPECT_FALSE(TranslateMacKeyInput(cmd_c).has_value());

    // Left Shift flagsChanged KeyDown -> is_key_up = false
    MacKeyInput lshift_down{};
    lshift_down.mac_keycode = kvk::kShift;
    lshift_down.modifiers = mac_mod::kShift;
    lshift_down.is_flags_changed = true;
    lshift_down.timestamp_ms = 1000;
    auto ev_down = TranslateMacKeyInput(lshift_down);
    EXPECT_TRUE(ev_down.has_value());
    EXPECT_EQ(ev_down->vk_code, vk::kLShift);
    EXPECT_FALSE(ev_down->is_key_up);

    // Left Shift flagsChanged KeyUp -> is_key_up = true
    MacKeyInput lshift_up{};
    lshift_up.mac_keycode = kvk::kShift;
    lshift_up.modifiers = 0;
    lshift_up.is_flags_changed = true;
    lshift_up.timestamp_ms = 1150;
    auto ev_up = TranslateMacKeyInput(lshift_up);
    EXPECT_TRUE(ev_up.has_value());
    EXPECT_EQ(ev_up->vk_code, vk::kLShift);
    EXPECT_TRUE(ev_up->is_key_up);
}

TEST(MacKeyMapEngineIntegration) {
    using namespace zzhuyin;
    using namespace zzhuyin::macos;

    StubMacDict dict;
    ZhuyinEngine engine(dict);

    // Compose ㄓㄨˋ via macOS Standard keys: '5' (kAnsi5), 'j' (kAnsiJ), '4' (kAnsi4)
    auto k1 = TranslateMacKeyInput(MacKeyInput{kvk::kAnsi5, 0, u'5', false, false, 100});
    auto k2 = TranslateMacKeyInput(MacKeyInput{kvk::kAnsiJ, 0, u'j', false, false, 150});
    auto k3 = TranslateMacKeyInput(MacKeyInput{kvk::kAnsi4, 0, u'4', false, false, 200});
    EXPECT_TRUE(k1.has_value() && k2.has_value() && k3.has_value());

    EXPECT_EQ(engine.ProcessKey(*k1).composition, u"ㄓ");
    EXPECT_EQ(engine.ProcessKey(*k2).composition, u"ㄓㄨ");
    auto out = engine.ProcessKey(*k3);
    EXPECT_EQ(out.commit_text, u"住");

    // Left Shift short press toggles to English mode
    auto s_down = TranslateMacKeyInput(MacKeyInput{kvk::kShift, mac_mod::kShift, 0, true, false, 300});
    auto s_up   = TranslateMacKeyInput(MacKeyInput{kvk::kShift, 0, 0, true, true, 450});
    EXPECT_FALSE(engine.ProcessKey(*s_down).handled);
    auto toggle_out = engine.ProcessKey(*s_up);
    EXPECT_TRUE(toggle_out.handled);
    EXPECT_TRUE(toggle_out.mode_changed);
    EXPECT_FALSE(engine.IsNativeMode());

    // CapsLock + Shift inversion matches Windows behavior for ㄇㄚ ('a' + '8' + Space)
    engine.SetNativeMode(true);
    auto caps_a = TranslateMacKeyInput(
        MacKeyInput{kvk::kAnsiA, mac_mod::kCapsLock, u'A', false, false, 500});
    EXPECT_TRUE(caps_a.has_value());
    EXPECT_EQ(caps_a->unicode_char, u'A');
    EXPECT_FALSE(engine.ProcessKey(*caps_a).handled);

    auto caps_shift_a = TranslateMacKeyInput(
        MacKeyInput{kvk::kAnsiA, mac_mod::kCapsLock | mac_mod::kShift, u'A', false, false, 550});
    EXPECT_TRUE(caps_shift_a.has_value());
    EXPECT_EQ(caps_shift_a->unicode_char, u'a');
    EXPECT_EQ(engine.ProcessKey(*caps_shift_a).composition, u"ㄇ");
}
