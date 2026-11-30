# Z注音（ZZhuyin）macOS Universal 移植與編譯規劃書

本規劃書旨在將現有的 **ZZhuyin（Z注音）** 傳統注音輸入法移植為 **macOS Universal Binary（`arm64` Apple Silicon + `x86_64` Intel）** 原生輸入法（`.app` Input Method Bundle），在完整保留 Windows 7 傳統注音（「ㄅ半」）手感與所有現有功能的同時，融入 macOS InputMethodKit（IMK）架構與原生使用體驗。

---

## 0. 現況盤點與架構評估

### 0.1 已具備的跨平台優勢
- **核心引擎零 Windows 相依**：[CMakeLists.txt](CMakeLists.txt) 中的 `zzhuyin_core`（位於 `src/core/`）採純標準 C++20 實作，未引入 `<windows.h>`，且 [types.h](src/core/types.h) 已定義與平台無關的 `zzhuyin::vk::*`、`zzhuyin::mod::*` 與 `char16_t` / `std::u16string` 資料結構，完美避開 macOS（`wchar_t` 為 32-bit）與 Windows（`wchar_t` 為 16-bit）的字寬差異。
- **字表格式跨架構安全**：[zdict.cpp](src/core/zdict.cpp)（`.zdict` / `ZZDICT01`）與 [imechlex_dict.cpp](src/core/imechlex_dict.cpp)（`IMECHLEX` / `LCPTR` / `LCPHRASE`）皆以 `ReadU16LE` / `ReadU32LE` 手動位元組解碼，無結構體對齊或未對齊存取問題，在 `arm64` 與 `x86_64` 皆可安全執行。
- **本機 Universal 編譯實測通過**：本機環境（AppleClang 21 / CMake 4.4 / Xcode 27.2）已驗證以 `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` 建置 `libzzhuyin_core.a` 與 `zzhuyin_tests`，可順利產出雙架構 Mach-O Universal Binary 並通過全部 `zzhuyin_core_tests`。

### 0.2 需在 macOS 替換／重構的元件對照表

| 功能模組 | Windows 現況（`src/tsf/`） | macOS 對應方案 | 備註 |
|---|---|---|---|
| **系統輸入法框架** | TSF COM DLL (`zzhuyin_tsf.dll`) | **InputMethodKit** (`IMKServer` + `IMKInputController`) | 獨立 `.app` bundle，安裝於 `/Library/Input Methods/` 或 `~/Library/Input Methods/` |
| **按鍵轉譯與修飾鍵** | `TranslateKeyEvent` (`WPARAM`/`LPARAM` + `ToUnicode`) | `NSEvent` (`handleEvent:client:` / `flagsChanged:`) + Carbon `kVK_*` 映射表 | 需區分 Numpad、左右 Shift 短按（`< 401 ms`）、CapsLock、macOS 快捷鍵 |
| **繁簡輸出轉換** | `LCMapStringEx(LCMAP_SIMPLIFIED_CHINESE)` | CoreFoundation `CFStringTransform`（ICU）或內建簡繁字表 | `src/tsf/text_service.cpp` 內的轉換邏輯需獨立至 macOS/共用層 |
| **設定儲存與 YAML** | Registry (`HKCU\Software\ZZhuyin`) + `config_reg.cpp` | 抽離共用 YAML / `PersistedConfig` + `NSUserDefaults`（`.plist`） | 保留與 Windows 版互通的 `.yaml` 匯出／匯入格式 |
| **候選字浮動視窗** | `CandidateWindow`（Win32 GDI 雙緩衝） | AppKit `NSPanel`（Non-activating、Floating Level） | 支援直／橫排、100%～200% 字級、深淺主題、滑鼠點擊選字、多螢幕定位 |
| **47 鍵符號小鍵盤** | `SymbolKeyboardWindow`（Win32 `Ctrl+Alt+,`） | AppKit `NSPanel`（自訂鍵帽繪製 `NSView`） | 支援 `Ctrl+Option+,` 開關、滑鼠點擊、實體按鍵直擊、拖曳與主題切換 |
| **狀態列圖示與選單** | `LangBarButton`（系統匣 `ㄅ`/`简`/`英`） | Input Menu 狀態圖示 + `IMKInputController` `menu` | 提供繁／簡輸出字種切換、中／英切換、開啟設定視窗 |
| **設定視窗** | `SettingsDialog`（Win32 4 頁籤 + 字元集子視窗） | 原生 AppKit / SwiftUI 視窗（4 頁籤 + Sheet） | 一般／進階／鍵盤（含 5 排即時預覽圖）／設定檔（YAML 匯出入） |
| **安裝打包與 CI** | Inno Setup (`.exe`) + Windows Actions | `.dmg` / `.pkg` + Codesign + Notarization + `macos` Actions | 自動產出 Universal `.app` 與安裝映像檔 |

