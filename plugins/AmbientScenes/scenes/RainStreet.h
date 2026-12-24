#pragma once

#include <shared/matrix/audio_kit.h>

#include <array>
#include <vector>

namespace AmbientScenes {

/// The still parts of the `rain` scene: a row of old town houses with shops at
/// dusk, painted once in a 128 × 128 design space and then resampled to the panel.
namespace RainStreet {

constexpr int Size = 128;
constexpr int Ground = 86;  // first row of the pavement, where the houses stand
constexpr int Kerb = 93;    // the road starts below this row
constexpr float LampX = 68.5f, LampY = 42.0f;

/// Awnings that shed water: from x0 to x1, dripping from row y.
struct Eave {
    int x0, x1, y;
};
constexpr std::array<Eave, 3> Eaves{{{1, 34, 71}, {75, 98, 70}, {101, 126, 69}}};

struct Weather {
    float fog = 0.0f;    // 0 clear air .. 1 thick mist
    float storm = 0.0f;  // 0 gentle evening .. 1 cloudburst
};

struct Picture {
    std::vector<AudioKit::RGB> scene;       // houses, sky, lamp and the bare wet ground
    std::vector<AudioKit::RGB> reflection;  // light mirrored on the ground, added on top (black above it)
    std::vector<float> light;               // how much lamp and shop light a falling drop catches, 0..1
};

[[nodiscard]] Picture paint(const Weather& weather);

}  // namespace RainStreet
}  // namespace AmbientScenes
