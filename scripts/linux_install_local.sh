#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

BUILD_DIR="${ROOT_DIR}/build-linux-release"
ZDICT_PATH=""
PREFIX="/usr/local"
NO_RESTART=0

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
        --prefix)
            PREFIX="$2"
            shift 2
            ;;
        --system)
            PREFIX="/usr"
            shift
            ;;
        --no-restart)
            NO_RESTART=1
            shift
            ;;
        -h|--help)
            cat <<EOF
Usage: $0 [--zdict <path>] [--build-dir <dir>] [--prefix <dir>] [--system] [--no-restart]

Builds ZZhuyin for Linux IBus, runs unit tests, installs binaries, dictionary,
IBus component XML, and hicolor icons to <prefix> (default: /usr/local, or /usr with --system).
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

GENERATOR_ARGS=()
if command -v ninja >/dev/null 2>&1; then
    GENERATOR_ARGS=(-G Ninja)
fi

echo "==> Configuring Linux IBus build in ${BUILD_DIR} (prefix: ${PREFIX})..."
cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
    "${GENERATOR_ARGS[@]}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="${PREFIX}" \
    -DZZHUYIN_ZDICT_PATH="${ZDICT_PATH}"

echo "==> Building targets and tests..."
cmake --build "${BUILD_DIR}" --parallel

echo "==> Running unit tests..."
ctest --test-dir "${BUILD_DIR}" --output-on-failure

SUDO=""
if [[ ! -w "${PREFIX}" && ${EUID:-$(id -u)} -ne 0 ]]; then
    SUDO="sudo"
fi

echo "==> Installing to ${PREFIX}..."
${SUDO} cmake --install "${BUILD_DIR}"

if command -v ibus >/dev/null 2>&1; then
    echo "==> Refreshing IBus component cache..."
    ${SUDO} ibus write-cache --system || true
    if [[ ${NO_RESTART} -eq 0 ]]; then
        echo "==> Restarting IBus daemon..."
        ibus restart || true
    fi
fi

if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    ${SUDO} gtk-update-icon-cache -q -t -f "${PREFIX}/share/icons/hicolor" || true
fi

echo "Install complete. Add 'Z注音 (ZZhuyin)' in your desktop Keyboard / Input Sources settings."
