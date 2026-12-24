#pragma once

// The film: a list of shots over the song, each a pure function of song time.

#include <vector>

#include "World.h"

namespace SongScenes::Suburb {

/// What a shot painter gets: song time, time into the shot, a cleared stage.
struct Ctx {
    float t = 0.0f;    ///< song seconds
    float u = 0.0f;    ///< seconds since the shot started
    float len = 1.0f;  ///< length of the shot
    Stage& s;
    Image& img;
    Workers& workers;
    void render() { s.render(img, workers); }
    [[nodiscard]] float k() const { return sat(u / len); }
};

using Painter = void (*)(Ctx&);
struct Shot {
    float start;  ///< song seconds
    Painter paint;
    float fade = 0.0f;  ///< crossfade from the previous shot, seconds; 0 = cut
};

const std::vector<Shot>& edit();

class Film {
public:
    using Pixels = std::vector<std::array<std::uint8_t, 3>>;
    void render(float t, Pixels& out);

private:
    void paint(int shot, float t, Image& img, Look& look);
    Stage stage_;
    Image a_, b_;
    Workers workers_;
};

inline constexpr float Duration = 318.586f;

}  // namespace SongScenes::Suburb
