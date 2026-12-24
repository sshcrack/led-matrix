#include "MessageInABottleOpus56Scene.h"

#include <algorithm>
#include <cmath>

#include "Music.h"

namespace SongScenes {

namespace {
SongInfo bottle_song()
{
    return {"song_message_in_a_bottle_opus56", "The Police", "Message In A Bottle", {"1oYYd2gnWZYrt89EBXdFiO"}, 290.28f};
}

/// Sections for the kit; the film's own edit and beats are in Act*.cpp and Timing.h.
Storyboard bottle_sections()
{
    return {290.28f,
            {{0.0f, "intro", 0.6f},
             {13.7f, "verse1", 0.6f},
             {38.6f, "chorus1", 0.8f},
             {61.5f, "verse2", 0.6f},
             {86.4f, "chorus2", 0.8f},
             {131.1f, "verse3", 0.65f},
             {159.5f, "chorus3", 0.9f},
             {178.0f, "voyage", 0.75f},
             {209.9f, "outro", 0.9f}},
            {},
            {{0.33f, 151.0f, 4}}};
}

/// Linear light to 0..255 sRGB.
float encode(float c)
{
    c = std::clamp(c, 0.0f, 1.0f);
    return 255.0f * (c <= 0.0031308f ? 12.92f * c : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f);
}
}  // namespace

MessageInABottleOpus56Scene::MessageInABottleOpus56Scene() : SongScene(bottle_song(), bottle_sections()) {}

void MessageInABottleOpus56Scene::initialize(int width, int height)
{
    SongScene::initialize(width, height);
    film_w_ = film_h_ = 0;
}

void MessageInABottleOpus56Scene::paint(const SongFrame& frame)
{
    if (film_w_ != buf_.w || film_h_ != buf_.h) {
        film_w_ = buf_.w;
        film_h_ = buf_.h;
        film_.resize(film_w_, film_h_);
    }
    film_.paint(frame.following_spotify ? Miab56::from_spotify(frame.t) : frame.t);
    const auto& picture = film_.frame().px;
    const size_t count = std::min(picture.size(), buf_.px.size());
    for (size_t i = 0; i < count; ++i) buf_.px[i] = {encode(picture[i].x), encode(picture[i].y), encode(picture[i].z)};
}

void MessageInABottleOpus56Scene::describe(Scenes::SceneDescriptor& d) const
{
    d.family = "song";
    d.intensity = 0.7f;
    d.motion = 0.65f;
    d.performance_cost = 1.0f;
}

}  // namespace SongScenes
