# AGENTS.md

## Work tracking

Track planned work in [GitHub issues](https://github.com/sshcrack/led-matrix/issues) and the [Led Matrix Road Map](https://github.com/users/sshcrack/projects/7), using the same organization as the [Talking Colonists Road Map](https://github.com/orgs/talking-colonists/projects/3). Search for an existing issue before creating one; update its scope and status as work changes.

- Group related work under a tracking issue using GitHub sub-issues; record real prerequisites with blocked-by links. Each implementation issue owns its problem, relevant code, constraints and acceptance criteria.
- Add issues to the project with an area label, Priority (`P0` highest, `P1` normal, `P2` lower urgency), Size (`XS`–`XL`) and the appropriate wave milestone. Sizes are rough scope estimates; fill numeric estimates and dates only when established. Deferred ideas keep the `deferred` label and remain outside active milestones.
- Use statuses `Backlog` → `In progress` → `In review` → `Done`; `Not planned` is for declined or superseded work. Link implementation PRs to their issues and close issues only when acceptance criteria are met. The project provides Backlog, Priority board, Team items, Roadmap and My items views.
- Keep repository docs focused on current behavior, setup, architecture and dated evidence. Track actionable follow-ups on GitHub instead of adding repo backlog/roadmap files or TODO lists. Remove resolved or obsolete TODOs rather than migrating them as new work.

## Project shape

Three binaries, one repo:
- **`src_matrix/`** — C++ daemon that runs on the Raspberry Pi, drives the LED matrix (entrypoint: `src_matrix/main.cpp`)
- **`src_desktop/`** — ImGui desktop app for GPU-intensive effects; talks to the Pi via UDP (pixel stream) and WebSocket (config) (entrypoint: `src_desktop/main.cpp`)
- **`react-web/`** — Vite + React + TypeScript PWA; talks to the Pi's REST API

Plugins live under `plugins/<Name>/` with a `matrix/` subdirectory for Pi code and an optional `desktop/` subdirectory for desktop code. Shared libraries are in `shared/common/`, `shared/matrix/`, and `shared/desktop/`.

## Build system

The owner also owns the [`sshcrack/rpi-rgb-led-matrix`](https://github.com/sshcrack/rpi-rgb-led-matrix) fork used here. When a led-matrix feature or fix needs library changes, follow [Matrix library ownership and changes](docs/MATRIX_LIBRARY.md): ship the library change through PR, checks, merge and release (the library equivalent of tier 3), then consume that release here. Keep the application on its separately requested shipping tier.

CMake + Ninja + vcpkg. Three presets, three distinct build dirs:

| Preset | Purpose | Build dir |
|---|---|---|
| `emulator` | x64 build with SDL2 emulator (for local development); desktop builds use the library's headless emulator without SDL | `emulator_build/` |
| `cross-compile` | arm64 for Raspberry Pi | `build/` |
| `desktop-linux` / `desktop-windows` | Desktop ImGui app | `desktop_build/` |

**`ENABLE_EMULATOR` and `ENABLE_DESKTOP` cannot both be ON — CMake will fatal-error.**

The root `CMakeLists.txt` holds the version, options, main target and its sources; the rest is in `cmake/`: `EmulatorTests`, `DesktopTests`, `SharedTests` (add tests there), `SceneWorker`, `PreviewGenerator`, `WebBuild`, `Install`, `Packaging`. Keep `set(VERSION …)` in the root file: the release workflow reads it there.

### Common commands

```bash
# Configure (first time, or after CMakeLists changes)
cmake --preset emulator

# Skip react-web rebuild when you haven't touched it (much faster)
cmake --preset emulator -DSKIP_WEB_BUILD=ON

# Build and install
cmake --build --preset emulator --target install

# Run the emulator (128×128, SDL window ×4)
./emulator_build/install/bin/led-matrix --led-chain 2 --led-parallel 2 --led-rows 64 --led-cols 64 --led-emulator --led-emulator-scale=4

# Convenience wrapper (reads .env, builds, then runs)
./scripts/run_emulator.sh
```

Desktop build on Windows (requires `VCToolsVersion` env var to align vcpkg and MSBuild toolsets):
```bash
# Configure
$env:VCToolsVersion="14.44.35207"; cmake --preset desktop-windows
# Build
$env:VCToolsVersion="14.44.35207"; cmake --build --preset desktop-windows
# Debug variant
$env:VCToolsVersion="14.44.35207"; cmake --preset desktop-windows-debug
$env:VCToolsVersion="14.44.35207"; cmake --build --preset desktop-windows-debug
```

Set `VCToolsVersion` to the latest MSVC version under `E:\PCProgs\VsCode2022\VC\Tools\MSVC\`.

Cross-compile for Pi and deploy:
```bash
cmake --preset cross-compile
cmake --build --preset cross-compile --target install
# build_upload.sh builds a DEB and installs it transactionally on ledmat
./build_upload.sh
```

### Worktrees and build caching

Fresh worktrees build in seconds instead of minutes: `cmake/BuildCache.cmake` finds vcpkg when `VCPKG_ROOT` is unset and routes compiles through ccache with `base_dir=<worktree>`, so object files are shared across all worktrees and the main checkout; vcpkg ports come from its binary cache. Run `scripts/setup_worktree.sh [--build]` in a new worktree (the T3 project runs it on worktree creation): it copies the git-ignored `.env`, `react-web/dist` and `scene_previews/` from the main checkout and configures the emulator preset. Build only through the presets; a hand-rolled `cmake -B` without the presets misses the shared cache.

### DEB packaging (cross-compile)

```bash
cmake --preset cross-compile
cmake --build --preset cross-compile --target package   # build/led-matrix-<version>_arm64.deb and a .tar.gz
```

The service starts as root for GPIO, then the library drops to `pi:pi`; runtime data lives in `/var/lib/led-matrix/`, settings in `/etc/default/led-matrix` (`sudo dpkg-reconfigure led-matrix`). Contents, maintainer scripts and installed paths: [`docs/PACKAGING.md`](docs/PACKAGING.md).

### Read-only panel card

`packaging/pi-image/` builds a power-cut-safe SD card: a read-only system (`led-matrix-system-mode readonly|writable|status`, never raspi-config's overlay switch) plus a data partition at `/srv/led-matrix`. The public image must hold no secrets (`check_image_secrets.sh`). Details: [`docs/PI_IMAGE.md`](docs/PI_IMAGE.md). The live panel `ledmat` is reached on the LAN at `192.168.178.65` (not WireGuard).

### Updates and the launcher

`update_service.sh` never runs `dpkg`: it unpacks each release into `/var/lib/led-matrix-app/versions/` and switches a symlink; the launcher runs `current` → `previous` → the factory `/usr/bin/led-matrix` and switches back from a version that keeps failing. So an update replaces neither the systemd units nor anything else outside the version folder, and binaries must find their files relative to themselves (`get_share_dir()`; don't hardcode `/usr/share/led-matrix`). `dpkg -i`/`apt install` resets to the factory copy. Details: [`docs/transactional-updates.md`](docs/transactional-updates.md); recovery mode (`src_matrix/recovery/`): [`docs/RECOVERY.md`](docs/RECOVERY.md).

### Sanitizers, warnings and core dumps

```bash
cmake --preset emulator-asan && cmake --build --preset emulator-asan --target install
source scripts/sanitizers/env.sh   # *SAN_OPTIONS + third-party suppressions
ctest --test-dir emulator_asan_build --output-on-failure
```

Also `emulator-tsan`, `desktop-linux-asan` and `desktop-linux-tsan`. Fix our own findings; the suppression files are for third-party frames only. Don't add compiler warnings: CI builds with `-DLED_MATRIX_WERROR=ON`. Core dumps, the recovery soak and the live-network tests: [`docs/SANITIZERS.md`](docs/SANITIZERS.md). Installed packages carry function names only; file and line need the release's debug symbols ([`docs/DEBUG_SYMBOLS.md`](docs/DEBUG_SYMBOLS.md)).

### clangd

`.clangd` points at `emulator_build/` for `compile_commands.json`. Configure the emulator preset before expecting IDE completion to work.

### Web frontend

```bash
cd react-web
pnpm install   # installs deps (scripts/install_deps.sh wraps this)
pnpm run build # tsc + vite build → dist/ (gets bundled into the matrix binary install)
pnpm run dev   # local dev server
```

The matrix CMake build embeds `react-web/dist/` into the installed binary tree. Add `-DSKIP_WEB_BUILD=ON` on every `cmake --preset` reconfigure when you haven't changed the web app.

### Web UI

`react-web/src/core/` is the shared layer, `react-web/src/shell/` the layout. Read [`docs/WEB_UI.md`](docs/WEB_UI.md) before changing either, or before adding UI to a plugin. Rules:

- Screens never call the API themselves: they use `useMatrix()`, and every preset read and write goes through `useMatrix().persistence`.
- Phones (<1024px): touch targets ≥40px, inputs ≥16px.
- Plugin web modules (`plugins/<Name>/web/`) may import only `react`, `lucide-react` and `~/plugin-sdk`. Removing a name from the SDK needs a `UI_API_VERSION` bump.
- The UI talks to its own origin. `LED_MATRIX_DEV_API=http://ledmat pnpm dev` points the dev server at a panel; the default is the emulator on `http://localhost:8080`.

## Plugin development

**Creating or changing a scene:** follow [`docs/SCENE_AUTHORING.md`](docs/SCENE_AUTHORING.md): descriptor and tags, variants, real-world environment, music layer, music reactivity, Pi cost, previews and startup checks, review, retiring, and a final checklist. Code mechanics: [`docs/PLUGIN_DEVELOPMENT.md`](docs/PLUGIN_DEVELOPMENT.md).

Plugins auto-register via `register_plugin()` in their `CMakeLists.txt`. The macro is defined in `plugins/CMakeLists.txt`. No changes to the root `CMakeLists.txt` or `vcpkg.json` are needed for plugins with no extra vcpkg dependencies.

Minimal plugin structure:
```
plugins/MyPlugin/
  CMakeLists.txt          ← register_plugin(MyPlugin matrix/... DESKTOP desktop/...)
  matrix/
    MyPlugin.cpp          ← REGISTER_PLUGIN(MyPlugin, MyPlugin) → extern "C" createMyPlugin / destroyMyPlugin
    MyPlugin.h
  scenes/                 ← portable scene code (HobbyScenes and older plugins use matrix/scenes/)
    MyScene.cpp
    MyScene.h
```

`extern "C"` factory names **must match the plugin name exactly** — `createMyPlugin` / `destroyMyPlugin`. The `PLUGIN_NAME` macro is injected by CMake via `target_compile_definitions`.

A scene is only considered by Automatic Mode if its `get_descriptor()` sets `d.automatic_eligible = true`; `Scene::get_descriptor()` defaults it to **false** (`tests/scenery_eligibility_coverage.py` catches scenery that forgets it).

Key headers:
- Scene base class: `shared/matrix/include/shared/matrix/Scene.h`
- Plugin entry: `shared/matrix/include/shared/matrix/plugin/main.h`
- Properties (auto-serialized to JSON config): `shared/matrix/include/shared/matrix/plugin/property.h` — use the `MAKE_PROPERTY` macro
- Desktop plugin entry: `shared/desktop/include/shared/desktop/plugin/main.h`

Plugin code reads the host's config through `BasicPlugin::host_config()` (there is no global config). Hosts attach it with `PluginManager::attach_host_config()` before `before_server_init()`; it is null while the host is still building its config, so scenes created for saved presets must tolerate null. Code that is not the plugin object gets the config, or just the values it needs, passed in (e.g. `TetrisSceneWrapper` passes its plugin to the scene, the `Spotify` client owns a config reference). The same goes for the other host state: `BasicPlugin::desktop_hub()` (the daemon's desktop sockets and producer election, `Server::DesktopHub`; null in the scene worker and preview generator, where `send_msg_to_desktop()` drops messages) and `matrix_size()` (scenes use their canvas size). Shutdown requests go through `Shutdown::` (`interrupt.h`), restarts and skips through `PlaybackControl::`; there are no exported daemon globals left (#139).

For plugins with additional vcpkg dependencies, add a feature entry to `vcpkg.json` named `<kebab-plugin-name>-matrix` or `<kebab-plugin-name>-desktop`.

## Design constraints (read before proposing features)

The matrix is a passive prop in a room. Every scene must be:
- **Runs smoothly** — keep compute low where the look allows; party scenes may spend more, including rendering on the desktop. Scenes run on a single Raspberry Pi 3 Model B (the real device, `ssh ledmat`: Cortex-A53 at 1.2 GHz, 906 MB RAM), no GPU
- **Non-interactive** — no input from viewers (configuration via the web UI is fine; the running display needs no input)
- **No readable text in Automatic Mode** — scenes it can pick (`automatic_eligible`) show no tickers, scores, headlines or anything requiring active reading. Manual utility scenes (clock, countdown, weather, tetris) may show text; the `clock` is becoming a nixie-tube clock (#307).
- **A look that fits its category** — a scene follows what its category and `style:` tags are for. Ambient and scenery scenes are calm and recognisable: places or objects that reward occasional glances (aquariums, planetary vistas, natural landscapes with sparse events); standalone crystal/gyroid sculpture shaders were rejected there (2026-09-06). Party scenes (`style:party`, `style:edm`) are not bound by that: they may be loud, busy, abstract or show the music directly. The author chooses.
- **Complete within ~3 s, alive for hours** — a scene looks finished about 3 s after activation and never freezes, collapses or sits near-black during a long run: simulations pre-warm or seed densely, scenes with arrivals start mid-performance. The `scene_startup_liveness` ctest enforces it for every Automatic Mode scene and variant (90 s virtual, 3 s windows; opt-outs need a reason). This was the most common fault in the 2026-11-27 audit (#300); details in `docs/SCENE_AUTHORING.md` §7.
- Coverage minimums (`tests/music_showcase_coverage.py`, e.g. hiphop exactly at its 10) are floors that keep a style from going empty, not a reason to keep a weak scene: replace a scene you retire.

Rejected ideas (do not implement without asking the owner):

| Idea | Reason |
|---|---|
| Home Assistant / MQTT | Not needed |
| Continuously pushed / always-on live preview | Too heavy on the Pi; live capture must stay viewer-demand-driven (pull-based, see the live preview rule below) |
| RSS / news, sports scores, crypto/stock tickers, scrolling text | Violates the no-text rule |
| Web paint / pixel canvas | Too interactive |
| Emoji signal scene | Implies active triggering from a user |

Live preview rule (2026-08-22): `/live_frame` is a WebSocket-only, pull-based transport (no HTTP polling). A connected socket does no capture work; each browser `next` message requests exactly one future composed frame, concurrent viewers coalesce, and hidden/off-screen previews stop requesting. Without outstanding demand, `LiveFrameSnapshot` must not read matrix pixels, allocate RGB buffers, take the publish mutex, or run a lease/timer; a connected WebSocket by itself is **not** demand.

Scene systems (music director and `style:` tags, the music layer and its global `config.json` → `music_layer` switch, `render_quality_scale()`, Pi cost, previews): `docs/SCENE_AUTHORING.md`.

SpotifyMV note: standalone plugin that plays YouTube music videos on Spotify track change; audio is intentionally disabled, yt-dlp/ffmpeg decoding happens on the desktop and the Pi only copies UDP pixels. `VideoStreamEngine` lives in `SharedToolsDesktop`; cache is keyed by Spotify track_id.

Desktop frame streams: plugins that stream whole frames from the desktop (Shadertoy, Video, SpotifyMV) use `FrameStream::Sender` on the desktop and `FrameStream::Receiver` on the Pi (chunked, reassembled, legacy single-datagram fallback, counters in `/diagnostics` → `udp.frame_streams`). New desktop-streamed scenes should reuse it instead of their own UDP framing; see `docs/transition-performance.md`.

Desktop offload: the Pi offloads a scene to the desktop scene worker when its p95 exceeds 72% of the frame budget or its quality is below 1. Offload requires matching `RemoteRenderProtocol::Version` and the scene's `Scene::remote_contract_version()` (worker advertises `scene_contracts`; `/diagnostics` → `remote_render`). Bump the scene contract for incompatible property/variant/runtime-state changes, the protocol for shared wire changes, and keep saved payload fixtures; rules and tests: `docs/SCENE_EXECUTION.md`.

Releases and the desktop app's self-update ([`docs/RELEASES.md`](docs/RELEASES.md)): `shared/common/Releases.{h,cpp}` is the only module that fetches or checks releases. Never install a package without a valid SHA-256 digest, and keep the release asset names: installed updaters look for them.

## Real-world environment (time of day, weather, season)

Outdoor scenes follow the real world through `shared/matrix/environment/`:
- `Environment::Service` (daemon thread, started in `daemon.cpp`) locates the Pi (manual setting, else IP), polls Open-Meteo every 15 min and publishes the `environment` Runtime Input (mirrored to the desktop scene worker). Settings live in `config.json` → `environment`; REST: `GET/POST /environment`, `GET /environment/geocode?q=` (`src_matrix/server/environment_routes.cpp`); UI: `react-web/src/components/environment/EnvironmentCard.tsx` on the Integrations page.
- Scene side (`SceneEnvironment`/`Look`, `Adapt`, `add_variants()`, `paint.h`, `HobbySceneBase::use_environment()`, `Backdrop.h`, `fits:*`/`occasion:*` tags, holidays in `registry()` of `occasions.cpp`): `docs/SCENE_AUTHORING.md` §4.
- Director: `AutomaticDirector::Mode` (`mixed|environment|party|chill`, `config.json` → `automatic_director_mode`, `GET/POST /automatic_director/mode`, picker under the home now-playing bar) weighs the fit, scenery and energy differently and changes dwell; `tests/automatic_director_smoke.cpp` covers it.

## Port

The daemon serves HTTP, WebSocket and UDP on port 80 (`PORT` overrides it; the emulator defaults to 8080, as it does not run as root). The port is opened after the library's privilege drop, so `src_matrix/server_port.cpp` keeps `CAP_NET_BIND_SERVICE`, and only that, across it. Versions before 1.25 used 8080: the health checks in `scripts/launcher.sh` try the other default as well, so updates and rollbacks across the change work with a 1.25 or newer installed package. An older installed package must be reinstalled first, because its launcher only checks 8080.

## Rear halo light

Optional WS2812B strip driven by a Pro Micro (`firmware/halo-pro-micro/`) over UART; `src_matrix/halo/halo_service.*` sends, `shared/matrix/include/shared/matrix/halo/protocol.h` is shared with the firmware. Never sample it from `/live_frame`, and never write LED numbers in scenes: they add light with `Scene::paint_halo()`. Keep the UART closed while the halo is off, because an open one can cost refresh time. Details and Pi setup: [`docs/HALO.md`](docs/HALO.md).

## LED refresh flicker

Brightness follows the library's refresh rate, so a slow refresh dims the panel and a single long one flickers (`/diagnostics` → `refresh`). Every program start on the Pi stretches refreshes through memory traffic: don't spawn processes from the daemon, and keep OS changes in both image scripts (`customize_root.sh`, `provision.sh`). Measurements and the opt-in `steady_brightness`: [`docs/REFRESH_FLICKER.md`](docs/REFRESH_FLICKER.md).

## Home detection

Opt-in: `src_matrix/presence/` looks for registered phones (one UDP byte, then `/proc/net/arp`; no processes) and `MainConfig::set_nobody_home()` keeps the panel off while all are away. That flag is never saved; `set_turned_off()` is the power switch and wins, the scheduler uses `set_scheduled_off()`. Details: [`docs/HOME_DETECTION.md`](docs/HOME_DETECTION.md).

## Panel hardware settings

The web UI's Panel hardware card changes the `--led-*` panel options: `POST /hardware` (`src_matrix/server/hardware_routes.cpp`, validation in `src_matrix/hardware/panel_options.cpp`) queues `hardware/request.json`; `led-matrix-hardware.path` runs `scripts/apply_hardware.sh` as root, which validates again (keep both whitelists in sync), rewrites `MATRIX_OPTS`, restarts and restores the old flags when the daemon does not come back. The `panel_test` scene (plugin `PanelSetup`) is the test pattern. Details: `docs/PANEL_HARDWARE.md`.

## REST route convention

GET only reads; changes are POST (DELETE removes). Read parameters with `Server::request_param()` (query, JSON body or form body). A route that used to change state on GET keeps a GET handler that returns `Server::reply_use_post()` (405, `Allow: POST`). Keep existing paths; new routes are feature-grouped nouns (`/halo`, `/environment`). `tests/route_methods_test.py` checks the migrated routes against the installed daemon.

## API security

`src_matrix/server/request_guard.{h,cpp}` wraps the REST router (unit-tested by `tests/request_guard_smoke.cpp`):
- **Cross-origin browser requests are rejected** (`Origin` vs `Host`, and `Sec-Fetch-Site: cross-site` when no `Origin` is sent). `ENABLE_CORS` builds disable this check.
- **Optional token**: set `LED_MATRIX_API_TOKEN` (debconf `led-matrix/api-token` writes it to `/etc/default/led-matrix`). When set, requests must carry it as `Authorization: Bearer`, `X-Api-Token`, the `led_matrix_token` SameSite=Strict cookie (set by the web UI's token prompt), or `?token=`. `/`, `/web` and `/web/*` are always public so the UI can load and ask for the token.
- `LED_MATRIX_ALLOWED_ORIGINS` (comma-separated) allowlists extra browser origins, e.g. the Vite dev server `http://localhost:5173`.
- The desktop app has an "API token" setting; it sends it on its WebSocket/HTTP calls and exports it as `LED_MATRIX_API_TOKEN` to scene workers.

## Environment quirks

- Cross-compile toolchain is downloaded automatically by `cmake/PI.cmake` on first configure if `CROSS_COMPILE_ROOT` env var isn't set and `build/cross-compile/` doesn't exist.
- vcpkg binary cache for CI reads from `https://nuget.sshcrack.me/v3/index.json`. Locally, vcpkg builds from source.
- A `.env` file in the repo root is sourced by `scripts/run_emulator.sh` if present (useful for `SPOTIFY_CLIENT_ID` etc.).
- The devcontainer (`postCreateCommand`) runs `git submodule update --init --recursive` — submodules are required.
- WSL users: see `scripts/WSL_SYNC_README.md` for the file-watch sync setup between Windows and WSL.

## Preview Generator (`src_preview_gen`)

The `src_preview_gen` binary generates animated GIF previews for all registered matrix scenes. It is **tightly coupled to the emulator preset** — CMake builds it only with `ENABLE_EMULATOR`, and it exits unless `EmulatorMatrix::Supported()`. It will **not** build under the cross-compile or desktop presets.

Usage after building the emulator preset:
```bash
# Generate previews for all scenes (requires emulator preset build)
./emulator_build/install/bin/preview_gen --output ./previews

# Dump scene manifest as JSON
./emulator_build/install/bin/preview_gen --dump-manifest

# Generate specific scenes
./emulator_build/install/bin/preview_gen --scenes SceneA,SceneB --frames 60 --fps 10
```

Scene-side preview declarations (`get_preview_spec()`, `Previews::DataProvider` fixtures, `--preview-option`), startup/long-run checks and published GIFs: `docs/SCENE_AUTHORING.md` §7 and §9.

Network-dependent scenes (`weather`, `image_scene`) switch to offline fixtures only when `LED_MATRIX_PREVIEW_OFFLINE=1` is set (CI's `sanitizer_scene_sweep` sets it, so a slow network cannot fail `--strict`); normal runs and published previews keep live data.

## Scene videos and PR media

Show visual changes in PRs as videos, not descriptions: `scripts/render_scene_video.sh` (LED-panel MP4s, `--replay song.audr` for real music) and `scripts/pr_media.sh [--comment] <files>` (uploads to the `pr-media` prerelease, prints markdown). Keep copyrighted audio out of uploads. Details: `docs/SCENE_AUTHORING.md` §9.

## Keeping the repo small

Every committed blob stays in history forever and slows every `git clone`. History was rewritten on 2026-11-04 to drop ~140 MiB of old GIFs, a 51 MiB `.aab` and profiler dumps (clone ~188 MiB → ~46 MiB). Keep it that way:

- `scripts/check_repo_size.sh` fails on files > 2 MiB, blocked artifact types (`.aab .apk .zip .deb heaptrack.*` …) and > 10 MiB of added/modified files per PR. CI runs it on every PR (`repo-size` job); enable the local hook once per clone with `git config core.hooksPath .githooks`.
- Exempt a deliberate file via `.repo-size-allow`; waive the total budget with `[large-ok]` in a commit message.
- **`scene_previews/*.gif` are not tracked in git** (each regeneration cost 0.5–1.5 MiB of history forever; the guard blocks them). They live as assets of the rolling `scene-previews` **prerelease**: `./scripts/generate_scene_previews.sh …` then `./scripts/publish_scene_previews.sh` (needs `gh auth login`; uploads only changed files, removes stale ones). `./scripts/fetch_scene_previews.sh [--if-missing]` downloads them into `scene_previews/` (CMake installs that dir; CI fetches before the cross-compile/.deb build; `run_emulator.sh` and `build_upload.sh` fetch when missing). The release publishes `scene_previews.tar.gz` (exact names, what builds use) plus individual URL-safe GIFs for README embeds. It is a prerelease with a non-`v*` tag so `/releases/latest`, the updater and `create-release.yml` ignore it; `/api/update/releases` filters it out. Never delete it.
- C++ formatting: CI (`cpp-format` job) runs `scripts/check_cpp_format.sh origin/<base>`, which checks only the first-party C++ lines a PR changed against `.clang-format` (clang-format 21.1.8 via pip; `thirdparty/` excluded). Run it locally the same way, `--staged` before committing, or `--fix` to reformat just those lines. Never mass-reformat files.
- Build outputs, profiles, videos belong in release assets, not git.
- README screenshots and animations live in `docs/media/` (keep each file small; `.gitignore` ignores any directory named `images`, so don't use that name). Regenerate them with the emulator + Playwright instead of hand-editing; `scripts/render_scene_video.sh` gives the LED-panel look for scene clips.

## CI

`.github/workflows/ci.yml` runs on pushes to `master` and PRs to any base branch. It lints, tests and builds react-web (pnpm + Node 22), then uploads `web-build`. The reusable `.github/workflows/build-matrix.yml` downloads that artifact for the Pi and desktop packages (`cross-compile`, `desktop-linux`, `desktop-windows`), the complete emulator suite, and selected ASan+UBSan regressions plus `sanitizer_scene_sweep` (every previewable scene for 30 frames via `preview_gen --strict --allow-still`; registered only in sanitizer builds). TSan remains a local preset. See `docs/ci-performance.md` for cache and release-artifact reuse.
