#include "test_runner.h"

#include "core/engine.h"
#include "core/imechlex_dict.h"

#include <filesystem>

namespace {

const zzhuyin::ImechlexDictionary& TestDict() {
    static zzhuyin::ImechlexDictionary dict;
    static bool loaded = false;
    if (!loaded) {
        auto root = std::filesystem::path(ZZHUYIN_SOURCE_DIR) / "targets";
        dict.LoadImechlex(root / "DICTS/IMTCPH.IMD");
        dict.LoadAssociateTables(root / "lcptr.tbl", root / "lcphrase.tbl");
        loaded = true;
    }
    return dict;
}

zzhuyin::KeyEvent MakeCharKey(char ch, uint16_t vk_override = 0, uint16_t mods = 0, uint64_t ts = 0) {
    zzhuyin::KeyEvent ev;
    ev.unicode_char = static_cast<char16_t>(ch);
    ev.modifiers = mods;
    ev.timestamp_ms = ts;
    if (vk_override != 0) {
        ev.vk_code = vk_override;
    } else if (ch >= 'a' && ch <= 'z') {
        ev.vk_code = static_cast<uint16_t>(ch - 'a' + 'A');
    } else if (ch >= 'A' && ch <= 'Z') {
        ev.vk_code = static_cast<uint16_t>(ch);
    } else if (ch >= '0' && ch <= '9') {
        ev.vk_code = static_cast<uint16_t>(ch);
    } else if (ch == ' ') {
        ev.vk_code = zzhuyin::vk::kSpace;
    } else if (ch == ',') {
        ev.vk_code = zzhuyin::vk::kOemComma;
    } else if (ch == '.') {
        ev.vk_code = zzhuyin::vk::kOemPeriod;
    } else if (ch == ';') {
        ev.vk_code = zzhuyin::vk::kOem1;
    } else if (ch == '/') {
        ev.vk_code = zzhuyin::vk::kOem2;
    } else if (ch == '-') {
        ev.vk_code = zzhuyin::vk::kOemMinus;
    } else if (ch == '=') {
        ev.vk_code = zzhuyin::vk::kOemPlus;
    } else if (ch == '[') {
        ev.vk_code = zzhuyin::vk::kOem4;
    } else if (ch == '\'') {
        ev.vk_code = zzhuyin::vk::kOem7;
    }
    return ev;
}

zzhuyin::KeyEvent MakeVkKey(uint16_t vk_code, uint16_t mods = 0, bool is_up = false, uint64_t ts = 0) {
    zzhuyin::KeyEvent ev;
    ev.vk_code = vk_code;
    ev.modifiers = mods;
    ev.is_key_up = is_up;
    ev.timestamp_ms = ts;
    return ev;
}

} // namespace

TEST(T3_1_InvalidCombinationBeepAndRevertTone) {
    zzhuyin::ZhuyinEngine engine(TestDict());

    // 1 (ㄅ) -> m (ㄩ) -> 4 (ˋ) : invalid syllable ㄅㄩˋ
    auto o1 = engine.ProcessKey(MakeCharKey('1'));
    EXPECT_TRUE(o1.handled);
    EXPECT_EQ(o1.composition, u"ㄅ");

    auto o2 = engine.ProcessKey(MakeCharKey('m'));
    EXPECT_TRUE(o2.handled);
    EXPECT_EQ(o2.composition, u"ㄅㄩ");

    auto o3 = engine.ProcessKey(MakeCharKey('4'));
    EXPECT_TRUE(o3.handled);
    EXPECT_TRUE(o3.beep);
    EXPECT_EQ(o3.composition, u"ㄅㄩ"); // Tone reverted, body kept
    EXPECT_TRUE(o3.commit_text.empty());
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Composing);
}

#define REQUIRE_TEST_DICT()                                                    \
    do {                                                                       \
        if (!TestDict().IsLoaded()) {                                          \
            std::cout << "  [SKIP] IMTCPH.IMD not present\n";                  \
            return;                                                            \
        }                                                                      \
    } while (0)

