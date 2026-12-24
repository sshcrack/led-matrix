#pragma once

// Where in its song a song scene is. While Spotify plays the scene's song the
// clock follows Spotify's playback position (smoothed: small drift is slewed,
// seeks snap). Otherwise it runs freely from 0 and loops over the song, which
// is what previews, `render_scene_video.sh --replay` (whose audio also starts
// at 0) and manually started scenes see. Header-only so tests can use it.

#include <algorithm>
#include <cmath>
#include <optional>

namespace SongScenes {

class SongClock {
public:
    explicit SongClock(float duration) : duration_(std::max(1.0f, duration)) {}

    struct Reading {
        float t = 0.0f;          ///< song seconds
        bool following = false;  ///< Spotify plays this song and drives the clock
        bool seeked = false;     ///< the clock jumped this frame (seek, loop, resync)
    };

    /// `spotify_seconds`: Spotify's position in this song (already advanced by
    /// the input's age), or nullopt when Spotify does not play it.
    Reading update(float dt, std::optional<float> spotify_seconds)
    {
        dt = std::clamp(dt, 0.0f, 0.25f);
        Reading r;
        if (spotify_seconds) {
            const float target = std::clamp(*spotify_seconds, 0.0f, duration_);
            const float error = target - t_;
            if (!following_ || std::fabs(error) > SnapSeconds) {
                r.seeked = std::fabs(error) > 0.05f;
                t_ = target;
            }
            else {
                // Slew at most 10 % faster or slower: drift fades within seconds
                // without visibly speeding up the animation.
                t_ += dt * (1.0f + std::clamp(error * 0.5f, -0.1f, 0.1f));
            }
            following_ = true;
        }
        else {
            following_ = false;
            t_ += dt;
            if (t_ >= duration_) {
                t_ = std::fmod(t_, duration_);
                r.seeked = true;
            }
        }
        r.t = std::clamp(t_, 0.0f, duration_);
        r.following = following_;
        return r;
    }

    void reset(float t = 0.0f)
    {
        t_ = t;
        following_ = false;
    }
    [[nodiscard]] float duration() const { return duration_; }

    static constexpr float SnapSeconds = 1.5f;

private:
    float duration_;
    float t_ = 0.0f;
    bool following_ = false;
};

}  // namespace SongScenes
