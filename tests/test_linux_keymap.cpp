#include "core/dictionary.h"
#include "core/engine.h"
#include "linux/LinuxKeyMap.h"
#include "test_runner.h"

#include <vector>

namespace {

class StubLinuxDict final : public zzhuyin::IDictionary {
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

    std::vector<std::u16string> LookupAssociate(char16_t ch) const override {
        if (ch == u'住') {
            return {u"宅", u"所", u"戶"};
        }
        return {};
    }
};

} // namespace

TEST(LinuxKeyMapCoreMappings) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    EXPECT_EQ(MapXkbKeyvalToVk('a'), static_cast<uint16_t>('A'));
    EXPECT_EQ(MapXkbKeyvalToVk('A'), static_cast<uint16_t>('A'));
    EXPECT_EQ(MapXkbKeyvalToVk('5'), static_cast<uint16_t>('5'));
    EXPECT_EQ(MapXkbKeyvalToVk('!'), static_cast<uint16_t>('1'));
    EXPECT_EQ(MapXkbKeyvalToVk('('), static_cast<uint16_t>('9'));
    EXPECT_EQ(MapXkbKeyvalToVk(')'), static_cast<uint16_t>('0'));
    EXPECT_EQ(MapXkbKeyvalToVk(','), vk::kOemComma);
    EXPECT_EQ(MapXkbKeyvalToVk('<'), vk::kOemComma);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kBackSpace), vk::kBackspace);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kDelete), vk::kDelete);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kPageUp), vk::kPageUp);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kPageDown), vk::kPageDown);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kKpEnter), vk::kReturn);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kKp0), vk::kNumpad0);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kKp9), vk::kNumpad9);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kKpAdd), vk::kAdd);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kKpDivide), vk::kDivide);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kShiftL), vk::kLShift);
    EXPECT_EQ(MapXkbKeyvalToVk(xkb::kShiftR), vk::kRShift);
}

TEST(LinuxKeyMapSystemBypassAndModifiers) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    // Super+Space must be bypassed as a desktop shortcut
    LinuxKeyInput super_space{' ', 65, ibus_mod::kMod4Mask, 100};
    EXPECT_TRUE(IsSystemShortcutEvent(super_space));
    EXPECT_FALSE(TranslateLinuxKeyInput(super_space).has_value());

    LinuxKeyInput super_mask_c{'c', 54, ibus_mod::kSuperMask, 110};
    EXPECT_TRUE(IsSystemShortcutEvent(super_mask_c));
    EXPECT_FALSE(TranslateLinuxKeyInput(super_mask_c).has_value());

    LinuxKeyInput super_key{xkb::kSuperL, 133, 0, 120};
    EXPECT_TRUE(IsSystemShortcutEvent(super_key));
    EXPECT_FALSE(TranslateLinuxKeyInput(super_key).has_value());

    // NumLock (Mod2) must NOT be treated as Alt/Super or pollute modifiers
    LinuxKeyInput numlock_kp5{xkb::kKp5, 84, ibus_mod::kMod2Mask, 130};
    EXPECT_FALSE(IsSystemShortcutEvent(numlock_kp5));
    auto kp5_ev = TranslateLinuxKeyInput(numlock_kp5);
    EXPECT_TRUE(kp5_ev.has_value());
    EXPECT_EQ(kp5_ev->vk_code, vk::kNumpad0 + 5);
    EXPECT_EQ(kp5_ev->unicode_char, u'5');
    EXPECT_EQ(kp5_ev->modifiers, 0);
    EXPECT_FALSE(kp5_ev->is_key_up);
}

