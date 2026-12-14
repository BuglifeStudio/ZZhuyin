# Changelog

本專案的所有重要變更都會記錄於此檔案。

---

## [1.0.1] - 2026-12-14

### 問題修正
- **修正候選字視窗編號與候選字未對齊的問題（macOS / Windows）**：
  - **macOS**：於 [src/macos/MacCandidatePanel.mm](src/macos/MacCandidatePanel.mm) 將預設系統字體改為等寬數字（`monospacedDigitSystemFontOfSize:weight:`），並將編號前綴（如 `1.`、`S+1.`）與候選字拆為獨立欄位繪製；垂直候選模式下依該頁最大前綴寬度統一對齊候選字起始位置，避免因數字寬度不同造成候選字左右偏移。
  - **Windows (TSF)**：於 [src/tsf/candidate_wnd.h](src/tsf/candidate_wnd.h) 與 [src/tsf/candidate_wnd.cpp](src/tsf/candidate_wnd.cpp) 同步將前綴與候選字分欄計算與繪製，確保使用者切換自訂非等寬數字字體時仍能維持垂直對齊。
  - **Linux (IBus)**：[src/linux/ZZhuyinIBusEngine.cpp](src/linux/ZZhuyinIBusEngine.cpp) 已透過 `IBusLookupTable` 分別傳入標籤與候選字，無此問題。

---

## [1.0.0] - 2026-12-11

### 新增與改進
- **重構三平台設定介面：整合為「外觀」分頁並新增多種配色樣式（Windows / macOS / Linux）**：
  - 移除「候選字」分頁並將相關設定整合至新增的**「外觀」**分頁，將原本位於「一般」分頁的「外觀主題」移入「外觀」分頁。
  - **字型設定**：置於「外觀」分頁頂部，所有配色樣式皆可自由指定候選字字型。
  - **外觀樣式**：新增四種配色樣式下拉選單：
    - **Z注音(預設)**：維持既有淺色／深色配色，並支援「外觀主題」（跟隨系統／淺色／深色）切換。
    - **Windows**：經典 Windows IME 配色（一般打字為灰底黑字，相關字詞提示為灰底綠字）。
    - **Yahoo Key Key**：Yahoo! 奇摩輸入法經典配色，支援淺色（灰底黑字／紫底選取）與深色（黑底白字／紫底選取）主題切換。
    - **自訂**：提供「文字顏色」、「背景顏色」與「選擇顏色」自訂，並於即時預覽右側提供「恢復預設」按鈕。
  - **即時預覽與系統主題分離**：改為單一即時預覽卡片（候選範例調整為 `1. 繁`、`2. 體`、`3. 简`、`4. 体`），即時反映所選字型、配色樣式與深淺主題；設定視窗本身則維持跟隨系統深淺外觀。
  - **設定檔匯出／匯入**：於 [src/shared/config_yaml.cpp](src/shared/config_yaml.cpp) 新增 `appearance_style`、`custom_text_color`、`custom_bg_color`、`custom_sel_bg_color` 之 YAML 序列化與解析支援。

---

## [0.3.9] - 2026-12-09

### 新增與改進
- **新增 macOS 版自動簽章與公證（Notarization）建置流程**：
  - 於 [.github/workflows/release.yml](.github/workflows/release.yml) 加入 Apple 程式碼簽章與公證設定（匯入暫時 Keychain、簽署 `ZZhuyin.app` 與 `.pkg` 安裝檔、執行公證並在結束後自動清理 Keychain）。
- **新增英文版 README 與專案網址更新**：
  - 新增英文版說明文件 [README.en.md](README.en.md) 並於 [README.md](README.md) 加入語言切換連結，同時將專案首頁與更新檢查網址統一更新為 `BuglifeStudio/ZZhuyin`。

### 授權變更
- **專案授權調整為純 Apache License 2.0（配合 Windows 免費開源簽章申請需求）**：
  - 移除 [LICENSE](LICENSE) 原先附加的 `Commons Clause License Condition v1.0`，改採 OSI 核可之純 **Apache License 2.0** 授權（同步更新 [README.md](README.md)、[README.en.md](README.en.md)、[CMakeLists.txt](CMakeLists.txt)、Linux 套件設定與 Windows / macOS / Linux 三平台「關於」分頁說明），以符合 Windows 免費開源程式碼簽章服務（如 SignPath Foundation）之授權資格規範。

### 問題修正
- **修正 Windows (TSF) 於 Chromium／Electron 切換焦點時重複改寫 `OPENCLOSE` 狀態的問題（Issue #2）**：
  - 於 [src/tsf/text_service.h](src/tsf/text_service.h) 與 [src/tsf/text_service.cpp](src/tsf/text_service.cpp) 將 `GUID_COMPARTMENT_KEYBOARD_DISABLED`（`in_disabled_context_`）與真正的密碼欄位（`IS_PASSWORD` / `ES_PASSWORD`）拆開處理；遇到 `KEYBOARD_DISABLED` 過渡 context 時僅隱藏候選／符號視窗並靜默放行按鍵，不再反覆修改 `native_mode_` 與寫入 `GUID_COMPARTMENT_KEYBOARD_OPENCLOSE`，避免在 Electron 切換焦點時引發多餘的 TSF compartment 震盪。

---

## [0.3.8] - 2026-12-09

