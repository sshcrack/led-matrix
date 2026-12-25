# Shadertoy Plugin for LED Matrix

This plugin integrates Shadertoy shaders into the LED Matrix system, allowing you to display and interact with a wide variety of Shadertoy visual effects on your LED matrix hardware. It supports both desktop and matrix environments, providing a seamless experience for previewing and running shaders.

## Features
- Fetches and displays shaders from [Shadertoy](https://www.shadertoy.com/)
- Supports random shader selection and prefetching
- Scene properties for customizing shader selection (URL, random mode, page range)
- Efficient caching and asynchronous fetching for smooth operation
- Desktop preview and matrix rendering support

## API Key Recommendation
For best results, it is **recommended** to set the `SHADERTOY_API_KEY` environment variable. This enables the plugin to use the official Shadertoy API for fetching shaders, which is more reliable and robust than HTML scraping.

- You can create an app and obtain your API key at: [https://www.shadertoy.com/myapps](https://www.shadertoy.com/myapps)
- Set the environment variable before running the application:
  ```sh
  export SHADERTOY_API_KEY=your_api_key_here
  ```
- If the API key is not set, the plugin will fall back to HTML scraping, which may be less reliable and subject to Shadertoy website changes.

## How It Works
- The plugin manages scenes that can display a specific shader or select random shaders from a configurable page range.
- It uses a scraper component to fetch shader IDs, either via the API (if the key is set) or by scraping the website.
- Prefetching and caching mechanisms ensure smooth transitions and minimal loading times.
- The desktop component allows previewing shaders before sending them to the matrix.

## Directory Structure
- `desktop/` – Desktop preview and plugin integration
- `matrix/` – Matrix plugin, scene, and scraper logic
- `overlay-ports/` – vcpkg overlays for the Shadertoy renderer dependency

## Requirements
- C++23 or later
- [cpr](https://github.com/libcpr/cpr) for HTTP requests
- [nlohmann/json](https://github.com/nlohmann/json) for JSON parsing

## License
See the repository license files and dependency licenses installed by vcpkg for details.

## Atmospheric scenes

- `shader:scenic_tidal_aquarium`: a planted aquarium beneath a shimmering water surface, with moss-topped rocks in a sand bed. Cichlids and an angelfish wander, slow down and turn around; a neon-tetra school turns as a ripple. A larger fish visits roughly every 73 seconds and the school parts around it; roughly every 3.5 minutes food flakes sink from the surface and the foreground fish rise to feed.
- `shader:scenic_planetary_vista`: a shaded ringed planet with drifting cloud bands and ring shadows, distant stars, and layered hills rim-lit by planetshine. A small moon orbits roughly every 2.5 minutes, passing behind the planet and then in front of it, and a meteor crosses the sky roughly every 23 seconds.
- `shader:scenic_aurora`: northern lights above a snow-dusted mountain range and an irregular spruce shoreline, reflected in gently rippling water. Roughly every 2.6 minutes a substorm brightens the curtains, speeds them up and adds a pink lower fringe for about 20 seconds.

`plugins/AmbientScenes/` has native Pi versions of the aquarium and the aurora (`tidal_aquarium`, `aurora_lake`) with the same look; change both when changing one. Its `planetary_vista` shows a different world. Automatic Mode uses only the native scenes, so the same picture does not come up twice; the shaders stay available for presets.

These scenes favor slow, calm motion. The aquarium and planetary vista respond subtly to music without depending on it. All three run on the connected desktop GPU and stream pixels to the Pi; no Shadertoy API key is required.

Built-in `shader:` scenes and local `custom_shader:` scenes also opt into the normal emulator `preview_gen` pipeline. The generator uses an isolated hidden-OpenGL helper, so it renders the real shader code without a running desktop client or Shadertoy network request. Audio-reactive shaders automatically use the same deterministic preview audio options (`--audio-bpm`, `--audio-profile`) as the other audio scenes. The network-backed random `shadertoy` scene remains excluded because it has no deterministic local shader source. On headless Linux, install `xvfb` so the helper can create its OpenGL context.

```bash
./scripts/generate_scene_previews.sh \
  --scenes 'shader:scenic_aurora,shader:music_neon_orbit' \
  --audio-bpm 132 --audio-profile percussion
```

Render a review set with `scripts/preview_shadertoy_shader.sh <shader.frag>`. The preview executable accepts an optional final frames-directory argument after the temporal limit, for capturing every rendered frame at 60 FPS:

```bash
xvfb-run -a desktop_build/tools/shadertoy_shader_preview \
  plugins/Shadertoy/shaders/scenic_tidal_aquarium.frag /tmp/aquarium.png \
  128 128 900 none -1 /tmp/aquarium-frames
```
