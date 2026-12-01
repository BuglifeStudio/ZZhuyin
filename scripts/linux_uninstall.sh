#!/usr/bin/env bash
set -euo pipefail

PREFIX="/usr/local"
PURGE=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --prefix)
            PREFIX="$2"
            shift 2
            ;;
        --system)
            PREFIX="/usr"
            shift
            ;;
        --purge)
            PURGE=1
            shift
            ;;
        -h|--help)
            cat <<EOF
Usage: $0 [--prefix <dir>] [--system] [--purge]

Removes ZZhuyin IBus binaries, component XML, dictionary, and icons from <prefix>
(default: /usr/local, or /usr with --system).
Use --purge to also remove ~/.config/zzhuyin/ and ~/.local/share/zzhuyin/.
EOF
            exit 0
            ;;
        *)
            echo "Unknown argument: $1" >&2
            exit 1
            ;;
    esac
done

echo "==> Stopping running ZZhuyin Linux processes (if any)..."
pkill -x ibus-engine-zzhuyin 2>/dev/null || true
pkill -x ibus-setup-zzhuyin 2>/dev/null || true
pkill -x ibus-zzhuyin-symbol-ui 2>/dev/null || true

SUDO=""
if [[ ! -w "${PREFIX}" && ${EUID:-$(id -u)} -ne 0 ]]; then
    SUDO="sudo"
fi

echo "==> Removing installed files under ${PREFIX}..."
${SUDO} rm -f \
    "${PREFIX}/bin/ibus-setup-zzhuyin" \
    "${PREFIX}/libexec/ibus-engine-zzhuyin" \
    "${PREFIX}/libexec/ibus-zzhuyin-symbol-ui" \
    "${PREFIX}/lib/ibus-zzhuyin/ibus-engine-zzhuyin" \
    "${PREFIX}/lib/ibus-zzhuyin/ibus-zzhuyin-symbol-ui" \
    "${PREFIX}/share/ibus/component/zzhuyin.xml" \
    "${PREFIX}/share/icons/hicolor/scalable/apps/zzhuyin.svg" \
    "${PREFIX}/share/icons/hicolor/scalable/status/zzhuyin-trad.svg" \
    "${PREFIX}/share/icons/hicolor/scalable/status/zzhuyin-simp.svg" \
    "${PREFIX}/share/icons/hicolor/scalable/status/zzhuyin-en.svg"
${SUDO} rm -rf "${PREFIX}/share/zzhuyin"

for sz in 16 24 32 48 64 128; do
    ${SUDO} rm -f "${PREFIX}/share/icons/hicolor/${sz}x${sz}/apps/zzhuyin.png"
done

if [[ ${PURGE} -eq 1 ]]; then
    echo "==> Purging user configuration and dictionaries..."
    rm -rf "${XDG_CONFIG_HOME:-${HOME}/.config}/zzhuyin"
    rm -rf "${XDG_DATA_HOME:-${HOME}/.local/share}/zzhuyin"
fi

if command -v ibus >/dev/null 2>&1; then
    echo "==> Refreshing IBus component cache..."
    ${SUDO} ibus write-cache --system || true
    ibus restart || true
fi

if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    ${SUDO} gtk-update-icon-cache -q -t -f "${PREFIX}/share/icons/hicolor" || true
fi

echo "Uninstall complete."
