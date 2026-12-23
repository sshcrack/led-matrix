# LED refresh flicker on the Pi

The library's refresh thread (SCHED_FIFO 99, CPU 3, `isolcpus=3`) clocks every row and bit plane
out of the GPIO pins, and hardware timers set how long each bit plane stays lit. So the lit time
per refresh is fixed, and **the brightness follows the refresh rate**. A refresh that takes
longer makes the panel dimmer for that moment. A single long refresh shows as a flicker, and a
sustained slowdown (an upload) shows as dimming.

## Measuring it

`/diagnostics` → `refresh` (`src_matrix/matrix_control/refresh_monitor.*`, from the library's
`RGBMatrix::GetRefreshTiming()`, sshcrack/rpi-rgb-led-matrix#21) shows windows over the last 10 s
and 60 s:
- `refresh_hz`
- min/median/p99/max refresh time
- `late`: refreshes over 1.5 × median
- per-CPU interrupt rates from `/proc/interrupts`, IPIs kept separate
- the top interrupts on the refresh CPU

The web UI shows it on the Diagnostics page ("Panel refresh"). Late refreshes catch single
glitches. Dimming shows only in `refresh_hz` and the median.

## What causes it (ledmat, Pi 3B, 2026-11-20)

Hardware: 128×128 (64×64, chain 2, parallel 2), `--led-slowdown-gpio=3`, scene `digitalrain`. All
windows are 60 s unless noted.

| Condition | Refresh rate | Median | p99 | Max | Late / 1000 |
|---|---:|---:|---:|---:|---:|
| Idle | 94.8 Hz | 10.56 ms | 11.03 ms | 12.34 ms | 0 |
| 1 GiB scp → `/dev/null` | 84.2 Hz | 11.91 ms | 13.26 ms | 13.88 ms | 0 |
| 1 GiB scp → SD card | 82.8 Hz | 12.02 ms | 14.06 ms | 16.00 ms | 0 |
| Interactive SSH session (`top`) | 94.4 Hz | 10.58 ms | 11.77 ms | 13.16 ms | 0 |
| A new SSH login every ~3 s | 91.6 Hz | 10.59 ms | 16.42 ms | 19.61 ms | 16.4 |
| Halo on, mini UART receiver on | 66.7 Hz | 14.99 ms | 15.51 ms | 17.94 ms | — |

- **Uploads dim the panel by ~12 %** through memory and bus contention, not interrupts. In 10 s
  windows, one `dd if=/dev/zero of=/dev/null bs=8M` pinned to CPU 0 dropped the refresh to 18 Hz.
  Three of them, on CPUs 0–2, dropped it to 9.6 Hz. Interrupts on CPU 3 *fell* meanwhile
  (8,460 → 2,500/s). The same `dd` with cache-resident 4 KiB blocks cost 7 % (87.9 Hz).
- **SSH logins cause single long refreshes** (up to ~20–24 ms), i.e. visible flicker.
- **The halo's mini UART receiver** sees a break on every character (its RX pin, GPIO15, is the
  panel's E line): ~12,000 interrupts/s, 30 % dimmer. Fixed: the daemon switches that receiver
  off (see [HALO.md](HALO.md)).

**Interrupts cannot be moved off CPU 3 on a Pi 3.** The BCM2836 interrupt controller driver
(`irq-bcm2836.c`, `bcm2836_arm_irqchip_spin_gpu_irq()`, RPi kernel) routes the GPU interrupts
(USB, SD/Wi-Fi `mmc1`, UARTs, DMA) to the next active core after *every* interrupt. Writes to
`/proc/irq/*/smp_affinity` fail with EIO, `irqaffinity=` has no effect, and `isolcpus` does not
change the active cores. The USB FIQ (`dwc_otg_sim-fiq`, ~2,000/s) and the local timer also run on
every core. The daemon logs this at start, and `/diagnostics` → `hardware.irq_affinity_supported`
records it. On interrupt controllers that support affinity (GIC, Pi 4/5) the daemon warns and
suggests `irqaffinity=0-2`.

## Steady brightness (opt-in)

Settings: `config.json` → `steady_brightness`, `GET/POST /steady_brightness`
`{"enabled": bool}`, the Diagnostics page switch. Off by default.

How it works:
1. When it is switched on, the refresh monitor removes any refresh limit for 3 s.
2. It measures the fastest refresh.
3. It sets the library's refresh limit (`RGBMatrix::SetRefreshLimit()`) to 1 / (1.2 × that
   time). The limit is ≥ 50 Hz, otherwise pacing is skipped.

