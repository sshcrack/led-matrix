# Song scenes

A song scene is a pixel-art music video for one specific song. It plays in Automatic Mode only while Spotify plays that song, follows the song's position, and animates what is being sung: each lyric line gets its own drawn moment (an eye opening on a line about eyes, a snake sliding through on a line about a snake), shots change with the song's phrases and flow into each other. It tells the song: its structure, what the lyrics are about and, where the song suggests one, a story or a character that develops over the video. The lines are interpreted, not illustrated word by word. It is neither one tableau where a single element changes nor a slick motion-graphics reel: camera moves and transitions serve the story. Agents design them from the song's lyrics, structure and sound. Status: pilot (2026-12-01). The first song is Soundgarden's "Black Hole Sun".

Everything in [Scene authoring](SCENE_AUTHORING.md) still applies (startup look, previews, review) except the Pi cost budget. This page covers what is different.

## How it fits together

| Part | Where | What it does |
|---|---|---|
| Song identity | `shared/matrix/include/shared/matrix/song_match.h` | Tags `song-scene`, `song:<spotify track id>`, `song-title:<artist>\|<title>`; `SongMatch::matches()` is the one matching rule (track id, or artist + title without "- Remaster" / "(Live)" decorations) |
| Director | `src_matrix/matrix_control/AutomaticDirector{Ranking,Switching}.cpp` | A song scene is eligible only while its song plays and the desktop app is connected, then outranks everything (`weight::song_scene`), cuts in once per track in every mode, holds for the rest of the track (`presentation_duration`), and leaves when the song stops or changes. Role `media`: drops and sections do not cut it. Tests: `automatic_director_smoke` (codes 80–88) |
| Kit | `plugins/SongScenes/scenes/kit/` | `SongScene` base class (plays the shot list; subclass paints shots), `SongClock` (song time), `Storyboard` (sections, cues, tempo map), `Video.h` (shot list and transitions, easing, keyframes, camera, pixel-art sprites, lines). Test: `song_scene_kit_smoke` |
| Scenes | `plugins/SongScenes/scenes/<Song>/` | One folder per song, registered in `matrix/SongScenes.cpp` and `CMakeLists.txt` |
| Prep | `scripts/song_scenes/prepare_song.sh` | Audio, analyzer recording, per-second timeline and synced lyrics in `.song-scenes/<slug>/` (git-ignored) |

### Song time

`SongClock` gives every frame the song position in seconds:
- While Spotify plays the scene's song: Spotify's `progress_ms` plus the input's age. Drift under 1.5 s is slewed (at most ±10 % speed); larger jumps (seeks) snap and set `SongFrame::seeked`.
- Otherwise (previews, renders, a manually started scene): free-running from 0 and looping over the song. `render_scene_video.sh --replay song.audr --audio audio.wav` also starts at 0, so the render lines up with the song.

The scene must look right at **any** second: people join a song mid-way and seek. Never build state up over the song so that a later moment depends on having watched the earlier ones. Derive the look from `t` and the storyboard, and keep only short-lived state (particles, flashes) that you reset on `seeked`.

### SongFrame

`paint(const SongFrame&)` gets: `t`, `dt`, `section` (id, progress, time since/until), `beat` (tempo-map index, phase, bar position), `beat_hit` (live beat when the analyzer is confident, else the tempo map), `bar_hit`, `energy` (storyboard energy, lifted by live loudness), and when live audio flows: `audio`, `analysis`, `spectrum`, `loudness`, `kick`, `snare`, `drop_hit`, `section_hit`. On the Pi, Spotify often plays without audio capture: the scene must work from the storyboard alone and treat live audio as extra detail.

### Shots and transitions

A song scene is an edit of shots. `ShotList` tiles the song with `Shot{start, id, in, in_length}`; the base class's default `paint()` calls `paint_shot(frame, id, local, length, target)` for the current shot and, while a shot enters, for the outgoing one too, then mixes them with `paint_transition()`:

