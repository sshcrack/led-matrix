// Song scene kit (plugins/SongScenes/scenes/kit, shared/matrix/song_match.h):
// matching rules, storyboard timing and the Spotify-following clock.
#include <shared/matrix/song_match.h>

#include <cmath>
#include <iostream>

#include "SongClock.h"
#include "Storyboard.h"
#include "Video.h"

namespace {
int failures = 0;
void check(bool ok, const char* what)
{
    if (!ok) {
        std::cerr << "FAIL: " << what << "\n";
        ++failures;
    }
}
bool near(float a, float b, float eps = 1e-3f)
{
    return std::fabs(a - b) <= eps;
}
}  // namespace

int main()
{
    using namespace SongScenes;

    // ---- matching ---------------------------------------------------------
    check(SongMatch::title_key("Song 2 - 2012 Remaster") == "song 2", "remaster suffix dropped");
    check(SongMatch::title_key("Foo (Live at Wembley)") == "foo", "parenthetical dropped");
    check(SongMatch::normalize("The Kids Aren't Alright") == "the kids arent alright", "apostrophe dropped");
    check(SongMatch::normalize("Guns N' Roses") == SongMatch::normalize("guns n roses"), "artist punctuation");
    check(SongMatch::normalize("Die Toten Hosen") == "die toten hosen", "spaces kept");
    const std::vector<std::string> tags{std::string(SongMatch::SceneTag), SongMatch::track_tag("abc"),
                                        SongMatch::title_tag("Soundgarden", "Black Hole Sun")};
    check(SongMatch::is_song_scene(tags), "song scene tag");
    check(SongMatch::matches(tags, "abc", "", ""), "track id match");
    check(SongMatch::matches(tags, "zzz", "Soundgarden", "Black Hole Sun - Remastered 2016"), "title match");
    check(!SongMatch::matches(tags, "zzz", "Soundgarden", "Fell on Black Days"), "other title");
    check(!SongMatch::matches(tags, "", "", ""), "nothing playing");

    // ---- storyboard -------------------------------------------------------
    const Storyboard board(100.0f, {{0.0f, "intro", 0.2f}, {20.0f, "verse", 0.4f}, {50.0f, "chorus", 0.9f}},
                           {{30.0f, 5.0f, "flash"}, {60.0f, 5.0f, "flash"}}, {{1.0f, 120.0f, 4}, {41.0f, 60.0f, 3}});
    auto s = board.section_at(35.0f);
    check(s.section && s.section->id == "verse" && near(s.progress, 0.5f), "section lookup");
    check(board.section_at(99.0f).next == nullptr, "last section has no next");
    check(near(board.energy_at(10.0f), 0.2f) && near(board.energy_at(50.0f), 0.65f), "energy crossfade midpoint");
    check(board.cue_progress("flash", 62.5f) > 0.49f && board.cue_progress("flash", 40.0f) < 0.0f, "cue progress");
    check(near(board.cue_level("flash", 33.0f), 1.0f) && board.cue_level("flash", 36.5f) < 0.5f, "cue envelope");
    check(near(board.since_cue("flash", 70.0f), 10.0f) && board.since_cue("flash", 10.0f) < 0.0f, "since cue");
    auto b = board.beat_at(3.0f);  // 120 bpm from 1 s: beat 4 -> bar 2, downbeat
    check(b.index == 4 && b.in_bar == 0 && near(b.phase, 0.0f), "beat grid");
    b = board.beat_at(42.5f);  // 80 beats in the first segment, then 60 bpm in 3/4
    check(b.index == 81 && b.in_bar == 1 && near(b.phase, 0.5f) && near(b.bpm, 60.0f), "tempo change");

    // ---- clock ------------------------------------------------------------
    SongClock clock(100.0f);
    auto r = clock.update(0.2f, std::nullopt);
    check(!r.following && near(r.t, 0.2f), "free run starts at 0");
    r = clock.update(0.1f, 42.0f);
    check(r.following && r.seeked && near(r.t, 42.0f), "first Spotify reading snaps");
    r = clock.update(0.1f, 42.3f);  // 0.2 s ahead of the clock: slew, not snap
    check(!r.seeked && r.t > 42.1f && r.t < 42.12f, "small drift is slewed");
    r = clock.update(0.1f, 80.0f);
    check(r.seeked && near(r.t, 80.0f), "seek snaps");
    SongClock looping(10.0f);
    for (int i = 0; i < 50; ++i) r = looping.update(0.25f, std::nullopt);  // 12.5 s on a 10 s song
    check(near(r.t, 2.5f), "free run loops");

    // ---- music video: easing, keyframes, camera, shots, transitions --------
    check(near(Ease::out_back(0.0f), 0.0f) && near(Ease::out_back(1.0f), 1.0f) && Ease::out_back(0.7f) > 1.0f, "out_back overshoots");
    const Keyframes zoom{{0.0f, 1.0f}, {2.0f, 3.0f, Ease::linear}, {4.0f, 3.0f}};
    check(near(zoom.at(-1.0f), 1.0f) && near(zoom.at(1.0f), 2.0f) && near(zoom.at(9.0f), 3.0f), "keyframes");
    Camera cam;
    cam.x = 100.0f;
    cam.y = 20.0f;
    cam.zoom = 2.0f;
    cam.angle = 0.4f;
    const auto [wx, wy] = cam.to_world(10.0f, 90.0f);
    const auto [sx, sy] = cam.to_screen(wx, wy);
    check(near(sx, 10.0f) && near(sy, 90.0f), "camera round trip");
    const ShotList edit(30.0f, {{0.0f, "eye"}, {10.0f, "snake", Transition::Morph, 2.0f}, {20.0f, "sun"}});
    auto shot = edit.at(11.0f);
    check(shot.shot->id == "snake" && shot.previous && shot.previous->id == "eye" && near(shot.transition, 0.5f) &&
              near(shot.previous_local, 11.0f) && near(shot.previous_length, 10.0f),
          "shot transition state");
    shot = edit.at(20.5f);
    check(shot.shot->id == "sun" && !shot.previous && near(shot.transition, 1.0f), "hard cut has no transition");
    AudioKit::Buffer from, to, out;
    from.resize(16, 16);
    to.resize(16, 16);
    out.resize(16, 16);
    from.fill({255, 0, 0});
    to.fill({0, 0, 255});
    for (const auto kind : {Transition::Crossfade, Transition::WipeLeft, Transition::WipeDown, Transition::Iris, Transition::ZoomIn,
                            Transition::Flash, Transition::Glitch, Transition::Pixelate, Transition::Morph, Transition::LumaKey,
                            Transition::ZoomThrough, Transition::Authored}) {
        composite(out, from, to, kind, 0.0f);
        const bool starts_old = out.px[136].r > 200.0f || kind == Transition::Glitch;
        composite(out, from, to, kind, 1.0f);
        check(starts_old && out.px[136].b > 200.0f && out.px[0].b > 200.0f, "transition ends on the new shot");
    }

    if (failures)
        return 1;
    std::cout << "song scene kit: matching, storyboard and clock behave\n";
    return 0;
}
