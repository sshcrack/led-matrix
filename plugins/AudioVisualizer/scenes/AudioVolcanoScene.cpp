#include "MusicVistaScenes.h"
#include "kit/GenreVistaKit.h"
#include "kit/SceneryKit.h"

namespace Scenes {
using namespace AudioKit;
using namespace SceneryKit;

namespace {
constexpr float PeakX = 63.0f, CraterY = 37.0f;
constexpr int HorizonY = 90, ShoreY = 99;  // open sea behind the island, its near waterline
constexpr int BillowSize = 24, BillowShapes = 4;
constexpr int CrustSize = 64;
constexpr float PlumeLife = 13.0f;
constexpr RGB LavaLight{255, 92, 26};

RGB lava_color(float heat)
{
    static constexpr std::array<RGB, 6> Ramp{RGB{58, 12, 14},  RGB{128, 20, 10},  RGB{205, 44, 8},
                                             RGB{250, 98, 12}, RGB{255, 158, 30}, RGB{255, 206, 70}};
    return gradient(Ramp, heat);
}

// Half width of the mountain at slope position s (0 crater rim, 1 shore).
float half_width(float s)
{
    return 7.0f + 17.0f * s + 33.0f * s * s;
}
}  // namespace

void AudioVolcanoScene::register_properties()
{
    add_property(sensitivity_);
    add_property(eruption_);
    add_property(lightning_);
}

void AudioVolcanoScene::paint_mountain()
{
    static constexpr std::array<RGB, 6> Rock{RGB{24, 16, 34}, RGB{38, 25, 46},  RGB{57, 37, 58},
                                             RGB{82, 53, 70}, RGB{114, 74, 82}, RGB{152, 104, 98}};
    static constexpr std::array<RGB, 4> Jungle{RGB{12, 26, 34}, RGB{18, 42, 42}, RGB{30, 62, 48}, RGB{54, 88, 56}};
    for (int y = static_cast<int>(CraterY) - 3; y < ShoreY; ++y)
        for (int x = 0; x < Side; ++x) {
            const float s = (static_cast<float>(y) - CraterY) / (static_cast<float>(ShoreY) - CraterY);
            const float jag =
                (fbm(static_cast<float>(x) * 0.13f, static_cast<float>(y) * 0.16f, 5) - 0.5f) * (3.0f + 9.0f * std::max(0.0f, s));
            const float u = (static_cast<float>(x) + 0.5f - PeakX + jag) / half_width(std::max(0.0f, s));
            // The rim is notched, higher on the left.
            const float rim = 1.6f - 1.3f * u + 1.2f * noise(static_cast<float>(x) * 0.5f, 3.0f, 8);
            if (std::fabs(u) > 1.0f || static_cast<float>(y) < CraterY - rim)
                continue;
            // Ridges run down the cone; gullies multiply towards the foot.
            const float phi = std::asin(u);
            const auto height = [s](float a) {
                const float wander = a + (fbm(a * 1.6f, s * 3.2f, 21, 3) - 0.5f) * 0.9f * s;
                const float r1 = 1.0f - std::fabs(2.0f * noise(wander * 3.1f + 9.0f, s * 0.9f, 31) - 1.0f);
                const float r2 = 1.0f - std::fabs(2.0f * noise(wander * 7.3f + 3.0f, s * 2.0f, 32) - 1.0f);
                const float r3 = noise(wander * 17.0f, s * 7.0f, 33);
                return r1 * 0.9f + r2 * (0.25f + 0.45f * s) + r3 * 0.22f;
            };
            const float slope = (height(phi + 0.05f) - height(phi - 0.05f)) * 2.6f;
            // Dusk light from the upper left, shadow side to the right.
            float light = 0.40f - 0.27f * std::sin(phi) + 0.34f * std::clamp(slope, -1.3f, 1.3f) - 0.06f * s;
            light += (noise(static_cast<float>(x) * 0.6f, static_cast<float>(y) * 0.8f, 44) - 0.5f) * 0.12f;
            RGB c = tone(Rock, light, x, y, 0.55f);
            const float tree =
                s + (fbm(static_cast<float>(x) * 0.11f, static_cast<float>(y) * 0.10f, 61) - 0.5f) * 0.55f - 0.10f * height(phi);
            if (tree > 0.74f) {
                const float crown = noise(static_cast<float>(x) * 0.55f, static_cast<float>(y) * 0.75f, 71);
                c = tone(Jungle, 0.15f + light * 0.75f + (crown - 0.5f) * 0.7f, x, y, 0.4f);
            }
            if (y >= ShoreY - 1)
                c = RGB{74, 58, 66};  // pale strip of beach
            back_.at(x, y) = c;
            land_[index(x, y)] = 1;
            glow_[index(x, y)] = 0.35f + 1.05f * std::clamp(0.5f + slope * 0.6f, 0.0f, 1.0f);  // scaled by the flows below
        }
}

void AudioVolcanoScene::paint_flows()
{
    // Each stream follows a gully (u = position across the cone), some leave
    // another one half way down, some die as cooled crust above the forest.
    struct Stream {
        float from, to, u0, u1, meander, width;
        int band;
    };
    static constexpr std::array<Stream, 7> Streams{{{0.0f, 1.0f, -0.20f, -0.33f, 0.085f, 1.0f, 0},
                                                    {0.30f, 0.80f, -0.24f, 0.03f, 0.075f, 0.7f, 1},
                                                    {0.0f, 1.0f, 0.35f, 0.47f, 0.080f, 0.9f, 2},
                                                    {0.42f, 0.86f, 0.38f, 0.20f, 0.060f, 0.6f, 1},
                                                    {0.0f, 0.52f, -0.62f, -0.72f, 0.060f, 0.55f, 3},
                                                    {0.55f, 0.90f, -0.27f, -0.58f, 0.050f, 0.55f, 3},
                                                    {0.55f, 0.78f, 0.42f, 0.70f, 0.040f, 0.5f, 3}}};
    std::vector<float> spread(Pixels, 0.0f);
    std::vector<int> owner(Pixels, -1);
    lava_.clear();
    for (std::size_t k = 0; k < Streams.size(); ++k) {
        const auto& st = Streams[k];
        const int y0 = static_cast<int>(CraterY + st.from * (ShoreY - CraterY)),
                  y1 = static_cast<int>(CraterY + st.to * (ShoreY - CraterY));
        float last = -1.0f;
        for (int y = y0; y < y1; ++y) {
            const float s = (static_cast<float>(y) - CraterY) / (ShoreY - CraterY);
            const float t = static_cast<float>(y - y0) / static_cast<float>(std::max(1, y1 - y0));
            const float bend =
                std::sin(s * 13.0f + static_cast<float>(k) * 2.1f) + 0.6f * std::sin(s * 29.0f + static_cast<float>(k) * 4.7f);
            const float u = st.u0 + (st.u1 - st.u0) * smoothstep(0.0f, 1.0f, t) + st.meander * bend * std::min(1.0f, t * 5.0f);
            const float x = PeakX + u * half_width(s);
            const float ends = st.to < 1.0f ? std::min(1.0f, (1.0f - t) * 4.0f) : 1.0f;
            const float half =
                st.width * (0.45f + 1.5f * s + 0.5f * noise(static_cast<float>(y) * 0.35f, static_cast<float>(k), 91)) * ends;
            const float left = std::min(x, last < 0 ? x : last) - half, right = std::max(x, last < 0 ? x : last) + half;
            last = x;
            for (int px = static_cast<int>(std::floor(left)); px <= static_cast<int>(std::floor(right)); ++px) {
                if (px < 0 || px >= Side || !land_[index(px, y)] || owner[index(px, y)] >= 0)
                    continue;
                owner[index(px, y)] = static_cast<int>(k);
                const float edge = std::clamp(std::fabs(static_cast<float>(px) + 0.5f - x) / std::max(0.8f, half), 0.0f, 1.0f);
                const float tip = st.to < 1.0f ? t * t : 0.55f * s;
                lava_.push_back({px, y, s, edge, tip, st.band});
                spread[index(px, y)] = 1.0f - 0.55f * tip;
            }
        }
    }
    // Lava light: a tight halo on the banks and a wide one over the slopes.
    std::vector<float> wide = spread;
    blur(spread, 1, 2);
    blur(wide, 5, 2);
    for (int y = 0; y < Side; ++y)
        for (int x = 0; x < Side; ++x) {
            const std::size_t i = index(x, y);
            const float d = len((static_cast<float>(x) + 0.5f - PeakX) * 0.8f, static_cast<float>(y) - CraterY + 3.0f);
            const float vent = std::exp(-d / 9.0f);
            if (land_[i])
                glow_[i] *= 0.50f * spread[i] + 0.62f * wide[i] + 0.26f * vent;
            else
                glow_[i] = 0.40f * vent + 0.16f * std::exp(-d / 26.0f) + (y >= HorizonY ? 0.45f * wide[i] : 0.0f);
        }
}

void AudioVolcanoScene::paint_coast()
{
    // Near shore: a fishing village on the left, palms on the right.
    front_.resize(Side, Side);
    frontMask_.assign(Pixels, 0);
    const auto put = [&](int x, int y, const RGB& c, float lit = 0.0f) {
        if (!front_.inside(x, y))
            return;
        front_.at(x, y) = c;
        frontMask_[index(x, y)] = 1;
        glow_[index(x, y)] = lit;
    };
    const auto bank = [](int x) {
        const float fx = static_cast<float>(x);
        const float left = 113.0f + 0.0052f * fx * fx + 1.3f * noise(fx * 0.25f, 1.0f, 3);
        const float right = 119.0f - 7.5f * smoothstep(92.0f, 118.0f, fx) + 1.2f * noise(fx * 0.3f, 2.0f, 4);
        return static_cast<int>(std::min({left, right, 125.0f}));
    };
    static constexpr std::array<RGB, 4> Ground{RGB{12, 18, 26}, RGB{18, 28, 34}, RGB{28, 42, 42}, RGB{44, 58, 48}};
    for (int x = 0; x < Side; ++x)
        for (int y = bank(x); y < Side; ++y) {
            const float grass = noise(static_cast<float>(x) * 0.7f, static_cast<float>(y) * 0.9f, 12);
            const int top = y - bank(x);
            put(x, y, tone(Ground, (top < 2 ? 0.75f : 0.45f - 0.03f * static_cast<float>(top)) + (grass - 0.5f) * 0.6f, x, y),
                top == 0 ? 0.55f : 0.0f);
        }
    struct House {
        int x, w, h;
        RGB wall, roof;
    };
    static constexpr std::array<House, 4> Houses{{{1, 11, 8, {78, 62, 74}, {92, 42, 46}},
                                                  {14, 9, 10, {92, 74, 70}, {58, 48, 78}},
                                                  {25, 12, 7, {70, 60, 78}, {104, 54, 44}},
                                                  {40, 8, 7, {84, 66, 72}, {62, 50, 76}}}};
    for (const auto& h : Houses) {
        const int base = bank(h.x + h.w / 2) + 2, top = base - h.h;
        for (int y = top; y <= base; ++y)
            for (int x = h.x; x < h.x + h.w; ++x)
                put(x, y, x >= h.x + h.w - 2 ? h.wall * 1.15f : h.wall * 0.8f, x == h.x + h.w - 1 ? 0.6f : 0.05f);
        const int rise = h.w / 2;
        for (int r = 0; r <= rise; ++r)  // gable roof with a lit ridge
            for (int x = h.x - 1 + r; x < h.x + h.w + 1 - r; ++x) {
                const bool right = x > h.x + h.w / 2;
                put(x, top - 1 - r, h.roof * (right ? 1.25f : 0.85f), x == h.x + h.w - r ? 0.8f : right ? 0.18f : 0.05f);
            }
        for (int wx = h.x + 2; wx + 1 < h.x + h.w - 1; wx += 4) {
            const RGB light = hash(static_cast<std::uint32_t>(wx * 7)) > 0.25f ? RGB{255, 190, 88} : RGB{196, 120, 60};
            for (int y = 0; y < 3; ++y)
                for (int x = 0; x < 2; ++x) put(wx + x, top + 2 + y, light);
        }
    }
    // Palms: a bent trunk and drooping fronds, their left edges lit by the lava.
    const auto palm = [&](float x, float base, float height, float lean, float size, const RGB& leaf) {
        float tx = x;
        for (int s = 0; s < static_cast<int>(height); ++s) {
            const float t = static_cast<float>(s) / height;
            tx = x + lean * t * t;
            const int y = static_cast<int>(base) - s;
            put(static_cast<int>(tx), y, RGB{58, 42, 48} * (s % 3 == 0 ? 0.75f : 1.0f), 0.6f);
            put(static_cast<int>(tx) + 1, y, RGB{34, 26, 38});
            if (t < 0.4f)
                put(static_cast<int>(tx) + 2, y, RGB{26, 20, 32});
        }
        const float topY = base - height;
        for (int f = 0; f < 9; ++f) {
            const float a = -Pi * 1.08f + static_cast<float>(f) * Pi * 1.16f / 8.0f;
            const float reach = size * (0.85f + 0.3f * hash(static_cast<std::uint32_t>(f * 13) + static_cast<std::uint32_t>(x)));
            for (int s = 0; s < static_cast<int>(reach * 1.4f); ++s) {
                const float t = static_cast<float>(s) / (reach * 1.4f);
                const float fx = tx + 0.5f + std::cos(a) * reach * t, fy = topY + std::sin(a) * reach * 0.62f * t + reach * 0.62f * t * t;
                const int drop = static_cast<int>((1.0f - t) * t * size * 0.55f + 0.6f);
                for (int d = 0; d <= drop; ++d)
                    if (d == 0 || (s + d) % 2 == 0)
                        put(static_cast<int>(fx), static_cast<int>(fy) + d, leaf * (d == 0 ? 1.35f : 0.8f),
                            d == 0 && std::cos(a) < 0.35f ? 0.45f : 0.0f);
            }
        }
    };
    palm(121.0f, 124.0f, 50.0f, -11.0f, 17.0f, RGB{24, 48, 46});
    palm(103.0f, 121.0f, 25.0f, 5.0f, 11.0f, RGB{30, 54, 48});
}

void AudioVolcanoScene::init_world()
{
    art_.resize(Side, Side);
    back_.resize(Side, Side);
    land_.assign(Pixels, 0);
    glow_.assign(Pixels, 0.0f);

    static constexpr std::array<RGB, 6> Sky{RGB{22, 20, 58},  RGB{38, 26, 76},  RGB{74, 34, 86},
                                            RGB{128, 48, 84}, RGB{190, 78, 74}, RGB{236, 132, 78}};
    static constexpr std::array<RGB, 3> Water{RGB{132, 66, 84}, RGB{54, 36, 78}, RGB{20, 22, 52}};
    for (int y = 0; y < Side; ++y)
        for (int x = 0; x < Side; ++x) {
            const float fx = static_cast<float>(x), fy = static_cast<float>(y);
            if (y >= HorizonY) {
                back_.at(x, y) = gradient(Water, (fy - HorizonY) / 34.0f);
                continue;
            }
            const float t = fy / HorizonY;
            RGB c = gradient(Sky, t * t * 0.35f + t * 0.65f);
            // Long streaks of cloud over the horizon, lit from below.
            const float streak = fbm(fx * 0.035f + 4.0f, fy * 0.19f, 14);
            c = lerp(c, lerp(RGB{70, 38, 84}, RGB{246, 142, 96}, t * t),
                     smoothstep(0.56f, 0.68f, streak) * smoothstep(0.25f, 0.7f, t) * 0.55f);
            if (hash(static_cast<std::uint32_t>(y * 131 + x * 7919)) > 0.9945f && t < 0.5f)
                c = c + RGB{120, 120, 140} * (1.0f - t * 1.7f);
            // Far islands.
            const float isle = 4.5f * smoothstep(0.0f, 14.0f, fx) * smoothstep(32.0f, 18.0f, fx) + 7.0f * smoothstep(100.0f, 116.0f, fx);
            if (fy > HorizonY - isle * (0.7f + 0.6f * noise(fx * 0.2f, 0.0f, 6)))
                c = RGB{96, 46, 88};
            back_.at(x, y) = c;
        }
    paint_mountain();
    paint_flows();
    paint_coast();

    crust_.resize(static_cast<std::size_t>(CrustSize * CrustSize));
    for (int y = 0; y < CrustSize; ++y)
        for (int x = 0; x < CrustSize; ++x) {
            // Two noise layers cross-faded over the height, so the scroll has no seam.
            const float f = static_cast<float>(y) / CrustSize;
            const float a = fbm(static_cast<float>(x) * 0.42f, static_cast<float>(y) * 0.27f, 81, 3);
            const float b = fbm(static_cast<float>(x) * 0.42f, static_cast<float>(y - CrustSize) * 0.27f, 81, 3);
            crust_[static_cast<std::size_t>(y * CrustSize + x)] = a + (b - a) * f;
        }

    billows_.resize(static_cast<std::size_t>(BillowSize * BillowSize * BillowShapes));
    for (int k = 0; k < BillowShapes; ++k)
        for (int y = 0; y < BillowSize; ++y)
            for (int x = 0; x < BillowSize; ++x) {
                // A big ball with smaller bulges around it; the nearest wins.
                const float px = (static_cast<float>(x) + 0.5f) / BillowSize * 2.0f - 1.0f,
                            py = (static_cast<float>(y) + 0.5f) / BillowSize * 2.0f - 1.0f;
                Billow best{0.0f, 0.0f, 0.0f};
                float front = -1.0f;
                for (int b = 0; b < 5; ++b) {
                    const std::uint32_t seed = static_cast<std::uint32_t>(k * 41 + b * 7 + 3);
                    const float a = static_cast<float>(b) * Tau / 4.0f + 1.4f * hash(seed);
                    const float off = b == 0 ? 0.0f : 0.40f + 0.12f * hash(seed + 2), r = b == 0 ? 0.62f : 0.36f + 0.16f * hash(seed + 1);
                    const float nx = (px - std::cos(a) * off) / r, ny = (py - std::sin(a) * off) / r;
                    const float d2 = nx * nx + ny * ny;
                    if (d2 >= 1.0f)
                        continue;
                    const float nz = std::sqrt(1.0f - d2), depth = nz * r + (b == 0 ? 0.0f : 0.22f);
                    if (depth > front) {
                        front = depth;
                        best = {std::min(1.0f, nz * 3.0f), std::clamp(0.42f - 0.38f * nx - 0.42f * ny + 0.12f * nz, 0.0f, 1.0f),
                                std::clamp(0.25f + 0.85f * ny - 0.1f * nx, 0.0f, 1.0f)};
                    }
                }
                billows_[static_cast<std::size_t>((k * BillowSize + y) * BillowSize + x)] = best;
            }

    embers_.clear();
    embers_.reserve(400);
    smoke_.clear();
    smoke_.reserve(80);
    steam_.clear();
    steam_.reserve(32);
    // Open on a standing column.
    for (int i = 0; i < 160; ++i) step_plume(0.1f, 0.35f);
}

void AudioVolcanoScene::step_plume(float dt, float energy)
{
    puffClock_ += dt * (1.35f + 0.5f * energy);
    while (puffClock_ >= 1.0f && smoke_.size() < 64) {
        puffClock_ -= 1.0f;
        smoke_.push_back({PeakX + (rnd() - 0.5f) * 6.0f, CraterY - 1.0f, 4.4f + rnd() * 3.0f, 0.0f, static_cast<int>(rnd() * 3.99f)});
    }
    for (auto& p : smoke_) {
        // Fast and narrow at the vent, then the wind bends it over below the top edge.
        p.life += dt;
        const float slow = std::max(0.0f, 1.0f - p.life / 9.0f);
        const float side = p.shape % 2 == 0 ? 1.0f : -1.0f;
        p.y -= dt * (0.15f + 4.4f * slow);
        p.x += dt * (0.2f + p.life * 0.80f + side * 0.9f);
        p.r += dt * (0.38f + 0.35f * slow);
    }
    std::erase_if(smoke_, [](const Puff& p) { return p.life > PlumeLife; });

    // Steam where the two long flows run into the sea.
    steamClock_ += dt * 2.2f;
    while (steamClock_ >= 1.0f && steam_.size() < 24) {
        steamClock_ -= 1.0f;
        const float x = rnd() < 0.5f ? 43.0f : 88.5f;
        steam_.push_back({x + (rnd() - 0.5f) * 5.0f, ShoreY - 1.0f, 1.6f + rnd(), 0.0f, static_cast<int>(rnd() * 3.99f)});
    }
    for (auto& p : steam_) {
        p.life += dt;
        p.y -= dt * 2.6f;
        p.x += dt * 1.5f;
        p.r += dt * 0.8f;
    }
    std::erase_if(steam_, [](const Puff& p) { return p.life > 3.6f; });
}

void AudioVolcanoScene::draw_puff(const Puff& p, const RGB* tones, float light, float alpha)
{
    const int x0 = std::max(0, static_cast<int>(p.x - p.r)), x1 = std::min(Side - 1, static_cast<int>(p.x + p.r));
    const int y0 = std::max(0, static_cast<int>(p.y - p.r)), y1 = std::min(HorizonY + 8, static_cast<int>(p.y + p.r));
    const float scale = BillowSize / (2.0f * p.r);
    for (int y = y0; y <= y1; ++y) {
        const int v = std::clamp(static_cast<int>((static_cast<float>(y) + 0.5f - p.y + p.r) * scale), 0, BillowSize - 1);
        const Billow* row = &billows_[static_cast<std::size_t>((p.shape * BillowSize + v) * BillowSize)];
        for (int x = x0; x <= x1; ++x) {
            const Billow& b = row[std::clamp(static_cast<int>((static_cast<float>(x) + 0.5f - p.x + p.r) * scale), 0, BillowSize - 1)];
            if (b.alpha <= 0.0f)
                continue;
            const int step = std::clamp(static_cast<int>(b.dusk * 4.0f + (bayer(x, y) - 0.5f) * 0.2f), 0, 3);
            art_.mix(x, y, lerp(tones[step], RGB{236, 96, 34}, std::min(0.80f, b.under * light)), b.alpha * alpha);
        }
    }
}

bool AudioVolcanoScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (art_.px.empty())
        init_world();
    spectrum_.update(audio, dt, 0.06f, 0.35f);