TEST(T4_1_SingleCandidateAutoCommitNoAssociate) {
    REQUIRE_TEST_DICT();
    zzhuyin::EngineConfig cfg;
    cfg.prompt_associate_phrase = false;
    zzhuyin::ZhuyinEngine engine(TestDict(), cfg);

    // ㄅ(1) ㄞ(9) ˊ(6) -> only 1 candidate: 白
    engine.ProcessKey(MakeCharKey('1'));
    engine.ProcessKey(MakeCharKey('9'));
    auto out = engine.ProcessKey(MakeCharKey('6'));

    EXPECT_TRUE(out.handled);
    EXPECT_EQ(out.commit_text, u"白");
    EXPECT_FALSE(out.candidates.active);
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);
}

TEST(T4_2_SingleCandidateAutoCommitWithAssociate) {
    REQUIRE_TEST_DICT();
    zzhuyin::EngineConfig cfg;
    cfg.prompt_associate_phrase = true;
    zzhuyin::ZhuyinEngine engine(TestDict(), cfg);

    // ㄅ(1) ㄞ(9) ˊ(6) -> auto-commits 白 and opens associate candidates
    engine.ProcessKey(MakeCharKey('1'));
    engine.ProcessKey(MakeCharKey('9'));
    auto out = engine.ProcessKey(MakeCharKey('6'));

    EXPECT_TRUE(out.handled);
    EXPECT_EQ(out.commit_text, u"白");
    EXPECT_TRUE(out.candidates.active);
    EXPECT_TRUE(out.candidates.is_associate);
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::CandidateAssociate);
}

TEST(T5_6_DigitSelectAndEscCancel) {
    REQUIRE_TEST_DICT();
    zzhuyin::ZhuyinEngine engine(TestDict());

    // ㄉ(2) ㄜ(k) ˙(7) -> 的, 得, 地
    engine.ProcessKey(MakeCharKey('2'));
    engine.ProcessKey(MakeCharKey('k'));
    auto o_cand = engine.ProcessKey(MakeCharKey('7'));
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::CandidateHomophone);
    EXPECT_EQ(o_cand.candidates.total_count, 3u);

    // Press '2' -> commit 得
    auto o_sel = engine.ProcessKey(MakeCharKey('2'));
    EXPECT_TRUE(o_sel.handled);
    EXPECT_EQ(o_sel.commit_text, u"得");
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);

    // Trigger again and cancel with Esc
    engine.ProcessKey(MakeCharKey('2'));
    engine.ProcessKey(MakeCharKey('k'));
    engine.ProcessKey(MakeCharKey('7'));
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::CandidateHomophone);

    auto o_esc = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kEscape));
    EXPECT_TRUE(o_esc.handled);
    EXPECT_TRUE(o_esc.commit_text.empty());
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);
}

