#!/usr/bin/env python3
"""Per-second overview of a recording, to find sections and tempo for a song
scene's storyboard (docs/SONG_SCENES.md).

Usage: song_timeline.py audio.wav > timeline.txt

Columns per second:
  t        start second (mm:ss)
  loud     RMS level, 0..1 relative to the loudest second (bar shows it)
  low/mid/high  share of energy below 250 Hz, 250-2500 Hz, above 2500 Hz
  onsets   attack density 0..1 (drums, strums)
  change   how different this second sounds from the 4 s before (0..1);
           peaks mark likely section boundaries ("<<" marks the strongest)
  bpm      tempo estimate over the surrounding 8 s (autocorrelation; half/double
           tempo errors happen, check by ear)
Only numpy is needed.
"""
import sys
import wave

import numpy as np


def read_mono(path):
    with wave.open(path, "rb") as w:
        rate, channels, width = w.getframerate(), w.getnchannels(), w.getsampwidth()
        raw = w.readframes(w.getnframes())
    if width != 2:
        sys.exit("expected 16-bit PCM wav (prepare_song.sh writes one)")
    data = np.frombuffer(raw, dtype="<i2").astype(np.float32) / 32768.0
    return data.reshape(-1, channels).mean(axis=1), rate


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    x, rate = read_mono(sys.argv[1])
    hop = rate // 100  # 10 ms frames
    n_fft = 2048
    frames = (len(x) - n_fft) // hop
    window = np.hanning(n_fft).astype(np.float32)
    freqs = np.fft.rfftfreq(n_fft, 1.0 / rate)
    low_band, mid_band, high_band = freqs < 250, (freqs >= 250) & (freqs < 2500), freqs >= 2500

    rms = np.zeros(frames)
    bands = np.zeros((frames, 3))
    flux = np.zeros(frames)
    prev = None
    for i in range(frames):
        seg = x[i * hop:i * hop + n_fft]
        rms[i] = np.sqrt(np.mean(seg * seg))
        mag = np.abs(np.fft.rfft(seg * window))
        bands[i] = [mag[low_band].sum(), mag[mid_band].sum(), mag[high_band].sum()]
        if prev is not None:
            flux[i] = np.maximum(mag - prev, 0.0).sum()
        prev = mag

    per_s = 100
    seconds = frames // per_s
    flux = flux / (np.percentile(flux, 99) + 1e-9)
    onset_env = np.clip(flux - np.convolve(flux, np.ones(50) / 50, mode="same"), 0, None)

    loud = np.array([rms[s * per_s:(s + 1) * per_s].mean() for s in range(seconds)])
    loud = loud / (loud.max() + 1e-9)
    shares = np.array([bands[s * per_s:(s + 1) * per_s].sum(axis=0) for s in range(seconds)])
    shares = shares / (shares.sum(axis=1, keepdims=True) + 1e-9)
    onsets = np.array([(onset_env[s * per_s:(s + 1) * per_s] > 0.15).mean() for s in range(seconds)])
    onsets = onsets / (onsets.max() + 1e-9)

    profile = np.column_stack([loud, shares, onsets])
    change = np.zeros(seconds)
    for s in range(4, seconds):
        change[s] = np.abs(profile[s] - profile[s - 4:s].mean(axis=0)).sum()
    change = change / (change.max() + 1e-9)
    strong = set(np.argsort(change)[-12:])

    def bpm_at(s):
        a, b = max(0, (s - 4) * per_s), min(len(onset_env), (s + 4) * per_s)
        seg = onset_env[a:b] - onset_env[a:b].mean()
        if len(seg) < 300 or not seg.any():
            return 0.0
        ac = np.correlate(seg, seg, mode="full")[len(seg) - 1:]
        lags = np.arange(len(ac))
        valid = (lags >= int(per_s * 60 / 200)) & (lags <= int(per_s * 60 / 55))
        lag = lags[valid][np.argmax(ac[valid])]
        return 60.0 * per_s / lag

    print(f"# {sys.argv[1]}  {len(x) / rate:.1f} s")
    print("#   t    loud               low  mid  high onsets change   bpm")
    for s in range(seconds):
        bar = "#" * int(round(loud[s] * 16))
        mark = " <<" if s in strong else ""
        print(f"{s // 60:2d}:{s % 60:02d} {loud[s]:4.2f} {bar:<16} {shares[s][0]:4.2f} {shares[s][1]:4.2f} "
              f"{shares[s][2]:4.2f} {onsets[s]:5.2f} {change[s]:5.2f} {bpm_at(s):6.1f}{mark}")


if __name__ == "__main__":
    main()
