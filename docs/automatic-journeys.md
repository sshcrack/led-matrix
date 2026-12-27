# Automatic visual journeys

Automatic Mode now follows a repeating 24–36 minute composition. The configured Director seed determines its duration and initial motif. Five phases smoothly shape intensity, motion, and scene dwell: settle, explore, rise, crest, and release. Successive journeys rotate through organic, depth, geometric, and particle motifs; motif preference fades away at each cycle boundary.

For about half of all Spotify tracks an album-cover look also goes up 4–14 s before the song ends (up to 30 s when the current scene's dwell is over anyway), so the song change happens on screen; it then keeps running for about 10 s of the new song. Outside and Chill are exempt, like the other Spotify cuts.

Journeys influence ranking rather than excluding scenes. Existing runtime eligibility, render-budget penalties, recent-scene penalties, Spotify track introductions, and prepared-video handoffs still apply. Active music retains 82% of the intensity/motion target; without music the journey has more influence. Detected silence keeps the display restrained. Album art and music-video dwell times retain their track-aware timing.

Only time spent running Automatic Mode advances the journey. Manual playback, pinned scenes, and Scene Lab do not advance it. Applying a Director seed resets the journey and selection history. A process restart starts at the beginning; journey position is not persisted. Reproducible playback requires the same seed, selection history, input timeline, elapsed playback time, and eligible catalog.

The web Diagnostics page shows the current phase, motif, elapsed time, and progress. `/diagnostics` exposes these under `director.journey`, alongside the composed targets in `director.context` and explanations on ranked candidates.

## Rotation

A scene that was shown rests: its score starts low and recovers with every other scene that follows, until most of the catalogue had a turn (at most 32 presentations). When only a few scenes suit the moment, such as December evenings or one music style, the rest shrinks to fit. Another look of the same scene counts as the scene itself, and the very same look costs a little extra.

The director then draws between scenes first and between the looks of the chosen scene second, so a scene with many variants is not more likely than one without. The last presentations are saved to `automatic_recent.json` in the data directory (at most every five minutes), so a restart continues the rotation instead of opening with the same favourites. Applying a Director seed clears them.

Without music, a scene that no longer fits the target is cut only after 20 seconds. `director_music_sim --ambient <minutes>` prints how many scenes a run used and how soon they came back.

## Musical sections

The desktop audio analyzer detects sustained changes in the relative spectral shape. A short smoothed profile is compared with a slower reference. A difference must persist for approximately 1.5 beats (bounded to 0.65–1.2 seconds); a six-second cooldown limits repeated events. Startup and sustained silence/resume reacquire the reference without emitting a section.

This recognizes changes in instrumentation without requiring a simultaneous percussive onset. Its profile is normalized independently of the adaptive visual bands, so changing playback volume does not itself imply a new section. It is a timbral-change heuristic, not a verse/chorus classifier. Beat, onset, and drop detection retain their existing logic and wire format.

## Verification

- `automatic_director_smoke`: phase-dependent selection/pacing, reset/repeatability, and six simulated hours of continuous, cadence-independent progression.
- `section_tracker_smoke`: sustained changes, transient/percussion rejection, silence/resume, and multiple update cadences.
- `audio_analyzer_benchmark`: full FFT/feature pipeline, a smooth instrumentation crossfade followed by a volume change, steady drums across 72–180 BPM, silence, noise, resume, and tempo changes.
- Built-in shader smoke tests and the five-frame shader review workflow cover idle and music rendering at 128×128.

## Automatic styles and feedback

The style picker also offers Cozy (warm interiors and scenery), Cinema
(landscapes and space), Focus (steady, minimal motion) and Sleep (low activity).
These styles give scenes more time, up to 210 seconds. Sleep does not change
panel brightness. Media timing and the render-cost cap still apply.

Without music, handoffs last longer (up to 1.8 s) and the planner avoids
repeating the effect it used last; `soft_wipe` and `cloud_dissolve` exist for
these calm moments.

For ordinary transitions the director uses tags such as garden, desert and
night to estimate palette continuity. Repeating the same subject costs more
than matching its palette earns. No frame capture is needed. A music drop can
break the pattern. Diagnostics explain both adjustments.

Skipping an automatic look lowers its score for 15 minutes of automatic
playback, with the penalty fading linearly. This affects the exact variant,
keeps it eligible in small collections, and clears on reseed or restart.
Explicit favorites and hidden looks remain saved separately.