TEST(T6_1_And_T6_2_AssociatePhraseSelectionVsTyping) {
    REQUIRE_TEST_DICT();
    zzhuyin::EngineConfig cfg;
    cfg.prompt_associate_phrase = true;
    zzhuyin::ZhuyinEngine engine(TestDict(), cfg);

    // ㄅㄞˊ -> 白 + associate phrases (no item auto-selected by default)
    engine.ProcessKey(MakeCharKey('1'));
    engine.ProcessKey(MakeCharKey('9'));
    auto o_assoc = engine.ProcessKey(MakeCharKey('6'));
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::CandidateAssociate);
    EXPECT_FALSE(o_assoc.candidates.has_selection);
    const std::u16string expected_first = o_assoc.candidates.page_items[0];

    // T6-1: Shift+1 selects first associate phrase
    auto o_shift1 = engine.ProcessKey(MakeCharKey('!', '1', zzhuyin::mod::kShift));
    EXPECT_TRUE(o_shift1.handled);
    EXPECT_EQ(o_shift1.commit_text, expected_first);
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);

    // Trigger associate again: pressing Enter without selecting must NOT auto-select #1
    engine.ProcessKey(MakeCharKey('1'));
    engine.ProcessKey(MakeCharKey('9'));
    engine.ProcessKey(MakeCharKey('6'));
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::CandidateAssociate);

    auto o_enter = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kReturn));
    EXPECT_FALSE(o_enter.handled);
    EXPECT_TRUE(o_enter.commit_text.empty());
    EXPECT_FALSE(o_enter.candidates.active);
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);

    // Trigger associate again: Down arrow explicitly selects #1, then Enter commits it
    engine.ProcessKey(MakeCharKey('1'));
    engine.ProcessKey(MakeCharKey('9'));
    engine.ProcessKey(MakeCharKey('6'));
    auto o_down = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kDown));
    EXPECT_TRUE(o_down.handled);
    EXPECT_TRUE(o_down.candidates.has_selection);
    EXPECT_EQ(o_down.candidates.selected_index, 0u);
    auto o_enter_sel = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kReturn));
    EXPECT_TRUE(o_enter_sel.handled);
    EXPECT_EQ(o_enter_sel.commit_text, expected_first);
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);

    // Trigger associate again
    engine.ProcessKey(MakeCharKey('1'));
    engine.ProcessKey(MakeCharKey('9'));
    engine.ProcessKey(MakeCharKey('6'));
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::CandidateAssociate);

    // T6-2: Bare '1' closes associate window and starts composing ㄅ
    auto o_bare1 = engine.ProcessKey(MakeCharKey('1'));
    EXPECT_TRUE(o_bare1.handled);
    EXPECT_TRUE(o_bare1.commit_text.empty());
    EXPECT_EQ(o_bare1.composition, u"ㄅ");
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Composing);
}

TEST(T7_1_BackspaceRemovesHighestSlot) {
    zzhuyin::ZhuyinEngine engine(TestDict());

    // ㄓ(5) ㄨ(j) ㄥ(/)
    engine.ProcessKey(MakeCharKey('5'));
    engine.ProcessKey(MakeCharKey('j'));
    engine.ProcessKey(MakeCharKey('/'));
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Composing);

    auto b1 = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kBackspace));
    EXPECT_EQ(b1.composition, u"ㄓㄨ");
    auto b2 = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kBackspace));
    EXPECT_EQ(b2.composition, u"ㄓ");
    auto b3 = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kBackspace));
    EXPECT_EQ(b3.composition, u"");
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);
}

TEST(T7_2_EnterAutoTone1) {
    REQUIRE_TEST_DICT();
    zzhuyin::ZhuyinEngine engine(TestDict());

    // ㄓ(5) ㄨ(j) ㄥ(/) + Enter -> lookup ㄓㄨㄥ (tone 1), first candidate 中
    engine.ProcessKey(MakeCharKey('5'));
    engine.ProcessKey(MakeCharKey('j'));
    engine.ProcessKey(MakeCharKey('/'));
    auto out = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kReturn));

    EXPECT_TRUE(out.handled);
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::CandidateHomophone);
    EXPECT_TRUE(!out.candidates.page_items.empty());
    EXPECT_EQ(out.candidates.page_items[0], u"中");
}

TEST(T7_3_CapsLockInversion) {
    zzhuyin::ZhuyinEngine engine(TestDict());

    // CapsLock ON, unshifted 'a' -> ToUnicode gives 'A' -> pass through uppercase English
    auto o_upper = engine.ProcessKey(MakeCharKey('A', 'A', zzhuyin::mod::kCapsLock));
    EXPECT_FALSE(o_upper.handled);
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);

    // CapsLock ON + Shift + 'a' -> ToUnicode gives 'a' -> enters Bopomofo ㄇ
    auto o_lower = engine.ProcessKey(
        MakeCharKey('a', 'A', static_cast<uint16_t>(zzhuyin::mod::kCapsLock | zzhuyin::mod::kShift)));
    EXPECT_TRUE(o_lower.handled);
    EXPECT_EQ(o_lower.composition, u"ㄇ");
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Composing);
}

