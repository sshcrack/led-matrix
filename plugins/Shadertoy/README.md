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

## Built-in shaders

All of them react to music and have an idle animation without it. They run on the connected desktop GPU and stream pixels to the Pi; no Shadertoy API key is required.

- `shader:music_celestial_bloom`: a lotus on a night pond, mirrored in the water between lily pads. Bass opens the petals, beats send rings over the pond.
- `shader:music_neon_orbit`: a black hole that bends the light of its disc. Each radius of the disc follows one band of the spectrum; a drop fires the jets.
- `shader:music_spectrum_tunnel`: a glide through a brick vault whose lamp arches light up with the spectrum and mirror in the wet floor.
- `shader:music_subwoofer`: a speaker stack in a neon-lit alley; kicks throw the cone and shake the puddles.

`plugins/AmbientScenes/` has native Pi scenes for the calm motifs (`tidal_aquarium`, `aurora_lake`, `planetary_vista`); the shader versions of those were retired.

Built-in `shader:` scenes and local `custom_shader:` scenes also opt into the normal emulator `preview_gen` pipeline. The generator uses an isolated hidden-OpenGL helper, so it renders the real shader code without a running desktop client or Shadertoy network request. Audio-reactive shaders automatically use the same deterministic preview audio options (`--audio-bpm`, `--audio-profile`) as the other audio scenes. The network-backed random `shadertoy` scene remains excluded because it has no deterministic local shader source. On headless Linux, install `xvfb` so the helper can create its OpenGL context.

```bash
./scripts/generate_scene_previews.sh \
  --scenes 'shader:music_celestial_bloom,shader:music_neon_orbit' \
  --audio-bpm 132 --audio-profile percussion
```

Render a review set with `scripts/preview_shadertoy_shader.sh <shader.frag>`. The preview executable accepts an optional final frames-directory argument after the temporal limit, for capturing every rendered frame at 60 FPS:

```bash
xvfb-run -a desktop_build/tools/shadertoy_shader_preview \
  plugins/Shadertoy/shaders/music_celestial_bloom.frag /tmp/lotus.png \
  128 128 900 none -1 /tmp/lotus-frames
```