### 新增與改進
- **工作列與狀態列圖示解析度提升至 `128×128`（Windows / Linux / macOS）**：
  - **Windows (TSF)**：於 [src/tsf/lang_bar.cpp](src/tsf/lang_bar.cpp) 將輸入狀態圖示畫布由 `64×64` 升級為 **`128×128`** 抗鋸齒圓角鍵帽設計（含超取樣字形遮罩與漸層鍵面），並更新 [src/tsf/zzhuyin.ico](src/tsf/zzhuyin.ico) 與 [tools/make_windows_ico.py](tools/make_windows_ico.py)。
  - **Linux (IBus)**：於 [tools/make_linux_icons.py](tools/make_linux_icons.py) 將 SVG 狀態圖示尺寸由 `64×64` 提升至 **`128×128`**（加入漸層鍵面並將簡體字元統一為 `簡`）。
- **macOS 改用預先產生的靜態 `Z` 圖示（取消執行時動態繪製）**：
  - 更新 [tools/make_macos_icons.py](tools/make_macos_icons.py)，直接由 Windows 品牌 `Z` 圖示（[src/tsf/zzhuyin.ico](src/tsf/zzhuyin.ico)）預先轉出靜態 `zzhuyin.icns` 與 HiDPI 選單列圖示 `zzhuyin_menu.tiff`（`16×16 @1x` + `32×32 @2x`）並納入 [src/macos/Resources/](src/macos/Resources/)；[CMakeLists.txt](CMakeLists.txt) 建置時直接複製資源至 `ZZhuyin.app/Contents/Resources/`，不再於編譯期或執行期動態產生圖示。
  - 移除執行時動態繪製模組 `src/macos/MacModeIcon.h`／`src/macos/MacModeIcon.mm`，於 [src/macos/Info.plist.in](src/macos/Info.plist.in) 與 [src/macos/ZZhuyinInputController.mm](src/macos/ZZhuyinInputController.mm) 維持單一「Z注音」輸入法模式（透過選單／設定切換繁簡體輸出），並更新 [tests/test_macos_bridge.mm](tests/test_macos_bridge.mm) 驗證靜態 HiDPI `.tiff` 資源載入，以及於 [installer/macos/postinstall](installer/macos/postinstall) 安裝後重啟 `TextInputMenuAgent` 以刷新圖示快取。

### 問題修正
- **修正候選字與相關字詞總筆數為 9 的倍數時無法循環翻頁的問題（Windows / macOS / Linux 三平台）**：
  - 修正 [src/core/candidate.cpp](src/core/candidate.cpp) `CandidateManager::PageDown()` 邊界條件，改以 `last_page_start = ((n - 1) / kPageSize) * kPageSize` 判斷是否已在最後一頁，解決 `libchewing-data` 詞庫上限 36 筆（4 頁）等滿頁情境下卡在最後一頁無法循環翻回第 1 頁的問題。
  - 於 [tests/test_candidate.cpp](tests/test_candidate.cpp) 新增 `T5_6_PaginationWrapExactMultipleOfPageSize` 單元測試驗證 36 筆與 18 筆滿頁循環翻頁。

---

## [0.3.7] - 2026-12-08

### 新增與改進
- **新增「相關字詞換頁鍵」設定（Windows / macOS / Linux 三平台同步）**：
  - 於核心引擎 [src/core/types.h](src/core/types.h) 與 [src/core/engine.cpp](src/core/engine.cpp) 新增 `AssociatePageKey`（預設 `Space`，可選 `Enter` 或 `Tab`），讓使用者在開啟「提示相關字詞」時可自訂相關字詞翻頁鍵（選擇 `Enter` 或 `Tab` 時單按 `Space` 不再攔截翻頁；無相關字詞視窗時 `Tab` 正常透傳）。
  - 於三平台「一般」設定分頁加入「**相關字詞換頁鍵**」下拉選單，僅在勾選「提示相關字詞」時顯示、取消勾選時自動隱藏，並完整支援 Registry／`NSUserDefaults`／YAML 設定檔持久化與單元測試。
- **新增「候選字」外觀設定分頁（Windows / macOS / Linux 三平台同步）**：
  - **共用設定與 YAML 匯出入**（[src/shared/config.h](src/shared/config.h)、[src/shared/config_yaml.cpp](src/shared/config_yaml.cpp)）：於 `UiConfig` 新增自訂候選字字型（`font_family`）、淺色主題背景／文字顏色（`light_bg_rgb`、`light_text_rgb`，預設 `#FCFCFC` / `#202020`）、深色主題背景／文字顏色（`dark_bg_rgb`、`dark_text_rgb`，預設 `#202020` / `#F0F0F0`）及 `ResetCandidateAppearance()`，支援 YAML 設定檔跨平台互通。
  - **Windows (TSF)**：於 [src/tsf/settings_dlg.cpp](src/tsf/settings_dlg.cpp) 新增「候選字」分頁（系統字型下拉選單、淺／深色 `ChooseColorW` 選色器、雙主題即時預覽與「還原預設」按鈕）及設定視窗底部「**套用(A)**」按鈕（不關閉視窗即時套用設定），並於 [src/tsf/config_reg.cpp](src/tsf/config_reg.cpp) 與 [src/tsf/candidate_wnd.cpp](src/tsf/candidate_wnd.cpp) 持久化與即時套用至候選字視窗。
  - **macOS (IMK)**：於 [src/macos/MacSettingsWindow.mm](src/macos/MacSettingsWindow.mm) 新增「候選字」分頁（系統字型下拉選單、原生 `NSColorWell` 選色器、雙主題即時預覽與「還原預設」按鈕）及底部「**套用**」按鈕，並於 [src/macos/MacConfigStore.mm](src/macos/MacConfigStore.mm) 與 [src/macos/MacCandidatePanel.mm](src/macos/MacCandidatePanel.mm) 持久化與即時套用。
  - **Linux (IBus / GTK4)**：於 [src/linux/setup/main.cpp](src/linux/setup/main.cpp) 新增「候選字」分頁（可搜尋 Pango 字型選單、淺／深色 `GtkColorButton` 選色器、Cairo 雙主題即時預覽與「還原預設」按鈕），完整持久化至 `config.yaml`。
  - 擴充 [tests/test_config_yaml.cpp](tests/test_config_yaml.cpp) 與 [tests/test_tsf_smoke.cpp](tests/test_tsf_smoke.cpp) 驗證候選字外觀設定的 YAML 與 Windows Registry 往返讀寫及一鍵還原預設值。
