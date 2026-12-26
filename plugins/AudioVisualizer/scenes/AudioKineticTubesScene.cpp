// A hanging grid of light tubes that turn on motors. Waves of light and
// rotation cross it, every kick snaps it, and a build-up lines all of them up.
#include "PartyScenes.h"

namespace Scenes {
using namespace AudioKit;

namespace {
enum Pattern { Wheel, Checker, Curtain, Propeller, Breathe, LineUp };
constexpr std::array<std::array<RGB, 2>, 4> Palettes{{{{{1, 0.12f, 0}, {1, 0.5f, 0.1f}}},
                                                      {{{0, 0.25f, 1}, {0, 0.9f, 1}}},
                                                      {{{1, 0, 0.35f}, {0.45f, 0, 1}}},
                                                      {{{0.1f, 1, 0.1f}, {1, 0.9f, 0}}}}};
}  // namespace

AudioKineticTubesScene::AudioKineticTubesScene()
{
    for (size_t i = 0; i < tubes_.size(); ++i) {
        const float u = static_cast<float>(i % Grid) - 3.5f, v = static_cast<float>(i / Grid) - 3.5f;
        tubes_[i].around = std::atan2(v, u);
        tubes_[i].out = len(u, v);
        tubes_[i].angle = tubes_[i].around;
    }
}

int AudioKineticTubesScene::pattern() const
{
    if (building_)
        return LineUp;
    if (pulse_.sinceDrop < 16.0f)
        return static_cast<int>(pulse_.sinceDrop / 4.0f);
    // Tracks that just keep going still change every two bars; quiet ones stay
    // with the two soft patterns.
    constexpr std::array<int, 5> Lively{Breathe, Wheel, Curtain, Propeller, Checker};
    if (pulse_.energy > 0.55f)
        return Lively[static_cast<size_t>(pulse_.beat() / 8 % 5)];
    return pulse_.beat() / 16 % 2 ? Curtain : Breathe;
}

bool AudioKineticTubesScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0;
    const bool keep = listen(dt);
    light_.fade(0.5f, dt);
    const float build = pulse_.build, kick = pulse_.kick, phase = pulse_.phase(), beats = static_cast<float>(std::fmod(pulse_.beats, 64.0));
    building_ = build > (building_ ? 0.04f : 0.18f);
    sway_ += dt * (1.0f + pulse_.energy + build * 5.0f);
    chase_ += dt * 8.0f * (build > 0.75f ? 4.0f : build > 0.4f ? 2.0f : 1.0f);  // rows per second, bottom to top
    chase_ -= 8.0f * std::floor(chase_ / 8.0f);
    const int now = pattern();
    const auto& colors = Palettes[static_cast<size_t>(pulse_.cycle % 4)];
    const float lineUp = smoothstep(0.1f, 0.8f, build), snap = 0.85f + 0.35f * kick;
    const int steps = std::max(1, static_cast<int>(std::ceil(dt * 60.0f)));
    const float h = dt / static_cast<float>(steps);

    for (size_t n = 0; n < tubes_.size(); ++n) {
        auto& tube = tubes_[n];
        const int i = static_cast<int>(n) % Grid, j = static_cast<int>(n) / Grid;
        const float u = static_cast<float>(i) - 3.5f, v = static_cast<float>(j) - 3.5f, d = tube.out;
        float aim = 0, b = 0;
        int color = j;
        switch (now) {
            case Wheel: {
                const float ring = d - phase * 7.5f;
                aim = tube.around + Pi / 2 + beats * Pi / 4;
                b = std::exp(-ring * ring * 1.1f) * (1.0f - phase * 0.35f) * 1.5f + 0.12f;
                break;
            }
            case Checker:
                aim = std::floor(beats - d * 0.09f) * Pi / 2 + ((i + j) % 2 ? Pi / 4 : -Pi / 4);
                b = ((i + j + pulse_.beat()) % 2 ? 1.0f : 0.14f) * (0.4f + 0.8f * kick) + 0.1f;
                color = i + j;
                break;
            case Curtain: {
                const float wave = 0.5f + 0.5f * std::sin(sway_ * 3.0f + u * 0.9f + v * 0.5f);
                aim = std::sin(sway_ * 1.2f + u * 0.55f) * 1.3f + v * 0.22f;
                b = wave * wave * wave * 1.3f + 0.08f;
                color = i + j;
                break;
            }
            case Propeller: {
                const float wave = 0.5f + 0.5f * std::cos(tube.around * 2.0f - beats * Pi / 2 + d * 0.55f);
                aim = tube.around * 2.0f + sway_ * 1.5f;
                b = 0.12f + 1.3f * wave * wave * wave * wave;
                break;
            }
            case Breathe: {
                const float wave = 0.5f + 0.5f * std::sin(sway_ * 1.7f - d * 1.1f);
                aim = Pi / 4 + std::sin(sway_ * 0.7f + d * 0.5f) * 0.9f;
                b = wave * wave * wave + 0.08f + (d < 2.2f ? 0.35f * kick : 0.0f);
                break;
            }
            default: {
                const float row = std::fabs(static_cast<float>(j) - (7.0f - chase_)), start = (i + j) % 2 ? Pi / 4 : -Pi / 4;
                aim = start + (Pi / 2 - start) * lineUp + (1.0f - build) * std::sin(sway_ + d);
                b = std::exp(-row * row * 0.6f) * 1.4f + 0.07f + build * build * 0.45f;
            }
        }
        b += pulse_.hush * ((d < 1.0f ? 0.55f : 0.0f) - b);  // four lamps left in the gap

        // The motor: a stiff spring that takes the shorter way, since a tube
        // looks the same after half a turn.
        for (int s = 0; s < steps; ++s) {
            float off = aim - tube.angle;
            off -= Pi * std::round(off / Pi);
            tube.speed += (off * 240.0f - tube.speed * 20.0f) * h;
            tube.angle += tube.speed * h;
        }
        b = (b + (phase < 0.5f ? pulse_.drop * 0.35f : 0.0f)) * snap;
        const RGB& c = colors[static_cast<size_t>(now == Propeller ? 0 : color % 2)];
        const float white = std::max(0.0f, b - 0.55f) * 0.75f;
        const float x = static_cast<float>(i) * 16.0f + 8.0f, y = static_cast<float>(j) * 16.0f + 8.0f;
        const float dx = std::cos(tube.angle) * 6.9f, dy = std::sin(tube.angle) * 6.9f;
        light_.line(x - dx, y - dy, x + dx, y + dy, (c * b + RGB{white, white, white}) * 1.05f, 1.15f);
        light_.line(x - dx, y - dy, x + dx, y + dy, c * (b * 0.24f), 2.8f);
    }
    present(canvas, 0.85f);
    return keep;
}

SceneDescriptor AudioKineticTubesScene::get_descriptor() const
{
    auto d = describe("kinetic-tubes", {"geometric", "symmetry", "lights"});
    d.intensity = 0.84f;
    d.motion = 0.80f;
    return d;
}
}  // namespace Scenes