TEST(T7_4_IgnoreCapsLock) {
    zzhuyin::EngineConfig cfg{};
    cfg.ignore_capslock = true;
    zzhuyin::ZhuyinEngine engine(TestDict(), cfg);

    // CapsLock ON, unshifted 'a' (ToUnicode gives 'A') -> ignored, enters Bopomofo ㄇ
    auto o_bopomofo = engine.ProcessKey(MakeCharKey('A', 'A', zzhuyin::mod::kCapsLock));
    EXPECT_TRUE(o_bopomofo.handled);
    EXPECT_EQ(o_bopomofo.composition, u"ㄇ");
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Composing);

    // CapsLock ON + Shift + 'a' (ToUnicode gives 'a') -> clears composing and commits uppercase 'A'
    auto o_shift = engine.ProcessKey(
        MakeCharKey('a', 'A', static_cast<uint16_t>(zzhuyin::mod::kCapsLock | zzhuyin::mod::kShift)));
    EXPECT_TRUE(o_shift.handled);
    EXPECT_EQ(o_shift.commit_text, u"A");
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);

    // English mode is not affected: CapsLock passes through normally
    engine.SetNativeMode(false);
    auto o_eng = engine.ProcessKey(MakeCharKey('A', 'A', zzhuyin::mod::kCapsLock));
    EXPECT_FALSE(o_eng.handled);
}

TEST(T8_1_And_T8_2_LeftShiftShortPress) {
    zzhuyin::ZhuyinEngine engine(TestDict());
    EXPECT_TRUE(engine.IsNativeMode());

    // T8-1: Short press (200 ms < 401 ms) toggles native -> English
    auto down1 = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kLShift, zzhuyin::mod::kShift, false, 1000));
    EXPECT_FALSE(down1.handled);
    auto up1 = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kLShift, 0, true, 1200));
    EXPECT_TRUE(up1.handled);
    EXPECT_TRUE(up1.mode_changed);
    EXPECT_FALSE(engine.IsNativeMode());

    // T8-2a: Long press (500 ms >= 401 ms) does NOT toggle
    engine.ProcessKey(MakeVkKey(zzhuyin::vk::kLShift, zzhuyin::mod::kShift, false, 2000));
    auto up2 = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kLShift, 0, true, 2500));
    EXPECT_FALSE(up2.mode_changed);
    EXPECT_FALSE(engine.IsNativeMode());

    // T8-2b: Shift + A (interrupted) does NOT toggle
    engine.ProcessKey(MakeVkKey(zzhuyin::vk::kLShift, zzhuyin::mod::kShift, false, 3000));
    engine.ProcessKey(MakeCharKey('A', 'A', zzhuyin::mod::kShift, 3050));
    auto up3 = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kLShift, 0, true, 3100));
    EXPECT_FALSE(up3.mode_changed);
    EXPECT_FALSE(engine.IsNativeMode());
}

TEST(T8_3_PunctuationShortcutsAndDirectFullWidth) {
    zzhuyin::ZhuyinEngine engine(TestDict());

    auto o_comma = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kOemComma, zzhuyin::mod::kControl));
    EXPECT_TRUE(o_comma.handled);
    EXPECT_EQ(o_comma.commit_text, u"，");

    auto o_period = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kOemPeriod, zzhuyin::mod::kControl));
    EXPECT_TRUE(o_period.handled);
    EXPECT_EQ(o_period.commit_text, u"。");

    auto o_excl = engine.ProcessKey(MakeCharKey('!', '1', zzhuyin::mod::kShift));
    EXPECT_TRUE(o_excl.handled);
    EXPECT_EQ(o_excl.commit_text, u"！");

    const uint16_t ctrl_shift = static_cast<uint16_t>(zzhuyin::mod::kControl | zzhuyin::mod::kShift);
    auto o_cs_colon = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kOem1, ctrl_shift));
    EXPECT_TRUE(o_cs_colon.handled);
    EXPECT_EQ(o_cs_colon.commit_text, u"：");

    auto o_cs_quest = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kOem2, ctrl_shift));
    EXPECT_TRUE(o_cs_quest.handled);
    EXPECT_EQ(o_cs_quest.commit_text, u"？");

    auto o_cs_excl = engine.ProcessKey(MakeVkKey('1', ctrl_shift));
    EXPECT_TRUE(o_cs_excl.handled);
    EXPECT_EQ(o_cs_excl.commit_text, u"！");

    auto o_cs_lbrace = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kOem4, ctrl_shift));
    EXPECT_TRUE(o_cs_lbrace.handled);
    EXPECT_EQ(o_cs_lbrace.commit_text, u"｛");

    auto o_cs_rbrace = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kOem6, ctrl_shift));
    EXPECT_TRUE(o_cs_rbrace.handled);
    EXPECT_EQ(o_cs_rbrace.commit_text, u"｝");
}