- **強化 Windows (TSF) 遠端桌面（RDP）與鎖定解鎖後狀態回復與診斷（Issue #2）**：
  - 於 [src/tsf/text_service.cpp](src/tsf/text_service.cpp) 的 `OnSetFocus` 主動重同步 `GUID_COMPARTMENT_KEYBOARD_OPENCLOSE` 與焦點 `ITfContext`，並監聽 `WM_WTSSESSION_CHANGE`（透過動態載入 `wtsapi32.dll` 註冊 `WTS_REMOTE_CONNECT`／`WTS_SESSION_UNLOCK` 等事件）於工作階段重連或解鎖時自動清理殘留組字並重建狀態。
  - 於 `ApplyOutput` 檢查 `RequestEditSession` 回傳結果，失敗時自動重置組字狀態並回傳未吃鍵（`*pfEaten = FALSE`），避免異常時吞鍵導致無法輸入。

---

## [0.3.6] - 2026-12-07

### 新增與改進
- **macOS (IMK) 與 Linux (IBus / GTK4) 補齊「關於」分頁與自動／手動檢查更新功能**：
  - **共用模組擴充**（[src/shared/update_checker.h](src/shared/update_checker.h)、[src/shared/update_checker.cpp](src/shared/update_checker.cpp)）：新增 `FormatDisplayVersion` 與 HTTP/1.1 回應及 `Transfer-Encoding: chunked` 解碼 `ExtractHttpResponseBody`。
  - **macOS (IMK / AppKit)**：
    - 新增 [src/macos/MacUpdateChecker.h](src/macos/MacUpdateChecker.h) / [src/macos/MacUpdateChecker.mm](src/macos/MacUpdateChecker.mm)，透過原生 `NSURLSession` 檢查 GitHub Releases、透過 `NSWorkspace` 開啟預設瀏覽器，並於 [src/macos/ZZhuyinInputController.mm](src/macos/ZZhuyinInputController.mm) `activateServer:` 觸發開機單次自動檢查（依 `kern.boottime` 與 `NSUserDefaults` 記錄，無網路 5 分鐘冷卻重試）。
    - 於 [src/macos/MacSettingsWindow.mm](src/macos/MacSettingsWindow.mm) 新增「關於」分頁與「檢查更新」按鈕。
  - **Linux (IBus / GTK4)**：
    - 新增 [src/linux/LinuxUpdateState.h](src/linux/LinuxUpdateState.h) / [src/linux/LinuxUpdateState.cpp](src/linux/LinuxUpdateState.cpp) 與 [src/linux/LinuxUpdateChecker.h](src/linux/LinuxUpdateChecker.h) / [src/linux/LinuxUpdateChecker.cpp](src/linux/LinuxUpdateChecker.cpp)，使用 `gio-2.0` TLS（並提供 `curl` 備援）查詢 GitHub Releases，透過 `/proc/sys/kernel/random/boot_id` 與 `$XDG_RUNTIME_DIR/zzhuyin-update-check.state` 控制每次開機單次自動檢查。
    - 於 [src/linux/ZZhuyinIBusEngine.cpp](src/linux/ZZhuyinIBusEngine.cpp) `OnEnable` 觸發背景自動檢查，並於 [src/linux/setup/main.cpp](src/linux/setup/main.cpp) 新增「關於」分頁、「檢查更新」按鈕與 `--notify-update` 原生 GTK4 更新提示視窗。
  - 擴充 [tests/test_update_checker.cpp](tests/test_update_checker.cpp)，新增版本格式化、HTTP chunked/plain 解析與 Linux boot session 狀態機測試。
- **新增專案開發規範 [AGENTS.md](AGENTS.md)**：明訂凡涉及 UI 或使用者互動的功能皆須同步實作於 Windows (TSF)、macOS (IMK) 與 Linux (IBus/GTK4) 三平台。

---

## [0.3.5] - 2026-12-06

