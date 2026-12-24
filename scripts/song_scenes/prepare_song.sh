#!/usr/bin/env bash
#
# prepare_song.sh: collect everything an agent needs to design a song scene,
# in a git-ignored work dir (.song-scenes/<slug>/). Nothing here is committed:
# audio and lyrics are copyrighted and stay local (docs/SONG_SCENES.md).
#
# Usage: scripts/song_scenes/prepare_song.sh <spotify track url|id> [--audio file] [--youtube url]
#
#   <spotify track>  e.g. https://open.spotify.com/track/2EoOZnxNgtmZaD8uUmz2nD
#                    artist, title and duration come from Spotify's public embed page
#   --audio file     use this recording instead of searching YouTube
#   --youtube url    use this YouTube video instead of searching
#
# Produces in .song-scenes/<slug>/:
#   song.json        spotify id, artist, title, duration (the timeline everything is timed against)
#   audio.wav        the recording, checked against Spotify's duration
#   song.audr        analyzer recording for render_scene_video.sh --replay
#   timeline.txt     energy / bands / onsets / tempo per second (scripts/song_scenes/song_timeline.py)
#   lyrics.lrc       time-synced lyrics from lrclib.net (if found), lyrics.txt plain lyrics
#
# Needs: curl, python3 (numpy), yt-dlp, ffmpeg, the emulator build (audio_analysis_dump).
set -euo pipefail

repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TRACK="" AUDIO="" YOUTUBE=""
while [[ $# -gt 0 ]]; do
    case "$1" in
        --audio) AUDIO="$(realpath "$2")"; shift 2 ;;
        --youtube) YOUTUBE="$2"; shift 2 ;;
        -h|--help) sed -n '2,24p' "$0"; exit 0 ;;
        *) TRACK="$1"; shift ;;
    esac
done
[[ -n "$TRACK" ]] || { sed -n '2,24p' "$0"; exit 2; }
say() { printf '\033[1;36m[song]\033[0m %s\n' "$*"; }

id="$(sed -E 's#.*track[/:]##; s#\?.*##' <<<"$TRACK")"
[[ "$id" =~ ^[A-Za-z0-9]{22}$ ]] || { echo "not a Spotify track id: $id" >&2; exit 2; }

meta="$(curl -fsSL -A "Mozilla/5.0" "https://open.spotify.com/embed/track/$id" | python3 -I -c '
import json, re, sys
s = sys.stdin.read()
m = re.search(r"<script id=\"__NEXT_DATA__\"[^>]*>(.*?)</script>", s, re.S)
e = json.loads(m.group(1))["props"]["pageProps"]["state"]["data"]["entity"]
print(json.dumps({"spotify_track_id": e["id"], "artist": e["artists"][0]["name"],
                  "artists": [a["name"] for a in e["artists"]], "title": e["name"],
                  "duration": e["duration"] / 1000.0}))
')"
artist="$(python3 -I -c 'import json,sys; print(json.loads(sys.argv[1])["artist"])' "$meta")"
title="$(python3 -I -c 'import json,sys; print(json.loads(sys.argv[1])["title"])' "$meta")"
duration="$(python3 -I -c 'import json,sys; print(json.loads(sys.argv[1])["duration"])' "$meta")"
slug="$(python3 -I -c 'import re,sys; print(re.sub(r"[^a-z0-9]+","_",sys.argv[1].lower()).strip("_"))' "$title")"
dir="$repo/.song-scenes/$slug"
mkdir -p "$dir"
printf '%s\n' "$meta" | python3 -I -m json.tool > "$dir/song.json"
say "$artist - $title (${duration}s) -> $dir"

# ---- audio -------------------------------------------------------------------
if [[ ! -s "$dir/audio.wav" ]]; then
    if [[ -n "$AUDIO" ]]; then
        ffmpeg -loglevel error -y -i "$AUDIO" -ac 2 -ar 44100 "$dir/audio.wav"
    else
        url="$YOUTUBE"
        if [[ -z "$url" ]]; then
            # The storyboard is timed against Spotify's recording, so pick the
            # search hit whose length is closest to it (album audio, not a video edit).
            say "searching YouTube for a recording close to ${duration}s"
            url="$(yt-dlp --flat-playlist --print "%(duration)s %(url)s" \
                    "ytsearch8:$artist $title official audio" 2>/dev/null | python3 -I -c '
import sys
target = float(sys.argv[1]); best = None
for line in sys.stdin:
    parts = line.split()
    if len(parts) != 2 or parts[0] in ("NA", "None"): continue
    d = abs(float(parts[0]) - target)
    if best is None or d < best[0]: best = (d, parts[1])
print(best[1] if best else "")
' "$duration")"
            [[ -n "$url" ]] || { echo "no YouTube match; pass --audio or --youtube" >&2; exit 1; }
        fi
        say "downloading $url"
        yt-dlp -q -f bestaudio -o "$dir/download.%(ext)s" "$url"
        ffmpeg -loglevel error -y -i "$dir"/download.* -ac 2 -ar 44100 "$dir/audio.wav"
        rm -f "$dir"/download.*
    fi
fi
wav_len="$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$dir/audio.wav")"
python3 -I -c '
import sys
a, b = float(sys.argv[1]), float(sys.argv[2])
print(f"[song] recording {a:.1f}s vs Spotify {b:.1f}s (diff {a-b:+.1f}s)")
if abs(a - b) > 2.5:
    print("[song] WARNING: lengths differ; cue times may drift against Spotify. Check the intro offset.")
' "$wav_len" "$duration"

# ---- analysis ----------------------------------------------------------------
dump="$repo/emulator_build/install/bin/audio_analysis_dump"
[[ -x "$dump" ]] || { echo "$dump missing; build the emulator preset" >&2; exit 1; }
if [[ ! -s "$dir/song.audr" ]]; then
    say "recording analyzer output (song.audr)"
    "$dump" "$dir/audio.wav" "$dir/song.audr" 30 0 "$wav_len" >/dev/null
fi
say "writing timeline.txt"
python3 -I "$repo/scripts/song_scenes/song_timeline.py" "$dir/audio.wav" > "$dir/timeline.txt"

# ---- lyrics ------------------------------------------------------------------
if [[ ! -s "$dir/lyrics.txt" ]]; then
    say "fetching lyrics from lrclib.net"
    if curl -fsS -G -A "song-scene-prep/1.0" \
            --data-urlencode "artist_name=$artist" --data-urlencode "track_name=$title" \
            --data-urlencode "duration=$(printf '%.0f' "$duration")" \
            https://lrclib.net/api/get -o "$dir/lrclib.json"; then
        python3 -I -c '
import json, sys
d = json.load(open(sys.argv[1]))
open(sys.argv[2], "w").write(d.get("syncedLyrics") or "")
open(sys.argv[3], "w").write(d.get("plainLyrics") or "")
' "$dir/lrclib.json" "$dir/lyrics.lrc" "$dir/lyrics.txt"
    else
        say "no lyrics found on lrclib.net; add lyrics.txt by hand (instrumental songs need none)"
    fi
fi
[[ -s "$dir/lyrics.lrc" ]] || say "no time-synced lyrics: time lyric cues by listening/timeline.txt"

say "done. Next: docs/SONG_SCENES.md -> write $dir/storyboard.md"