---

## Phase 1：跨平台抽象與 Universal Core 建置基礎

**目標**：將可跨平台的設定邏輯從 `src/tsf/` 抽離，確立 CMake Universal Binary 建置結構與 ObjC++ 橋接邊界，且不破壞現有 Windows 建置。

### 任務項目
1. **抽離平台無關設定模組（`src/shared/` 或 `src/core/`）**
   - 將 [config_reg.h](src/tsf/config_reg.h) 中的 `UiConfig`、`PersistedConfig` 及 [config_reg.cpp](src/tsf/config_reg.cpp) 的 `ToYaml` / `FromYaml`（純 UTF-8 `std::string` 與 `std::filesystem::path` I/O）拆出為純 C++20 共用模組（例如 `src/shared/config.h`、`src/shared/config_yaml.cpp`）。
   - Windows 的 `src/tsf/config_reg.cpp` 僅保留 Registry 讀寫並呼叫共用 YAML 邏輯。
   - macOS 實作 `ConfigStoreMac`（使用 `NSUserDefaults` / `CFPreferences` 持久化，並支援 UTF-8 路徑匯出入 `.yaml`）。
2. **CMake Universal Build 設定擴充**
   - 在 [CMakeLists.txt](CMakeLists.txt) 加入 `APPLE` 條件分支：
     - 預設或透過 preset/option 設定 `CMAKE_OSX_ARCHITECTURES="arm64;x86_64"` 與 `CMAKE_OSX_DEPLOYMENT_TARGET`（建議 `12.0` 或 `13.0`）。
     - 啟用 Objective-C++（`OBJCXX`）支援。
     - 確認 `zzhuyin_core` 與 `zzhuyin_tests` 於 Universal 模式下無任何編譯警告（`-Wall -Wextra -Wpedantic`）。
3. **建立 C++ ↔ Objective-C++ 橋接介面與測試基準**
   - 設計薄型橋接層（`src/macos/bridge/`），負責 `std::u16string` ↔ `NSString`（`stringWithCharacters:length:`，無 UTF-8 轉碼損耗）以及 `EngineOutput` / `KeyEvent` 的轉換。
   - 新增「Mac 按鍵轉譯」與「YAML 設定互通」的單元測試於 `tests/`。

### 驗收標準
- `cmake -B build-macos -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` 可一鍵編譯 `libzzhuyin_core.a` 與 `zzhuyin_tests`。
- `lipo -info` / `file` 確認產物同時包含 `arm64` 與 `x86_64` slices，且 `ctest` 100% 通過。
- Windows CI / MSVC 建置維持正常運作。

---

## Phase 2：macOS InputMethodKit（IMK）核心輸入法骨架（MVP）

**目標**：建立可被 macOS 系統載入的 `ZZhuyin.app` Input Method Bundle，接通「打注音 → 組字底線 → 上字」的完整輸入迴圈。

### 任務項目
1. **建立 `.app` Bundle 與 `Info.plist` 規格**
   - 目錄：`src/macos/`（包含 `main.mm`、`AppDelegate.mm`、`ZZhuyinInputController.mm`、`Info.plist`、`Assets`）。
   - `Info.plist` 關鍵設定：
     - `LSBackgroundOnly = YES` / `LSUIElement = YES`（不顯示 Dock 圖示）。
     - `InputMethodConnectionName`（如 `ZZhuyin_Connection`）與 `InputMethodServerControllerClass`（`ZZhuyinInputController`）。
     - `TISIntendedLanguage = zh-Hant`、`tsInputMethodIconFileKey`、`CFBundleIdentifier`（如 `com.buglife.inputmethod.ZZhuyin`）。
   - Bundle 內資源：`Contents/Resources/zzhuyin.zdict`（透過 `tools/build_zdict.py --fetch-chewing` 產生，亦支援使用者自行放置外部 `.zdict` 或 `IMTCPH.IMD` 於 `~/Library/Application Support/ZZhuyin/`）。
2. **`IMKInputController` 生命週期與組字上字**
   - 實作 `activateServer:`、`deactivateServer:`、`commitComposition:`：切換視窗或失焦時呼叫 `ZhuyinEngine::Reset()` 並隱藏候選／符號視窗。
   - 透過 `client`（`id<IMKTextInput>`）執行：
     - `setMarkedText:selectionRange:replacementRange:` 顯示組字中注音或預覽字（對應 Windows `ITfComposition` 虛線底線）。
     - `insertText:replacementRange:` 提交最終上字內容。
