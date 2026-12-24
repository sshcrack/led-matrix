#include "Film.h"

#include "Set.h"

namespace SongScenes::Suburb {

const std::vector<Shot>& edit()
{
    static const std::vector<Shot> shots = [] {
        std::vector<Shot> s;
        s.reserve(80);
        act1(s);
        act2(s);
        act3(s);
        return s;
    }();
    return shots;
}

void Film::paint(int shot, float t, Image& img, Look& look)
{
    const auto& shots = edit();
    const auto i = static_cast<size_t>(shot);
    const float end = i + 1 < shots.size() ? shots[i + 1].start : Duration;
    stage_.reset();
    stage_.look.time = t;
    Ctx c{t, t - shots[i].start, end - shots[i].start, stage_, img, workers_};
    shots[i].paint(c);
    look = stage_.look;
}

void Film::render(float t, Pixels& out)
{
    const auto& shots = edit();
    t = std::clamp(t, 0.0f, Duration);
    int i = 0;
    while (static_cast<size_t>(i) + 1 < shots.size() && shots[static_cast<size_t>(i) + 1].start <= t) ++i;
    const Shot& now = shots[static_cast<size_t>(i)];
    Look look;
    paint(i, t, a_, look);
    grade(a_, look, out);
    if (i > 0 && t - now.start < now.fade) {
        static thread_local Pixels before;
        Look old;
        paint(i - 1, t, b_, old);
        grade(b_, old, before);
        const float k = ss(0.0f, 1.0f, (t - now.start) / now.fade);
        for (size_t p = 0; p < out.size(); ++p)
            for (size_t ch = 0; ch < 3; ++ch)
                out[p][ch] =
                    static_cast<std::uint8_t>(std::lround(mixf(static_cast<float>(before[p][ch]), static_cast<float>(out[p][ch]), k)));
    }
}

}  // namespace SongScenes::Suburb