    const float kickF = feature(audio, AudioProtocol::Feature::Kick);
    const float snareF = feature(audio, AudioProtocol::Feature::Snare);
    const float bass = spectrum_.band(0.0f, 0.22f);
    const float strength = eruption_->get();
    const std::array<float, 4> bands{bass, spectrum_.band(0.2f, 0.4f), spectrum_.band(0.4f, 0.65f), spectrum_.band(0.65f, 1.0f)};

    const std::size_t maxEmbers = static_cast<std::size_t>(320.0f * render_quality_scale());
    const auto fountain = [&](int count, float power) {
        for (int i = 0; i < count && embers_.size() < maxEmbers; ++i) {
            const float spread = (rnd() - 0.5f) * (0.7f + power * 0.45f);
            const float speed = (22.0f + rnd() * 26.0f) * power;
            embers_.push_back({PeakX + (rnd() - 0.5f) * 7.0f, CraterY - 1.0f, std::sin(spread) * speed, -std::cos(spread) * speed, 0.0f,
                               1.4f + rnd() * 1.6f, 0.62f + rnd() * 0.30f});
        }
    };
    if (events_.onsetHit && kickF > 0.35f) {
        kick_.hit(0.5f + 0.5f * kickF);
        fountain(static_cast<int>((4 + kickF * 9) * strength), 0.75f + 0.35f * kickF);
    }
    if (events_.beatHit) {
        beatGlow_.hit(0.6f + 0.4f * bass);
        fountain(static_cast<int>((3 + bass * 7) * strength), 0.6f + 0.4f * bass);
    }
    // A steady trickle of spatter keeps the crater alive between hits.
    if (rnd() < dt * (7.0f + bass * 10.0f) * strength)
        fountain(1, 0.5f + 0.3f * bass);
    if (events_.dropHit) {
        drop_.hit();
        fountain(static_cast<int>(80 * strength), 1.35f);
    }
    boltCooldown_ -= dt;
    // Volcanic lightning in the ash cloud on hard snares, rarely.
    if (lightning_->get() && events_.onsetHit && snareF > 0.6f && boltCooldown_ <= 0 && rnd() < 0.35f + drop_.v) {
        boltCooldown_ = 6.0f;
        bolt_env_.hit();
        bolt_.clear();
        float bx = PeakX + 4.0f + rnd() * 26.0f, by = 5.0f + rnd() * 6.0f;
        for (int s = 0; s < 11; ++s) {
            bolt_.push_back({bx, by});
            bx += (rnd() - 0.6f) * 6.0f;
            by += 1.6f + rnd() * 1.4f;
        }
    }
    kick_.decay(dt, 0.30f);
    beatGlow_.decay(dt, 0.45f);
    drop_.decay(dt, 2.5f);
    bolt_env_.decay(dt, 0.30f);
    flow_ += dt * (3.0f + 5.0f * bass + 3.0f * drop_.v);
    step_plume(dt, spectrum_.level + drop_.v);

