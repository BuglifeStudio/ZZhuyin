# Z注音（ZZhuyin）

**官方網站：** [https://buglifestudio.github.io/ZZhuyin/](https://buglifestudio.github.io/ZZhuyin/)  
**語言：** 繁體中文 | [English](README.en.md)

在 **Windows 10 / 11（x64 / ARM64 / x86，TSF）**、**macOS 12+ Universal（Apple Silicon `arm64` + Intel `x86_64`，InputMethodKit）** 與 **Linux（Wayland & X11，IBus + GTK4）** 上復刻 **Windows 7 傳統注音（「ㄅ半」）** 手感與規則的繁體中文輸入法。

本專案採 **純 C++20 核心邏輯層（`zzhuyin_core`）**、**跨平台設定與 YAML 序列化層（`zzhuyin_shared`）** 與 **各平台薄型原生外殼（Windows TSF COM / macOS InputMethodKit / Linux IBus + GTK4）** 分離設計，在三大桌面平台提供一致、流暢且穩定的傳統單字注音體驗。

---

## 核心特色

- **純靜態固定候選排序**：完全不啟用動態詞頻學習（MRU）或長句自動選字，選字順序永遠固定，保留最穩定的打字肌肉記憶。
- **4-Slot 亂序拼字與同類音覆蓋**：支援任意順序輸入聲母、介音、韻母與聲調，同槽位後鍵自動覆蓋前鍵；不合法注音組合時發出提示音並僅撤銷聲調，保留原聲／介／韻母。
- **流暢連續打字**：
  - 唯一候選字無條件自動上字。
  - 選字視窗開啟時，若未按數字鍵而直接繼續輸入下一個注音或標點，自動將目前反白字（預設 1 號字）上字並緊接著處理新按鍵。
  - 右側數字鍵盤區（`0`～`9`、`/`、`*`、`-`、`+`、`.`）不論在中／英文或全／半形模式下一律輸出半形字元。
- **四種內建鍵盤配置**：支援 **標準大千**、**倚天（ETen）**、**IBM**、**精業（Gin-Yieh）**，並於設定畫面提供即時 5 排注音鍵盤預覽圖。
- **經典 9 字分頁與相關字詞（聯想詞）**：
  - `1`～`9` 選字、`Space` / `PageDown` 循環翻頁、`PageUp` 不循環、`↑` / `↓` 首尾循環、`Esc` / `Backspace` 取消選字。
  - 啟用相關字詞時採 `Shift + 1`～`9` 或滑鼠點選，預設不自動預選第一項，並可於設定自訂**相關字詞換頁鍵**（預設 `Space`，可改為 `Enter` 或 `Tab`）；未選取時按下其他按鍵（如 `Backspace`、`Enter`、`Command` 等）會自動關閉聯想視窗並放行按鍵，裸按 `1`～`9` 則自動關閉聯想窗並開始新組字，不干擾大千鍵盤連續輸入。
- **中／英文與繁／簡體切換**：
  - **Windows**：支援 `Ctrl + Space`、`Left Shift` 短按（`< 401 ms`）或點擊系統匣 `ㄅ`／`英` 圖示切換中／英文（與 Windows `GUID_COMPARTMENT_KEYBOARD_OPENCLOSE` 雙向同步）。
  - **macOS**：遵循 macOS 原生輸入法體驗，英文輸入直接透過系統快速鍵切換至內建 **ABC**（`Control + Space` 與所有 `Command` 快捷鍵完整交還系統）；選單列採用靜態 `Z` 字圖示，點選即可快速切換 **「輸出簡體中文」**。
  - **Linux（IBus）**：支援 `Ctrl + Space`、`Left Shift` 短按（`< 401 ms`）或透過桌面面板 `ㄅ`／`简`／`英` 屬性選單切換中／英文、全半形與繁／簡體輸出（`Super` 快捷鍵與密碼欄位自動放行）。
- **全形標點符號小鍵盤與快捷鍵**：
  - 支援 47 鍵全形標點符號螢幕小鍵盤（Windows / Linux：`Ctrl + Alt + ,`；macOS：`Control + Option + ,`，支援滑鼠點選或實體鍵盤對應按鍵，選完自動關閉），以及 13 組標點快捷鍵。
- **原生設定視窗、深淺主題與跨平台設定檔**：
  - **Windows**：對右下角系統匣 `ㄅ` 圖示按右鍵 → **「設定值」**（或於 Windows 設定 → 語言選項 → Z注音 → 鍵盤選項）開啟設定視窗，設定儲存於 `HKCU\Software\ZZhuyin`。
  - **macOS**：點選選單列圖示 → **「Z注音 設定...」** 開啟原生設定視窗（含一般／候選字／進階／鍵盤／設定檔／關於分頁），設定儲存於 `NSUserDefaults`（`com.buglife.inputmethod.ZZhuyin`）。
  - **Linux（IBus）**：點選面板屬性選單 **「Z注音 設定...」** 或執行 `ibus-setup-zzhuyin` 開啟 GTK4 設定視窗，設定儲存於 `~/.config/zzhuyin/config.yaml` 並即時熱重載至引擎。
  - 支援 **跟隨系統（System）／淺色（Light）／深色（Dark）** 主題即時切換（macOS 預設跟隨系統深淺模式；Linux 候選視窗外觀隨桌面 IBus 面板主題）、自訂候選字字型與淺／深色背景／文字顏色、**繁體字／简体字** 輸出、**BIG5 / Unicode（Ext-A / Ext-B / HKSCS / CNS11643）** 字元集設定，並內建 **YAML 設定檔匯出／匯入**（Windows、macOS 與 Linux 設定檔完全互通）。
  - **自訂字庫相容**：預設內建開源 `zzhuyin.zdict`，亦相容 Windows 7 傳統注音字庫（`IMTCPH.IMD` / `LCPTR.TBL` / `LCPHRASE.TBL`）；macOS 使用者可置於 `~/Library/Application Support/ZZhuyin/`、Linux 使用者可置於 `~/.local/share/zzhuyin/` 目錄下優先載入。

---

## 安裝與移除

### Windows

#### 方式一：下載安裝檔（推薦）
前往 [GitHub Releases](https://github.com/BuglifeStudio/ZZhuyin/releases) 依系統架構下載對應的安裝程式：
- 64 位元 Windows（x64）：`ZZhuyin-Setup-<版本>-x64.exe`
- Windows on ARM（ARM64）：`ZZhuyin-Setup-<版本>-arm64.exe`
- 32 位元 Windows（或 64 位元系統上需支援 32 位元程式）：`ZZhuyin-Setup-<版本>-x86.exe`

執行安裝程式後即可透過 `Win + Space` 切換至 **「Z注音」**。
需要移除時，請直接至 **Windows 設定 → 應用程式 → 已安裝的應用程式** 尋找 **「Z注音」** 並點選「解除安裝」。

#### 方式二：本機手動建置安裝（開發者）
以 **系統管理員身分** 開啟 PowerShell：

```powershell
# 產生開源注音字表
python tools/build_zdict.py --fetch-chewing -o build-release/zzhuyin.zdict

# 安裝並註冊（x64 + x86）至 C:\Program Files\ZZhuyin
.\scripts\install.ps1 -ZDictPath .\build-release\zzhuyin.zdict

# 移除並解除註冊
.\scripts\uninstall.ps1
```

### macOS（Apple Silicon + Intel Universal）

#### 方式一：下載 `.pkg` 安裝檔（推薦）
前往 [GitHub Releases](https://github.com/BuglifeStudio/ZZhuyin/releases) 下載：
- macOS 12+ Universal（Apple Silicon / Intel 通用）：`ZZhuyin-<版本>-macOS-Universal.pkg`

雙擊 `.pkg` 即可安裝至 `/Library/Input Methods/ZZhuyin.app` 並自動完成輸入法註冊與啟用（若 macOS Gatekeeper 提示未驗證開發者，請對 `.pkg` 按右鍵 → **「打開」** 執行）。
若未立即出現於選單列，請至 **系統設定 → 鍵盤 → 文字輸入 → 輸入法 → 編輯...** 加入 **「Z注音」**，或重新登出並登入 macOS 一次。

需要移除時，可執行本專案移除腳本，或手動刪除 `/Library/Input Methods/ZZhuyin.app` 後重新登出登入：

```bash
# 移除系統安裝版本（加上 --purge 可一併清除個人偏好設定）
./scripts/macos_uninstall.sh --system
```

#### 方式二：本機手動建置安裝（開發者）

```bash
# 一鍵建置 Universal (arm64 + x86_64)、執行測試並安裝至 ~/Library/Input Methods/ZZhuyin.app
./scripts/macos_install_local.sh

# 移除本機使用者安裝版本
./scripts/macos_uninstall.sh
```

### Linux（IBus，Wayland & X11）

#### 方式一：下載發行版安裝套件（推薦）
前往 [GitHub Releases](https://github.com/BuglifeStudio/ZZhuyin/releases) 下載對應發行版套件：
- **Ubuntu / Debian（`.deb`）**：
  ```bash
  sudo apt install ./ibus-zzhuyin_<版本>_<架構>.deb
  ```
- **Fedora（`.rpm`）**：
  ```bash
  sudo dnf install ./ibus-zzhuyin-<版本>*.rpm
  ```
- **Arch Linux（`PKGBUILD`）**：
  使用 [installer/linux/PKGBUILD](installer/linux/PKGBUILD) 執行 `makepkg -si`。

安裝完成後請執行 `ibus restart`（或重新登入桌面工作階段），接著至 **設定 → 鍵盤 → 輸入來源 → 加入「中文（台灣）→ Z注音 (ZZhuyin)」** 即可使用（KDE Plasma 請確認已設定為使用 IBus 輸入法框架）。

#### 方式二：本機手動建置安裝（開發者）

```bash
# 一鍵建置、執行測試並安裝至 /usr/local（加上 --system 可安裝至 /usr）
./scripts/linux_install_local.sh

# 移除本機安裝（加上 --purge 可一併清除 ~/.config/zzhuyin 與 ~/.local/share/zzhuyin）
./scripts/linux_uninstall.sh
```

---

## 專案結構

```text
ZZhuyin/
├── CMakeLists.txt              # CMake 建置設定（Core、Shared、Tests、Windows TSF / macOS App / Linux IBus）
├── .github/workflows/
│   ├── pages.yml               # GitHub Actions 自動部署介紹官網至 GitHub Pages
│   └── release.yml             # GitHub Actions 自動編譯 Windows、macOS Universal 與 Linux (.deb / .rpm) 並發佈 Release
├── docs/
│   └── site/                   # Z注音官方介紹網站靜態檔案（HTML / CSS / JS）
├── installer/
│   ├── zzhuyin.iss             # Windows Inno Setup 安裝腳本（x64 / arm64 / x86）
│   ├── macos/
│   │   └── postinstall         # macOS .pkg 安裝後自動註冊並啟用輸入法腳本
│   └── linux/                  # Linux 套件腳本與設定（postinst/postrm、ibus-zzhuyin.spec、PKGBUILD）
├── src/
│   ├── core/                   # zzhuyin_core（純標準 C++20，零平台／UI 相依）
│   │   ├── types.h             # 16-bit 注音編碼、事件與設定結構
│   │   ├── key_mapper.*        # 4 種鍵盤配置、標點快捷鍵與 47 鍵符號表
│   │   ├── composer.*          # 4-Slot 亂序組字與覆蓋
│   │   ├── candidate.*         # 9 字分頁與邊界循環邏輯
│   │   ├── zdict.*             # .zdict (ZZDICT01) 字典讀取器
│   │   ├── imechlex_dict.*     # Windows 7 IMTCPH.IMD / LCPTR.TBL 相容讀取器
│   │   └── engine.*            # 核心輸入狀態機
│   ├── shared/                 # zzhuyin_shared（跨平台設定結構與 YAML 匯出／匯入）
│   │   ├── config.h            # ThemeMode / UiConfig / PersistedConfig
│   │   └── config_yaml.cpp     # Windows、macOS 與 Linux 互通之 YAML 序列化器
│   ├── tsf/                    # zzhuyin_tsf.dll（Windows TSF COM 外殼）
│   │   ├── dll_main.cpp        # COM 工廠與 RegSvr32 註冊
│   │   ├── text_service.*      # ITfTextInputProcessorEx / KeyEventSink / CompartmentSink / FnConfigure
│   │   ├── candidate_wnd.*     # 高 DPI 雙緩衝浮動候選視窗（直／橫排、深淺主題）
│   │   ├── symbol_wnd.*        # Ctrl+Alt+, 全形標點符號螢幕小鍵盤（深淺主題）
│   │   ├── settings_dlg.*      # 內嵌設定視窗（一般／進階／鍵盤／設定檔、深淺主題）
│   │   ├── lang_bar.*          # 系統匣ㄅ／英圖示與右鍵「設定值」選單
│   │   ├── display_attr.*      # 組字虛線底線屬性
│   │   └── config_reg.*        # Registry 設定持久化
│   └── macos/                  # ZZhuyin.app（macOS InputMethodKit 原生外殼）
│       ├── main.mm             # IMKServer 進入點與 --register / --register-and-enable
│       ├── ZZhuyinInputController.* # IMKInputController（事件處理、選單、繁簡圖示切換）
│       ├── MacBridge.*         # UTF-16 橋接、NSEvent 轉譯、CFStringTransform 繁轉簡、字庫載入
│       ├── MacKeyMap.*         # Carbon kVK_* 至核心按鍵映射
│       ├── MacCandidatePanel.* # 非搶焦浮動候選視窗（Retina 多螢幕定位、深淺／跟隨系統主題）
│       ├── MacSymbolPanel.*    # Control+Option+, 全形標點符號螢幕小鍵盤
│       ├── MacSettingsWindow.* # 原生設定視窗（一般／候選字／進階／鍵盤／設定檔／關於）
│       ├── MacConfigStore.*    # NSUserDefaults 持久化與系統主題解析
│       ├── MacUpdateChecker.*  # GitHub Releases 更新檢查
│       └── Info.plist.in       # InputMethodKit / TIS 宣告設定
│   └── linux/                  # Linux IBus 引擎與 GTK4 UI
│       ├── main.cpp            # ibus-engine-zzhuyin 進入點（--ibus）
│       ├── ZZhuyinIBusEngine.* # IBusEngine 子類別、LookupTable、PropList、GFileMonitor、IPC
│       ├── LinuxKeyMap.*       # XKB / IBus keyval 至核心按鍵映射
│       ├── LinuxUtf8.*         # UTF-16 <-> UTF-8 無損編解碼（含 Surrogate Pairs）
│       ├── LinuxPaths.*        # XDG Config/Data 與系統字典路徑解析
│       ├── LinuxConfigStore.*  # YAML 原子讀寫持久化
│       ├── LinuxTextConverter.*# OpenCC / ICU 繁簡轉換
│       ├── LinuxEngineSession.*# 無 GUI 核心會話封裝
│       ├── LinuxPanelState.*   # 面板屬性狀態計算與動作處理
│       ├── LinuxIpc.*          # 本地 Unix Socket IPC 協定與用戶端
│       ├── LinuxUiModels.*     # 5 排鍵盤預覽與 47 鍵符號佈局模型
│       ├── zzhuyin.xml.in      # IBus component 描述檔範本
│       ├── setup/main.cpp      # ibus-setup-zzhuyin（GTK4 設定程式 + Cairo 預覽）
│       └── symbol_ui/main.cpp  # ibus-zzhuyin-symbol-ui（GTK4 47 鍵視覺符號小鍵盤）
├── tests/                      # 核心、YAML、按鍵映射、macOS Bridge、Linux 橋接與 TSF COM 測試
├── tools/
│   ├── build_zdict.py          # .zdict 字表編譯打包工具（支援 libchewing-data 與 TSV）
│   ├── make_windows_ico.py     # Windows 品牌 Z 圖示與工作列模式 .ico 產生腳本
│   ├── make_macos_icons.py     # macOS 靜態 zzhuyin.icns 與 HiDPI zzhuyin_menu.tiff 產生腳本
│   └── make_linux_icons.py     # Linux Freedesktop hicolor SVG/PNG 圖示產生腳本
└── scripts/
    ├── install.ps1             # Windows 本機開發用安裝腳本
    ├── uninstall.ps1           # Windows 本機開發用移除腳本
    ├── macos_install_local.sh  # macOS 本機一鍵編譯、測試與安裝腳本
    ├── macos_package.sh        # macOS Universal .pkg 打包腳本
    ├── macos_uninstall.sh      # macOS 移除腳本（支援使用者與系統目錄）
    ├── linux_install_local.sh  # Linux 本機一鍵編譯、測試與安裝腳本
    └── linux_uninstall.sh      # Linux 移除腳本（支援 --system 與 --purge）
```

---

## 建置與測試

### Windows（x64 / ARM64 / x86）

#### 環境需求
- Windows 10 / 11
- Visual Studio 2022（或 Visual Studio Build Tools 2022，含 MSVC C++20、CMake、Ninja、Windows SDK）
- Python 3.10+（打包字表用）
- Inno Setup 6（選配，於本機打包 `.exe` 安裝檔用）

#### 編譯與測試

```bat
:: 建置 x64 Release 並執行測試
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
ctest --test-dir build-release --output-on-failure

:: 建置 ARM64 Release（需於 Visual Studio Installer 勾選 MSVC C++ ARM64 建置工具）
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" amd64_arm64
cmake -B build-release-arm64 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=ARM64
cmake --build build-release-arm64

:: 建置 x86 Release 並執行測試
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat"
cmake -B build-release-x86 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release-x86
ctest --test-dir build-release-x86 --output-on-failure
```

### macOS Universal（Apple Silicon + Intel）

#### 環境需求
- macOS 12+
- Xcode Command Line Tools（Clang C++20 / Objective-C++）
- CMake 3.20+、Python 3.10+（選配安裝 `Pillow` 以產生最佳品質圖示）

#### 編譯、測試與打包

```bash
# 一鍵建置 Universal (arm64 + x86_64)、執行測試並安裝至 ~/Library/Input Methods/ZZhuyin.app
./scripts/macos_install_local.sh

# 打包 Universal .pkg 安裝檔（支援 --app-sign-identity / --pkg-sign-identity / --notarize-profile）
./scripts/macos_package.sh --app build-macos-release/ZZhuyin.app --out-dir dist --no-dmg

# 移除本機安裝
./scripts/macos_uninstall.sh
```

### Linux（IBus）

#### 環境需求
- GCC 11+ / Clang 14+（C++20）、CMake 3.20+、Ninja、pkg-config、Python 3.10+
- 開發套件：`libibus-1.0-dev`、`libgtk-4-dev`、`libopencc-dev`（Ubuntu/Debian）或 `ibus-devel`、`gtk4-devel`、`opencc-devel`（Fedora）
- 選配：`libcanberra-dev`（提示音）、`libgtk4-layer-shell-dev`（Wayland wlroots 置頂符號鍵盤）

#### 編譯、測試與打包

```bash
# 產生開源字表
python3 tools/build_zdict.py --fetch-chewing -o dist/zzhuyin.zdict

# 編譯與執行測試
cmake -B build-linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build-linux-release --parallel
ctest --test-dir build-linux-release --output-on-failure

# 打包 .deb 或 .rpm
cpack -G DEB --config build-linux-release/CPackConfig.cmake -B dist
```

### 產生字表（`.zdict`）

```bash
# 自動下載開源 libchewing-data 並打包為 zzhuyin.zdict
python3 tools/build_zdict.py --fetch-chewing -o build-release/zzhuyin.zdict

# 或從自訂 UTF-8 TSV 純文字字表編譯
# TSV 格式：<注音音節>\t<單一漢字>[\t<旗標hex，預設0x02 Big5>]
python3 tools/build_zdict.py --from-text words.tsv --assoc-text assoc.tsv -o build-release/zzhuyin.zdict
```

---

## 授權條款

- 本專案程式碼採用 **Apache License 2.0** 授權，詳見 [LICENSE](LICENSE)。
- Release 安裝檔內建之開源字詞庫資料來自 [libchewing-data](https://codeberg.org/chewing/libchewing-data)（LGPL-2.1-or-later）。