### 新增與改進
- **Windows 版外觀主題新增「跟隨系統 (System)」並設為預設值**：
  - 於 [src/tsf/config_reg.h](src/tsf/config_reg.h) 與 [src/tsf/config_reg.cpp](src/tsf/config_reg.cpp) 實作 `IsSystemDarkTheme()`／`ResolveDarkTheme()`，讀取 Windows `HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize\AppsUseLightTheme` 並持久化 `ThemeMode`（預設為 `ThemeMode::System`，並向下相容舊版 `DarkTheme` 機碼）。
  - 於 [src/tsf/settings_dlg.cpp](src/tsf/settings_dlg.cpp) 外觀主題選單加入「跟隨系統 (System)」，切換主題、重設預設值與匯入 YAML 設定檔時皆即時同步解析系統深淺色主題。
- **工作列輸入狀態圖示升級為 64×64 高解析度並改回 `ㄅ`**：
  - 於 [src/tsf/lang_bar.cpp](src/tsf/lang_bar.cpp) 將 `RenderModeIcon` 畫布由 `32×32` 提升至 `64×64`（含外框、內緣與全形角標等比例放大，字級 `-46` 粗體並強化對比），在高 DPI 工作列下縮放更清晰。
  - 將繁體中文模式圖示與文字由 `繁` 改回 **`ㄅ`**（簡體維持 `簡`、英文維持 `英`）。
- **補上安裝程式與「新增或移除程式」圖示**：
  - 於 [installer/zzhuyin.iss](installer/zzhuyin.iss) 新增 `SetupIconFile=..\src\tsf\zzhuyin.ico` 與 `UninstallDisplayIcon={app}\zzhuyin_tsf.dll,0`，使安裝檔與 Windows「已安裝的應用程式」清單正確顯示 Z注音 圖示。

### 問題修正
- **修正全新 Windows 環境首次安裝後未自動出現在「已安裝的鍵盤」清單的問題**：
  - 於 [installer/zzhuyin.iss](installer/zzhuyin.iss) 將 `regsvr32` 註冊邏輯改由 `[Files]` 的 `AfterInstall: RegisterTsfDlls` 觸發（取代原本晚於 `[Run]` 執行的 `CurStepChanged(ssPostInstall)`），確保 `[Run]` 執行 `{sys}\WindowsPowerShell\v1.0\powershell.exe` `Set-WinUserLanguageList` 時 TSF TIP 已完成註冊。

---

## [0.3.4] - 2026-12-05

### 問題修正
- **修正 Windows 11 Start Menu 搜尋列候選字視窗被遮擋的問題**：
  - 於 [src/tsf/text_service.cpp](src/tsf/text_service.cpp) 新增 `ResolveHostOwnerHwnd()`，透過 `ITfContextView::GetWnd()`／`GetFocus()`／`GetActiveWindow()`／`GetForegroundWindow()` 取得同程序宿主頂層視窗（`GA_ROOT`）。
  - 於 [src/tsf/candidate_wnd.cpp](src/tsf/candidate_wnd.cpp) 與 [src/tsf/symbol_wnd.cpp](src/tsf/symbol_wnd.cpp) 新增 `EnsureWindowForOwner()`，以宿主視窗作為 `hWndParent` 建立或重建 `WS_POPUP`，使候選字視窗與符號小鍵盤繼承 `SearchHost.exe` 等 Immersive 視窗的 Z-order 層級，不再被開始功能表蓋住；並補上 `WM_NCDESTROY` 清理與 `OnSetFocus` 的 `EndUIElement()`。
- **修正重開機後偏好設定變回預設值的問題**：
  - 修正 [src/tsf/update_checker_win.cpp](src/tsf/update_checker_win.cpp) `OpenSessionStateKey()`：先以 `REG_OPTION_NON_VOLATILE` 開啟／建立父機碼 `HKCU\Software\ZZhuyin`，再建立揮發性子機碼 `SessionState`，避免當父機碼尚未存在時被誤標為揮發性機碼而於重開機後清空設定。
  - 強化 [src/tsf/config_reg.cpp](src/tsf/config_reg.cpp) `ConfigStore::Save()`：自動偵測並將誤建為揮發性的 `HKCU\Software\ZZhuyin` 重建為永久性機碼，並補上 `READ_CONTROL | WRITE_DAC` 存取權限以確保 AppContainer 讀取權限正常寫入。
- **修正首次安裝後未自動加入系統「已安裝的鍵盤」清單的問題**：
  - 修正 [installer/zzhuyin.iss](installer/zzhuyin.iss) `[Run]` 與 `[UninstallRun]` 區段中 Inno Setup 大括號跳脫語法（移除多餘的 `}}`），確保 PowerShell `Set-WinUserLanguageList` 指令正確執行。
- **修正 `CandidateListUIElement::Update` 編譯錯誤**：
  - 於 [src/tsf/ui_element.cpp](src/tsf/ui_element.cpp) 將 `view.highlight_index` 修正為 `view.selected_index`，並依 `view.page_start` 與 `view.has_selection` 換算分頁內索引。

---

## [0.3.3] - 2026-12-05