    // Eased, so beats swell over the slopes instead of flashing them.
    const float glowing = std::clamp(0.62f + bass * 0.34f + beatGlow_.v * 0.16f + drop_.v * 0.35f, 0.0f, 1.35f);
    heat_ += (glowing - heat_) * (1.0f - std::exp(-dt / 0.22f));
    const float heat = heat_;

    // --- dusk sky, sea and mountain, with the lava light on them ---
    for (std::size_t i = 0; i < static_cast<std::size_t>(ShoreY * Side); ++i) {
        const float g = glow_[i] * heat;
        const RGB& b = back_.px[i];
        art_.px[i] = {b.r + LavaLight.r * g, b.g + LavaLight.g * g, b.b + LavaLight.b * g};
    }

    // --- flows: bright channels, plates of dark crust riding down on them ---
    const int scroll = static_cast<int>(flow_);
    for (const auto& l : lava_) {
        const float level = bands[static_cast<std::size_t>(l.band)];
        const float plate = crust_[static_cast<std::size_t>(((l.y - scroll) & (CrustSize - 1)) * CrustSize + (l.x & (CrustSize - 1)))];
        // Surges leave the crater and travel to the shore.
        const float surge = 1.0f - std::fabs(2.0f * AudioKit::fract(l.along * 1.6f - flow_ * 0.032f) - 1.0f);
        float h = 0.80f + 0.20f * level + 0.16f * surge + 0.10f * drop_.v - 0.40f * l.tip - 0.30f * l.edge * (0.5f + l.along);
        h -= smoothstep(0.62f - 0.22f * l.tip - 0.10f * l.edge, 0.70f - 0.14f * l.tip, plate) * (0.30f + 0.35f * l.tip) *
             (1.0f - 0.4f * level);
        art_.at(l.x, l.y) = lava_color(h);
    }

