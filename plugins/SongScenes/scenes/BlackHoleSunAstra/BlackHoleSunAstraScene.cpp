#include "BlackHoleSunAstraScene.h"

namespace SongScenes {
namespace {
constexpr float durationSeconds = 318.586f;
}

BlackHoleSunAstraScene::BlackHoleSunAstraScene()
    : SongScene({"song_black_hole_sun_astra", "Soundgarden", "Black Hole Sun", {"2EoOZnxNgtmZaD8uUmz2nD"}, durationSeconds},
                Storyboard(durationSeconds,
                           {{0, "lamp", .18f},
                            {15.50f, "keeper", .47f},
                            {54.25f, "eclipse", .83f},
                            {74.64f, "watch", .42f},
                            {113.26f, "release", .85f},
                            {145.38f, "ascent", .9f},
                            {172.03f, "chase", 1},
                            {203.70f, "submerged", .24f},
                            {217.58f, "resurface", .83f},
                            {249.12f, "shatter", 1},
                            {281.64f, "flower", .91f},
                            {302.02f, "home", .35f},
                            {308.73f, "feather", .1f}},
                           {},
                           {{0, 105},
                            {15.50f, 104.5f},
                            {54.53f, 106},
                            {74.97f, 104.8f},
                            {113.83f, 106.2f},
                            {145.66f, 106.9f},
                            {172.60f, 109},
                            {206.97f, 106},
                            {249.66f, 108}}))
{
}

void BlackHoleSunAstraScene::paint(const SongFrame& frame)
{
    // preview_gen timestamps the start of each exposure. Scene has already
    // advanced the frame clock by dt here. Keep the double timeline until
    // the final conversion to avoid accumulating error over 9,558 frames.
    const auto& clock = frame_context();
    float t = frame.t;
    if (clock.deterministic && !frame.following_spotify)
        t = static_cast<float>(std::fmod(clock.elapsed_seconds - clock.delta_seconds, durationSeconds));
    Astra::expose(frame_, buf_, t);
}

void BlackHoleSunAstraScene::describe(Scenes::SceneDescriptor& d) const
{
    SongScene::describe(d);
    d.intensity = .78f;
    d.motion = .76f;
    d.performance_cost = .93f;
}
}  // namespace SongScenes
