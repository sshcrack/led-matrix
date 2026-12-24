#include "SongScene.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "shared/matrix/input_ids.h"
#include "shared/matrix/runtime_inputs.h"
#include "shared/matrix/song_match.h"

namespace SongScenes {

namespace {
const RuntimeInputs::SignalValue* find_signal(const RuntimeInputs::Signals& signals, std::string_view name)
{
    const auto it = std::find_if(signals.begin(), signals.end(), [name](const auto& entry) { return entry.first == name; });
    return it == signals.end() ? nullptr : &it->second;
}

/// Spotify's position in seconds when it plays a track these tags claim.
std::optional<float> spotify_position(const std::vector<std::string>& tags)
{
    std::optional<float> position;
    const auto read = [&](const RuntimeInputs::Signals& signals, double age) {
        const auto* playing = std::get_if<bool>(find_signal(signals, "playing"));
        if (!playing || !*playing)
            return;
        const auto text = [&](std::string_view name) -> std::string_view {
            const auto* s = std::get_if<std::string>(find_signal(signals, name));
            return s ? std::string_view(*s) : std::string_view{};
        };
        if (!SongMatch::matches(tags, text("track_id"), text("artist"), text("track")))
            return;
        const auto* progress = find_signal(signals, "progress_ms");
        if (const auto* ms = std::get_if<double>(progress))
            position = static_cast<float>(*ms / 1000.0 + age);
        else if (const auto* whole_ms = std::get_if<std::int64_t>(progress))
            position = static_cast<float>(*whole_ms / 1000.0 + age);
    };
    RuntimeInputs::inspect_available(RuntimeInputIds::SpotifyPlayback, std::cref(read));
    return position;
}
}  // namespace

SongScene::SongScene(SongInfo info, Storyboard storyboard, ShotList shots)
    : info_(std::move(info)), storyboard_(std::move(storyboard)), shots_(std::move(shots)), clock_(info_.duration)
{
    match_tags_.emplace_back(SongMatch::SceneTag);
    for (const auto& id : info_.spotify_track_ids) match_tags_.push_back(SongMatch::track_tag(id));
    if (!info_.artist.empty() && !info_.title.empty())
        match_tags_.push_back(SongMatch::title_tag(info_.artist, info_.title));
}

void SongScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    // Below 1 the Pi hands the scene to the desktop worker right away instead
    // of first measuring how slow it is locally (docs/SCENE_EXECUTION.md).
    set_render_quality_hint(0.5f);
    buf_.resize(matrix_width, matrix_height);
    buf_.prepare_blit();
    from_buf_.resize(matrix_width, matrix_height);
    mix_buf_.resize(matrix_width, matrix_height);
    audio_.spectrum.reserve(AudioProtocol::MaxSpectrumBins);
    audio_.waveform.reserve(AudioProtocol::MaxWaveformPoints);
    clock_.reset();
    have_last_beat_ = false;
    events_ = {};
}

