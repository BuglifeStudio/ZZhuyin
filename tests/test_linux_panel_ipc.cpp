#include "linux/LinuxIpc.h"
#include "linux/LinuxPanelState.h"
#include "linux/LinuxUtf8.h"
#include "test_runner.h"

#include <memory>
#include <string>
#include <vector>

namespace {

class StubPanelDict final : public zzhuyin::IDictionary {
public:
    std::vector<std::u16string> LookupReading(
        uint16_t, const zzhuyin::CharsetFilterConfig&) const override {
        return {};
    }

    std::vector<std::u16string> LookupAssociate(char16_t) const override {
        return {};
    }
};

zzhuyin::linux_ibus::LoadedDictionary MakePanelTestDict() {
    zzhuyin::linux_ibus::LoadedDictionary d{};
    d.dict = std::make_shared<StubPanelDict>();
    d.loaded = true;
    return d;
}

} // namespace

TEST(LinuxPanelStatusComputation) {
    using namespace zzhuyin::linux_ibus;

    const auto trad = ComputePanelStatus(true, false, false, false);
    EXPECT_EQ(trad.mode_symbol, "ㄅ");
    EXPECT_EQ(trad.mode_icon, "zzhuyin-trad");
    EXPECT_FALSE(trad.full_shape_checked);
    EXPECT_FALSE(trad.simplified_checked);
    EXPECT_FALSE(trad.symbol_kbd_checked);

    const auto simp = ComputePanelStatus(true, true, true, true);
    EXPECT_EQ(simp.mode_symbol, "简");
    EXPECT_EQ(simp.mode_icon, "zzhuyin-simp");
    EXPECT_TRUE(simp.full_shape_checked);
    EXPECT_TRUE(simp.simplified_checked);
    EXPECT_TRUE(simp.symbol_kbd_checked);

    // English mode overrides simplified icon/symbol
    const auto en = ComputePanelStatus(false, false, true, false);
    EXPECT_EQ(en.mode_symbol, "英");
    EXPECT_EQ(en.mode_icon, "zzhuyin-en");
}

TEST(LinuxPanelPropertyActions) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    LinuxEngineSession session(MakePanelTestDict(), PersistedConfig{});
    EXPECT_TRUE(session.IsNativeMode());

    // Toggle InputMode -> English
    auto r1 = HandlePropertyActivate(session, kPropInputMode, false);
    EXPECT_TRUE(r1.handled);
    EXPECT_TRUE(r1.refresh_ui);
    EXPECT_TRUE(r1.engine_output.mode_changed);
    EXPECT_FALSE(session.IsNativeMode());

    // Toggle FullShape -> on
    auto r2 = HandlePropertyActivate(session, kPropFullShape, true);
    EXPECT_TRUE(r2.handled);
    EXPECT_TRUE(session.IsFullShapeMode());

    // Toggle OutputSimplified -> persisted config change
    auto r3 = HandlePropertyActivate(session, kPropOutputSimplified, true);
    EXPECT_TRUE(r3.handled);
    EXPECT_TRUE(r3.config_changed);
    EXPECT_TRUE(session.Config().engine.output_simplified);

    // Enable SymbolKeyboard -> sets auxiliary banner
    auto r4 = HandlePropertyActivate(session, kPropSymbolKeyboard, true);
    EXPECT_TRUE(r4.handled);
    EXPECT_TRUE(r4.symbol_ui_toggled);
    EXPECT_TRUE(r4.refresh_ui);
    EXPECT_TRUE(r4.engine_output.symbol_keyboard_active);
    EXPECT_FALSE(r4.engine_output.candidates.auxiliary_text.empty());
    EXPECT_TRUE(session.IsSymbolKeyboardActive());

    // Setup launches settings executable
    auto r5 = HandlePropertyActivate(session, kPropSetup, false);
    EXPECT_TRUE(r5.handled);
    EXPECT_TRUE(r5.launch_setup);

    // Unknown property returns unhandled
    auto r6 = HandlePropertyActivate(session, "UnknownProp", false);
    EXPECT_FALSE(r6.handled);
}

TEST(LinuxIpcProtocolRoundTripAndDispatch) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    // Encode/Parse Ping, Status, SetSymbolKeyboard, CommitSymbol (sanitizing CR/LF)
    EXPECT_EQ(EncodeIpcRequest({IpcCommandType::Ping, {}, false}), "PING\n");
    EXPECT_EQ(EncodeIpcRequest({IpcCommandType::Status, {}, false}), "STATUS\n");
    EXPECT_EQ(EncodeIpcRequest({IpcCommandType::SetSymbolKeyboard, {}, true}), "SYMBOL_KBD 1\n");

    const std::string sym_u8 = U16ToUtf8(u"「");
    const std::string encoded_commit =
        EncodeIpcRequest({IpcCommandType::CommitSymbol, sym_u8 + "\r\n", false});
    EXPECT_EQ(encoded_commit, "COMMIT " + sym_u8 + "\n");

    const auto parsed_commit = ParseIpcRequest(encoded_commit);
    EXPECT_EQ(parsed_commit.type, IpcCommandType::CommitSymbol);
    EXPECT_EQ(parsed_commit.payload, sym_u8);

    const auto parsed_ping = ParseIpcRequest("PING\r\n");
    EXPECT_EQ(parsed_ping.type, IpcCommandType::Ping);

    const auto parsed_symkbd = ParseIpcRequest("SYMBOL_KBD 0\n");
    EXPECT_EQ(parsed_symkbd.type, IpcCommandType::SetSymbolKeyboard);
    EXPECT_FALSE(parsed_symkbd.flag);

    EXPECT_EQ(ParseIpcRequest("BOGUS").type, IpcCommandType::Invalid);
    EXPECT_EQ(ParseIpcRequest("COMMIT \n").type, IpcCommandType::Invalid);

    // Dispatch against nullptr session
    EXPECT_EQ(DispatchIpcRequest({IpcCommandType::Ping, {}, false}, nullptr), "OK PONG\n");
    EXPECT_EQ(DispatchIpcRequest({IpcCommandType::Status, {}, false}, nullptr),
              "ERR no_active_engine\n");

    // Dispatch against live session
    LinuxEngineSession session(MakePanelTestDict(), PersistedConfig{});
    session.SetFullShapeMode(true);
    const std::string status_resp =
        DispatchIpcRequest({IpcCommandType::Status, {}, false}, &session);
    const auto st = ParseIpcStatusResponse(status_resp);
    EXPECT_TRUE(st.has_value());
    EXPECT_TRUE(st->native_mode);
    EXPECT_TRUE(st->full_shape);
    EXPECT_FALSE(st->output_simplified);
    EXPECT_FALSE(st->symbol_keyboard_active);

    LinuxEngineOutput out{};
    EXPECT_EQ(DispatchIpcRequest({IpcCommandType::SetSymbolKeyboard, {}, true}, &session, &out),
              "OK\n");
    EXPECT_TRUE(out.symbol_keyboard_active);
    EXPECT_FALSE(out.candidates.auxiliary_text.empty());

    EXPECT_EQ(DispatchIpcRequest(parsed_commit, &session, &out), "OK\n");
    EXPECT_TRUE(out.handled);
    EXPECT_FALSE(out.symbol_keyboard_active);
    EXPECT_EQ(out.commit_text, sym_u8);

    // Password mode blocks symbol commit
    session.SetPasswordMode(true);
    EXPECT_EQ(DispatchIpcRequest(parsed_commit, &session, &out), "ERR password_mode\n");
}