TEST(T9_1_MultiKeyboardLayouts) {
    REQUIRE_TEST_DICT();
    // ETen: d(ㄉ) r(ㄜ) 1(˙) -> 的, 得, 地
    {
        zzhuyin::EngineConfig cfg;
        cfg.layout = zzhuyin::KeyboardLayout::Eten;
        zzhuyin::ZhuyinEngine engine(TestDict(), cfg);

        engine.ProcessKey(MakeCharKey('d'));
        engine.ProcessKey(MakeCharKey('r'));
        auto out = engine.ProcessKey(MakeCharKey('1'));
        EXPECT_EQ(out.candidates.total_count, 3u);
        EXPECT_EQ(out.candidates.page_items[0], u"的");
        EXPECT_EQ(out.candidates.page_items[1], u"得");
        EXPECT_EQ(out.candidates.page_items[2], u"地");
    }

    // IBM: 5(ㄉ) h(ㄜ) /(˙) -> 的, 得, 地
    {
        zzhuyin::EngineConfig cfg;
        cfg.layout = zzhuyin::KeyboardLayout::Ibm;
        zzhuyin::ZhuyinEngine engine(TestDict(), cfg);

        engine.ProcessKey(MakeCharKey('5'));
        engine.ProcessKey(MakeCharKey('h'));
        auto out = engine.ProcessKey(MakeCharKey('/'));
        EXPECT_EQ(out.candidates.total_count, 3u);
        EXPECT_EQ(out.candidates.page_items[0], u"的");
        EXPECT_EQ(out.candidates.page_items[1], u"得");
        EXPECT_EQ(out.candidates.page_items[2], u"地");
    }
}

TEST(DryRunWillHandleKeyDoesNotMutate) {
    zzhuyin::ZhuyinEngine engine(TestDict());
    EXPECT_TRUE(engine.WillHandleKey(MakeCharKey('1')));
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);
}

TEST(CtrlSpaceTogglesNativeAndEnglishMode) {
    zzhuyin::ZhuyinEngine engine(TestDict());
    EXPECT_TRUE(engine.IsNativeMode());

    // Start composing, then press Ctrl + Space -> clears composition and switches to English
    engine.ProcessKey(MakeCharKey('1'));
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Composing);

    auto o1 = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kSpace, zzhuyin::mod::kControl));
    EXPECT_TRUE(o1.handled);
    EXPECT_TRUE(o1.mode_changed);
    EXPECT_FALSE(engine.IsNativeMode());
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);

    // Press Ctrl + Space again in English mode -> switches back to Chinese
    auto o2 = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kSpace, zzhuyin::mod::kControl));
    EXPECT_TRUE(o2.handled);
    EXPECT_TRUE(o2.mode_changed);
    EXPECT_TRUE(engine.IsNativeMode());
}