bool SongScene::render(rgb_matrix::FrameCanvas* canvas)
{
    if (buf_.w != matrix_width || buf_.h != matrix_height) {
        buf_.resize(matrix_width, matrix_height);
        buf_.prepare_blit();
        from_buf_.resize(matrix_width, matrix_height);
        mix_buf_.resize(matrix_width, matrix_height);
    }
    const float dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);

    const auto reading = clock_.update(dt, spotify_position(match_tags_));

    SongFrame f;
    f.t = reading.t;
    f.dt = dt;
    f.following_spotify = reading.following;
    f.seeked = reading.seeked;
    f.section = storyboard_.section_at(f.t);
    f.beat = storyboard_.beat_at(f.t);
    f.energy = storyboard_.energy_at(f.t);
    f.shot = shots_.at(f.t);

    const bool grid_beat = have_last_beat_ && !reading.seeked && f.beat.index != last_beat_;
    f.bar_hit = grid_beat && f.beat.in_bar == 0;
    last_beat_ = f.beat.index;
    have_last_beat_ = true;

    AudioState::snapshot(audio_);
    const auto& audio = audio_;
    f.audio = audio.fresh();
    if (f.audio) {
        events_.update(audio);
        spectrum_.update(audio, dt);
        f.analysis = &audio;
        f.spectrum = &spectrum_;
        f.loudness = std::clamp(audio.feature(AudioProtocol::Feature::Loudness), 0.0f, 1.0f);
        f.kick = std::clamp(audio.feature(AudioProtocol::Feature::Kick), 0.0f, 1.0f);
        f.snare = std::clamp(audio.feature(AudioProtocol::Feature::Snare), 0.0f, 1.0f);
        f.drop_hit = events_.dropHit;
        f.section_hit = events_.sectionHit;
        // Trust live beats once the tracker is confident; the tempo map is the
        // fallback (Spotify without audio capture, quiet intros).
        const bool live_beats = audio.feature(AudioProtocol::Feature::BeatConfidence) > 0.35f;
        f.beat_hit = live_beats ? events_.beatHit : grid_beat;
        const float k = 1.0f - std::exp(-dt / 0.6f);
        live_loudness_ += (f.loudness - live_loudness_) * k;
        // The storyboard sets the shape; live loudness nudges it so a quiet
        // live take or a loud remaster still reads right.
        f.energy = std::clamp(f.energy * 0.75f + live_loudness_ * 0.35f, 0.0f, 1.0f);
    }
    else {
        events_.primed = false;
        f.beat_hit = grid_beat;
    }

    paint(f);
    buf_.blit(canvas);
    return true;
}

void SongScene::paint(const SongFrame& frame)
{
    const auto& st = frame.shot;
    if (!st.shot) {
        buf_.fill({0, 0, 0});
        return;
    }
    buf_.fill({0, 0, 0});
    paint_shot(frame, st.shot->id, st.local, st.end - st.start, buf_);
    if (st.previous && st.transition < 1.0f) {
        from_buf_.fill({0, 0, 0});
        paint_shot(frame, st.previous->id, st.previous_local, st.previous_length, from_buf_);
        paint_transition(frame, st, from_buf_, buf_, mix_buf_);
        buf_.px.swap(mix_buf_.px);
    }
}

void SongScene::paint_shot(const SongFrame&, std::string_view, float, float, AudioKit::Buffer& target)
{
    target.fill({0, 0, 0});
}

void SongScene::paint_transition(const SongFrame&, const ShotList::State& state, const AudioKit::Buffer& from, const AudioKit::Buffer& to,
                                 AudioKit::Buffer& out)
{
    const auto& shot = *state.shot;
    composite(out, from, to, shot.in, state.transition, shot.focus_x, shot.focus_y, shot.focus_r);
}

void SongScene::describe(Scenes::SceneDescriptor& d) const
{
    d.family = "song";
    d.intensity = 0.6f;
    d.motion = 0.6f;
    d.performance_cost = 0.4f;
}

Scenes::SceneDescriptor SongScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    describe(d);
    // Eligible, but the director only plays it while its song plays
    // (AutomaticDirectorRanking.cpp, SongMatch).
    d.automatic_eligible = true;
    d.music_affinity = 1.0f;
    for (const auto& tag : {"music", "song"})
        if (std::find(d.tags.begin(), d.tags.end(), tag) == d.tags.end())
            d.tags.emplace_back(tag);
    d.tags.insert(d.tags.end(), match_tags_.begin(), match_tags_.end());
    return d;
}

Scenes::SceneInputSpec SongScene::get_runtime_input_spec() const
{
    Scenes::SceneInputSpec s;
    s.accept(RuntimeInputIds::SpotifyPlayback);
    s.accept(RuntimeInputIds::Audio);
    return s;
}

Scenes::SceneCapabilities SongScene::get_capabilities() const
{
    auto caps = Scene::get_capabilities();
    caps.supports_audio = true;
    return caps;
}

Previews::SceneSpec SongScene::get_preview_spec() const
{
    // The audio fixture (or `render_scene_video.sh --replay song.audr`) drives
    // the analysis; the clock free-runs from 0 so it lines up with the replay.
    return Previews::SceneSpec::with_inputs({Previews::Inputs::Audio});
}

}  // namespace SongScenes