Every refresh is then padded with dark time to the same period. The brightness stays constant
as long as a stretched refresh still fits, and the whole panel is about 15–17 % dimmer. Turning
it off restores the `--led-limit-refresh` value from the command line.

Measured on ledmat with the same build and the halo on (receiver off). Steady brightness
calibrated to 81 Hz from a fastest refresh of 10.27 ms. Brightness change is the refresh rate relative to idle in
the same mode:

| Condition | Steady off: rate | median / p99 / max | Brightness | Steady on: rate | median / p99 / max | Brightness |
|---|---:|---|---:|---:|---|---:|
| Idle | 94.7 Hz | 10.57 / 11.04 / 12.28 ms | — | 81.0 Hz | 12.35 / 12.35 / 12.38 ms | — |
| 1 GiB scp → `/dev/null` | 84.2 Hz¹ | 11.91 / 13.26 / 13.88 ms | −11 % | 80.2 Hz | 12.35 / 13.41 / 14.00 ms | −1.0 % |
| 1 GiB scp → SD card | 82.0 Hz | 12.16 / 14.21 / 15.31 ms | −13 % | 79.5 Hz | 12.35 / 14.12 / 17.14 ms | −1.9 % |
| Interactive SSH (`top`) | 94.4 Hz¹ | 10.58 / 11.77 / 13.16 ms | −0.3 % | 81.0 Hz | 12.35 / 12.35 / 12.62 ms | 0 % |
| SSH login every ~3 s | 91.2 Hz | 10.61 / 16.83 / 19.28 ms | −3.7 % | 79.5 Hz | 12.35 / 16.91 / 19.88 ms | −1.9 % |

¹ From the baseline run (halo off), same conditions otherwise.

Steady brightness removes the dimming during uploads. It does not remove the single long
refreshes during SSH logins (max ~20 ms either way). Those exceed any useful period, so they need
their cause found on the login path, not pacing.

## Automatic Mode stalls during music playback (ledmat, 2026-12-23, #344)

Presentation and GPIO refresh have separate deadlines. During desktop music playback on
the Pi 3B, some scenes missed about four presentation deadlines per second. The render
thread checks for early handoffs every 250 ms. A prepared video or a sustained energy
mismatch can trigger a full ranking on successive checks, even when the current scene
keeps playing. The old ranking rebuilt descriptors including sibling variants and their
JSON properties. The Shadertoy plugin also opened and parsed bundled shader files for
descriptor and capability queries.

Automatic Mode now prepares the selected variant's ordinary and music-layer profiles
when building the catalog. Input availability, music, environment, preferences, playback
history and desktop availability still affect each ranking. Release shaders keep their
parsed metadata per instance. Editable user shaders still read their files.

A temporary GPIO-free benchmark ran beside the service on the Pi. It loaded the installed
plugins, built the automatic catalog (261 looks, 86 eligible), seeded the director with 7
and called `consider_switch` 64 times at 250 ms intervals with `audio_campfire` current.
The fixed input snapshot had desktop, active audio (loudness 0.9), a playing Spotify
track at 30 of 120 s and a prepared video for that track. Keeping the current scene
instead of accepting the suggested cover forced a ranking on every call. Elapsed and
planned scene time were fixed at 12 and 60 s. All runs returned the same sequence of
alternative scores and switch reasons.

| Build | Median check | p95 check |
|---|---:|---:|
| Original | 23.66 ms | 27.56 ms |
| Bundled shader metadata cached | 18.59 ms | 20.41 ms |
| Shader metadata and catalog profiles cached | 3.83 ms | 4.20 ms |