TEST(DefaultSelectFirstCandidateWhenContinuingTyping) {
    REQUIRE_TEST_DICT();
    zzhuyin::ZhuyinEngine engine(TestDict());

    // Type ㄓ(5) ㄨ(j) ˋ(4) -> candidate window opens, #1 is 住 (previewed in composition)
    engine.ProcessKey(MakeCharKey('5'));
    engine.ProcessKey(MakeCharKey('j'));
    auto o_cand = engine.ProcessKey(MakeCharKey('4'));
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::CandidateHomophone);
    EXPECT_EQ(o_cand.composition, u"住");

    // Without pressing 1..9, directly type next syllable ㄧ(u) -> auto-commits #1 住 and composes ㄧ
    auto o_next = engine.ProcessKey(MakeCharKey('u'));
    EXPECT_TRUE(o_next.handled);
    EXPECT_EQ(o_next.commit_text, u"住");
    EXPECT_EQ(o_next.composition, u"ㄧ");
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Composing);

    // Finish ㄧㄣ(p + Space) -> candidate window opens (#1 is 因), then press Ctrl+, -> commits 因，
    engine.ProcessKey(MakeCharKey('p'));
    auto o_yin = engine.ProcessKey(MakeCharKey(' '));
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::CandidateHomophone);
    EXPECT_EQ(o_yin.composition, u"因");

    auto o_punc = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kOemComma, zzhuyin::mod::kControl));
    EXPECT_TRUE(o_punc.handled);
    EXPECT_EQ(o_punc.commit_text, u"因，");
    EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);
}

TEST(SymbolKeyboardCtrlAltComma) {
    zzhuyin::ZhuyinEngine engine(TestDict());
    EXPECT_FALSE(engine.IsSymbolKeyboardActive());

    // Open symbol keyboard with Ctrl + Alt + ,
    const uint16_t ctrl_alt = static_cast<uint16_t>(zzhuyin::mod::kControl | zzhuyin::mod::kAlt);
    auto o_open = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kOemComma, ctrl_alt));
    EXPECT_TRUE(o_open.handled);
    EXPECT_TRUE(o_open.symbol_keyboard_active);
    EXPECT_TRUE(engine.IsSymbolKeyboardActive());

    // Press '=' -> commits 「 and auto-closes symbol keyboard
    auto o1 = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kOemPlus));
    EXPECT_TRUE(o1.handled);
    EXPECT_EQ(o1.commit_text, u"「");
    EXPECT_FALSE(o1.symbol_keyboard_active);
    EXPECT_FALSE(engine.IsSymbolKeyboardActive());

    // Open again and verify Esc closes without committing
    engine.ProcessKey(MakeVkKey(zzhuyin::vk::kOemComma, ctrl_alt));
    EXPECT_TRUE(engine.IsSymbolKeyboardActive());
    auto o_esc = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kEscape));
    EXPECT_TRUE(o_esc.handled);
    EXPECT_FALSE(o_esc.symbol_keyboard_active);
    EXPECT_FALSE(engine.IsSymbolKeyboardActive());

    // Normal Bopomofo resumes
    auto o_bo = engine.ProcessKey(MakeCharKey('1'));
    EXPECT_TRUE(o_bo.handled);
    EXPECT_EQ(o_bo.composition, u"ㄅ");
}

