#!/usr/bin/env bash
set -euo pipefail

REMOVE_SYSTEM=0
PURGE=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --system)
            REMOVE_SYSTEM=1
            shift
            ;;
        --purge)
            PURGE=1
            shift
            ;;
        -h|--help)
            cat <<EOF
Usage: $0 [--system] [--purge]

Removes ZZhuyin.app from ~/Library/Input Methods/ (and /Library/Input Methods/ with --system).
Use --purge to also remove saved preferences and ~/Library/Application Support/ZZhuyin/.
EOF
            exit 0
            ;;
        *)
            echo "Unknown argument: $1" >&2
            exit 1
            ;;
    esac
done

echo "==> Stopping ZZhuyin process (if running)..."
pkill -x ZZhuyin 2>/dev/null || true

if [[ -d "${HOME}/Library/Input Methods/ZZhuyin.app" ]]; then
    echo "==> Removing ${HOME}/Library/Input Methods/ZZhuyin.app"
    rm -rf "${HOME}/Library/Input Methods/ZZhuyin.app"
fi

if [[ ${REMOVE_SYSTEM} -eq 1 && -d "/Library/Input Methods/ZZhuyin.app" ]]; then
    echo "==> Removing /Library/Input Methods/ZZhuyin.app (requires sudo)"
    sudo rm -rf "/Library/Input Methods/ZZhuyin.app"
fi

if [[ ${PURGE} -eq 1 ]]; then
    echo "==> Purging preferences and user data..."
    defaults delete com.buglife.inputmethod.ZZhuyin 2>/dev/null || true
    rm -rf "${HOME}/Library/Application Support/ZZhuyin"
fi

LSREGISTER="/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister"
if [[ -x "${LSREGISTER}" ]]; then
    echo "==> Clearing LaunchServices cache..."
    "${LSREGISTER}" -u "${HOME}/Library/Input Methods/ZZhuyin.app" 2>/dev/null || true
    "${LSREGISTER}" -u "/Library/Input Methods/ZZhuyin.app" 2>/dev/null || true
fi

killall TextInputMenuAgent 2>/dev/null || true

echo "Uninstall complete. Close and reopen System Settings (or log out and back in) to refresh the Input Sources list."
