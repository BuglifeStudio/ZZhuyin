#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

APP_PATH=""
VERSION=""
OUT_DIR="${ROOT_DIR}/dist"
APP_SIGN_IDENTITY="-"
PKG_SIGN_IDENTITY=""
NOTARIZE_PROFILE=""
BUILD_DMG=1

while [[ $# -gt 0 ]]; do
    case "$1" in
        --app)
            APP_PATH="$2"
            shift 2
            ;;
        --version)
            VERSION="$2"
            shift 2
            ;;
        --out-dir)
            OUT_DIR="$2"
            shift 2
            ;;
        --app-sign-identity)
            APP_SIGN_IDENTITY="$2"
            shift 2
            ;;
        --pkg-sign-identity)
            PKG_SIGN_IDENTITY="$2"
            shift 2
            ;;
        --notarize-profile)
            NOTARIZE_PROFILE="$2"
            shift 2
            ;;
        --no-dmg)
            BUILD_DMG=0
            shift
            ;;
        -h|--help)
            cat <<EOF
Usage: $0 --app <path/to/ZZhuyin.app> [--version <ver>] [--out-dir <dir>]
          [--app-sign-identity <id>] [--pkg-sign-identity <id>] [--notarize-profile <profile>]

Signs ZZhuyin.app (Universal arm64 + x86_64) and packages both .pkg installer and .dmg image.
EOF
            exit 0
            ;;
        *)
            echo "Unknown argument: $1" >&2
            exit 1
            ;;
    esac
done

if [[ -z "${APP_PATH}" || ! -d "${APP_PATH}" ]]; then
    echo "Error: --app must point to an existing ZZhuyin.app bundle" >&2
    exit 1
fi

if [[ -z "${VERSION}" ]]; then
    VERSION="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "${APP_PATH}/Contents/Info.plist")"
fi

mkdir -p "${OUT_DIR}"
OUT_DIR="$(cd "${OUT_DIR}" && pwd)"

echo "==> Verifying Universal Binary and Info.plist..."
plutil -lint "${APP_PATH}/Contents/Info.plist"
ARCHS="$(lipo -archs "${APP_PATH}/Contents/MacOS/ZZhuyin")"
echo "    Architectures: ${ARCHS}"
if [[ "${ARCHS}" != *"arm64"* || "${ARCHS}" != *"x86_64"* ]]; then
    echo "Error: Expected Universal Binary (arm64 + x86_64), got: ${ARCHS}" >&2
    exit 1
fi

STAGING_DIR="$(mktemp -d)"
trap 'rm -rf "${STAGING_DIR}"' EXIT

STAGE_APP="${STAGING_DIR}/root/Library/Input Methods/ZZhuyin.app"
mkdir -p "$(dirname "${STAGE_APP}")"
cp -R "${APP_PATH}" "${STAGE_APP}"

echo "==> Signing ZZhuyin.app (identity: ${APP_SIGN_IDENTITY})..."
if [[ "${APP_SIGN_IDENTITY}" == "-" ]]; then
    codesign --force --deep --sign - "${STAGE_APP}"
else
    codesign --force --deep --options runtime --timestamp --sign "${APP_SIGN_IDENTITY}" "${STAGE_APP}"
fi
codesign --verify --deep --strict "${STAGE_APP}"

PKG_SCRIPTS="${STAGING_DIR}/scripts"
mkdir -p "${PKG_SCRIPTS}"
cp "${ROOT_DIR}/installer/macos/postinstall" "${PKG_SCRIPTS}/postinstall"
chmod +x "${PKG_SCRIPTS}/postinstall"

COMPONENT_PKG="${STAGING_DIR}/ZZhuyin-component.pkg"
FINAL_PKG="${OUT_DIR}/ZZhuyin-${VERSION}-macOS-Universal.pkg"
FINAL_DMG="${OUT_DIR}/ZZhuyin-${VERSION}-macOS-Universal.dmg"

echo "==> Building component package..."
pkgbuild \
    --root "${STAGING_DIR}/root" \
    --identifier "com.buglife.inputmethod.ZZhuyin" \
    --version "${VERSION}" \
    --scripts "${PKG_SCRIPTS}" \
    --install-location "/" \
    "${COMPONENT_PKG}"