### 新增與改進
- **新增 GitHub Release 自動與手動檢查更新功能（Windows）**：
  - 新增跨平台共用模組（[src/shared/update_checker.h](src/shared/update_checker.h)、[src/shared/update_checker.cpp](src/shared/update_checker.cpp)），提供語意版本比對、GitHub Releases API（`/repos/zack709/ZZhuyin/releases/latest`）頂層欄位解析，以及 Release URL 安全性驗證。
  - 新增 Windows WinHTTP 檢查器（[src/tsf/update_checker_win.h](src/tsf/update_checker_win.h)、[src/tsf/update_checker_win.cpp](src/tsf/update_checker_win.cpp)）：
    - **設定「關於」分頁檢查更新**：於 [src/tsf/settings_dlg.cpp](src/tsf/settings_dlg.cpp) 加入「檢查更新(U)」按鈕與狀態提示，按下後於背景檢查 GitHub Releases，若有新版本則自動以預設瀏覽器開啟 Release 頁面。
    - **開機啟用自動檢查**：於 [src/tsf/text_service.cpp](src/tsf/text_service.cpp) `ActivateEx` 觸發非同步背景檢查；透過揮發性登錄機碼（`HKCU\Software\ZZhuyin\SessionState`）與具名 Mutex 確保每次開機／登入工作階段僅檢查一次（無網路時間隔 5 分鐘重試），自動略過鎖定畫面／UAC 與 AppContainer 程序，偵測到新版時提示並開啟 Release 頁面。
  - 新增 4 項更新檢查單元測試（[tests/test_update_checker.cpp](tests/test_update_checker.cpp)）。

---

## [0.3.2] - 2026-12-04

### 新增與改進
- **區分 Windows 工作列「品牌圖示」與「輸入狀態圖示」**：
  - 將 [src/tsf/zzhuyin.ico](src/tsf/zzhuyin.ico) 更新為多解析度（16 / 24 / 32 / 48 / 64 / 256 px）的**深青色圓角方塊＋白色 `Z`** 品牌徽章，解決安裝多個輸入法時工作列右下角出現兩個相同 `ㄅ` 圖示的問題，同時讓 `Win + Space` 切換清單更易辨識。
  - 重新設計 [src/tsf/lang_bar.cpp](src/tsf/lang_bar.cpp) 狀態圖示（改用抗鋸齒繪製），顯示 **`繁` / `簡` / `英`** 三種模式，並強化英文全／半形視覺區分：
    - 繁體中文：冰白底＋深青框 `繁`（全形時右下角帶琥珀金角標）
    - 簡體中文：暖米底＋赤陶框 `簡`（全形時右下角帶青色角標）
    - 英文（半形）：淺灰底＋深灰框 `英`
    - 英文（全形）：深藍灰反白底＋加粗亮琥珀金框＋暖白 `英`＋右下角琥珀金角標
  - 於工作列狀態圖示右鍵選單新增 **`全形模式 (Shift+Space)`** 勾選切換項目。
- **新增 `Shift + Space` 全形／半形切換快捷鍵**：
  - 於核心引擎 [src/core/engine.cpp](src/core/engine.cpp) 與 Windows TSF（[src/tsf/guids.h](src/tsf/guids.h)、[src/tsf/text_service.cpp](src/tsf/text_service.cpp)）支援以 `Shift + Space` 即時切換全形／半形（中、英文模式皆適用，且不誤觸單按 Shift 切換中英）。
- **新增「關於」設定分頁**：
  - 於「Z注音 設定」視窗（[src/tsf/settings_dlg.cpp](src/tsf/settings_dlg.cpp)、[CMakeLists.txt](CMakeLists.txt)）新增「關於」分頁，顯示品牌圖示、目前版本號、版權宣告（`Copyright © 2026 zack709 / Buglife Corporation`）與 `Apache License 2.0 + Commons Clause v1.0` 授權說明，並支援淺色／深色主題。

---

## [0.3.1] - 2026-12-03

### 新增與改進
- **新增 5 組 `Ctrl + Shift` 全形標點快捷鍵**（[src/core/key_mapper.cpp](src/core/key_mapper.cpp)，Windows / macOS / Linux 全平台同步支援）：
  - `Ctrl + Shift + :` → `：`（`U+FF1A`）
  - `Ctrl + Shift + ?` → `？`（`U+FF1F`）
  - `Ctrl + Shift + !` → `！`（`U+FF01`）
  - `Ctrl + Shift + {` → `｛`（`U+FF5B`）
  - `Ctrl + Shift + }` → `｝`（`U+FF5D`）

### 問題修正
- **修正部分 Windows 環境安裝後找不到 Z注音 鍵盤的問題**：
  - 於 [CMakeLists.txt](CMakeLists.txt) 改採靜態連結 MSVC Runtime（`/MT`），消除 `zzhuyin_tsf.dll` 對目標電腦 `MSVCP140.dll` / `VCRUNTIME140.dll` 的外部相依，避免缺少對應 VC++ 可轉散發套件時 `regsvr32` 靜默載入失敗。
  - 強化 [installer/zzhuyin.iss](installer/zzhuyin.iss)：在 `x64` 安裝時依序註冊 `x86` 與主 64 位元 TSF DLL、驗證 `regsvr32` 回傳碼與 `HKLM\SOFTWARE\Microsoft\CTF\TIP\...` 註冊表鍵存在（失敗時明確彈出錯誤提示），並優先將輸入法掛入 `zh-Hant*` / `zh-TW` 語言設定。

---

## [0.3.0] - 2026-12-01