3. **macOS `NSEvent` → `zzhuyin::KeyEvent` 精準轉譯器**
   - 啟用 `recognizedEvents:` 同時監聽 `NSEventMaskKeyDown` 與 `NSEventMaskFlagsChanged`（必要時處理修飾鍵）。
   - 實作 Carbon `HIToolbox/Events.h` `kVK_*` → `zzhuyin::vk::*` 對照表：
     - **Numpad 鍵區分**：將 `kVK_ANSI_Keypad0..9`、Keypad `+` / `-` / `*` / `/` / `.` / `Enter` 映射為 `vk::kNumpad0..kDivide`，確保比照 Windows 版不論中英/全半形皆輸出半形。
     - **修飾鍵對照**：`NSEventModifierFlagShift`、`Control`、`Option`（對應 `mod::kAlt`）、`CapsLock`。注意：**`Command`（`⌘`）鍵按下時一律不攔截**（直接透傳系統快捷鍵 `⌘C`/`⌘V`/`⌘Space` 等）。
     - **左右 Shift 短按偵測（`< 401 ms`）**：於 `flagsChanged:` 解析硬體 KeyCode（`kVK_Shift = 0x38`、`kVK_RightShift = 0x3C`）與事件時間戳（`timestamp * 1000`），精準對接 `ZhuyinEngine::HandleShiftShortPress`。
     - **ASCII 字元擷取**：從 `[event charactersIgnoringModifiers]` 取得基礎鍵位，並依 `Shift` 與 `CapsLock` 狀態正確還原大小寫（支援 `ignore_capslock` 選項）。
     - **`Ctrl + Space` 熱鍵相容提醒**：由於 macOS 預設可能綁定 `Ctrl + Space` 切換系統輸入源，文件需說明使用者若要使用輸入法內建中/英切換可改用 `Left Shift` 短按或調整系統熱鍵。
4. **繁簡輸出轉換與提示音**
   - 實作 macOS 版 `ConvertToSimplified`：使用 `CFStringTransform((CFMutableStringRef)str, NULL, CFSTR("Traditional-Simplified"), false)`（或評估補充字表以確保常見單字如「臺/台」「裡/裏」與 Windows `LCMapStringEx` 一致）。
   - 實作 `out.beep` 觸發 `NSBeep()`。
   - **密碼欄位安全處理**：利用 macOS Secure Input 機制與 `IsSecureEventInputEnabled()` 檢查，確保不攔截密碼輸入。

### 驗收標準
- 將編譯出的 Universal `ZZhuyin.app` 複製到 `~/Library/Input Methods/` 並於「系統設定 → 鍵盤 → 輸入法」新增 **Z注音**。
- 可在 macOS 內建「備忘錄」、「Safari」、「Terminal」、「VS Code」中流暢打字、4-Slot 亂序組字、自動上字、短按 `Left Shift` 切換中英文，且無卡鍵或吃掉 `⌘` 快捷鍵問題。

---

## Phase 3：原生浮動視窗（候選字窗與 47 鍵符號小鍵盤）

**目標**：在 macOS 上完整復刻高效能、不搶焦點且支援深淺主題的候選字窗與螢幕符號小鍵盤。

### 任務項目
1. **浮動候選字視窗（`MacCandidatePanel`）**
   - 繼承/封裝 `NSPanel`：
     - `styleMask`: `NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel`
     - `level`: `NSPopUpMenuWindowLevel`（可覆蓋全螢幕 App 與其他視窗之上，且不搶主視窗焦點）。
     - `collectionBehavior`: `NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary`
   - **游標座標定位**：呼叫 `[client attributesForCharacterIndex:0 lineHeightRectangle:&rect]`（或 `firstRectForCharacterRange:`）取得組字區左下角螢幕座標；預設顯示於下方，若超出 `NSScreen.visibleFrame` 邊界則自動向上翻轉或水平內縮，支援 Retina 多螢幕不同 DPI。
   - **繪製與互動**：
     - 支援 **直排（Vertical）** 與 **橫排（Horizontal）** 佈局。
     - 支援 **字體大小 100%～200%（9～28 pt）** 與 **Dark / Light Theme**（含圓角與細邊框，貼合 macOS 原生視覺質感）。
     - 支援滑鼠 Hover 高亮與點擊直接選字（`1..9` / 聯想詞），並顯示頁碼／總頁數提示（如 `1/3`）。
