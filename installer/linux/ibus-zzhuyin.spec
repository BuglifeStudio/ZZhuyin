Name:           ibus-zzhuyin
Version:        1.0.1
Release:        1%{?dist}
Summary:        Traditional Windows 7 style Zhuyin (Bopomofo) input method for IBus

License:        Apache-2.0
URL:            https://github.com/BuglifeStudio/ZZhuyin
Source0:        %{url}/archive/refs/tags/v%{version}.tar.gz

BuildRequires:  cmake >= 3.20
BuildRequires:  gcc-c++
BuildRequires:  ninja-build
BuildRequires:  python3
BuildRequires:  pkgconfig(gio-2.0)
BuildRequires:  pkgconfig(gio-unix-2.0)
BuildRequires:  pkgconfig(glib-2.0)
BuildRequires:  pkgconfig(gtk4)
BuildRequires:  pkgconfig(ibus-1.0)
BuildRequires:  pkgconfig(opencc)
BuildRequires:  pkgconfig(libcanberra)

Requires:       ibus
Requires:       gtk4
Requires:       opencc

%description
ZZhuyin reproduces the classic Windows 7 Traditional Zhuyin ("ㄅ半") typing
experience on Linux IBus, featuring 4-slot out-of-order composition, static
candidate ordering, 4 keyboard layouts (Standard, ETen, IBM, Gin-Yieh),
associate phrases, Traditional/Simplified output, and a GTK4 setup utility.

%prep
%autosetup -n ZZhuyin-%{version}

%build
python3 tools/build_zdict.py --fetch-chewing -o zzhuyin.zdict
%cmake -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DZZHUYIN_ZDICT_PATH="%{_builddir}/ZZhuyin-%{version}/zzhuyin.zdict"
%cmake_build

%check
%ctest --output-on-failure

%install
%cmake_install

%post
if command -v ibus >/dev/null 2>&1; then
    ibus write-cache --system >/dev/null 2>&1 || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -q -t -f %{_datadir}/icons/hicolor >/dev/null 2>&1 || true
fi

%postun
if command -v ibus >/dev/null 2>&1; then
    ibus write-cache --system >/dev/null 2>&1 || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -q -t -f %{_datadir}/icons/hicolor >/dev/null 2>&1 || true
fi

%files
%license LICENSE
%doc README.md
%{_bindir}/ibus-setup-zzhuyin
%{_libexecdir}/ibus-engine-zzhuyin
%{_libexecdir}/ibus-zzhuyin-symbol-ui
%{_datadir}/ibus/component/zzhuyin.xml
%{_datadir}/zzhuyin/zzhuyin.zdict
%{_datadir}/icons/hicolor/scalable/apps/zzhuyin.svg
%{_datadir}/icons/hicolor/scalable/status/zzhuyin-trad.svg
%{_datadir}/icons/hicolor/scalable/status/zzhuyin-simp.svg
%{_datadir}/icons/hicolor/scalable/status/zzhuyin-en.svg

%changelog
* Mon Dec 14 2026 ZZhuyin Contributors <https://github.com/BuglifeStudio/ZZhuyin> - 1.0.1-1
- Align candidate prefixes and words into separate columns on macOS and Windows

* Fri Dec 11 2026 ZZhuyin Contributors <https://github.com/BuglifeStudio/ZZhuyin> - 1.0.0-1
- Remove candidate background color settings and unify live preview by theme

* Wed Dec 09 2026 ZZhuyin Contributors <https://github.com/BuglifeStudio/ZZhuyin> - 0.3.9-1
- Add Apple code signing and notarization workflow for macOS releases
- Switch project license to pure Apache-2.0 for Windows code signing eligibility

* Tue Dec 08 2026 ZZhuyin Contributors <https://github.com/zack709/ZZhuyin> - 0.3.8-1
- Upgrade taskbar/status icons to 128x128 anti-aliased rounded keycap style
- Fix PageDown wrap-around when candidate count is an exact multiple of 9 (e.g. 36 associate phrases)
- Replace macOS Z menu bar/app icon with Traditional ㄅ and Simplified 簡 keycap icons

* Tue Dec 08 2026 ZZhuyin Contributors <https://github.com/zack709/ZZhuyin> - 0.3.7-1
- Add Candidate appearance settings tab (font family, light/dark text & background colors, live preview, reset defaults) across Windows, macOS, and Linux

* Mon Dec 07 2026 ZZhuyin Contributors <https://github.com/zack709/ZZhuyin> - 0.3.6-1
- Add About tab, manual update check button, and startup auto-update check to macOS (IMK) and Linux (IBus/GTK4)

* Sun Dec 06 2026 ZZhuyin Contributors <https://github.com/zack709/ZZhuyin> - 0.3.5-1
- Fix fresh Windows keyboard list registration order, add installer/uninstall icons, and upgrade taskbar icon to 64x64 with ㄅ glyph

* Sat Dec 05 2026 ZZhuyin Contributors <https://github.com/zack709/ZZhuyin> - 0.3.4-1
- Fix Start Menu candidate/symbol window Z-order, volatile registry key reboot reset, and installer keyboard registration

* Sat Dec 05 2026 ZZhuyin Contributors <https://github.com/zack709/ZZhuyin> - 0.3.3-1
- Add GitHub Release update checker in About settings tab and startup auto-check on Windows

* Fri Dec 04 2026 ZZhuyin Contributors <https://github.com/zack709/ZZhuyin> - 0.3.2-1
- Separate Z brand profile icon from mode icons (繁/簡/英) and add Shift+Space full-shape toggle

* Thu Dec 03 2026 ZZhuyin Contributors <https://github.com/zack709/ZZhuyin> - 0.3.1-1
- Add Ctrl+Shift punctuation shortcuts and Windows static MSVC runtime linkage

* Tue Dec 01 2026 ZZhuyin Contributors <https://github.com/zack709/ZZhuyin> - 0.3.0-1
- Initial Linux IBus release