### 新增與改進
- **新增 Linux（IBus / GTK4，Wayland & X11）原生輸入法**：
  - 共用純 C++20 核心引擎 `zzhuyin_core` 與跨平台 YAML 設定層 `zzhuyin_shared`，新增 Linux 橋接層（XKB / IBus 按鍵映射、UTF-16 ↔ UTF-8 含 Ext-B Surrogate Pairs 編解碼、XDG 路徑與字典優先序載入、原子化 `~/.config/zzhuyin/config.yaml` 儲存）。
  - 實作 `ibus-engine-zzhuyin`（`IBusEngine` 子類別）：支援組字 Preedit 底線、9 字分頁 `IBusLookupTable`（直／橫排、滑鼠選字、聯想詞預設不反白第一項 `cursor_visible = FALSE`）、左右 Shift 短按切換中英、`Super` 系統快捷鍵放行、密碼欄位保護（`set_content_type`）、OpenCC（`t2s.json`）／ICU 繁簡轉換、選配 `libcanberra` 提示音與 `GFileMonitor` 即時熱重載設定。
  - 整合桌面面板 `IBusPropList` 屬性選單（中／英、半／全形、繁／簡體、符號小鍵盤與開啟設定），並新增 [tools/make_linux_icons.py](tools/make_linux_icons.py) 產生 Freedesktop `hicolor` 向量 SVG 圖示（`ㄅ`／`简`／`英`）。
  - 新增獨立 GTK4 四頁籤設定程式 `ibus-setup-zzhuyin`（一般／進階／鍵盤含 Cairo 即時 5 排注音預覽／設定檔 YAML 匯出入與字庫管理）與 47 鍵視覺符號小鍵盤 `ibus-zzhuyin-symbol-ui`（透過本地 Unix Socket IPC 回傳上字，並選配支援 `gtk4-layer-shell` Wayland Overlay）。
- **Linux 多發行版打包與 CI/CD 自動化**：
  - 新增 [CMakeLists.txt](CMakeLists.txt) Linux `install()` 與 CPack `.deb` / `.rpm` 設定、`installer/linux/`（`postinst`/`postrm`、`ibus-zzhuyin.spec`、`PKGBUILD`）與本機安裝／移除腳本（`scripts/linux_install_local.sh`、`scripts/linux_uninstall.sh`）。
  - 擴充 [.github/workflows/release.yml](.github/workflows/release.yml) 新增 `build-linux-ibus-deb`（Ubuntu 24.04）與 `build-linux-ibus-rpm`（Fedora 41）並納入 GitHub Release 發佈產物。
  - 新增 Linux 橋接、會話、面板屬性、IPC 與 UI 模型單元測試（`zzhuyin_core_tests` 擴充至 52 項測試）。

---

## [0.2.0] - 2026-11-30

### 新增與改進
- **新增 macOS Universal 原生輸入法（Apple Silicon `arm64` + Intel `x86_64`）**：
  - 基於 **InputMethodKit（`IMKServer` / `IMKInputController`）** 實作原生 `ZZhuyin.app` 輸入法，共用純 C++20 核心引擎 `zzhuyin_core`，完整保留 Windows 7 傳統注音（「ㄅ半」）固定候選排序、4-Slot 亂序拼字、四種鍵盤配置（標準大千／倚天／IBM／精業）、9 字分頁、相關字詞（`Shift + 1`～`9`）與 Numpad 半形輸出規則。
  - 配合 macOS 系統原生的 ABC 輸入法切換習慣，macOS 版專注於中文注音輸入（移除輸入法內部中／英數切換與 Shift 短按切換，並放行 `Ctrl + Space` 與 `Command` 系統快捷鍵）。
  - 實作 **原生非搶焦點浮動候選字視窗**（`MacCandidatePanel`：直／橫排、100%～200% 字級、滑鼠選字、Retina 多螢幕游標定位防裁切）與 **`Control + Option + ,` 47 鍵全形標點符號小鍵盤**（`MacSymbolPanel`：支援拖曳、實體鍵與滑鼠點選，並修正 Chromium / Electron 應用程式呼叫符號表時漏出半形 `,` 的問題）。
  - 實作 **原生 4 頁籤設定視窗**（一般／進階／鍵盤即時 5 排注音預覽／設定檔 YAML 匯出與匯入）與「字元集設定」Sheet，並支援透過 `CFStringTransform` 即時輸出繁體／簡體中文；設定透過 `NSUserDefaults` 持久化並與 Windows 版 `.yaml` 設定檔互通。
  - 外觀主題新增 **「跟隨系統 (System)」** 預設模式（同時保留淺色／深色手動切換），設定視窗、候選字窗與符號小鍵盤皆隨 macOS 系統深淺模式即時同步。
  - 沿用 Windows 版原版彩色青綠 `ㄅ` 圖示產出 macOS `.icns` 與 HiDPI 選單列 `.tiff` 圖示。
- **跨平台共用設定層與 macOS 封裝／CI 自動化**：
  - 將 `PersistedConfig`、`UiConfig` 與 YAML 序列化抽離至平台無關共用模組 `src/shared/`。
  - 新增本機安裝／移除／封裝腳本（`scripts/macos_install_local.sh`、`scripts/macos_uninstall.sh`、`scripts/macos_package.sh`）與 `.pkg` `postinstall` 自動註冊機制（`TISRegisterInputSource` / `TISEnableInputSource`）。
  - 更新 `.github/workflows/release.yml`，新增 `build-macos-universal`（`macos-latest`）自動編譯測試並打包 `ZZhuyin-<版本>-macOS-Universal.pkg`，與 Windows 安裝檔一併發佈至 GitHub Release。

---

## [0.1.6] - 2026-11-29