- Built-in transitions (`composite()` in `Video.h`): `Cut`, `Crossfade`, `WipeLeft`, `WipeDown`, `Iris`, `ZoomIn`, `Flash`, `Glitch`, `Pixelate`, `Morph` (both shots ripple like liquid while one melts into the other), `LumaKey` (the new shot's bright parts appear first) and `ZoomThrough`: the camera flies into a point of the outgoing shot (`Shot::focus_x/y/r`, e.g. a pupil or a window) and the new shot opens out of that opening until it fills the screen.
- **Choose each transition for the story.** A hard cut where the song or the story jumps; a seamless move where one image grows out of the other, like one long camera move: fly into an eye and come out in the next scene (`ZoomThrough`), match cuts (a round eye becomes the round sun), shapes that morph, a camera move that carries on across the shot change. Write these as `Transition::Authored` and override `paint_transition()`; both shots are painted at their own times, so it can, for example, zoom the outgoing shot into a point and grow the incoming one out of it. Don't force seamlessness: a cut on a downbeat or a story jump is often the right call.
- Within a shot, animate: `Keyframes` and `Ease::*` for motion with weight (pop-ins with `out_back`, settles with `out_elastic`), `Camera` for pans, push-ins, rotation and shake (`to_world()` for per-pixel painting, `to_screen()` for placing sprites), `window()` for timed sub-animations.
- Draw characters and props as pixel art: `draw_sprite()` takes text rows with a palette, a scale and a flip; animate them by switching frames and moving them. Combine sprites with painted lighting and particles so it reads as a video, not clip art.

## Workflow for one song

1. **Prepare:** `scripts/song_scenes/prepare_song.sh <spotify track url>` (build the emulator preset first). Check that the recording's length matches Spotify's (the script warns otherwise): every timestamp is in Spotify's recording time.
2. **Study the song:** `lyrics.lrc` (time-synced lines), `timeline.txt` (per-second loudness, bands, onsets, change, tempo estimate), what you know about the song and its meaning. Settle on the arc, sections, tempo and meter, and the images it is about.
3. **Write the storyboard** in `.song-scenes/<slug>/storyboard.md` (local, it quotes lyrics): what the song is about in two sentences, the visual world and palette, the recurring signature image for the chorus, and a **shot list**: every sung line (from `lyrics.lrc`) with its time, what is animated on it, and how each shot turns into the next. Shots typically last one or two lines (2–8 s), shorter in loud parts; instrumental passages get their own shots driven by the music (solo, riffs, breaks).
4. **Build the scene** in `plugins/SongScenes/scenes/<Song>/`: a `SongInfo` (scene id `song_<slug>`, artist, title, Spotify id, duration), a `Storyboard` table (sections, line cues, tempo map), a `ShotList`, `paint_shot()` with one painter per shot, and `paint_transition()` for authored transitions. Describe the profile in `describe()` (family, intensity, motion, performance cost).
5. **Render against the song:** `scripts/render_scene_video.sh --scenes song_<slug> --replay .song-scenes/<slug>/song.audr --audio .song-scenes/<slug>/audio.wav --seconds <full length>`. Watch it with sound; also check single moments (`--start s --seconds n`).
6. **Visual review** like any scene (SCENE_AUTHORING §10), giving the reviewer the song's meaning (not the lyrics text) so it can judge the fit.

## Rules

- **No readable text.** The lyrics guide the visuals, they never appear on the panel: no words, letters or titles.
- **Lyrics and audio stay local.** `.song-scenes/` is git-ignored. Code, comments and commits may name the song and describe imagery and timing ("1:12 the sun sinks into the black disc"), but must not quote lyric lines.
- **A song scene is a music video, not scenery.** It only plays during its song, so it is busy with motion and storytelling where the song is, but each frame still reads at 128×128 and it follows the song's dynamics: quiet verses look quiet.
- **Animate the words, never write them.** Each sung line gets a visible animated beat that matches what is sung, on time (within about a beat of the line's timestamp).
- **Rendered on the desktop.** Song scenes require the desktop app (`needs_desktop_app()`; it is connected while its owner listens) and start with a quality hint below 1, so the Pi hands them to the desktop scene worker at once. They may be as expensive as a desktop CPU allows at 128×128; the Pi cost rules of SCENE_AUTHORING §8 do not apply. Without the desktop app the director does not play them. Still allocate nothing per frame, and render full quality whatever `render_quality_scale()` says.
- **Startup and any-time entry:** complete within 3 s from any start second; `scene_startup_liveness` checks the start of the song like any Automatic Mode scene.
- **Name clash:** don't name a free helper `storyboard()` or `shots()` and call it from your scene's constructor: it resolves to the `SongScene` member of that name, on an object that isn't built yet.
- **Identity:** scene id `song_<slug>`. Add the Spotify ids of the recordings you play; artist + title covers remasters.

## Model comparison

The pilot doubles as a model benchmark: several models made their own video for the same song. Everything is kept side by side in `plugins/SongScenes/scenes/`.

| Scene id | Folder | Model (effort) | Brief |
|---|---|---|---|
| `song_black_hole_sun` | `BlackHoleSun/` | gpt-6.2-sol (high) | Guided: kit, story direction, self-review; third pass |
| `song_black_hole_sun_opus` | `BlackHoleSunOpus/` | Claude Opus 5.5 (medium) | Guided: kit, story direction, self-review |
| `song_black_hole_sun_astra` | `BlackHoleSunAstra/` | gpt-6.3-astra (high) | Open: song material and technical rules only, told to listen to the audio |
| `song_black_hole_sun_opus56` | `BlackHoleSunOpus56/` | Claude Opus 5.6 (high) | Open: song material and technical rules only |
| `song_message_in_a_bottle_opus56` | `MessageInABottleOpus56/` | Claude Opus 5.6 (high) | Open: song material and technical rules only |

The Black Hole Sun scenes all match the same track, so Automatic Mode treats them as equal candidates. Start one by hand to see a specific version.