    // --- ash column, behind the mountain; the vent lights its undersides ---
    static constexpr std::array<RGB, 4> Ash{RGB{46, 34, 62}, RGB{74, 54, 84}, RGB{112, 80, 104}, RGB{160, 116, 122}};
    static constexpr std::array<RGB, 4> Steam{RGB{104, 72, 92}, RGB{140, 98, 108}, RGB{178, 130, 126}, RGB{214, 168, 150}};
    for (const auto& p : smoke_) {
        const float nearby = std::max(0.0f, 1.0f - (CraterY - p.y) / 42.0f);
        const float fade = std::clamp((PlumeLife - p.life) / 7.0f, 0.0f, 1.0f);
        draw_puff(p, Ash.data(), (0.10f + 0.95f * nearby * nearby) * heat, 0.92f * fade);
    }
    if (bolt_env_.v > 0.05f)
        for (std::size_t i = 1; i < bolt_.size(); ++i)
            trace(bolt_[i - 1].first, bolt_[i - 1].second, bolt_[i].first, bolt_[i].second,
                  [&](int x, int y) { art_.mix(x, y, RGB{214, 206, 255}, bolt_env_.v); });
    for (std::size_t i = static_cast<std::size_t>((static_cast<int>(CraterY) - 6) * Side);
         i < static_cast<std::size_t>((static_cast<int>(CraterY) + 14) * Side); ++i)
        if (land_[i]) {
            const float g = glow_[i] * heat;
            const RGB& b = back_.px[i];
            art_.px[i] = {b.r + LavaLight.r * g, b.g + LavaLight.g * g, b.b + LavaLight.b * g};
        }
    for (const auto& l : lava_) {
        if (l.y >= static_cast<int>(CraterY) + 14)
            continue;
        art_.at(l.x, l.y) = lava_color(0.78f + 0.10f * bands[static_cast<std::size_t>(l.band)] - 0.25f * l.edge);
    }
    // The lava lake brims in the notch of the rim.
    for (int y = -2; y <= 1; ++y)
        for (int x = -5; x <= 5; ++x) {
            const float e = static_cast<float>(x * x) / 28.0f + static_cast<float>(y * y) / 4.5f;
            if (e < 1.0f)
                art_.set(static_cast<int>(PeakX) + x, static_cast<int>(CraterY) + y, lava_color(0.92f - 0.34f * e + 0.08f * kick_.v));
        }