TEST(NumpadAlwaysHalfWidthInAllModes) {
    zzhuyin::ZhuyinEngine engine(TestDict());

    struct NumpadCase {
        uint16_t vk;
        char ch;
    };
    const NumpadCase cases[] = {
        {zzhuyin::vk::kNumpad0, '0'},
        {zzhuyin::vk::kNumpad9, '9'},
        {zzhuyin::vk::kMultiply, '*'},
        {zzhuyin::vk::kAdd, '+'},
        {zzhuyin::vk::kSubtract, '-'},
        {zzhuyin::vk::kDecimal, '.'},
        {zzhuyin::vk::kDivide, '/'},
    };

    // 1. Chinese + Half-shape: Numpad '.' must NOT become '。', all pass through as half-width
    for (const auto& c : cases) {
        auto out = engine.ProcessKey(MakeCharKey(c.ch, c.vk));
        EXPECT_FALSE(out.handled);
        EXPECT_TRUE(out.commit_text.empty());
    }

    // 2. Chinese + Full-shape: Numpad keys must still pass through as half-width
    engine.SetFullShapeMode(true);
    for (const auto& c : cases) {
        auto out = engine.ProcessKey(MakeCharKey(c.ch, c.vk));
        EXPECT_FALSE(out.handled);
        EXPECT_TRUE(out.commit_text.empty());
    }

    // 3. English + Full-shape: Numpad keys must still pass through as half-width
    engine.SetNativeMode(false);
    for (const auto& c : cases) {
        auto out = engine.ProcessKey(MakeCharKey(c.ch, c.vk));
        EXPECT_FALSE(out.handled);
        EXPECT_TRUE(out.commit_text.empty());
    }

    // 4. Chinese + Full-shape while candidate window is open:
    //    Numpad '1' auto-commits #1 candidate + half-width '1' (not '１')
    if (TestDict().IsLoaded()) {
        engine.SetNativeMode(true);
        engine.ProcessKey(MakeCharKey('5'));
        engine.ProcessKey(MakeCharKey('j'));
        engine.ProcessKey(MakeCharKey('4')); // ㄓㄨˋ -> candidate #1 is 住
        EXPECT_EQ(engine.State(), zzhuyin::EngineState::CandidateHomophone);

        auto out = engine.ProcessKey(MakeCharKey('1', zzhuyin::vk::kNumpad0 + 1));
        EXPECT_TRUE(out.handled);
        EXPECT_EQ(out.commit_text, u"住1");
        EXPECT_EQ(engine.State(), zzhuyin::EngineState::Idle);
    }
}

TEST(ShiftSpaceToggleFullShape) {
    zzhuyin::EngineConfig cfg{};
    cfg.left_shift_toggle_mode = true;
    zzhuyin::ZhuyinEngine engine(TestDict(), cfg);

    EXPECT_TRUE(engine.IsNativeMode());
    EXPECT_FALSE(engine.IsFullShapeMode());

    // Simulate holding Left Shift + pressing Space + releasing Left Shift
    zzhuyin::KeyEvent shift_down{};
    shift_down.vk_code = zzhuyin::vk::kLShift;
    shift_down.modifiers = zzhuyin::mod::kShift;
    shift_down.timestamp_ms = 1000;
    engine.ProcessKey(shift_down);

    auto o_toggle = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kSpace, zzhuyin::mod::kShift));
    EXPECT_TRUE(o_toggle.handled);
    EXPECT_TRUE(o_toggle.mode_changed);
    EXPECT_TRUE(engine.IsFullShapeMode());
    EXPECT_TRUE(engine.IsNativeMode());

    zzhuyin::KeyEvent shift_up{};
    shift_up.vk_code = zzhuyin::vk::kLShift;
    shift_up.is_key_up = true;
    shift_up.timestamp_ms = 1100;
    auto o_shift_up = engine.ProcessKey(shift_up);
    EXPECT_FALSE(o_shift_up.handled);
    EXPECT_TRUE(engine.IsNativeMode()); // Shift+Space must NOT trigger Shift short-press

    // Switch to English mode and verify Full-Shape outputs full-width ASCII
    engine.SetNativeMode(false);
    auto o_fw = engine.ProcessKey(MakeCharKey('a'));
    EXPECT_TRUE(o_fw.handled);
    EXPECT_EQ(o_fw.commit_text, u"ａ");

    // Shift + Space in English mode toggles back to Half-Shape
    auto o_half = engine.ProcessKey(MakeVkKey(zzhuyin::vk::kSpace, zzhuyin::mod::kShift));
    EXPECT_TRUE(o_half.handled);
    EXPECT_TRUE(o_half.mode_changed);
    EXPECT_FALSE(engine.IsFullShapeMode());
    EXPECT_FALSE(engine.IsNativeMode());

    // Half-shape English passes ASCII through unhandled
    auto o_hw = engine.ProcessKey(MakeCharKey('a'));
    EXPECT_FALSE(o_hw.handled);
    EXPECT_TRUE(o_hw.commit_text.empty());
}