DIST_XML="${STAGING_DIR}/Distribution.xml"
cat > "${DIST_XML}" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>Z注音 (ZZhuyin) ${VERSION}</title>
    <organization>com.buglife.inputmethod.ZZhuyin</organization>
    <domains enable_localSystem="true" enable_currentUserHome="false" enable_anywhere="false"/>
    <options customize="never" require-scripts="false" hostArchitectures="x86_64,arm64"/>
    <choices-outline>
        <line choice="default">
            <line choice="com.buglife.inputmethod.ZZhuyin"/>
        </line>
    </choices-outline>
    <choice id="default"/>
    <choice id="com.buglife.inputmethod.ZZhuyin" visible="false" title="Z注音 (ZZhuyin)">
        <pkg-ref id="com.buglife.inputmethod.ZZhuyin"/>
    </choice>
    <pkg-ref id="com.buglife.inputmethod.ZZhuyin" version="${VERSION}" onConclusion="none">ZZhuyin-component.pkg</pkg-ref>
</installer-gui-script>
EOF

echo "==> Building distribution installer (${FINAL_PKG})..."
if [[ -n "${PKG_SIGN_IDENTITY}" ]]; then
    productbuild \
        --distribution "${DIST_XML}" \
        --package-path "${STAGING_DIR}" \
        --sign "${PKG_SIGN_IDENTITY}" \
        --timestamp \
        "${FINAL_PKG}"
else
    productbuild \
        --distribution "${DIST_XML}" \
        --package-path "${STAGING_DIR}" \
        "${FINAL_PKG}"
fi

if [[ ${BUILD_DMG} -eq 1 ]]; then
    echo "==> Building disk image (${FINAL_DMG})..."
    DMG_ROOT="${STAGING_DIR}/dmg"
    mkdir -p "${DMG_ROOT}"
    cp "${FINAL_PKG}" "${DMG_ROOT}/"
    cat > "${DMG_ROOT}/README-macOS.txt" <<EOF
Z注音 (ZZhuyin) v${VERSION} — macOS Universal (Apple Silicon + Intel)

安裝方式：
1. 雙擊執行 ZZhuyin-${VERSION}-macOS-Universal.pkg 完成安裝（會安裝至 /Library/Input Methods/ZZhuyin.app）。
2. 開啟「系統設定 → 鍵盤 → 文字輸入 → 輸入法 → 編輯...」，點選「+」→「繁體中文」→ 選擇「Z注音」加入。
3. 若未立即顯示於清單中，請重新登出並登入 macOS 一次。

快捷鍵說明：
- Control + Option + ,：開啟／關閉 47 鍵全形標點符號小鍵盤
- Shift + 1~9：選取相關字詞（需於設定中開啟）
- 切換中／英文請直接使用 macOS 系統輸入法切換鍵（ABC ↔ Z注音）
EOF

    rm -f "${FINAL_DMG}"
    hdiutil create \
        -volname "ZZhuyin ${VERSION}" \
        -srcfolder "${DMG_ROOT}" \
        -ov \
        -format UDZO \
        "${FINAL_DMG}" >/dev/null
fi

if [[ -n "${NOTARIZE_PROFILE}" ]]; then
    echo "==> Submitting package for Apple Notarization (profile: ${NOTARIZE_PROFILE})..."
    xcrun notarytool submit "${FINAL_PKG}" --keychain-profile "${NOTARIZE_PROFILE}" --wait
    xcrun stapler staple "${FINAL_PKG}"
    if [[ ${BUILD_DMG} -eq 1 ]]; then
        xcrun notarytool submit "${FINAL_DMG}" --keychain-profile "${NOTARIZE_PROFILE}" --wait
        xcrun stapler staple "${FINAL_DMG}"
    fi
fi

echo "==> Packaging complete:"
if [[ ${BUILD_DMG} -eq 1 ]]; then
    ls -lh "${FINAL_PKG}" "${FINAL_DMG}"
else
    ls -lh "${FINAL_PKG}"
fi