### 新增與改進
- **簡體輸出模式工作列圖示區分**：
  - 當輸出字種設定為簡體中文時，工作列圖示改為暖橘／赤陶色系鍵帽搭配 `简` 字樣（全形狀態點改為高對比青綠色），與繁體中文的青綠色 `ㄅ`、英文模式的灰藍色 `英` 明顯區隔。
  - 更新工作列圖示 Tooltip 提示為「繁體中文／簡體中文」，並於透過右鍵選單或設定視窗切換字種時即時刷新圖示。
- **新增「忽略 Caps Lock 狀態」選項**：
  - 於「Z注音 設定」→「一般」分頁新增 `忽略 Caps Lock 狀態(L)` 核取方塊，並支援 Registry（`IgnoreCapsLock`）與 YAML 設定檔（`ignore_capslock`）匯出／匯入。
  - 勾選後在中文模式下將忽略 Caps Lock 開啟狀態，直接輸入英文字母仍可正常拼注音，按住 `Shift + 字母` 則維持輸出大寫英文字母；切換至英文模式時不影響 Caps Lock 原有行為。

### 問題修正
- **修正 x86 / IMM32 應用程式的 Shift 切換輸入模式**：
  - 透過 `OnTestKeyDown` / `OnTestKeyUp` 備援處理，修正在部分 32 位元與 IMM32 應用程式中無法以短按 Shift 切換中英文模式的問題。

---

## [0.1.5] - 2026-11-27

### 新增與改進
- **於系統鍵盤切換選單顯示 Z注音 圖示**：
  - 將與工作列一致的經典深青色鍵帽框「ㄅ」多尺寸圖示（`src/tsf/zzhuyin.ico`）透過資源檔（`src/tsf/zzhuyin_tsf.rc`）內嵌至 `zzhuyin_tsf.dll`，對應 TSF 註冊的 `IconIndex = 0`。
  - 在 Windows 11 `Win + 空白鍵` 鍵盤配置切換選單中直接顯示 Z注音 圖示，不再退回顯示「繁體」文字。
- **x64 安裝檔升級為 x64 / x86 合一安裝版**：
  - 更新 [installer/zzhuyin.iss](installer/zzhuyin.iss) 與 [.github/workflows/release.yml](.github/workflows/release.yml)，`ZZhuyin-Setup-<版本>-x64.exe` 現已同時包含 64 位元（`zzhuyin_tsf.dll`）與 32 位元相容元件（`x86\zzhuyin_tsf.dll`），並共用同一份 `zzhuyin.zdict`。
  - 在 64 位元 Windows 上執行一次安裝程式即可自動註冊 x64 與 x86 TSF 元件，同時支援 64 位元與 32 位元應用程式（解除安裝亦一併反註冊兩者）。
- **x86 與 x64 設定統一**：
  - 於 `ConfigStore` 讀寫 `HKEY_CURRENT_USER\Software\ZZhuyin` 時明確指定 `KEY_WOW64_64KEY`，確保 32 位元與 64 位元應用程式永遠共用同一份設定，不需重複設定。
- **設定視窗新增「設定檔」分頁（YAML 匯出／匯入）**：
  - 於「Z注音 設定」視窗新增第 4 個分頁「**設定檔**」，提供「**匯出(E)...**」與「**匯入(I)...**」按鈕，透過系統檔案選擇視窗將所有設定匯出為 `.yaml` 檔案備份，或從 `.yaml` 檔案還原設定。
- **不限文字輸入框皆可切換中文／英數模式**：
  - 透過 TSF `TF_PRESERVEDKEY`（`TF_MOD_LSHIFT | TF_MOD_ON_KEYUP`、`TF_MOD_RSHIFT | TF_MOD_ON_KEYUP`）註冊左／右 Shift 鍵，並將非編輯區（`GUID_COMPARTMENT_EMPTYCONTEXT`／`GUID_COMPARTMENT_KEYBOARD_DISABLED`）與實際密碼欄位區分，使桌面、檔案總管或任意非輸入框焦點下皆可直接以 `Shift`、`Ctrl + Space` 或工作列圖示切換中文／英數模式（實際密碼欄位仍會自動維持英文模式）。

---

## [0.1.4] - 2026-11-26

### 新增與改進
- **輸入法圖示右鍵選單新增「輸出字種」子選單**：
  - 在輸入法圖示右鍵選單與 TSF 選單中新增兩層選單「輸出字種」→「繁體」／「簡體」。
  - 依目前設定在「繁體」或「簡體」前方顯示打勾符號，點選即可即時切換輸出字種並同步儲存設定。

---

## [0.1.3] - 2026-11-24

### 新增與改進
- **新增 ARM64（Windows on ARM）建置與安裝檔打包支援**：
  - 更新 [installer/zzhuyin.iss](installer/zzhuyin.iss) 新增 `/DArch=arm64` 分支，可獨立產出 `ZZhuyin-Setup-<版本>-arm64.exe`。
  - 更新 [.github/workflows/release.yml](.github/workflows/release.yml) 新增 `Build Release arm64`（`vcvarsall.bat amd64_arm64` 交叉編譯）與 `Package arm64 Installer`，於 Release 同步發佈 ARM64 安裝檔。
  - 更新 [scripts/install.ps1](scripts/install.ps1) 在 ARM64 環境下自動偵測 `build-release-arm64`。
