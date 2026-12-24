#include "BlackHoleSunOpus56Scene.h"

namespace SongScenes {

namespace {

SongInfo song_info()
{
    return {"song_black_hole_sun_opus56", "Soundgarden", "Black Hole Sun", {"2EoOZnxNgtmZaD8uUmz2nD"}, Suburb::Duration};
}

Storyboard song_sections()
{
    return Storyboard(Suburb::Duration,
                      {{0.0f, "intro", 0.2f},
                       {15.3f, "verse1", 0.55f},
                       {53.1f, "refrain1", 0.8f},
                       {72.0f, "hush", 0.3f},
                       {74.8f, "verse2", 0.5f},
                       {113.0f, "refrain2", 0.95f},
                       {171.5f, "solo", 1.0f},
                       {203.6f, "underwater", 0.25f},
                       {217.8f, "refrain3", 0.9f},
                       {303.1f, "outro", 0.4f}},
                      {}, {{16.39f, 52.6f, 4}});
}

}  // namespace

BlackHoleSunOpus56Scene::BlackHoleSunOpus56Scene() : SongScene(song_info(), song_sections()) {}

void BlackHoleSunOpus56Scene::describe(Scenes::SceneDescriptor& d) const
{
    d.family = "song";
    d.intensity = 0.7f;
    d.motion = 0.7f;
    d.performance_cost = 0.9f;
}

void BlackHoleSunOpus56Scene::paint(const SongFrame& frame)
{
    film_.render(frame.t, pixels_);
    for (int y = 0; y < buf_.h; ++y)
        for (int x = 0; x < buf_.w; ++x) {
            const int sx = x * Suburb::Size / buf_.w, sy = y * Suburb::Size / buf_.h;
            const auto& p = pixels_[static_cast<size_t>(sy * Suburb::Size + sx)];
            buf_.set(x, y, {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])});
        }
}

}  // namespace SongScenes
