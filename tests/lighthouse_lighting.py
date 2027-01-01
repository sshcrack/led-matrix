"""Check the lighthouse's light through a full turn at the preview tempo."""
from pathlib import Path
import subprocess
import sys
import tempfile


with tempfile.TemporaryDirectory() as work:
    subprocess.run([sys.argv[1], "--scenes", "audio_lighthouse", "--fps", "15",
                    "--frames", "90", "--raw-out", work, "--halo-out", work],
                   check=True, cwd=work)
    frames = (Path(work) / "audio_lighthouse.rgb").read_bytes()
    halo = (Path(work) / "audio_lighthouse.halo").read_bytes()

# The recorder emits two clockwise RGB loops from top left, edges alone
# followed by edges plus scene lights. Compare red to isolate the extra light.
both_sides = bottom = warm_surf = 0
for frame in range(90):
    def added(i):
        start = frame * 240 + 3 * i
        return halo[start + 120] - halo[start]

    if added(12) > 25 and added(38) > 25:
        both_sides += 1
    bottom = max(bottom, *(added(i) for i in range(20, 31)))
    # Look below the cliff at the lantern's x, away from the moon and boat.
    for y in range(122, 128):
        for x in range(88, 108):
            p = ((frame * 128 + y) * 128 + x) * 3
            if frames[p] > frames[p + 2] + 10:
                warm_surf += 1

print(f"Two illuminated sides in {both_sides} frames, bottom peak {bottom}, warm surf pixels {warm_surf}")
if both_sides < 10 or bottom > 5 or warm_surf < 20:
    sys.exit("Expected opposing beams at lantern height and warm reflections below the tower")
