# Hobby and seasonal scenes

Native scenery uses a shared float RGB canvas and runs on the Pi, in previews,
and on the desktop scene worker. Outdoor scenes follow the environment Runtime
Input; time of day, weather and season can each be overridden in the web UI.

## Seasonal scenery

- **Forest path** (`season_forest_path`): a winding woodland path, grazing deer,
  seasonal foliage and drifting petals/leaves/fireflies. Clear daylight adds
  broken sunlight on the path; rain leaves small sky-reflecting pools with sparse
  ripples. Snow hides wet-ground details.
- **Cottage** (`season_cottage`): a garden, chimney smoke, windows and a gate lamp.
  Wet paving catches broken warm reflections after dusk. Snow collects along
  the roof ridge, eaves and fence rails, with short icicles under the eaves.
  Decorations follow active occasions or the scene's Decorations override.

Both scenes include fixed time/weather/season variants. The cottage also has
Christmas, Halloween, Easter and New Year's Eve looks. Automatic Mode uses their
real-world-following look; fixed variants are off by default in Automatic Mode.

Static scenery is cached until the environment changes enough to repaint it.
Rain ripples and reflected highlights touch only small areas each frame. Shared
precipitation reduces its particle budget with `render_quality_scale()`.

## Railway Viaduct

**Railway Viaduct** (`railway_viaduct`) shows a short passenger train crossing a
stone viaduct over a river. It follows the real time of day, weather and season:
the sun or moon leaves a path on the water, clouds drift behind the ridges,
snow settles on the parapet and the far-bank trees change with the season. After
dark the carriage windows, headlight and cottage window light up, and the lit
windows reflect in the river. The first train runs as the scene opens, then one
crosses every two minutes at default speed.

## Balloon festival

**Balloon festival** (`balloon_festival`) shows hot-air balloons drifting over a
patchwork valley with a village, festival tents and one balloon held on the
ground. It follows the real time of day, weather and season; after dark the
burners light the envelopes from inside.

## Starling murmuration

**Starling murmuration** (`boids`, the id of the flocking demo it replaced, so
saved presets keep working) shows starlings over a wetland at dusk. Each bird
steers by its seven nearest neighbours (found through a grid), keeps a nearly
constant speed and turns smoothly; turns start at one bird and roll through the
flock as dark bands, because banking birds show more wing. Far birds are single
specks and the flock's shape comes from their density; a few nearer birds and
the occasional falcon show wingbeats.

The scene opens on a flock already wheeling in view. Each flock performs for a
while, then flies off or gathers over the reeds and drops into them to roost;
the sky stays empty for a spell (apart from small groups passing) until the
next flock, of a different size, flies in. Time of day stays dusk; weather
(clear, cloudy, fog) and season follow the real world. Flock size shrinks with
`render_quality_scale()`.

## Previewing changes

Build the emulator preset, then render the base scenes and their affected looks:

```bash
scripts/generate_scene_previews.sh --scenes season_forest_path,season_cottage
emulator_build/install/bin/preview_gen --scenes season_forest_path/rain,season_cottage/snow --quality 0.6 --output /tmp/seasonal-previews
```

Use `preview_gen --dump-manifest --manifest-out /tmp/scenes.json` to list the
current variants. See [scene execution](../../docs/SCENE_EXECUTION.md) for timing,
quality and remote-contract rules.

## River Village

`river_village` follows a mountain village along the water, below a volcano.
People stroll along the quay and over the red bridge (under umbrellas when it
rains), and a covered boat drifts by. A local train
passes every three minutes, individual homes settle down for the night, and
fireflies gather on summer evenings. Lanterns reflect in wet paving, and a meteor crosses clear night skies every eleven minutes. The timetable, lights, and reflections
are functions of wall time, so they continue across scene changes and
restarts without simulation in the background. Speed scales the timetable
as well as the animation. Deterministic renders use the preview timeline,
starting during a crossing. Pin the time, season or weather for a fixed look.

## Soccer pitch

`soccer_pitch` shows a floodlit match from the side stand; the camera follows
the ball. The match is simulated: the team in possession spreads and looks for a
free team mate with an open lane, the other side presses with its nearest player
and marks, tackles win the ball or knock it loose, and keepers dive for a corner
they may misjudge. `initialize()` plays ahead until an attack is on, so the scene
opens mid-match. With music passes wait for a beat and a drop asks for a shot.

## Drawing kit for landscapes and people

`matrix/scenes/LandscapeKit.h` adds to the shared painter: `bake()` paints a
transparent `Sprite` once (single copy or a layer that repeats sideways),
`paint_range()` paints craggy snow-capped mountains and `person()` draws an
outlined figure with real clothes from a `Pose`. `soccer_pitch`,
`activity_skiing`, `hike_alpine_lake`, `harbour_dawn` and `river_village` use it.

## Growing Town

`growing_town` is a town by a lake that really grows. It starts as one farmhouse
on the day the panel first runs it. A house is added every few days at first and
more rarely later; a church, a windmill, a quay with lamps, boats and a big wheel
follow, and houses get a second storey. After about two years the town is full and
only its trees still grow. Every panel has a different town.

Nothing is simulated in between: the picture is a function of a seed, the first day
and the clock (`matrix/scenes/TownPlan.h`). The plugin saves the seed and first day
once under `pluginConfigs` → `HobbyScenes.town` in `config.json` and publishes them
as the Runtime Input `town`, which the desktop worker receives too. They are not
saved while the Pi's clock is still unset. Previews use a fixed seed.

*Age in days* pins an age (-1 follows the calendar); the variants `day_1`,
`month_1`, `month_6`, `year_1` and `year_3` do the same.
