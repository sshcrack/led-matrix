#!/bin/bash
# Builds the desktop app from this checkout and installs it for the current
# user, the same way a release is installed (led-matrix-desktop --install into
# ~/.local/share/led-matrix-desktop/versions/<version>, `current` -> it).
#
# The source usually has the same version number as the installed release, and
# --install keeps a version that a running app still uses. So the running app
# (and its scene workers) is stopped first and started again afterwards.
#
#   ./build_install_desktop.sh            # build, install, restart the app
#   NO_START=1 ./build_install_desktop.sh # don't start it afterwards
#   JOBS=8 ./build_install_desktop.sh
set -euo pipefail
cd "$(dirname "$0")"

case "$(uname -s)" in
    Linux) ;;
    *) echo "Linux only; on Windows build the desktop-windows preset and run its setup." >&2; exit 1 ;;
esac

# Same reason as build_upload.sh: uncapped ninja can exhaust RAM on these TUs.
JOBS="${JOBS:-4}"
ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/led-matrix-desktop"

cmake --preset desktop-linux
cmake --build --preset desktop-linux --parallel "$JOBS"
# TGZ only: the same layout as the release asset led-matrix-desktop-<v>-Linux.tar.gz.
(cd desktop_build && cpack -G TGZ)

pkg=$(ls -t desktop_build/led-matrix-desktop-*-Linux.tar.gz 2>/dev/null | head -1 || true)
[ -n "$pkg" ] || { echo "ERROR: no desktop package in desktop_build/" >&2; exit 1; }
echo "Package: $pkg"

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
tar -xzf "$pkg" -C "$TMP"
EXE=$(find "$TMP" -path '*/bin/led-matrix-desktop' -type f | head -1)
[ -n "$EXE" ] || { echo "ERROR: package has no bin/led-matrix-desktop" >&2; exit 1; }

# Stop everything that runs from the install root (app + scene workers).
pids() {
    for p in /proc/[0-9]*; do
        exe=$(readlink "$p/exe" 2>/dev/null) || continue
        [[ "$exe" == "$ROOT"/* ]] && echo "${p#/proc/}"
    done
}
was_running=0
running=$(pids || true)
if [ -n "$running" ]; then
    was_running=1
    echo "Stopping the running app (pids: $(echo $running))..."
    kill -TERM $running 2>/dev/null || true
    for _ in $(seq 50); do
        [ -z "$(pids || true)" ] && break
        sleep 0.1
    done
    left=$(pids || true)
    [ -n "$left" ] && kill -KILL $left 2>/dev/null || true
fi

"$EXE" --install

if [ "${NO_START:-0}" != 1 ] && [ "$was_running" = 1 ]; then
    echo "Starting the app again..."
    setsid -f "$ROOT/current/bin/led-matrix-desktop" >/dev/null 2>&1 < /dev/null
fi
echo "Installed: $(readlink "$ROOT/current")"
