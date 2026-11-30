#!/usr/bin/env python3
"""Automatic Mode scenes look complete at startup and stay alive (#309).

AGENTS.md: a scene looks finished about 3 s after activation and never freezes,
collapses or sits near-black during a long run. This renders every
`automatic_eligible` scene and each of its variants for RUN_SECONDS of virtual
time with `preview_gen --no-gif --metrics-window`, then checks each window from
STARTUP_SECONDS on:

- startup:  the 3-6 s window reaches STARTUP_RATIO of the look's typical
            (median) brightness and lit area, so it does not start empty;
- collapse: no window falls below COLLAPSE_RATIO of the typical brightness;
- dark:     no window's mean luma is below MIN_LUMA (near-black);
- freeze:   every window has some pixels changing (MIN_ANY_CHANGE) and at most
            half of its frames identical to the frame before.

Usage: scene_startup_liveness.py <preview_gen> <scene manifest> <work dir>

Scenes that cannot pass yet go in OPT_OUT with a reason; a stale entry (scene
gone, no longer eligible, or passing) fails like scenery_eligibility_coverage.
Scenes whose previews are disabled or that only render in wall-clock time are
not measured and are listed in the output.
"""
import json
import os
import statistics
import subprocess
import sys

RUN_SECONDS = 90
FPS = 10
WINDOW_SECONDS = 3
STARTUP_SECONDS = 3

STARTUP_RATIO = 0.5
COLLAPSE_RATIO = 0.2
MIN_LUMA = 0.008
MIN_ANY_CHANGE = 0.0004

# Scene name (all its variants) or "scene--variant" -> reason it is exempt.
OPT_OUT: dict[str, str] = {
    "falling_sand": "starts empty and fills over ~90 s; storm drains to near-black. Rewrite tracked in #269",
}


def opt_out_reason(output: str) -> str | None:
    return OPT_OUT.get(output) or OPT_OUT.get(output.split("--", 1)[0])


def check_output(name: str, metrics: dict) -> list[str]:
    windows = metrics.get("windows", [])
    first = STARTUP_SECONDS // WINDOW_SECONDS
    measured = windows[first:]
    if len(measured) < 3:
        return [f"only {len(windows)} metric windows (scene stopped early?)"]

    typical_luma = statistics.median(w["mean_luma_average"] for w in measured)
    typical_lit = statistics.median(w["lit_fraction_average"] for w in measured)
    problems = []

    start = measured[0]
    if start["mean_luma_average"] < STARTUP_RATIO * typical_luma or \
            start["lit_fraction_average"] < STARTUP_RATIO * typical_lit:
        problems.append(
            f"startup: {STARTUP_SECONDS}-{STARTUP_SECONDS + WINDOW_SECONDS} s has luma "
            f"{start['mean_luma_average']:.3f} / lit {start['lit_fraction_average']:.2f}, typical "
            f"{typical_luma:.3f} / {typical_lit:.2f} (needs {STARTUP_RATIO:.0%})")

    frames_per_window = WINDOW_SECONDS * FPS
    for index, window in enumerate(measured, start=first):
        at = f"{index * WINDOW_SECONDS}-{(index + 1) * WINDOW_SECONDS} s"
        luma = window["mean_luma_average"]
        if luma < COLLAPSE_RATIO * typical_luma:
            problems.append(f"collapse: {at} luma {luma:.3f} < {COLLAPSE_RATIO:.0%} of typical {typical_luma:.3f}")
        if luma < MIN_LUMA:
            problems.append(f"dark: {at} luma {luma:.4f} < {MIN_LUMA}")
        if window["any_change_average"] < MIN_ANY_CHANGE or window["still_frames"] > frames_per_window // 2:
            problems.append(
                f"freeze: {at} changes {window['any_change_average']:.5f} of pixels per frame, "
                f"{window['still_frames']} still frames")
    return problems


def main(preview_gen: str, manifest_path: str, work_dir: str) -> int:
    with open(manifest_path, encoding="utf-8") as fh:
        manifest = json.load(fh)

    eligible: dict[str, list[str]] = {}
    for scene in manifest:
        descriptor = scene.get("descriptor", {})
        if descriptor.get("automatic_eligible", False):
            eligible[scene["name"]] = [v["id"] for v in descriptor.get("variants", [])]

    requested = []
    for name, variants in eligible.items():
        requested.append(name)
        requested += [f"{name}/{variant}" for variant in variants]

    os.makedirs(work_dir, exist_ok=True)
    metrics_path = os.path.join(work_dir, "liveness-metrics.json")
    env = dict(os.environ, LED_MATRIX_PREVIEW_OFFLINE="1")
    result = subprocess.run(
        [preview_gen, "--output", work_dir, "--scenes", ",".join(requested),
         "--frames", str(RUN_SECONDS * FPS), "--fps", str(FPS), "--virtual-time-only",
         "--no-gif", "--metrics-window", str(WINDOW_SECONDS), "--metrics-out", metrics_path],
        env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, check=False)
    if result.returncode != 0:
        print(result.stderr[-4000:], file=sys.stderr)
        print(f"FAIL: preview_gen exited with {result.returncode}", file=sys.stderr)
        return 1
    with open(metrics_path, encoding="utf-8") as fh:
        metrics = json.load(fh)

    errors = []
    unmeasured = []
    passing_opt_outs = set()
    failing_opt_outs = set()
    checked = 0
    for request in requested:
        output = request.replace("/", "--")
        if output not in metrics:
            unmeasured.append(output)
            continue
        checked += 1
        problems = check_output(output, metrics[output])
        reason = opt_out_reason(output)
        key = output if output in OPT_OUT else output.split("--", 1)[0]
        if reason is not None:
            (failing_opt_outs if problems else passing_opt_outs).add(key)
            continue
        errors += [f"{output}: {problem}" for problem in problems]

    for key, reason in OPT_OUT.items():
        scene = key.split("--", 1)[0]
        if not reason.strip():
            errors.append(f"OPT_OUT entry {key} has no reason")
        elif scene not in eligible:
            errors.append(f"OPT_OUT entry {key} is not an automatic_eligible scene; remove it")
        elif key in passing_opt_outs and key not in failing_opt_outs:
            errors.append(f"OPT_OUT entry {key} passes now; remove it from OPT_OUT")

    for error in errors:
        print("FAIL:", error, file=sys.stderr)
    print(f"{checked} scene looks checked over {RUN_SECONDS} s, {len(OPT_OUT)} opted out")
    if unmeasured:
        print("not measured (preview disabled or wall-clock only):", ", ".join(unmeasured))
    return 1 if errors else 0


if __name__ == "__main__":
    if len(sys.argv) != 4:
        print(__doc__, file=sys.stderr)
        sys.exit(2)
    sys.exit(main(sys.argv[1], sys.argv[2], sys.argv[3]))
