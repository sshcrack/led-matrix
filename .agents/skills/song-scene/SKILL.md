---
name: song-scene
description: Design and build a song scene in led-matrix, a pixel-art music video for one specific song that plays while Spotify plays it, with shots and animations timed to each sung line and transitions chosen for the story. Use when asked to make, rework or review a scene for a named song or a Spotify track link.
---

# Song scene

Read `docs/SONG_SCENES.md` first (kit, director behaviour, rules), then `docs/SCENE_AUTHORING.md` for the general scene rules. Build the emulator preset before starting (`scripts/setup_worktree.sh --build`).

1. `scripts/song_scenes/prepare_song.sh <spotify track url>` writes audio, `song.audr`, `timeline.txt` and `lyrics.lrc` to `.song-scenes/<slug>/`. Stop and report if the recording's length differs from Spotify's by more than 2.5 s.
2. Read the lyrics closely, in their original language, for meaning, recurring images and arc. Read `timeline.txt` for sections (loudness, `change` peaks), quiet/loud contrast and tempo; check the tempo against the `Bpm` the analyzer reports in `song.audr` renders and your knowledge of the song.
3. Write `.song-scenes/<slug>/storyboard.md`: meaning (two sentences), the story or character arc that the video follows through the song's sections (interpret freely; no motion-graphics reel), visual world and palette, the signature chorus image, and a shot list covering every sung line (time, what animates, how the shot flows into the next) plus the instrumental passages. Keep it local, since it quotes lyrics.
4. Implement `plugins/SongScenes/scenes/<Song>/` on `SongScenes::SongScene`: `SongInfo`, the `Storyboard` table (sections, line cues, tempo map), a `ShotList`, `paint_shot()` per shot and authored match-cut transitions in `paint_transition()` (`kit/Video.h`: easing, keyframes, camera, sprites, transitions). Register it in `matrix/SongScenes.cpp` and `CMakeLists.txt`. Before writing a sprite or painter, look for an existing one: `shared/matrix/environment/paint.h`, `audio_kit.h`, HobbyScenes `Backdrop.h`.
5. Render the full song with its audio and look at it critically: `scripts/render_scene_video.sh --scenes song_<slug> --replay .song-scenes/<slug>/song.audr --audio .song-scenes/<slug>/audio.wav --seconds <length> --output .song-scenes/<slug>/videos`. Extract frames at each storyboard moment (`ffmpeg -ss <t> -i video.mp4 -frames:v 1 f.png`) and check that each one shows what the storyboard says and is recognisable at a glance. Also start renders mid-song (`--start`) to check any-time entry. Song scenes render on the desktop worker, so cost is not a constraint.
6. Run `ctest --test-dir emulator_build -R "song_scene|automatic_director_smoke|scene_registry_smoke|scene_startup_liveness" --output-on-failure`.

Never show lyric text on the panel, never commit `.song-scenes/` content or quote lyric lines in code or commits.