- **相關字詞預設不自動選取第一項**：
  - 彈出相關字詞（聯想詞）視窗時預設不反白／不預選第 1 個字詞；若未先以 `↑` / `↓` 選取，直接按 `Enter` 或 `Backspace` 會關閉聯想視窗並放行按鍵，不會自動上字第 1 個相關字詞（仍可使用 `Shift + 1`～`9` 或滑鼠直接點選）。
- **數字鍵盤（Numpad）固定輸出半形字元**：
  - 不論處於中文／英文模式或全形／半形模式，右側數字鍵盤區（`0`～`9`、`/`、`*`、`-`、`+`、`.`）一律輸出半形字元，不會被轉為全形字元或全形句號。

---

## [0.1.2] - 2026-11-22

### 新增與改進
- **密碼欄位自動切換英文模式**：偵測 TSF 停用／空上下文（`GUID_COMPARTMENT_KEYBOARD_DISABLED` / `GUID_COMPARTMENT_EMPTYCONTEXT`）、`InputScope`（`IS_PASSWORD` / `IS_NUMERIC_PASSWORD` / `IS_ALPHANUMERIC_PIN` / `IS_NUMERIC_PIN`）以及 Win32 `Edit` / `RichEdit` 密碼控制項（`ES_PASSWORD` / `EM_GETPASSWORDCHAR`）；進入密碼欄位時自動切換為英文模式並放行按鍵，離開密碼欄位後自動恢復原本的輸入模式。
- **更新安裝程式發行者名稱**：將 Inno Setup 安裝程式 `AppPublisher` 更新為 `Buglife Corporation`。

---

## [0.1.1] - 2026-11-22

### 新增功能
- **內嵌三頁籤「Z注音 設定」視窗**（直接內建於 `zzhuyin_tsf.dll`，不需額外執行檔，x64 / x86 皆支援）：
  - **一般**：預設輸入模式、候選字窗字型大小（100%～200%）、候選字窗方向（直排／橫排）、外觀主題、提示相關字詞、輸出字種與字元集設定。
  - **進階**：左右 Shift 鍵切換輸入模式、標點符號輸入、警告嗶聲提示與還原全部設定為預設值。
  - **鍵盤**：支援標準大千／倚天／IBM／精業鍵盤切換，並內建即時 5 排注音鍵盤預覽圖。
- **輸出字種切換（繁體字 / 简体字）**：選取「简体字 (S)」時，透過 Windows 原生 `LCMapStringEx` 即時轉換候選字、預覽字與上字結果。
- **Dark / Light Theme（深色／淺色主題）**：可於設定畫面即時切換深色與淺色外觀，同步套用於設定視窗（含 Windows 11 深色標題列）、字元集子視窗與浮動候選字視窗。
- **改版「字元集設定」子視窗**：採 `BIG5 字元 (I)` / `Unicode 字元 (U)` 單選切換，自動連動啟用／停用 CJK 擴充 A／B 區選項，並提供 HKSCS 與 CNS11643 選項。
- **`Ctrl + Alt + ,` 全形標點符號螢幕小鍵盤**：完整支援 Windows 7 經典 47 鍵全形標點與製表符號，可用實體鍵盤對應按鍵或滑鼠直接點選輸入（選完符號後自動關閉視窗），支援視窗拖曳、高 DPI 與 Dark / Light Theme 同步切換，亦可按 `Esc`／`Ctrl + Alt + ,`／`✕` 關閉。
- **系統設定整合**：實作 `ITfFnConfigure`，可從 Windows 設定 → 語言選項 → Z注音 → 鍵盤選項直接開啟設定畫面。

### 外觀與互動調整
- **全新配色經典方框「ㄅ」圖示**：保留傳統方框 `ㄅ` 造型，改採深青外框＋冰白底＋深青綠粗體 `ㄅ`（英文模式為岩灰 `英`），並同步套用於設定視窗標題列。
- **精簡右鍵選單與定位修正**：對系統匣圖示按右鍵改為彈出單一「設定值」選項，並修正對齊於工作列上緣、不再遮擋圖示。
- **修正設定畫面控制項底色**：統一所有文字標籤、核取方塊與單選按鈕的背景色與分頁底色，消除灰色方塊。

---

## [0.1.0] - 2026-11-22

### 初始版本
- 實作純 C++20 核心引擎（`zzhuyin_core`）與 Windows TSF COM 外殼（`zzhuyin_tsf.dll`，支援 x64 / x86）。
- 完整復刻 Windows 7 傳統注音（「ㄅ半」）行為：固定候選字排序（無動態學習）、4-Slot 亂序拼字與同類音覆蓋、唯一候選字自動上字、未選字繼續打字自動上 1 號字、不合法組合提示音並僅撤銷聲調。
- 支援四種鍵盤配置（標準大千、倚天、IBM、精業）、9 字分頁、相關字詞（`Shift+1..9`）、`Ctrl+Space` 與 `Left Shift` 短按切換中／英文、13 組標點快捷鍵。
- 支援雙字表後端（獨立 `.zdict` 格式與 Windows 7 `IMTCPH.IMD` / `lcptr.tbl` / `lcphrase.tbl`）與 Registry 設定持久化。
- 提供 `tools/build_zdict.py` 字表打包工具與 `scripts/install.ps1` / `uninstall.ps1` 一鍵安裝腳本。
