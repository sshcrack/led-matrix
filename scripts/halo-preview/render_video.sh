#!/usr/bin/env bash
# Videos of scenes with their rear halo on the wall: edge colours only (left), with the scene's
# own light (right). Uses the daemon's sampling, smoothing and mixing through preview_gen
# --halo-out; the wall is an estimate (see wall.cpp).
#
# Usage: scripts/halo-preview/render_video.sh <out dir> <scene[/variant]>...
# Env:   SECONDS_LEN (default 12), START (default 0), PREVIEW_ARGS (extra preview_gen flags)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
bin="$here/../../emulator_build/install/bin/preview_gen"
[[ $# -ge 2 && -x "$bin" ]] || { sed -n 2,9p "$0" >&2; exit 2; }
out="$(mkdir -p "$1" && cd "$1" && pwd)"; shift
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
c++ -std=c++23 -O3 -march=native "$here/wall.cpp" -o "$work/wall"
frames=$(( (${START:-0} + ${SECONDS_LEN:-12}) * 15 ))
for scene in "$@"; do
    name="${scene//\//--}"
    # shellcheck disable=SC2086
    (cd "$work" && "$bin" --scenes "$scene" --frames "$frames" --fps 15 --raw-out "$work" --halo-out "$work" ${PREVIEW_ARGS:-} >"$work/log" 2>&1) \
        || { tail -20 "$work/log" >&2; exit 1; }
    python3 -I -c '
import sys
with open(sys.argv[1], "rb") as rgb, open(sys.argv[2], "rb") as led:
    while (a := rgb.read(128 * 128 * 3)) and (b := led.read(240)):
        sys.stdout.buffer.write(a + b)' "$work/$name.rgb" "$work/$name.halo" | "$work/wall" |
        ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s 720x360 -r 15 -i - -ss "${START:-0}" \
            -c:v libx264 -crf 20 -pix_fmt yuv420p -movflags +faststart "$out/$name.mp4"
    echo "$out/$name.mp4"
done