2. **47 鍵全形標點符號螢幕小鍵盤（`MacSymbolKeyboardPanel`）**
   - 對應 Windows `Ctrl + Alt + ,`，在 macOS 上以 **`Control + Option + ,`** 開關。
   - 使用獨立 `NSPanel` 實作 4 排 47 鍵鍵帽網格、標題列拖曳移動與右上角關閉按鈕（`✕`）。
   - 支援「實體鍵盤按對應鍵上字」與「滑鼠點擊鍵帽上字」，選完自動關閉；支援 Dark / Light 主題即時同步。

### 驗收標準
- 候選字窗在 Retina 外接雙螢幕、macOS 全螢幕視窗（如全螢幕 VS Code / Safari）及 Spotlight / 瀏覽器網址列皆能準確定位於游標旁且不搶奪輸入焦點。
- 直排／橫排切換、字體縮放、聯想詞（`Shift+1..9`）與 `Control + Option + ,` 符號小鍵盤運作與 Windows 版完全一致。

---

## Phase 4：選單列整合、多頁籤設定視窗與圖示視覺

**目標**：提供完整的 macOS 原生圖形化設定介面與選單列操作體驗，達到與 Windows 版 100% 功能對等。

### 任務項目
1. **Input Menu 狀態列圖示與選單（`IMKInputController -menu`）**
   - 準備／繪製高解析度（`@1x` / `@2x` PDF 或多尺寸 PNG）狀態列圖示：
     - 繁體中文模式（`ㄅ`）、簡體中文模式（`简`）、英文模式（`英`），以及全形／半形狀態指示點。
     - 注意 macOS 選單列彩色圖示需設定 `template = NO`（或提供符合 macOS 選單列深淺色自適應的單色 Template Icon 作為選項）。
   - 建構系統輸入法下拉選單：
     - 切換中文 / 英文模式
     - 切換半形 / 全形標點與英數
     - 子選單「輸出字種」→「繁體」/「簡體」（帶勾選狀態並即時切換圖示）
     - 「Z注音 設定...」（開啟設定視窗）
2. **原生 4 頁籤設定視窗（`MacSettingsWindowController`）**
   - 採 AppKit（或 SwiftUI + `NSHostingController` 搭配 Universal Swift/ObjC++ target）實作 4 個分頁：
     1. **一般**：預設輸入模式、候選窗字型大小（100%/125%/150%/200%）、直排／橫排、外觀主題（淺色/深色）、提示相關字詞、輸出字種（繁/簡）、忽略 Caps Lock 狀態、以及「字元集設定」Sheet（BIG5 / Unicode、Ext-A、Ext-B、HKSCS、CNS11643）。
     2. **進階**：左 Shift / 右 Shift 切換開關、標點符號輸入、警告嗶聲提示、以及「還原預設值」按鈕。
     3. **鍵盤**：四種配置選擇（標準大千 / 倚天 / IBM / 精業）＋ **即時 5 排注音鍵盤預覽圖**（`NSView` 自繪，隨配置與深淺主題即時更新）。
     4. **設定檔**：使用 `NSSavePanel` / `NSOpenPanel` 匯出與匯入 `.yaml` 設定檔（與 Windows 版 YAML 完全相容），並於儲存後立即套用至使用中的 `ZZhuyinInputController`（可透過 `NSDistributedNotificationCenter` 或內部通知同步）。
3. **字典檔案載入優先順序（macOS 版）**
   - 1) `~/Library/Application Support/ZZhuyin/IMTCPH.IMD`（若使用者自行置入原廠字表與聯想表，優先相容載入）。
   - 2) `~/Library/Application Support/ZZhuyin/zzhuyin.zdict`（使用者自訂字表）。
   - 3) `ZZhuyin.app/Contents/Resources/zzhuyin.zdict`（內建開源 `libchewing-data` 字表）。

### 驗收標準
- 所有 4 個設定分頁選項皆可即時套用並持久化（重開機或重新登入後設定依然保留）。
- Windows 匯出的 `.yaml` 設定檔可直接於 macOS 匯入並正確套用全部參數。

---

## Phase 5：Universal 封裝、簽章公證、安裝體驗與 CI/CD

**目標**：產出可讓一般 macOS 使用者一鍵安裝的 Universal 發行套件，並建立 GitHub Actions 自動化編譯發布流程。

