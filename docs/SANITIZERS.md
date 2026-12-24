# Sanitizers, warnings and core dumps

`-DLED_MATRIX_SANITIZE=address` (ASan+UBSan, UB aborts) or `=thread` (TSan) instruments every in-tree target, plugin DSOs included (`cmake/Sanitizers.cmake`; ASan and TSan are mutually exclusive). Presets with their own build dirs and `SKIP_WEB_BUILD=ON`: `emulator-asan` (`emulator_asan_build/`), `emulator-tsan`, `desktop-linux-asan` (`desktop_asan_build/`), `desktop-linux-tsan`.

```bash
cmake --preset emulator-asan && cmake --build --preset emulator-asan --target install
source scripts/sanitizers/env.sh   # *SAN_OPTIONS + third-party suppressions
./emulator_asan_build/install/bin/led-matrix --led-chain 2 --led-parallel 2 --led-rows 64 --led-cols 64 --led-emulator --led-emulator-headless
ctest --test-dir emulator_asan_build --output-on-failure
```

- `scripts/sanitizers/{lsan,tsan,ubsan,asan}.supp` suppress **third-party frames only** (SDL, GLFW, Mesa, portaudio, GraphicsMagick, ...). Fix our own findings instead of suppressing them.
- Sanitizer builds define `LED_MATRIX_SANITIZER_BUILD` and do not `dlclose()` plugins, so exit-time reports still symbolize plugin frames.
- Every build defines `_GLIBCXX_ASSERTIONS` (bounds-checked `operator[]` etc.; aborts with a message instead of corrupting memory).
- Our targets (not `thirdparty/`, not vcpkg) build with `-Wall -Wextra -Wshadow -Wnon-virtual-dtor -Wnull-dereference -Wuse-after-free=3` (`cmake/Warnings.cmake`). Warnings only by default; `-DLED_MATRIX_WERROR=ON` makes them errors for our targets (CI's `emulator-tests`, `desktop-linux`, `desktop-windows` and cross-compile builds set it; all were clean on 2026-11-13 with GCC 15 locally, the GCC 12.2 aarch64 toolchain and MSVC on `windows-latest`). MSVC gets `/W4` (narrowing conversions and C4251 off, CRT "unsafe function" nags silenced) and `/WX`. Don't add new warnings.
- Core dumps: the crash reporter writes `crashes/crash-*.txt` and then re-raises the signal, so the kernel still dumps core. The systemd unit sets `LimitCORE=infinity`; on the Pi install `systemd-coredump` (it also sets `fs.suid_dumpable=2`, which the daemon needs because it drops privileges after GPIO init). Then `coredumpctl list led-matrix`, `coredumpctl info led-matrix` (symbolized backtrace) and `coredumpctl debug led-matrix` (gdb; packages carry function names only; file and line need the release's debug symbols, see [Debug symbols](DEBUG_SYMBOLS.md)). Locally, run `ulimit -c unlimited` before reproducing.
- Daemon/worker recovery soak (kill/restart the scene worker during handoff, stale-session rejection, demand-driven `/live_frame`, zero capture without demand): `tests/recovery_soak.py` over the emulator install tree and the desktop build; `-DLED_MATRIX_SOAK_TESTS=ON` then `ctest -L soak-quick`. See [memory-safety-report.md](memory-safety-report.md).
- Live-network success paths (Open-Meteo, IP location, Deezer, GitHub update download + SHA-256): `LED_MATRIX_NETWORK_TESTS=1 ctest --test-dir emulator_asan_build -L network` (`tests/network_paths_probe.cpp`; skipped without the variable, so CI never hits the network).
- Findings and open risks so far: [memory-safety-report.md](memory-safety-report.md).