TEST(LinuxKeyMapEngineIntegration) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    StubLinuxDict dict;
    EngineConfig cfg{};
    cfg.prompt_associate_phrase = true;
    ZhuyinEngine engine(dict, cfg);

    // Compose ㄓㄨˋ via XKB keysyms: '5', 'j', '4'
    auto k1 = TranslateLinuxKeyInput(LinuxKeyInput{'5', 0, 0, 100});
    auto k2 = TranslateLinuxKeyInput(LinuxKeyInput{'j', 0, 0, 140});
    auto k3 = TranslateLinuxKeyInput(LinuxKeyInput{'4', 0, 0, 180});
    EXPECT_TRUE(k1.has_value() && k2.has_value() && k3.has_value());

    EXPECT_EQ(engine.ProcessKey(*k1).composition, u"ㄓ");
    EXPECT_EQ(engine.ProcessKey(*k2).composition, u"ㄓㄨ");
    auto out = engine.ProcessKey(*k3);
    EXPECT_EQ(out.commit_text, u"住");
    EXPECT_TRUE(out.candidates.active);
    EXPECT_TRUE(out.candidates.is_associate);
    EXPECT_FALSE(out.candidates.has_selection);

    // Shift+1 in IBus arrives as keyval '!' with kShiftMask -> selects 1st associate phrase "宅"
    auto shift_1 = TranslateLinuxKeyInput(LinuxKeyInput{'!', 10, ibus_mod::kShiftMask, 220});
    EXPECT_TRUE(shift_1.has_value());
    auto assoc_out = engine.ProcessKey(*shift_1);
    EXPECT_TRUE(assoc_out.handled);
    EXPECT_EQ(assoc_out.commit_text, u"宅");

    // Left Shift short press (press + release < 401ms) toggles to English mode
    auto s_down = TranslateLinuxKeyInput(LinuxKeyInput{xkb::kShiftL, 50, 0, 300});
    auto s_up = TranslateLinuxKeyInput(
        LinuxKeyInput{xkb::kShiftL, 50, ibus_mod::kShiftMask | ibus_mod::kReleaseMask, 450});
    EXPECT_TRUE(s_down.has_value() && s_up.has_value());
    EXPECT_FALSE(engine.ProcessKey(*s_down).handled);
    auto toggle_out = engine.ProcessKey(*s_up);
    EXPECT_TRUE(toggle_out.handled);
    EXPECT_TRUE(toggle_out.mode_changed);
    EXPECT_FALSE(engine.IsNativeMode());

    // CapsLock + Shift behavior with ignore_capslock = false vs true
    engine.SetNativeMode(true);
    auto caps_a = TranslateLinuxKeyInput(LinuxKeyInput{'A', 38, ibus_mod::kLockMask, 500});
    EXPECT_TRUE(caps_a.has_value());
    EXPECT_FALSE(engine.ProcessKey(*caps_a).handled);

    cfg.ignore_capslock = true;
    engine.SetConfig(cfg);
    auto caps_a_ignored = TranslateLinuxKeyInput(LinuxKeyInput{'A', 38, ibus_mod::kLockMask, 540});
    EXPECT_TRUE(caps_a_ignored.has_value());
    EXPECT_EQ(engine.ProcessKey(*caps_a_ignored).composition, u"ㄇ");

    engine.Reset();

    // Ctrl+Alt+, toggles symbol keyboard
    auto sym_toggle = TranslateLinuxKeyInput(
        LinuxKeyInput{',', 59, ibus_mod::kControlMask | ibus_mod::kMod1Mask, 600});
    EXPECT_TRUE(sym_toggle.has_value());
    auto sym_out = engine.ProcessKey(*sym_toggle);
    EXPECT_TRUE(sym_out.handled);
    EXPECT_TRUE(sym_out.symbol_keyboard_active);

    // Numpad stays half-width pass-through
    engine.SetSymbolKeyboardActive(false);
    auto kp_plus = TranslateLinuxKeyInput(LinuxKeyInput{xkb::kKpAdd, 86, ibus_mod::kMod2Mask, 650});
    EXPECT_TRUE(kp_plus.has_value());
    EXPECT_FALSE(engine.ProcessKey(*kp_plus).handled);
}
