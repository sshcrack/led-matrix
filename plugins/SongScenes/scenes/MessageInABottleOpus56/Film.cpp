#include "Film.h"

#include <array>
#include <span>

#include "Stage.h"

namespace SongScenes::Miab56 {

namespace {
constexpr float End = 290.5f;

struct Playing {
    const Shot* shot = nullptr;
    const Shot* previous = nullptr;
    float end = End, previous_start = 0.0f;
};

Playing find(float t)
{
    const std::array<std::span<const Shot>, 3> acts{act_one(), act_two(), act_three()};
    Playing p;
    for (const auto& act : acts)
        for (const auto& s : act) {
            if (s.start > t && p.shot) {
                p.end = s.start;
                return p;
            }
            p.previous = p.shot;
            p.shot = &s;
        }
    return p;
}

void play(Frame& f, const Shot& shot, float t, float end)
{
    f.fill({0, 0, 0});
    Stage stage(f, t, shot.start, end);
    shot.paint(stage);
    finish(f, stage.look);
}
}  // namespace

void Film::resize(int w, int h)
{
    now_.resize(w, h);
    before_.resize(w, h);
}

void Film::paint(float t)
{
    const Playing p = find(t);
    if (!p.shot) {
        now_.fill({0, 0, 0});
        return;
    }
    play(now_, *p.shot, t, p.end);
    const float k = p.shot->in_length > 0.0f ? (t - p.shot->start) / p.shot->in_length : 1.0f;
    if (k >= 1.0f || p.shot->in == Shot::In::Cut)
        return;
    if (p.shot->in == Shot::In::Fade && p.previous) {
        play(before_, *p.previous, t, p.shot->start);
        for (size_t i = 0; i < now_.px.size(); ++i) now_.px[i] = mix(before_.px[i], now_.px[i], smooth(k));
    }
    else if (p.shot->in == Shot::In::Flash) {
        const float a = pow2(1.0f - k);
        for (auto& c : now_.px) c = {std::min(1.0f, c.x + a), std::min(1.0f, c.y + 0.85f * a), std::min(1.0f, c.z + 0.6f * a)};
    }
    else if (p.shot->in == Shot::In::Black) {
        for (auto& c : now_.px) c *= smooth(k);
    }
}

}  // namespace SongScenes::Miab56