### 任務項目
1. **Universal Binary 驗證與最佳化**
   - 確認主執行檔 `ZZhuyin.app/Contents/MacOS/ZZhuyin` 與所有內含動態庫（若有）皆為 `x86_64` + `arm64` Universal Binary（`lipo -archs` 驗證）。
   - 檢查 Release 編譯最佳化旗標（`-O3` / LTO / Strip debug symbols）與 `dSYM` 除錯符號保留。
2. **Code Signing 與 Notarization（開發者簽章與公證）**
   - 本地開發測試：提供 `scripts/macos_install_local.sh`（執行 Ad-hoc `codesign --force --deep --sign -`、複製至 `~/Library/Input Methods/`、`killall ZZhuyin` 以便快速重載除錯）。
   - 正式發行：以 Developer ID Application / Developer ID Installer 憑證簽章（含 Hardened Runtime `--options runtime`），並透過 `xcrun notarytool submit --wait` 完成 Apple 公證與 `xcrun stapler staple`。
   - *(註：若尚未申請 Apple Developer ID，Plan 亦保留無簽章／Ad-hoc 發佈路徑與使用者「系統設定 → 隱私權與安全性」允許執行說明)*。
3. **安裝套件打包（`.pkg` 與 `.dmg`）**
   - **`.pkg` 安裝器**（推薦用於 macOS 輸入法）：透過 `pkgbuild` + `productbuild` 將 `ZZhuyin.app` 安裝至 `/Library/Input Methods/ZZhuyin.app`，並以 `postinstall` 腳本自動刷新登錄的 Input Method（`killall ZZhuyin` 等，必要時提示或自動啟用 TIS Input Source）。
   - 提供 `scripts/macos_uninstall.sh`（或於 `.dmg` 附帶解除安裝工具），移除 `/Library/Input Methods/ZZhuyin.app` 及清理偏好設定。
4. **GitHub Actions 自動化（`.github/workflows/release.yml` 或新增 `release-macos.yml`）**
   - 新增 `build-macos-universal` job（`runs-on: macos-14` / `macos-latest`）：
     1. 執行 `python3 tools/build_zdict.py --fetch-chewing -o dist/zzhuyin.zdict`。
     2. 建置 Universal Core 與 `ZZhuyin.app`（`arm64;x86_64`）。
     3. 執行 `ctest`（同時於本機架構與 Rosetta 2 `arch -x86_64` 下驗證測試）。
     4. 封裝產出 `ZZhuyin-<version>-macOS-Universal.dmg` / `.pkg` 並上傳至 GitHub Release。

### 驗收標準
- 產出的安裝檔於 **Apple Silicon（M 系列）** 與 **Intel Mac** 上皆能原生執行（Activity Monitor 顯示「Apple」與「Intel」原生，不需強制透過 Rosetta 轉譯）。
- GitHub Actions 可自動編譯、測試並打包出對應版本的 macOS Universal 發行檔。

---

## 附錄：建議新增與調整的目錄結構預覽

```text
ZZhuyin/
├── CMakeLists.txt                     # 新增 APPLE 分支與 Universal Binary 設定
├── MacOS_plan.md                      # 本移植規劃文件
├── src/
│   ├── core/                          # 現有純 C++20 核心（無須大幅修改）
│   ├── shared/                        # [新增] 從 src/tsf/ 抽離的平台無關 YAML/PersistedConfig
│   ├── tsf/                           # 現有 Windows TSF COM 實作
│   └── macos/                         # [新增] macOS IMK 輸入法實作
│       ├── Info.plist.in
│       ├── main.mm
│       ├── ZZhuyinInputController.h/.mm
│       ├── MacKeyTranslator.h/.mm     # NSEvent / kVK_* -> zzhuyin::KeyEvent
│       ├── MacCandidatePanel.h/.mm    # NSPanel 浮動候選窗
│       ├── MacSymbolPanel.h/.mm       # NSPanel 47 鍵符號小鍵盤
│       ├── MacSettingsWindow.h/.mm    # 4 頁籤設定視窗 + 鍵盤預覽 + 字元集 Sheet
│       ├── MacConfigStore.h/.mm       # NSUserDefaults + 共用 YAML 匯出入
│       ├── MacTextConverter.h/.mm     # 繁簡字元轉換（CFStringTransform）
│       └── Resources/                 # 狀態列多狀態圖示與 app icon
├── scripts/
│   ├── macos_install_local.sh         # [新增] 本機編譯與部署至 ~/Library/Input Methods
│   └── macos_uninstall.sh             # [新增] 本機移除腳本
└── .github/workflows/
    └── release.yml                    # 擴充 macos-universal 建置與 Release 上傳
```