    // --- lava bombs on their arcs ---
    for (auto& e : embers_) {
        e.life += dt;
        e.vy += 34.0f * dt;
        e.x += e.vx * dt;
        e.y += e.vy * dt;
        e.heat -= dt * 0.30f;
    }
    std::erase_if(embers_, [&](const Ember& e) {
        const int x = static_cast<int>(e.x), y = static_cast<int>(e.y);
        return e.life > e.maxLife || e.y >= ShoreY ||
               (e.vy > 0 && art_.inside(x, y) && land_[index(x, y)] && e.y > CraterY + 4.0f + e.heat * 9.0f);
    });
    for (const auto& e : embers_) {
        art_.mix(static_cast<int>(e.x - e.vx * 0.035f), static_cast<int>(e.y - e.vy * 0.035f), lava_color(e.heat * 0.55f), 0.7f);
        art_.set(static_cast<int>(e.x), static_cast<int>(e.y), lava_color(e.heat));
    }

    // --- sea: the island upside down, pulled apart by the swell ---
    for (int y = ShoreY; y < Side; ++y) {
        const float depth = static_cast<float>(y - ShoreY) / (Side - ShoreY);
        const float fy = static_cast<float>(y);
        const float swell = std::sin(fy * 1.9f - time_ * 1.7f) * (0.6f + 2.2f * depth) + std::sin(fy * 0.83f + time_ * 0.9f) * 1.5f * depth;
        const int shift = static_cast<int>(std::lround(swell));
        const int sy = std::max(0, ShoreY - 1 - static_cast<int>(static_cast<float>(y - ShoreY) * 1.9f));
        const float keep = 0.62f - 0.22f * depth;
        for (int x = 0; x < Side; ++x) {
            const std::size_t i = index(x, y);
            if (frontMask_[i]) {
                art_.px[i] = front_.px[i] + LavaLight * (glow_[i] * heat);
                continue;
            }
            const RGB& r = art_.at(std::clamp(x + shift, 0, Side - 1), sy);
            const RGB& w = back_.px[i];
            art_.px[i] = {w.r * 0.55f + r.r * keep, w.g * 0.55f + r.g * keep, w.b * 0.55f + r.b * keep};
        }
        // Lava glitter below the two flows that reach the water.
        for (int g = 0; g < 5; ++g) {
            const std::uint32_t cell = static_cast<std::uint32_t>(y * 17 + g * 101);
            const float tick = time_ * (0.9f + 0.5f * hash(cell + 3)) + hash(cell) * 7.0f;
            const float spark = 1.0f - std::fabs(2.0f * AudioKit::fract(tick) - 1.0f);
            const std::uint32_t turn = static_cast<std::uint32_t>(tick);
            const float cx = (g % 2 == 0 ? 43.0f : 88.0f) + (hash(cell + turn * 31u) - 0.5f) * (6.0f + 26.0f * depth);
            const int half = 1 + static_cast<int>(depth * 2.5f);
            for (int x = static_cast<int>(cx) - half; x <= static_cast<int>(cx) + half; ++x)
                if (art_.inside(x, y) && !frontMask_[index(x, y)])
                    art_.mix(x, y, lava_color(0.45f + 0.25f * heat),
                             spark * (0.35f + 0.3f * bass + 0.2f * beatGlow_.v) * (1.0f - 0.5f * depth));
        }
    }
    for (const auto& p : steam_) draw_puff(p, Steam.data(), 0.45f * heat, 0.42f * std::clamp((3.6f - p.life) / 2.0f, 0.0f, 1.0f));
    // Palms and roofs that stand above the waterline.
    for (std::size_t i = static_cast<std::size_t>(56 * Side); i < static_cast<std::size_t>(ShoreY * Side); ++i)
        if (frontMask_[i])
            art_.px[i] = front_.px[i] + LavaLight * (glow_[i] * heat);

    present(art_, buf_, canvas);
    return true;
}

SceneDescriptor AudioVolcanoScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "volcano";
    d.tags = {"music", "volcano", "landscape", "dusk", "fire", "audio-reactive", "beat-driven", "drop-reactive", "music-showcase",
              "style:rock", "style:edm"};
    d.intensity = 0.68f;
    d.motion = 0.55f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.42f;
    return d;
}
}  // namespace Scenes
