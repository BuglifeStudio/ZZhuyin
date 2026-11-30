#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

BUILD_DIR="${ROOT_DIR}/build-macos-release"
ZDICT_PATH=""
INSTALL_SYSTEM=0
SIGN_IDENTITY="-"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --zdict)
            ZDICT_PATH="$2"
            shift 2
            ;;
        --build-dir)
            BUILD_DIR="$2"
            shift 2
            ;;
        --system)
            INSTALL_SYSTEM=1
            shift
            ;;
        --sign-identity)
            SIGN_IDENTITY="$2"
            shift 2
            ;;
        -h|--help)
            cat <<EOF
Usage: $0 [--zdict <path>] [--build-dir <dir>] [--system] [--sign-identity <id>]

Builds ZZhuyin.app as a macOS Universal Binary (arm64 + x86_64), runs tests,
signs the bundle, and installs it to ~/Library/Input Methods/ (or /Library/Input Methods/ with --system).
EOF
            exit 0
            ;;
        *)
            echo "Unknown argument: $1" >&2
            exit 1
            ;;
    esac
done

if [[ -z "${ZDICT_PATH}" ]]; then
    if [[ -f "${ROOT_DIR}/dist/zzhuyin.zdict" ]]; then
        ZDICT_PATH="${ROOT_DIR}/dist/zzhuyin.zdict"
    else
        echo "==> Building open-source zzhuyin.zdict (libchewing-data)..."
        mkdir -p "${ROOT_DIR}/dist"
        python3 "${ROOT_DIR}/tools/build_zdict.py" --fetch-chewing -o "${ROOT_DIR}/dist/zzhuyin.zdict"
        ZDICT_PATH="${ROOT_DIR}/dist/zzhuyin.zdict"
    fi
fi

echo "==> Configuring Universal macOS build in ${BUILD_DIR}..."
cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
    -DZZHUYIN_ZDICT_PATH="${ZDICT_PATH}"

echo "==> Building ZZhuyin.app and tests..."
cmake --build "${BUILD_DIR}" --parallel

echo "==> Running unit tests..."
ctest --test-dir "${BUILD_DIR}" --output-on-failure

APP_PATH="${BUILD_DIR}/ZZhuyin.app"
ARCHS="$(lipo -archs "${APP_PATH}/Contents/MacOS/ZZhuyin")"
echo "==> Verifying Universal Binary architectures: ${ARCHS}"
if [[ "${ARCHS}" != *"arm64"* || "${ARCHS}" != *"x86_64"* ]]; then
    echo "Error: Expected Universal Binary (arm64 + x86_64), got: ${ARCHS}" >&2
    exit 1
fi

echo "==> Signing ${APP_PATH} (identity: ${SIGN_IDENTITY})..."
if [[ "${SIGN_IDENTITY}" == "-" ]]; then
    codesign --force --deep --sign - "${APP_PATH}"
else
    codesign --force --deep --options runtime --timestamp --sign "${SIGN_IDENTITY}" "${APP_PATH}"
fi
codesign --verify --deep --strict "${APP_PATH}"

if [[ ${INSTALL_SYSTEM} -eq 1 ]]; then
    DEST_DIR="/Library/Input Methods"
    echo "==> Installing to ${DEST_DIR}/ZZhuyin.app (requires sudo)..."
    sudo mkdir -p "${DEST_DIR}"
    sudo rm -rf "${DEST_DIR}/ZZhuyin.app"
    sudo cp -R "${APP_PATH}" "${DEST_DIR}/ZZhuyin.app"
else
    DEST_DIR="${HOME}/Library/Input Methods"
    echo "==> Installing to ${DEST_DIR}/ZZhuyin.app..."
    mkdir -p "${DEST_DIR}"
    rm -rf "${DEST_DIR}/ZZhuyin.app"
    cp -R "${APP_PATH}" "${DEST_DIR}/ZZhuyin.app"
fi

pkill -x ZZhuyin 2>/dev/null || true
"${DEST_DIR}/ZZhuyin.app/Contents/MacOS/ZZhuyin" --register-and-enable || true

cat <<EOF

Installation complete!
Next steps:
  1. Open System Settings -> Keyboard -> Text Input -> Input Sources -> Edit...
  2. Click '+' -> Chinese, Traditional -> select "Z注音" -> Add.
  3. If "Z注音" does not appear immediately, log out and log back in once.
EOF