The 60 fps budget is 16.67 ms, including rendering and presentation. In separate live
Automatic Mode samples of roughly three minutes each, the original recorded 384 late
presentations in 9,455 frames and the candidate recorded 67 in 9,053. The music, scenes
and network traffic varied, and part of the candidate run overlapped the benchmark.
These counts illustrate playback under load, not a controlled estimate of the improvement.
The candidate still recorded 38 late GPIO refreshes in its final 60 s. The test did
not establish a reduction in hardware flicker. Both runs used 128×128, 11 PWM bits,
GPIO slowdown 3, 130 ns LSB, no dithering and steady brightness off. The test used
temporary service mounts and the original 1.24.1 installation was restored afterward.

## Pixel clock under memory load (ledmat, 2026-12-23, #346)

The Pi 3B uses the BCM GPIO backend. At slowdown 3 the library writes to GPIO
nine times per shifted pixel. Clearing the previous clock and setting the
colors takes two writes, raising the clock takes one, and six writes of zero
pad the two edges. At 128 columns × 32 row addresses × 11 planes, the delay
alone adds **270,336 bus writes per refresh**.

A temporary arm64 library build timestamped the shift, previous pulse wait,
and address/latch/pulse setup for each plane with the architectural counter.
It wrote per-scan totals into a preallocated memory mapping. Of 7,271 scans,
the median scan took 11.21 ms, with 4.83 ms shifting and 6.25 ms waiting for
PWM. The longest took 24.35 ms, with 20.79 ms shifting and 3.01 ms waiting.
The longest individual shift in that scan took 138 µs. The delay accumulated
across the scan. As shifting slowed down, more of the previous pulse had
already elapsed by the time the thread checked it. Tuning nanosleep would
address a small part of this particular problem.

The experiment replaced only the six dummy writes with a 24-iteration
register countdown per half-clock on a stock 1.2 GHz Cortex-A53. The final
clock clear, row address, latch, hardware PWM, brightness and color depth
stayed the same. A fixed 16.5 ms threshold allowed comparisons across runs.
The daemon's normal late counter uses 1.5 × the window median instead.

| Timing during ordinary playback, in test order | Scans | Median | p99 | Maximum | Over 16.5 ms |
|---|---:|---:|---:|---:|---:|
| CPU delay, 15 s | 1,397 | 10.73 ms | 10.91 ms | 11.14 ms | 0 |
| GPIO delay, 15 s | 1,336 | 11.15 ms | 15.90 ms | 18.88 ms | 10 |
| GPIO delay, 15 s | 1,318 | 11.17 ms | 17.67 ms | 21.78 ms | 24 |
| CPU delay, 15 s | 1,388 | 10.75 ms | 11.93 ms | 12.90 ms | 0 |
| CPU delay, 70 s | 6,498 | 10.74 ms | 11.24 ms | 12.73 ms | 0 |

A repeatable burst of memory writes (8 MiB every 250 ms on CPU 1) produced
p99 scans of 17.01 and 16.70 ms in two 6 s control runs. With the CPU delay
p99 was 14.62 ms in a 6 s run. Memory pressure still affects the panel.

With the **uninstrumented** library and the original 1.24.1 daemon, a 60 s
playback window recorded 5,644 scans, 94.0 Hz, median 10.62 ms, p99 10.92 ms,
maximum 12.55 ms and zero late scans. Scenes varied. These are software
timings on one device, not measurements of light output or electrical edge
spacing. The temporary service override and rollback timer were removed and
the original library and daemon checksums verified.

### Image integrity and release decision

The operator observed severe random pixels and an unclear picture with CPU
pacing enabled on the 1.25.1 candidate, even while the last ten seconds
recorded 943 scans at 94.3 Hz with zero late scans. Disabling CPU pacing
on the same Pi, build and planetary shader restored a much clearer image.
The median absolute difference between consecutive 20×20 camera samples
(averaged over cells, excluding the first 50 frames of each clip) fell from
12.2 to 1.5 grayscale levels. Scene motion and camera exposure can affect
this metric. It does not measure individual pixel errors or GPIO edge timing.

