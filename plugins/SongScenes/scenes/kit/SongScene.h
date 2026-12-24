#pragma once

// Base class of every song scene: a scene made for one specific song
// (docs/SONG_SCENES.md). It owns the song identity, the song clock, the
// storyboard and the audio plumbing; a subclass only paints.
//
//   class BlackHoleSunScene final : public SongScene {
//   public:
//       BlackHoleSunScene() : SongScene(info(), storyboard()) {}
//   protected:
//       void paint(const SongFrame& f) override { ... buf_ ... }
//   };
//
// Every frame the base resolves the song time (Spotify position while the
// song plays there, otherwise free-running from 0), the current section, the
// beat (live audio beats when available, else the storyboard's tempo map)
// and the energy, then calls paint() and blits buf_.

#include <shared/matrix/audio_kit.h>

#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "SongClock.h"
#include "Storyboard.h"
#include "Video.h"
#include "shared/matrix/Scene.h"
#include "shared/matrix/plugin/main.h"

namespace SongScenes {

/// Which song a scene is made for. Spotify track ids are matched exactly;
/// artist + title also match other recordings (remasters, compilations).
struct SongInfo {
    std::string scene_id;  ///< "song_black_hole_sun"
    std::string artist;    ///< "Soundgarden"
    std::string title;     ///< "Black Hole Sun"
    std::vector<std::string> spotify_track_ids;
    float duration = 0.0f;  ///< seconds, Spotify's duration_ms / 1000
};

/// Everything a song scene needs to paint one frame.
struct SongFrame {
    float t = 0.0f;                  ///< song seconds
    float dt = 0.0f;                 ///< frame delta, clamped
    bool following_spotify = false;  ///< t comes from Spotify playback
    bool seeked = false;             ///< t jumped (seek, loop, resync): reset transient state
    Storyboard::SectionState section;
    Storyboard::Beat beat;                           ///< tempo-map beat at t
    bool beat_hit = false;                           ///< a beat landed this frame (audio, else tempo map)
    bool bar_hit = false;                            ///< a downbeat landed this frame (tempo map)
    float energy = 0.5f;                             ///< storyboard energy, lifted by live loudness when audio flows
    bool audio = false;                              ///< live audio analysis is fresh
    const AudioState::Snapshot* analysis = nullptr;  ///< valid during paint() only
    const AudioKit::SpectrumFollower* spectrum = nullptr;
    float loudness = 0.0f;                       ///< live loudness 0..1, 0 without audio
    float kick = 0.0f, snare = 0.0f;             ///< live drum features 0..1, 0 without audio
    bool drop_hit = false, section_hit = false;  ///< live analysis events
    ShotList::State shot;                        ///< the edit at t (empty when the scene has no shot list)
};

class SongScene : public Scenes::Scene {
public:
    SongScene(SongInfo info, Storyboard storyboard, ShotList shots = {});

    void initialize(int width, int height) override;
    bool render(rgb_matrix::FrameCanvas* canvas) final;
    void register_properties() override {}
    void set_random_seed(uint32_t seed) override { rng_.seed(seed); }

    [[nodiscard]] std::string get_name() const override { return info_.scene_id; }
    [[nodiscard]] std::string get_category() const override { return "Songs"; }
    [[nodiscard]] Scenes::SceneDescriptor get_descriptor() const final;
    [[nodiscard]] Scenes::SceneInputSpec get_runtime_input_spec() const override;
    [[nodiscard]] Scenes::SceneCapabilities get_capabilities() const override;
    [[nodiscard]] Previews::SceneSpec get_preview_spec() const override;
    [[nodiscard]] bool supports_virtual_time() const override { return true; }
    // Song scenes are rendered by the desktop scene worker: the desktop app is
    // connected while its owner listens, so the look may cost what it needs.
    bool needs_desktop_app() override { return true; }
    tmillis_t get_default_duration() override { return static_cast<tmillis_t>(info_.duration * 1000.0f); }
    int get_default_weight() override { return 1; }

    [[nodiscard]] const SongInfo& song() const { return info_; }
    [[nodiscard]] const Storyboard& storyboard() const { return storyboard_; }
    [[nodiscard]] const ShotList& shots() const { return shots_; }

protected:
    /// Paint one frame into buf_ (already sized; not cleared). The default
    /// plays the shot list: paint_shot() for the current shot and, during a
    /// transition, for the outgoing one too, then paint_transition().
    virtual void paint(const SongFrame& frame);
    /// Paint shot `shot.id` at `local` seconds into it (of `length`) into
    /// `target`. `frame` is the song-level frame (t, beat, energy, audio).
    virtual void paint_shot(const SongFrame& frame, std::string_view shot, float local, float length, AudioKit::Buffer& target);
    /// Mix the outgoing and incoming shot. Default: composite() with the
    /// shot's transition. Override for match cuts (Transition::Authored),
    /// e.g. zooming into a pupil that becomes the next shot's sun.
    virtual void paint_transition(const SongFrame& frame, const ShotList::State& state, const AudioKit::Buffer& from,
                                  const AudioKit::Buffer& to, AudioKit::Buffer& out);
    /// Fill the profile the director sees: family, intensity, motion,
    /// performance_cost and extra tags. Song tags are added afterwards.
    virtual void describe(Scenes::SceneDescriptor& d) const;

    float rnd() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(rng_); }
    [[nodiscard]] int field_step() const { return AudioKit::field_step(render_quality_scale()); }

    AudioKit::Buffer buf_;
    AudioKit::Buffer from_buf_;  ///< outgoing shot during transitions
    AudioKit::Buffer mix_buf_;   ///< transition output, swapped into buf_
    std::mt19937 rng_{0x50A6u};

private:
    SongInfo info_;
    Storyboard storyboard_;
    ShotList shots_;
    SongClock clock_;
    std::vector<std::string> match_tags_;
    AudioState::Snapshot audio_;
    AudioKit::SpectrumFollower spectrum_{32};
    AudioKit::EventTracker events_;
    long last_beat_ = 0;
    bool have_last_beat_ = false;
    float live_loudness_ = 0.0f;
};

/// Plugin wrapper for one song scene type.
template <typename SceneT>
class SongSceneWrapper final : public Plugins::SceneWrapper {
public:
    std::unique_ptr<Scenes::Scene> create() override { return std::make_unique<SceneT>(); }
};

}  // namespace SongScenes
