# ZZhuyin (Z注音)

**Language:** [繁體中文](README.md) | English

A Traditional Chinese Input Method Editor (IME) that recreates the feel and rules of the classic **Windows 7 Traditional Zhuyin ("ㄅ半")** on **Windows 10 / 11 (x64 / ARM64 / x86, TSF)**, **macOS 12+ Universal (Apple Silicon `arm64` + Intel `x86_64`, InputMethodKit)**, and **Linux (Wayland & X11, IBus + GTK4)**.

This project separates a **pure C++20 core logic layer (`zzhuyin_core`)**, a **cross-platform configuration & YAML serialization layer (`zzhuyin_shared`)**, and **thin native platform shells (Windows TSF COM / macOS InputMethodKit / Linux IBus + GTK4)** to deliver a consistent, responsive, and reliable classic single-character Zhuyin experience across all three major desktop platforms.

---

## Key Features

- **Pure Static Candidate Ordering**: Completely disables dynamic frequency learning (MRU) and sentence-level auto-selection. Candidate order never changes, preserving consistent typing muscle memory.
- **4-Slot Out-of-Order Composition & Same-Slot Overwrite**: Supports entering initials, medials, finals, and tones in any order. Pressing another key in the same slot automatically overwrites the previous one; invalid Zhuyin combinations play an alert sound and revert only the tone while preserving the existing initial/medial/final.
- **Smooth Continuous Typing**:
  - Single-candidate syllables are committed automatically without confirmation.
  - When the candidate window is open, typing the next Zhuyin key or punctuation directly (instead of pressing a number key) automatically commits the currently highlighted candidate (defaulting to #1) and immediately processes the new keystroke.
  - The numeric keypad (`0`–`9`, `/`, `*`, `-`, `+`, `.`) always outputs half-width characters regardless of Chinese/English or Full/Half-width mode.
- **Four Built-in Keyboard Layouts**: Supports **Standard Daqian (大千)**, **ETen (倚天)**, **IBM**, and **Gin-Yieh (精業)**, with a live 5-row Zhuyin keyboard preview in the settings window.
- **Classic 9-Candidate Pagination & Associated Phrases**:
  - `1`–`9` to select a candidate, `Space` / `PageDown` to cycle forward, `PageUp` to go back (non-wrapping), `↑` / `↓` to wrap between first and last items, and `Esc` / `Backspace` to cancel selection.
  - When Associated Phrases are enabled, use `Shift + 1`–`9` or click to select; no item is pre-selected by default. Pressing other keys (such as `Backspace`, `Enter`, `Command`, etc.) without selecting automatically closes the associated-phrase window and passes the key through, while pressing `1`–`9` directly closes it and starts a new composition—never interfering with continuous Daqian typing.
- **Chinese/English & Traditional/Simplified Switching**:
  - **Windows**: Supports `Ctrl + Space`, a short press of `Left Shift` (`< 401 ms`), or clicking the system tray `ㄅ` / `英` icon to toggle Chinese/English mode (two-way sync with Windows `GUID_COMPARTMENT_KEYBOARD_OPENCLOSE`).
  - **macOS**: Follows native macOS IME conventions—switch to the built-in **ABC** input source via system shortcuts for English (`Control + Space` and all `Command` shortcuts are passed directly to macOS); click the menu bar icon to quickly toggle **"Output Simplified Chinese"**, dynamically switching the colored `ㄅ` (Traditional) / `简` (Simplified) icon.
  - **Linux (IBus)**: Supports `Ctrl + Space`, a short press of `Left Shift` (`< 401 ms`), or the desktop panel `ㄅ` / `简` / `英` property menu to toggle Chinese/English, Full/Half-width, and Traditional/Simplified output (`Super` shortcuts and password fields are passed through automatically).
- **Full-Width Punctuation Keypad & Shortcuts**:
  - Includes a 47-key on-screen full-width punctuation keypad (Windows / Linux: `Ctrl + Alt + ,`; macOS: `Control + Option + ,`, supporting mouse clicks or physical key presses and auto-closing after selection), plus 13 punctuation shortcuts.
- **Native Settings Window, Light/Dark Themes & Cross-Platform Config**:
  - **Windows**: Right-click the system tray `ㄅ` icon → **"Settings"** (or Windows Settings → Language Options → ZZhuyin → Keyboard Options) to open the settings window. Settings are stored in `HKCU\Software\ZZhuyin`.
  - **macOS**: Click the menu bar `ㄅ` / `简` icon → **"ZZhuyin Settings..."** to open the native 4-tab settings window (General / Advanced / Keyboard / Profile). Settings are stored in `NSUserDefaults` (`com.buglife.inputmethod.ZZhuyin`).
  - **Linux (IBus)**: Click **"ZZhuyin Settings..."** in the panel property menu or run `ibus-setup-zzhuyin` to open the GTK4 4-tab settings window. Settings are stored in `~/.config/zzhuyin/config.yaml` and hot-reloaded into the engine immediately.
  - Supports instant switching between **System / Light / Dark** themes (macOS follows system appearance by default; Linux candidate window appearance follows the desktop IBus panel theme), **Traditional / Simplified Chinese** output, **BIG5 / Unicode (Ext-A / Ext-B / HKSCS / CNS11643)** character sets, and built-in **YAML configuration export/import** (fully interoperable across Windows, macOS, and Linux).
  - **Custom Dictionary Compatibility**: Ships with the open-source `zzhuyin.zdict`, and is also compatible with Windows 7 Traditional Zhuyin dictionary files (`IMTCPH.IMD` / `LCPTR.TBL` / `LCPHRASE.TBL`). Place custom files in `~/Library/Application Support/ZZhuyin/` on macOS or `~/.local/share/zzhuyin/` on Linux to load them with priority.

---

## Installation & Uninstallation

### Windows

#### Option 1: Download Installer (Recommended)
Download the installer matching your architecture from [GitHub Releases](https://github.com/BuglifeStudio/ZZhuyin/releases):
- 64-bit Windows (x64): `ZZhuyin-Setup-<version>-x64.exe`
- Windows on ARM (ARM64): `ZZhuyin-Setup-<version>-arm64.exe`
- 32-bit Windows (or 32-bit app support on 64-bit Windows): `ZZhuyin-Setup-<version>-x86.exe`

After running the installer, press `Win + Space` to switch to **"Z注音" (ZZhuyin)**.
To uninstall, go to **Windows Settings → Apps → Installed apps**, find **"Z注音"**, and click **Uninstall**.

#### Option 2: Build & Install Locally (Developers)
Open PowerShell as **Administrator**:

```powershell
# Generate the open-source Zhuyin dictionary
python tools/build_zdict.py --fetch-chewing -o build-release/zzhuyin.zdict

# Install and register (x64 + x86) to C:\Program Files\ZZhuyin
.\scripts\install.ps1 -ZDictPath .\build-release\zzhuyin.zdict

# Uninstall and unregister
.\scripts\uninstall.ps1
```

### macOS (Apple Silicon + Intel Universal)

#### Option 1: Download `.pkg` Installer (Recommended)
Download from [GitHub Releases](https://github.com/BuglifeStudio/ZZhuyin/releases):
- macOS 12+ Universal (Apple Silicon / Intel): `ZZhuyin-<version>-macOS-Universal.pkg`

Double-click the `.pkg` to install to `/Library/Input Methods/ZZhuyin.app` and automatically register and enable the input method (if macOS Gatekeeper warns about an unidentified developer, right-click the `.pkg` → **"Open"**).
If it does not appear in the menu bar immediately, go to **System Settings → Keyboard → Text Input → Input Sources → Edit...** to add **"Z注音"**, or log out and log back into macOS once.

To uninstall, run the uninstall script or manually delete `/Library/Input Methods/ZZhuyin.app` and log out/in:

```bash
# Uninstall system installation (add --purge to also remove user preferences)
./scripts/macos_uninstall.sh --system
```

#### Option 2: Build & Install Locally (Developers)

```bash
# Build Universal (arm64 + x86_64), run tests, and install to ~/Library/Input Methods/ZZhuyin.app
./scripts/macos_install_local.sh

# Uninstall local user installation
./scripts/macos_uninstall.sh
```

### Linux (IBus, Wayland & X11)

#### Option 1: Download Distribution Package (Recommended)
Download the package for your distribution from [GitHub Releases](https://github.com/BuglifeStudio/ZZhuyin/releases):
- **Ubuntu / Debian (`.deb`)**:
  ```bash
  sudo apt install ./ibus-zzhuyin_<version>_<arch>.deb
  ```
- **Fedora (`.rpm`)**:
  ```bash
  sudo dnf install ./ibus-zzhuyin-<version>*.rpm
  ```
- **Arch Linux (`PKGBUILD`)**:
  Use [installer/linux/PKGBUILD](installer/linux/PKGBUILD) and run `makepkg -si`.

After installation, run `ibus restart` (or log out and back into your desktop session), then go to **Settings → Keyboard → Input Sources → Add "Chinese (Taiwan) → Z注音 (ZZhuyin)"** (on KDE Plasma, make sure IBus is selected as the active input method framework).

#### Option 2: Build & Install Locally (Developers)

```bash
# Build, run tests, and install to /usr/local (add --system to install to /usr)
./scripts/linux_install_local.sh

# Uninstall local installation (add --purge to also remove ~/.config/zzhuyin and ~/.local/share/zzhuyin)
./scripts/linux_uninstall.sh
```

---

## Project Structure

```text
ZZhuyin/
├── CMakeLists.txt              # CMake build configuration (Core, Shared, Tests, Windows TSF / macOS App / Linux IBus)
├── .github/workflows/
│   └── release.yml             # GitHub Actions workflow for building & publishing Windows, macOS Universal, and Linux (.deb / .rpm) releases
├── installer/
│   ├── zzhuyin.iss             # Windows Inno Setup script (x64 / arm64 / x86)
│   ├── macos/
│   │   └── postinstall         # macOS .pkg post-install script to register & enable the input method
│   └── linux/                  # Linux packaging scripts & specs (postinst/postrm, ibus-zzhuyin.spec, PKGBUILD)
├── src/
│   ├── core/                   # zzhuyin_core (pure standard C++20, zero platform/UI dependencies)
│   │   ├── types.h             # 16-bit Zhuyin encoding, events, and configuration structs
│   │   ├── key_mapper.*        # 4 keyboard layouts, punctuation shortcuts, and 47-key symbol table
│   │   ├── composer.*          # 4-slot out-of-order composition & slot overwrite
│   │   ├── candidate.*         # 9-candidate pagination & boundary wrap-around logic
│   │   ├── zdict.*             # .zdict (ZZDICT01) dictionary reader
│   │   ├── imechlex_dict.*     # Windows 7 IMTCPH.IMD / LCPTR.TBL compatibility reader
│   │   └── engine.*            # Core input state machine
│   ├── shared/                 # zzhuyin_shared (cross-platform config structs & YAML export/import)
│   │   ├── config.h            # ThemeMode / UiConfig / PersistedConfig
│   │   └── config_yaml.cpp     # Interoperable YAML serializer for Windows, macOS, and Linux
│   ├── tsf/                    # zzhuyin_tsf.dll (Windows TSF COM shell)
│   │   ├── dll_main.cpp        # COM factory & RegSvr32 registration
│   │   ├── text_service.*      # ITfTextInputProcessorEx / KeyEventSink / CompartmentSink / FnConfigure
│   │   ├── candidate_wnd.*     # High-DPI double-buffered floating candidate window (vertical/horizontal, light/dark)
│   │   ├── symbol_wnd.*        # Ctrl+Alt+, on-screen full-width punctuation keypad (light/dark)
│   │   ├── settings_dlg.*      # Built-in settings window (General / Advanced / Keyboard / Profile, light/dark)
│   │   ├── lang_bar.*          # System tray ㄅ/英 icon & right-click "Settings" menu
│   │   ├── display_attr.*      # Dotted underline composition display attributes
│   │   └── config_reg.*        # Registry config persistence
│   └── macos/                  # ZZhuyin.app (macOS InputMethodKit native shell)
│       ├── main.mm             # IMKServer entry point & --register / --register-and-enable
│       ├── ZZhuyinInputController.* # IMKInputController (event handling, menu, Trad/Simp icon switching)
│       ├── MacBridge.*         # UTF-16 bridge, NSEvent translation, CFStringTransform Trad-to-Simp, dictionary loading
│       ├── MacKeyMap.*         # Carbon kVK_* to core key mapping
│       ├── MacCandidatePanel.* # Non-activating floating candidate panel (Retina multi-display positioning, light/dark/system)
│       ├── MacSymbolPanel.*    # Control+Option+, on-screen full-width punctuation keypad
│       ├── MacSettingsWindow.* # Native 4-tab settings window (General / Advanced / Keyboard / Profile)
│       ├── MacConfigStore.*    # NSUserDefaults persistence & system appearance resolution
│       ├── MacModeIcon.*       # AppKit vector status icon rendering
│       └── Info.plist.in       # InputMethodKit / TIS configuration
│   └── linux/                  # Linux IBus engine & GTK4 UI
│       ├── main.cpp            # ibus-engine-zzhuyin entry point (--ibus)
│       ├── ZZhuyinIBusEngine.* # IBusEngine subclass, LookupTable, PropList, GFileMonitor, IPC
│       ├── LinuxKeyMap.*       # XKB / IBus keyval to core key mapping
│       ├── LinuxUtf8.*         # Lossless UTF-16 <-> UTF-8 codec (including surrogate pairs)
│       ├── LinuxPaths.*        # XDG Config/Data & system dictionary path resolution
│       ├── LinuxConfigStore.*  # Atomic YAML config persistence
│       ├── LinuxTextConverter.*# OpenCC / ICU Traditional-Simplified conversion
│       ├── LinuxEngineSession.*# Headless core session wrapper
│       ├── LinuxPanelState.*   # Panel property state calculation & action handling
│       ├── LinuxIpc.*          # Local Unix socket IPC protocol & client
│       ├── LinuxUiModels.*     # 5-row keyboard preview & 47-key symbol layout models
│       ├── zzhuyin.xml.in      # IBus component descriptor template
│       ├── setup/main.cpp      # ibus-setup-zzhuyin (GTK4 4-tab settings app + Cairo preview)
│       └── symbol_ui/main.cpp  # ibus-zzhuyin-symbol-ui (GTK4 47-key visual symbol keypad)
├── tests/                      # Core, YAML, keymap, macOS Bridge, Linux bridge, and TSF COM tests
├── tools/
│   ├── build_zdict.py          # .zdict compiler/packer (supports libchewing-data and TSV)
│   ├── make_macos_icons.py     # macOS .icns & HiDPI colored menu bar icon (ㄅ / 简) generator
│   └── make_linux_icons.py     # Linux Freedesktop hicolor SVG/PNG icon generator
└── scripts/
    ├── install.ps1             # Windows local dev install script
    ├── uninstall.ps1           # Windows local dev uninstall script
    ├── macos_install_local.sh  # macOS one-step local build, test & install script
    ├── macos_package.sh        # macOS Universal .pkg packaging script
    ├── macos_uninstall.sh      # macOS uninstall script (user & system directories)
    ├── linux_install_local.sh  # Linux one-step local build, test & install script
    └── linux_uninstall.sh      # Linux uninstall script (supports --system and --purge)
```

---

## Building & Testing

### Windows (x64 / ARM64 / x86)

#### Prerequisites
- Windows 10 / 11
- Visual Studio 2022 (or Visual Studio Build Tools 2022 with MSVC C++20, CMake, Ninja, Windows SDK)
- Python 3.10+ (for building the dictionary)
- Inno Setup 6 (optional, for packaging `.exe` installers locally)

#### Build & Test

```bat
:: Build x64 Release and run tests
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
ctest --test-dir build-release --output-on-failure

:: Build ARM64 Release (requires MSVC C++ ARM64 build tools in Visual Studio Installer)
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" amd64_arm64
cmake -B build-release-arm64 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=ARM64
cmake --build build-release-arm64

:: Build x86 Release and run tests
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat"
cmake -B build-release-x86 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release-x86
ctest --test-dir build-release-x86 --output-on-failure
```

### macOS Universal (Apple Silicon + Intel)

#### Prerequisites
- macOS 12+
- Xcode Command Line Tools (Clang C++20 / Objective-C++)
- CMake 3.20+, Python 3.10+ (optionally install `Pillow` for optimal icon generation)

#### Build, Test & Package

```bash
# Build Universal (arm64 + x86_64), run tests, and install to ~/Library/Input Methods/ZZhuyin.app
./scripts/macos_install_local.sh

# Package Universal .pkg installer (supports --app-sign-identity / --pkg-sign-identity / --notarize-profile)
./scripts/macos_package.sh --app build-macos-release/ZZhuyin.app --out-dir dist --no-dmg

# Uninstall local installation
./scripts/macos_uninstall.sh
```

### Linux (IBus)

#### Prerequisites
- GCC 11+ / Clang 14+ (C++20), CMake 3.20+, Ninja, pkg-config, Python 3.10+
- Development packages: `libibus-1.0-dev`, `libgtk-4-dev`, `libopencc-dev` (Ubuntu/Debian) or `ibus-devel`, `gtk4-devel`, `opencc-devel` (Fedora)
- Optional: `libcanberra-dev` (alert sound), `libgtk4-layer-shell-dev` (Wayland wlroots always-on-top symbol keypad)

#### Build, Test & Package

```bash
# Generate the open-source dictionary
python3 tools/build_zdict.py --fetch-chewing -o dist/zzhuyin.zdict

# Build and run tests
cmake -B build-linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build-linux-release --parallel
ctest --test-dir build-linux-release --output-on-failure

# Package .deb or .rpm
cpack -G DEB --config build-linux-release/CPackConfig.cmake -B dist
```

### Generating the Dictionary (`.zdict`)

```bash
# Automatically download open-source libchewing-data and pack into zzhuyin.zdict
python3 tools/build_zdict.py --fetch-chewing -o build-release/zzhuyin.zdict

# Or compile from custom UTF-8 TSV plain-text tables
# TSV format: <Zhuyin syllable>\t<single Hanzi>[\t<hex flags, default 0x02 Big5>]
python3 tools/build_zdict.py --from-text words.tsv --assoc-text assoc.tsv -o build-release/zzhuyin.zdict
```

---

## License

- The source code of this project is licensed under **Apache License 2.0 + Commons Clause License Condition v1.0**; see [LICENSE](LICENSE) for details.
  You may freely use, modify, and distribute this software, provided you do not **Sell** this software (or derivative products/services).
- The open-source dictionary data bundled in release installers is derived from [libchewing-data](https://codeberg.org/chewing/libchewing-data) (LGPL-2.1-or-later).