### Cause and removal

GPIO writes are posted: the CPU continues before a write reaches the pins. A
benchmark on ledmat that wrote only zeros (no pin changes) measured, per step:

| Step | Time |
|---|---:|
| 24-iteration delay loop | 37 ns |
| Same loop plus one GPIO write | 32 ns |
| Same loop plus one GPIO write and `dsb st` | 100 ns |

The write adds nothing to the loop, so the CPU delay does not set the spacing
at the pins. When the bus stalls, queued data and clock edges can arrive back
to back. The half-clock was also shorter: about 37 ns instead of about 54 ns
(four bus writes of 13.6 ns). Dummy writes work because they pass through the
same queue as the edges they separate. That this caused the random pixels is
inferred from the timing; pin edges were not measured.

Waiting for each edge to complete removes the advantage. Microseconds per
128-column row, with memory load from two copying cores:

| Clock | Median | p99 | Median, load | p99, load |
|---|---:|---:|---:|---:|
| Conventional, slowdown 3 | 13.9 | 39.5 | 278 | 640 |
| CPU delay (corrupts) | 10.8 | 22.5 | 101 | 373 |
| `dsb` after each edge | 21.6 | 99.2 | 385 | 1039 |

The mode was therefore removed in
[library v0.2.6](https://github.com/sshcrack/rpi-rgb-led-matrix/releases/tag/v0.2.6);
`RGB_MATRIX_PI3_CPU_PACING=1` now only logs a notice. Long refreshes under
memory load can still occur.

Judge changes to the pixel clock by the picture, with full-resolution camera
frames and someone looking at the panel. Refresh counters cannot see
corrupted pixels.

## What stretches single refreshes, and brightness compensation (ledmat, 2026-12-23)

**Hardware or software.** A program with only the matrix library and a still, bright picture
was filmed with a phone (fixed exposure of a whole number of refreshes, linear tone curve).
The panel's brightness varied by 0.2 % or less (rms) in every mode, with one or two dips of
2-3 % in 20 s. The panel, wiring and power supply are not the cause. With the daemon showing
plain white it was 0.4-0.6 %, with dips up to 4.9 % (1.6 % with steady brightness).

**Triggers.** With the same program running, typical activity was triggered one at a time.
Slowest refresh (normal: 10.2 ms):

| Activity | Slowest refresh |
|---|---:|
| None (a status check every second or two) | 14 ms |
| `/bin/true` started repeatedly | 19 ms |
| Service start | 21 ms |
| Login session | 19-24 ms |
| 8 MiB written to the SD card | 25 ms |
| Repeated 8 MiB copies | 38 ms |

**Not scheduling.** The kernel trace of CPU 3 covered 36 refreshes of 16 ms or more. In 13 of
the 14 inspected, no other task ran on that core, and no gap between its events was longer
than 0.52 ms. The delay is memory and bus contention, so a real-time kernel is unlikely to
help (not tested). Pinning the started programs to CPU 0 made no clear difference.

**Compensation.** Steady brightness now also calls `SetBrightnessCompensation(true)` (library
v0.2.7). Before a row is lit, the library measures the time since its previous flash and
scales the pulses by it (0.75 to 1.75 times). Bright test picture, a Python process started
about once a second, 15 s per run, two runs each unless noted:

| | Flicker, 33 ms (rms) | Averaged over 99 ms (rms) | Deepest dip | Highest peak |
|---|---:|---:|---:|---:|
| No limit (one run) | 9.8 % | 8.8 % | -42 % | 0 % |
| 80 Hz limit | 4.8, 4.7 % | 3.6, 3.6 % | -27 % | +6 % |
| 80 Hz limit and compensation | 2.9, 3.0 % | 1.3, 1.4 % | -17 % | +18 % |

An 88 Hz limit (less dimming) with an earlier version of the compensation left about twice
the flicker of 80 Hz, so the 20 % margin stays. Large delays are softened, not removed.

**Bluetooth.** The Pi images no longer start `bluetooth.service` and `mpris-proxy.service`.
This removes background programs; its effect alone was not measured.