TEST(AssociatePhrasePageKeyModes) {
    class MockAssocDict final : public zzhuyin::IDictionary {
    public:
        std::vector<std::u16string> LookupReading(
            uint16_t /*reading_code*/, const zzhuyin::CharsetFilterConfig& /*filter*/) const override {
            return {u"中"};
        }
        std::vector<std::u16string> LookupAssociate(char16_t lead) const override {
            if (lead != u'中') return {};
            std::vector<std::u16string> res;
            for (int i = 0; i < 12; ++i) {
                res.push_back(std::u16string(1, static_cast<char16_t>(u'甲' + i)));
            }
            return res;
        }
    };
    MockAssocDict dict;

    auto open_assoc = [&](zzhuyin::ZhuyinEngine& eng) {
        eng.ProcessKey(MakeCharKey('5')); // ㄓ
        eng.ProcessKey(MakeCharKey('j')); // ㄨ
        eng.ProcessKey(MakeCharKey('/')); // ㄥ
        auto out = eng.ProcessKey(MakeCharKey(' ', zzhuyin::vk::kSpace));
        EXPECT_TRUE(out.candidates.active);
        EXPECT_TRUE(out.candidates.is_associate);
        EXPECT_EQ(out.candidates.page_start, 0u);
    };

    // 1. Space (default): Space pages down; Enter closes & passes through
    {
        zzhuyin::EngineConfig cfg;
        cfg.prompt_associate_phrase = true;
        cfg.associate_page_key = zzhuyin::AssociatePageKey::Space;
        zzhuyin::ZhuyinEngine eng(dict, cfg);
        open_assoc(eng);

        auto o_sp = eng.ProcessKey(MakeVkKey(zzhuyin::vk::kSpace));
        EXPECT_TRUE(o_sp.handled);
        EXPECT_TRUE(o_sp.candidates.active);
        EXPECT_EQ(o_sp.candidates.page_start, 9u);

        auto o_ret = eng.ProcessKey(MakeVkKey(zzhuyin::vk::kReturn));
        EXPECT_FALSE(o_ret.handled);
        EXPECT_FALSE(o_ret.candidates.active);
    }

    // 2. Enter: Enter pages down; Space closes & passes through
    {
        zzhuyin::EngineConfig cfg;
        cfg.prompt_associate_phrase = true;
        cfg.associate_page_key = zzhuyin::AssociatePageKey::Enter;
        zzhuyin::ZhuyinEngine eng(dict, cfg);
        open_assoc(eng);

        auto o_ret = eng.ProcessKey(MakeVkKey(zzhuyin::vk::kReturn));
        EXPECT_TRUE(o_ret.handled);
        EXPECT_TRUE(o_ret.candidates.active);
        EXPECT_EQ(o_ret.candidates.page_start, 9u);

        auto o_sp = eng.ProcessKey(MakeVkKey(zzhuyin::vk::kSpace));
        EXPECT_FALSE(o_sp.handled);
        EXPECT_FALSE(o_sp.candidates.active);
    }

    // 3. Tab: pages down when associate window is open; passes through when closed
    {
        zzhuyin::EngineConfig cfg;
        cfg.prompt_associate_phrase = true;
        cfg.associate_page_key = zzhuyin::AssociatePageKey::Tab;
        zzhuyin::ZhuyinEngine eng(dict, cfg);
        open_assoc(eng);

        auto o_tab = eng.ProcessKey(MakeVkKey(zzhuyin::vk::kTab));
        EXPECT_TRUE(o_tab.handled);
        EXPECT_TRUE(o_tab.candidates.active);
        EXPECT_EQ(o_tab.candidates.page_start, 9u);

        // Bare Space closes associate window & passes through
        auto o_sp = eng.ProcessKey(MakeVkKey(zzhuyin::vk::kSpace));
        EXPECT_FALSE(o_sp.handled);
        EXPECT_FALSE(o_sp.candidates.active);

        // Now without associate window, Tab passes through untouched
        auto o_tab_idle = eng.ProcessKey(MakeVkKey(zzhuyin::vk::kTab));
        EXPECT_FALSE(o_tab_idle.handled);
    }
}
