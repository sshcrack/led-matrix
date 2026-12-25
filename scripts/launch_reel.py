#!/usr/bin/env python3
"""Play the `launch_reel` scene on the matrix, for filming a short launch clip.

    scripts/launch_reel.py                         # repeats with a dark pause until Ctrl-C
    scripts/launch_reel.py --song clip.wav         # plays the song along with every take
    scripts/launch_reel.py --song clip.wav --speaker-delay 200   # Bluetooth speaker
    scripts/launch_reel.py --host http://localhost:8080   # emulator

Uses a temporary Scene Lab session: no preset or setting changes, and the matrix
goes back to what it was playing afterwards (after 45 s at the latest, even if this
script is killed).

The song file starts on the reel's first beat: its drop belongs on beat 8 and its drums
should stop on beat 52 (3.31 s and 21.52 s at 145 bpm). Run this on the PC with the desktop
app, which sends the music to the matrix. Without --song, the music scenes only take part
if something else is playing when the reel loads.
"""

import argparse
import json
import os
import shutil
import signal
import subprocess
import sys
import time
import urllib.error
import urllib.request

DEFAULT_HOST = "http://192.168.178.65"
LEAD_IN = 7  # dark seconds before the first beat; the matrix loads all scenes in this time
TAKE_BEATS = 60  # the reel with its dark pause (LaunchReelScene.cpp)
PLAYERS = (["pw-play"], ["paplay"], ["ffplay", "-nodisp", "-autoexit", "-loglevel", "error"])


class ApiError(Exception):
    def __init__(self, message, status=None):
        super().__init__(message)
        self.status = status


def call(host, path, body=None):
    headers = {"Content-Type": "application/json"}
    if token := os.environ.get("LED_MATRIX_API_TOKEN"):
        headers["Authorization"] = f"Bearer {token}"
    data = None if body is None else json.dumps(body).encode()
    try:
        with urllib.request.urlopen(urllib.request.Request(host + path, data=data, headers=headers), timeout=10) as response:
            return json.load(response)
    except urllib.error.HTTPError as error:
        raise ApiError(f"{path}: HTTP {error.code} {error.read().decode(errors='replace')}", error.code) from error
    except (OSError, ValueError) as error:
        raise ApiError(f"{path}: {error}") from error


def halo_hints(settings):
    if not settings["enabled"]:
        return ["The halo is off."]
    hints = []
    if settings["mode"] != "match":
        hints.append("The halo shows a fixed colour; the reel needs 'match' mode.")
    elif not settings["scene_lights"]:
        hints.append("The halo's scene light effects are off; the opening will stay dark.")
    if settings["brightness"] < 80:
        hints.append(f"The halo is at {settings['brightness']} % brightness.")
    return hints


def wait_until(moment):
    time.sleep(max(0.0, moment - time.monotonic()))


def play_takes(host, session, args, player):
    """Repeats the reel with the song. Every take restarts the scene, so they cannot drift apart."""
    properties = reel_properties(args)
    started = time.monotonic()
    take = 1
    while True:
        print(f"Take {take}: starts in {LEAD_IN} s. Ctrl-C to stop.", flush=True)
        wait_until(started + LEAD_IN - args.speaker_delay / 1000)
        song = subprocess.Popen([*player, args.song], stdin=subprocess.DEVNULL)
        try:
            end = started + LEAD_IN + TAKE_BEATS * 60 / args.bpm
            while (left := end - time.monotonic()) > 0:
                time.sleep(min(left, 10))
                call(host, "/scene_lab/heartbeat", {"session_id": session})
        finally:
            song.terminate()
            song.wait()
        call(host, "/scene_lab/update", {"session_id": session, "properties": properties, "fps": 30})
        started = time.monotonic()
        take += 1


def reel_properties(args):
    if not args.song:
        return {"bpm": args.bpm}
    return {"bpm": args.bpm, "music_scenes": True, "lead_in": LEAD_IN}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", default=os.environ.get("LED_MATRIX_URL", DEFAULT_HOST), help="matrix address (default: %(default)s)")
    parser.add_argument("--bpm", type=float, default=145, help="tempo of the song in the video, 60-200 (default: 145)")
    parser.add_argument("--song", metavar="FILE", help="sound file to play from the first beat of every take")
    parser.add_argument("--speaker-delay", type=int, default=0, metavar="MS", help="start the song this much earlier, for speakers that lag (default: 0)")
    parser.add_argument("--countdown", type=int, default=5, metavar="SECONDS", help="time to start the camera (default: 5)")
    args = parser.parse_args()
    if not 60 <= args.bpm <= 200:
        parser.error("--bpm must be between 60 and 200")
    if not 0 <= args.speaker_delay <= 3000:
        parser.error("--speaker-delay must be between 0 and 3000")
    player = next((p for p in PLAYERS if shutil.which(p[0])), None)
    if args.song and not os.path.isfile(args.song):
        parser.error(f"no such file: {args.song}")
    if args.song and not player:
        parser.error("--song needs pw-play, paplay or ffplay")
    host = args.host.rstrip("/")

    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))
    session = None
    try:
        if call(host, "/status")["turned_off"]:
            print("The matrix is turned off. Turn it on in the web UI first.", file=sys.stderr)
            return 1
        for hint in halo_hints(call(host, "/halo")["settings"]):
            print(f"Note: {hint} Change it under Integrations in the web UI.")
        for left in range(args.countdown, 0, -1):
            print(f"Starting in {left}...", flush=True)
            time.sleep(1)
        session = call(host, "/scene_lab/start", {"scene": "launch_reel", "properties": reel_properties(args), "fps": 30})["session_id"]
        if args.song:
            play_takes(host, session, args, player)
        print("Playing. Ctrl-C to stop.", flush=True)
        while True:
            time.sleep(10)
            call(host, "/scene_lab/heartbeat", {"session_id": session})
    except KeyboardInterrupt:
        print("\nStopped.")
        return 0
    except ApiError as error:
        if error.status == 409:
            print("Something else took over the matrix (Scene Lab in the web UI?). Stopped.", file=sys.stderr)
            session = None
        elif "Unknown scene" in str(error):
            print("This matrix does not have the launch_reel scene yet: install a build that includes it.", file=sys.stderr)
        else:
            print(f"Failed: {error}", file=sys.stderr)
        return 1
    finally:
        if session is not None:
            try:
                call(host, "/scene_lab/stop", {"session_id": session})
            except ApiError as error:
                if error.status != 409:
                    print(f"Could not stop the reel ({error}); it ends by itself within 45 s.", file=sys.stderr)


if __name__ == "__main__":
    sys.exit(main())
