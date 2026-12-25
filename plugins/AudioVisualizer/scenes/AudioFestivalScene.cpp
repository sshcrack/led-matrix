#include "MusicVistaScenes.h"
#include "kit/FigureKit.h"
#include "kit/GenreVistaKit.h"
#include "kit/SceneryKit.h"

namespace Scenes {
using namespace AudioKit;
using SceneryKit::index;
using SceneryKit::Side;

namespace {
constexpr int SkyW = 256, SkyH = 72;                           // the sky tiles after two panel widths
constexpr int WallL = 37, WallR = 92, WallT = 30, WallB = 63;  // LED wall [L, R) x [T, B)
constexpr int Deck = 65;                                       // where the band stands
constexpr float WheelX = 14.5f, WheelY = 45.5f, WheelR = 13.0f;
constexpr int Rows = 5, Looks = 6, Poses = 3;

struct Row {
    float y, size, step;
};
// Back to front: tiny heads at the barrier, the last row right before us.
constexpr std::array<Row, Rows> CrowdRows{
    {{77.0f, 1.45f, 4.6f}, {83.5f, 1.8f, 5.8f}, {91.5f, 2.4f, 8.0f}, {102.0f, 3.3f, 12.0f}, {117.0f, 4.7f, 19.5f}}};

constexpr std::array<RGB, 6> Paper{RGB{255, 92, 92},   RGB{255, 196, 70},  RGB{96, 214, 170},
                                   RGB{110, 170, 255}, RGB{240, 120, 220}, RGB{255, 240, 214}};

// Height of the arched stage roof above column x.
float roof_y(float x)
{
    const float u = (x - 64.5f) / 38.0f;
    return 14.0f + 14.0f * u * u;
}
}  // namespace

void AudioFestivalScene::register_properties()
{
    add_property(sensitivity_);
    add_property(crowdSize_);
    add_property(confettiOn_);
}

void AudioFestivalScene::paint_sky()
{
    using SceneryKit::fbm;
    static constexpr std::array<RGB, 6> Stops{RGB{34, 34, 92},   RGB{66, 48, 120},  RGB{128, 66, 136},
                                              RGB{206, 92, 124}, RGB{250, 142, 96}, RGB{255, 192, 112}};
    sky_.resize(SkyW, SkyH);
    for (int y = 0; y < SkyH; ++y)
        for (int x = 0; x < SkyW; ++x) {
            const float fy = static_cast<float>(y), wrap = static_cast<float>(x) / SkyW;
            const auto field = [&](float px, float py) {
                const float a = fbm(px * 0.028f, py * 0.095f, 61, 5), b = fbm((px - SkyW) * 0.028f, py * 0.095f, 61, 5);
                return a + (b - a) * smoothstep(0.6f, 1.0f, wrap);
            };
            const float v = field(static_cast<float>(x), fy), under = field(static_cast<float>(x), fy + 2.5f);
            const RGB air = SceneryKit::gradient(Stops, fy / 68.0f + 0.02f * (SceneryKit::bayer(x, y) - 0.5f));
            const float cloud = smoothstep(0.47f, 0.57f, v) * (1.0f - 0.6f * smoothstep(46.0f, 66.0f, fy));
            // Lit from below, where the sun went down.
            const float lit = std::clamp(0.36f + (v - under) * 5.5f + 0.5f * smoothstep(12.0f, 60.0f, fy), 0.0f, 1.0f);
            static constexpr std::array<RGB, 5> Cloud{RGB{52, 40, 98}, RGB{92, 52, 118}, RGB{160, 72, 126}, RGB{232, 112, 112},
                                                      RGB{255, 172, 122}};
            sky_.at(x, y) = lerp(air, SceneryKit::tone(Cloud, lit, x, y, 0.6f), cloud * 0.85f);
        }
    for (int i = 0; i < 40; ++i) {
        const int x = static_cast<int>(hash(i * 7u + 1u) * SkyW), y = static_cast<int>(hash(i * 13u + 5u) * 20.0f);
        sky_.add(x, y, RGB{120, 116, 130} * (0.35f + 0.65f * hash(i * 3u + 2u)));
    }
    sunset_.resize(Side, SkyH);
    for (int y = 0; y < SkyH; ++y)
        for (int x = 0; x < Side; ++x) {
            const float d = len((x - 20.0f) / 1.7f, y - 68.0f);
            sunset_.at(x, y) = RGB{74, 46, 14} * std::exp(-d / 17.0f);
        }
}

// Everything that stands still: hills, camp, stage, speaker towers, the field.
void AudioFestivalScene::paint_grounds()
{
    using namespace Painting;
    using Painting::Rgb;
    const Environment::Look evening = studio(Environment::Look{});
    Canvas art;
    art.resize(Side, Side);
    std::fill(art.px.begin(), art.px.end(), -1.0f);
    Painter p(art, evening);
    p.side = -1.0f;
    // Rolling hills, the far ones in the haze.
    auto range = [&](float base, float amp, float seed, Rgb top, Rgb low) {
        for (int x = 0; x < Side; ++x) {
            const int y0 = static_cast<int>(base - amp * hill(x * 1.3f, seed) - 1.4f * soft_noise(x * 0.5f, seed, 5));
            for (int y = y0; y < 80; ++y)
                art.set(x, y, scale(mix(top, low, (y - y0) / 14.0f), (y == y0 ? 1.25f : 1.0f) * (0.92f + 0.16f * grain(x, y, 6))));
        }
    };
    range(66.0f, 14.0f, 2.1f, {0.42f, 0.24f, 0.42f}, {0.50f, 0.28f, 0.40f});
    range(70.0f, 9.0f, 5.4f, {0.24f, 0.17f, 0.34f}, {0.30f, 0.19f, 0.34f});
    // A dark line of trees behind the camp.
    for (int i = 0; i < 34; ++i) {
        const float x = i * 4.0f + 2.0f * hash01(i * 5u), h = 3.0f + 4.0f * hash01(i * 7u + 1u);
        art.ellipse(x, 69.0f - h * 0.4f, 3.0f, h * 0.7f, 0, scale({0.15f, 0.13f, 0.24f}, 0.8f + 0.5f * hash01(i * 11u)));
        art.ellipse(x - 1.0f, 68.0f - h * 0.6f, 1.6f, h * 0.35f, 0, {0.26f, 0.18f, 0.28f});
    }
    // The field, warm from the stage lights and dark towards us.
    for (int y = 69; y < Side; ++y)
        for (int x = 0; x < Side; ++x) {
            const float t = (y - 69) / 59.0f, wash = std::exp(-std::hypot((x - 64.0f) / 52.0f, (y - 70.0f) / 20.0f));
            const float n = 0.75f + 0.5f * soft_noise(x * 0.22f, y * 0.5f, 8);
            art.set(x, y, scale(mix({0.30f, 0.20f, 0.27f}, {0.10f, 0.07f, 0.14f}, t), n + 0.9f * wash));
        }
    // Circus tent on the right, small food stands beside it.
    const Rgb red{0.78f, 0.22f, 0.24f}, cream{0.96f, 0.80f, 0.60f};
    for (int y = 46; y < 72; ++y) {
        const float t = (y - 46) / 12.0f, half = y < 58 ? 1.0f + 13.0f * t * t * 0.55f + 6.4f * t : 13.0f;
        for (int x = static_cast<int>(116 - half); x <= static_cast<int>(116 + half); ++x) {
            const float u = (x - 116) / half;
            const bool stripe = static_cast<int>(std::floor((u + 1.0f) * 4.5f)) % 2 == 0;
            float f = 0.80f - 0.42f * u + 0.08f * grain(x, y, 9);
            if (y == 58)
                f *= 1.4f;
            if (y == 59 || y == 60)
                f *= 0.55f;
            art.set(x, y, scale(stripe ? red : cream, f * 0.72f));
        }
    }
    for (int y = 62; y < 72; ++y)
        for (int x = 114; x < 119; ++x) art.set(x, y, {1.0f, 0.72f, 0.34f});
    for (int x = 104; x <= 127; x += 3) art.set(x, 59, {1.0f, 0.84f, 0.50f});
    for (int y = 41; y < 46; ++y) art.set(116, y, {0.24f, 0.15f, 0.22f});
    for (int x = 117; x < 121; ++x) art.set(x, 41 + (x == 120), {1.0f, 0.70f, 0.30f}), art.set(x, 42 + (x == 120), {0.86f, 0.46f, 0.26f});
    for (int i = 0; i < 3; ++i) {  // stands under the wheel
        static constexpr Rgb roofs[] = {{0.30f, 0.60f, 0.58f}, {0.90f, 0.58f, 0.26f}, {0.70f, 0.30f, 0.46f}};
        const int x0 = i * 9;
        for (int x = x0; x < x0 + 8; ++x) {
            art.set(x, 64, scale(roofs[i], 1.1f));
            art.set(x, 65, scale(x % 2 ? roofs[i] : cream, 0.85f));
            for (int y = 66; y < 72; ++y)
                art.set(x, y, y < 69 ? scale({1.0f, 0.76f, 0.42f}, x == x0 || x == x0 + 7 ? 0.35f : 0.92f) : scale(roofs[i], 0.42f));
        }
    }
    // Legs of the wheel.
    for (int s : {-1, 1}) art.capsule(WheelX, WheelY, 0.4f, WheelX + s * 7.0f, 64.0f, 0.5f, {0.36f, 0.18f, 0.36f});

    // The stage. Side scrims and speaker towers first.
    const Rgb steel{0.36f, 0.32f, 0.44f}, night{0.055f, 0.045f, 0.10f};
    for (int s : {-1, 1})
        for (int i = 0; i < 9; ++i) {
            const int x = s < 0 ? 28 + i : 100 - i;
            for (int y = static_cast<int>(roof_y(x)) + 4; y < 72; ++y) {
                const bool pole = i == 0 || i == 8, brace = (y + (s < 0 ? i : -i) + 64) % 8 == 0;
                art.set(x, y,
                        pole    ? scale(steel, i == 0 ? 1.25f : 0.8f)
                        : brace ? scale(steel, 0.75f)
                                : scale(night, 1.4f + 0.5f * grain(x, y, 10)));
            }
        }
    // Inside: a dark back wall that frames the screen.
    for (int x = 37; x < 93; ++x)
        for (int y = static_cast<int>(roof_y(x)) + 4; y < 72; ++y) {
            if (x >= WallL && x < WallR && y >= WallT && y < WallB)
                art.set(x, y, {-1.0f, -1.0f, -1.0f});
            else
                art.set(x, y, scale(night, 1.2f + 0.6f * grain(x, y / 2, 11)));
        }
    // Canopy: sewn panels of cloth, the sun's side brighter, a trim of bulbs is drawn live.
    for (int x = 27; x <= 102; ++x) {
        const int y0 = static_cast<int>(std::lround(roof_y(static_cast<float>(x))));
        const int panel = (x - 24) / 6;
        for (int k = 0; k < 7; ++k) {
            const float in = ((x - 24) % 6) / 5.0f;
            float f = (1.12f - 0.10f * k) * (0.86f + 0.22f * std::sin(in * kPi)) * (1.12f - 0.40f * (x - 24) / 81.0f);
            if (k == 0)
                f *= 1.35f;
            if (k == 5)
                f *= 0.62f;
            if (k == 6 && (x - 24) % 6 != 2 && (x - 24) % 6 != 3)
                continue;  // scalloped hem
            art.set(x, y0 + k, scale(panel % 2 ? cream : Rgb{0.86f, 0.30f, 0.32f}, f * 0.80f));
        }
    }
    // Lighting truss under the canopy.
    for (int x = 37; x < 93; ++x) {
        art.set(x, 27, scale(steel, 1.25f));
        art.set(x, 29, scale(steel, 0.8f));
        if (x % 3 != 0)
            art.set(x, 28, scale(steel, x % 3 == 1 ? 0.95f : 0.35f));
        else
            art.set(x, 28, scale(night, 1.0f));
    }
    // Hanging speaker arrays: a curved column of cabinets.
    for (int s : {-1, 1})
        for (int k = 0; k < 7; ++k) {
            const int x0 = (s < 0 ? 29 : 94) + (s < 0 ? 1 : -1) * (k > 4 ? k - 4 : 0), y0 = 32 + k * 4;
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 6; ++x)
                    art.set(x0 + x, y0 + y,
                            y == 3 ? scale(night, 0.7f)
                                   : scale({0.30f, 0.27f, 0.36f}, (x == 0 ? 1.4f : 0.95f - 0.06f * x) * (y == 0 ? 1.25f : 0.9f)));
        }
    // Deck with a lit edge, skirt and barrier in front of the crowd.
    for (int x = 26; x < 104; ++x) {
        art.set(x, Deck, {0.78f, 0.56f, 0.50f});
        art.set(x, Deck + 1, {0.46f, 0.32f, 0.36f});
        for (int y = Deck + 2; y < 72; ++y)
            art.set(x, y, scale({0.17f, 0.12f, 0.21f}, x % 5 == 0 ? 0.6f : 1.0f + 0.2f * grain(x / 5, 3, 12)));
        if (x % 2 == 0)
            for (int y = 71; y < 74; ++y) art.set(x, y, {0.44f, 0.38f, 0.48f});
        art.set(x, 71, {0.58f, 0.50f, 0.58f});
    }
    // Monitors on the deck.
    for (int x : {43, 57, 71, 85})
        for (int i = 0; i < 5; ++i) art.set(x + i, Deck - (i > 0 && i < 4 ? 1 : 0), {0.12f, 0.10f, 0.17f});

    set_.resize(Side, Side);
    for (size_t i = 0; i < set_.px.size(); ++i)
        set_.px[i] = art.px[i * 3] < 0.0f ? RGB{-1, 0, 0} : RGB{art.px[i * 3], art.px[i * 3 + 1], art.px[i * 3 + 2]} * 255.0f;
}

// Fans seen from behind, once per row size, look and arm pose.
void AudioFestivalScene::paint_people()
{
    struct Style {
        RGB hair, shirt;
        int cut;  // 0 short, 1 long, 2 bun, 3 cap, 4 straw hat, 5 curls
    };
    static constexpr std::array<Style, Looks> Styles{{{{86, 52, 44}, {196, 74, 70}, 0},
                                                      {{214, 150, 84}, {74, 124, 150}, 1},
                                                      {{70, 42, 52}, {222, 158, 74}, 2},
                                                      {{70, 122, 148}, {116, 88, 150}, 3},
                                                      {{226, 184, 120}, {88, 142, 112}, 4},
                                                      {{92, 50, 48}, {206, 110, 142}, 5}}};
    const RGB skin{206, 140, 110};
    looks_.clear();
    for (int row = 0; row < Rows; ++row)
        for (int look = 0; look < Looks; ++look)
            for (int pose = 0; pose < Poses; ++pose) {
                const Style& st = Styles[static_cast<size_t>(look)];
                const float s = CrowdRows[static_cast<size_t>(row)].size;
                Sprite sp;
                const float reach = std::array{0.0f, 2.3f, 4.4f}[static_cast<size_t>(pose)];
                sp.cx = static_cast<int>(std::ceil(3.6f * s)) + 1;
                sp.cy = static_cast<int>(std::ceil(std::max(1.8f, reach) * s)) + 2;
                sp.w = sp.cx * 2 + 1;
                sp.h = sp.cy + static_cast<int>(row == Rows - 1 ? 14 : 7.0f * s);
                sp.color.assign(static_cast<size_t>(sp.w * sp.h), {});
                sp.rim.assign(sp.color.size(), -1.0f);
                std::vector<int> part(sp.color.size(), 0);
                auto blob = [&](float ax, float ay, float r0, float bx, float by, float r1, const RGB& c, int id) {
                    for (int y = 0; y < sp.h; ++y)
                        for (int x = 0; x < sp.w; ++x) {
                            const float px = (x - sp.cx) / s, py = (y - sp.cy) / s, dx = bx - ax, dy = by - ay;
                            const float t = std::clamp(((px - ax) * dx + (py - ay) * dy) / std::max(0.001f, dx * dx + dy * dy), 0.0f, 1.0f);
                            if (len(px - ax - dx * t, py - ay - dy * t) > r0 + (r1 - r0) * t)
                                continue;
                            const size_t i = static_cast<size_t>(y * sp.w + x);
                            sp.color[i] =
                                c * (0.88f + 0.2f * SceneryKit::noise(px * 2.0f, py * 2.0f, static_cast<uint32_t>(id + look * 9)));
                            sp.rim[i] = 0.0f;
                            part[i] = id;
                        }
                };
                // Body, arms, head.
                blob(-1.25f, 2.5f, 0.95f, -1.0f, 9.0f, 1.0f, st.shirt, 1);
                blob(1.25f, 2.5f, 0.95f, 1.0f, 9.0f, 1.0f, st.shirt, 1);
                blob(0.0f, 2.3f, 0.95f, 0.0f, 9.0f, 1.5f, st.shirt, 1);
                for (int side : {-1, 1}) {
                    const auto f = static_cast<float>(side);
                    const bool up = pose > 0 && (look % 3 != 1 || side > 0);  // some raise one hand only
                    if (!up) {
                        blob(f * 2.0f, 2.8f, 0.72f, f * 2.4f, 6.0f, 0.62f, st.shirt * 0.9f, 2);
                        continue;
                    }
                    const float elbowY = pose == 2 ? 0.2f : 2.0f, handY = pose == 2 ? -3.4f : -0.6f, handX = pose == 2 ? 2.2f : 2.6f;
                    blob(f * 1.9f, 2.6f, 0.72f, f * 2.75f, elbowY, 0.55f, st.shirt * 0.95f, 2);
                    blob(f * 2.75f, elbowY, 0.5f, f * handX, handY, 0.42f, skin, 3);
                    blob(f * handX, handY - 0.2f, 0.55f, f * handX, handY - 0.4f, 0.5f, skin, 3);
                }
                blob(0.0f, 1.0f, 0.55f, 0.0f, 1.8f, 0.6f, skin * 0.85f, 4);
                const float wide = st.cut == 5 ? 1.5f : 1.18f;
                blob(0.0f, st.cut == 5 ? -0.2f : 0.0f, wide, 0.0f, 0.15f, wide * 0.96f, st.hair, 5);
                if (st.cut == 1) {  // ponytail
                    blob(0.1f, 0.7f, 0.42f, 0.35f, 3.6f, 0.30f, st.hair * 0.86f, 6);
                    blob(-0.15f, 0.6f, 0.26f, 0.35f, 0.6f, 0.26f, RGB{230, 90, 110}, 7);
                }
                if (st.cut == 2)
                    blob(0.0f, -1.35f, 0.62f, 0.0f, -1.4f, 0.6f, st.hair, 6);
                if (st.cut == 0 || st.cut == 3)
                    blob(-0.5f, 0.95f, 0.35f, 0.5f, 0.95f, 0.35f, skin * 0.9f, 4);
                if (st.cut == 3)
                    blob(-0.7f, 0.55f, 0.22f, 0.7f, 0.55f, 0.22f, st.hair * 0.55f, 6);
                if (st.cut == 4) {
                    blob(-1.9f, 0.1f, 0.38f, 1.9f, 0.1f, 0.38f, st.hair, 6);
                    blob(-0.9f, -0.35f, 0.25f, 0.9f, -0.35f, 0.25f, RGB{150, 60, 60}, 7);
                }
                // The stage lights the upper edge of every shape; the folds below stay dark.
                for (int y = 0; y < sp.h; ++y)
                    for (int x = 0; x < sp.w; ++x) {
                        const size_t i = static_cast<size_t>(y * sp.w + x);
                        if (sp.rim[i] < 0.0f)
                            continue;
                        const auto open = [&](int qx, int qy) {
                            return qx < 0 || qy < 0 || qx >= sp.w || sp.rim[static_cast<size_t>(qy * sp.w + qx)] < 0.0f ? 1.0f : 0.0f;
                        };
                        float rim = std::max({open(x, y - 1), 0.30f * open(x - 1, y), 0.30f * open(x + 1, y)});
                        if (row == Rows - 1)
                            rim = std::max(rim, 0.35f * open(x, y - 2));
                        if (y > 0 && part[i - static_cast<size_t>(sp.w)] != part[i] && rim == 0.0f)
                            sp.color[i] = sp.color[i] * 0.66f;
                        const float down = std::max(0.0f, (y - sp.cy) / s);
                        sp.color[i] = sp.color[i] * (1.0f - 0.105f * std::min(down, 7.0f));
                        sp.rim[i] = rim * (1.0f - 0.09f * std::min(down, 8.0f));
                    }
                looks_.push_back(std::move(sp));
            }
}

void AudioFestivalScene::gather_crowd()
{
    const float density = crowdSize_->get();
    crowdBuilt_ = density;
    crowd_.clear();
    int last = -1;
    for (int r = 0; r < Rows; ++r) {
        const Row& row = CrowdRows[static_cast<size_t>(r)];
        const float step = row.step / std::clamp(density, 0.45f, 1.25f);
        int i = 0;
        for (float x = -step * (r % 2 ? 0.2f : 0.6f); x < Side + step; x += step, ++i) {
            const auto seed = static_cast<uint32_t>(r * 71 + i);
            if (density < 0.7f && hash(seed * 23u) > density + 0.25f)
                continue;
            // Leave a gap in front of the stage so the band stays in sight.
            if (r == Rows - 1 && std::fabs(x - 66.0f) < 8.0f)
                continue;
            int look = static_cast<int>(hash(seed * 7u + 3u) * Looks) % Looks;
            if (look == last)
                look = (look + 1) % Looks;
            last = look;
            crowd_.push_back({x + (hash(seed) - 0.5f) * step * 0.35f, row.y + (hash(seed * 5u) - 0.5f) * row.size * 1.2f,
                              hash(seed * 13u + 7u), hash(seed * 29u + 1u), r, look});
        }
    }
}

void AudioFestivalScene::init_world()
{
    paint_sky();
    paint_grounds();
    paint_people();
    confetti_.reserve(220);
}

// The big wheel; every gondola glows with its own band.
void AudioFestivalScene::draw_wheel()
{
    constexpr int Cars = 10;
    const RGB iron{92, 46, 92};
    for (int i = 0; i < 56; ++i) {
        const float a = Tau * i / 56.0f;
        buf_.set(static_cast<int>(WheelX + WheelR * std::cos(a)), static_cast<int>(WheelY + WheelR * std::sin(a)), iron);
    }
    for (int i = 0; i < Cars; ++i) {
        const float a = wheel_ + Tau * i / Cars, cx = std::cos(a), cy = std::sin(a);
        for (int k = 2; k < static_cast<int>(WheelR); ++k)
            buf_.mix(static_cast<int>(WheelX + k * cx), static_cast<int>(WheelY + k * cy), iron, 0.6f);
    }
    for (int i = 0; i < Cars; ++i) {
        const float a = wheel_ + Tau * i / Cars, x = WheelX + WheelR * std::cos(a), y = WheelY + WheelR * std::sin(a);
        const float v = spectrum_.band(i / static_cast<float>(Cars), (i + 1) / static_cast<float>(Cars));
        const RGB c = Paper[static_cast<size_t>(i % 5)];
        const int ix = static_cast<int>(x), iy = static_cast<int>(y);
        rect(buf_, ix - 1, iy, ix + 2, iy + 1, c);
        rect(buf_, ix - 1, iy + 1, ix + 2, iy + 3, c * 0.62f);
        buf_.set(ix, iy + 1, lerp(c * 0.8f, RGB{255, 236, 190}, 0.35f + 0.65f * v));
        glow(buf_, x + 0.5f, y + 1.0f, 4.0f, c * (0.10f + 0.40f * v));
    }
    buf_.disc(WheelX, WheelY, 1.6f, RGB{255, 212, 150}, false);
}

// Beams from the roof into the evening sky.
void AudioFestivalScene::draw_beams(const RGB& tint)
{
    const RGB other = hsv(palette_.value + 40.0f, 0.55f, 1.0f);
    for (int i = 0; i < 6; ++i) {
        const float x0 = 37.0f + i * 11.0f, y0 = roof_y(x0) + 1.0f, side = i - 2.5f;
        const float v = spectrum_.band(i / 6.0f, (i + 1) / 6.0f);
        const float slope = side * 0.26f + 0.30f * std::sin(time_ * 0.45f + i * 0.9f);
        const float power = 0.10f + 0.30f * v * energy_ * 1.6f + 0.16f * beat_.v + 0.25f * drop_.v;
        const RGB c = (i % 2 ? other : tint) * power;
        for (int y = static_cast<int>(y0); y >= 0; --y) {
            const float s = y0 - y, half = 0.8f + s * 0.085f, x = x0 + slope * s, fade = 1.0f - 0.55f * s / 30.0f;
            const int a = std::max(0, static_cast<int>(x - half)), b = std::min(Side - 1, static_cast<int>(x + half));
            for (int px = a; px <= b; ++px) {
                const float u = std::fabs(px + 0.5f - x) / (half + 0.5f);
                if (u < 1.0f)
                    buf_.add(px, y, c * (fade * (1.0f - u * u)));
            }
        }
    }
}

// The LED wall: a sunrise behind the equaliser, made of visible lamps.
void AudioFestivalScene::draw_screen()
{
    const RGB low = hsv(palette_.value, 0.78f, 1.0f), high = lerp(low, RGB{255, 244, 214}, 0.62f);
    const RGB deep = hsv(palette_.value - 90.0f, 0.70f, 0.30f), dusk = hsv(palette_.value - 50.0f, 0.72f, 0.46f);
    constexpr int Bars = 14, Tall = WallB - WallT;
    const float sunR = 11.0f + 3.0f * beat_.v + 4.0f * drop_.v, sunX = (WallL + WallR) * 0.5f, sunY = WallB - 13.0f;
    for (int y = WallT; y < WallB; ++y) {
        const float v = static_cast<float>(y - WallT) / Tall;
        const RGB back = lerp(deep, dusk, v) * (0.75f + 0.25f * energy_ + 0.2f * beat_.v);
        for (int x = WallL; x < WallR; ++x) {
            const int bar = std::min(Bars - 1, (x - WallL) / 4), in = (x - WallL) % 4;
            const int up = WallB - 1 - y;
            const float level = wall_[static_cast<size_t>(bar)] * (Tall - 3.0f);
            RGB c = back;
            const float d = len(x + 0.5f - sunX, y + 0.5f - sunY);
            if (d < sunR && (y < sunY || (y - static_cast<int>(sunY)) % 3 != 0))
                c = lerp(high, low, (y - sunY + sunR) / (2.0f * sunR)) * 0.74f;
            if (in < 3 && up < 2.0f + level && up % 3 != 2)
                c = lerp(low, high, up / static_cast<float>(Tall)) * (0.86f + 0.24f * up / (3.0f + level) + 0.12f * beat_.v);
            else if (in < 3 && up / 3 == static_cast<int>(wallPeak_[static_cast<size_t>(bar)] * (Tall - 3.0f)) / 3 && up % 3 == 0 && up > 2)
                c = RGB{255, 240, 220} * 0.85f;
            buf_.at(x, y) = c * ((x + y) % 2 ? 1.0f : 0.90f);
        }
    }
}

// The band in front of the screen, lit from behind and by the footlights.
void AudioFestivalScene::draw_band(const RGB& tint)
{
    // h hair, s skin, t shirt, j trousers, g guitar, n neck of it, m microphone.
    static constexpr std::array<const char*, 17> Guitar{"...hhh......", "..hhhhh.....", "..hhsss.....", "..hhss....nn", "...tt....nn.",
                                                        ".tttttt.nn..", ".tttttsnn...", ".st.tnnt....", ".ssggnt.....", "..sgggg.....",
                                                        "..ggggg.....", "...ggjj.....", "..jjjjj.....", "..jj.jjj....", ".jjj..jj....",
                                                        ".jj....jj...", ".jj....jjj.."};
    static constexpr std::array<const char*, 17> Singer{"...hhh.....", "..hhhhh....", "..hhssm....", "..hhssmm...", "..hhtt.ss..",
                                                        ".httttsss..", ".ttttts....", "stttt......", "s.ttt......", "ss.tt......",
                                                        "...jjj.....", "..jjjjj....", "..jj.jj....", "..jj.jj....", "..jj..jj...",
                                                        ".jj...jj...", ".jjj..jjj.."};
    const RGB rim = lerp(tint, RGB{255, 226, 196}, 0.55f);
    auto stamp = [&](const std::array<const char*, 17>& art, int x0, bool flip, const RGB& hair, const RGB& shirt, const RGB& trousers,
                     const RGB& guitar, float phase) {
        const float hop = clock_.lift(phase) * (0.3f + 1.9f * energy_) + 1.5f * drop_.v;
        const int lean = clock_.sway(phase) * energy_ > 0.25f ? 1 : 0, up = static_cast<int>(hop);
        const int wide = static_cast<int>(std::char_traits<char>::length(art[0]));
        for (int y = 0; y < 17; ++y)
            for (int x = 0; x < wide; ++x) {
                const char c = art[static_cast<size_t>(y)][flip ? wide - 1 - x : x];
                if (c == '.')
                    continue;
                RGB col = c == 'h'   ? hair
                          : c == 's' ? RGB{236, 164, 128}
                          : c == 't' ? shirt
                          : c == 'j' ? trousers
                          : c == 'g' ? guitar
                                     : RGB{190, 150, 110};
                const char above = y > 0 ? art[static_cast<size_t>(y - 1)][flip ? wide - 1 - x : x] : '.';
                if (above == '.')
                    col = lerp(col, rim, 0.6f);
                buf_.set(x0 + x + (y < 8 ? lean : 0), Deck - 16 + y - up, col * (0.72f + 0.20f * beat_.v + 0.14f * energy_));
            }
    };
    // Drums on a riser behind the singer.
    const int dx = 71;
    rect(buf_, dx - 9, Deck - 3, dx + 10, Deck + 1, RGB{62, 44, 72});
    rect(buf_, dx - 9, Deck - 3, dx + 10, Deck - 2, RGB{148, 108, 124});
    const int nod = clock_.lift() < 0.5f ? 1 : 0, hit = beat_.v > 0.45f ? 2 : 0;
    rect(buf_, dx - 2, Deck - 17 + nod, dx + 3, Deck - 13 + nod, RGB{96, 52, 44});
    rect(buf_, dx - 1, Deck - 15 + nod, dx + 2, Deck - 12 + nod, RGB{230, 160, 124});
    rect(buf_, dx - 3, Deck - 12, dx + 4, Deck - 8, RGB{84, 150, 160});
    SceneryKit::stroke(buf_, dx - 3.0f, Deck - 11.0f, dx - 7.0f, Deck - 13.0f + hit, RGB{226, 156, 122});
    SceneryKit::stroke(buf_, dx + 3.0f, Deck - 11.0f, dx + 7.0f, Deck - 11.0f - hit, RGB{226, 156, 122});
    rect(buf_, dx - 8, Deck - 9, dx - 3, Deck - 5, RGB{192, 52, 58});
    rect(buf_, dx + 4, Deck - 9, dx + 9, Deck - 5, RGB{168, 42, 56});
    rect(buf_, dx - 8, Deck - 9, dx - 3, Deck - 8, RGB{250, 226, 200});
    rect(buf_, dx + 4, Deck - 9, dx + 9, Deck - 8, RGB{250, 226, 200});
    ellipse(buf_, dx + 0.5f, Deck - 6.0f, 4.6f, 4.4f, RGB{238, 212, 190});
    ellipse(buf_, dx + 0.5f, Deck - 6.0f, 3.6f, 3.4f, lerp(RGB{196, 60, 66}, RGB{255, 214, 150}, 0.7f * kick_.v));
    for (int s : {-1, 1})
        rect(buf_, dx + s * 9 - 2, Deck - 14 + (hit && s < 0), dx + s * 9 + 3, Deck - 13 + (hit && s < 0), RGB{255, 206, 104});

    stamp(Guitar, 40, false, RGB{70, 40, 40}, RGB{226, 90, 70}, RGB{62, 60, 104}, RGB{255, 202, 84}, 0.10f);
    stamp(Singer, 54, false, RGB{240, 180, 92}, RGB{246, 232, 220}, RGB{74, 46, 84}, {}, 0.0f);
    stamp(Guitar, 80, true, RGB{52, 38, 52}, RGB{80, 150, 170}, RGB{68, 48, 74}, RGB{232, 236, 240}, 0.18f);
}

void AudioFestivalScene::draw_crowd(const RGB& tint, float dt)
{
    const RGB warm = lerp(tint, RGB{255, 200, 190}, 0.35f);
    const int flagRow = 2;
    for (int row = 0; row < Rows; ++row) {
        const float depth = row / (Rows - 1.0f), size = CrowdRows[static_cast<size_t>(row)].size;
        // Far heads stand in the light of the stage, near ones only get an edge of it.
        const float body = 0.60f - 0.22f * depth + 0.08f * beat_.v * (1.0f - depth);
        const RGB dusk = RGB{0.86f, 0.74f, 1.06f} * body;
        const RGB wash = warm * ((0.07f + 0.10f * energy_ + 0.08f * beat_.v) * (1.0f - 0.9f * depth));
        const RGB rim = warm * ((0.26f + 0.18f * beat_.v + 0.20f * drop_.v) * (1.0f + 0.35f * depth));
        for (Fan& f : crowd_) {
            if (f.row != row)
                continue;
            const float want = f.eager < 0.05f + 0.50f * energy_ + 0.6f * drop_.v ? 1.0f : 0.0f;
            f.lift += (want - f.lift) * (1.0f - std::exp(-dt / 0.35f));
            const int pose = std::clamp(static_cast<int>(f.lift * 2.0f + 0.5f), 0, Poses - 1);
            const Sprite& sp = looks_[static_cast<size_t>((row * Looks + f.look) * Poses + pose)];
            const float hop = clock_.lift(f.phase * 0.16f) * size * (0.10f + 0.75f * energy_ * (0.6f + 0.4f * f.eager) + 0.5f * drop_.v);
            const float lean = clock_.sway(f.phase * 0.25f) * size * (0.16f + 0.22f * energy_);
            const int x0 = static_cast<int>(std::lround(f.x + lean)) - sp.cx, y0 = static_cast<int>(std::lround(f.y - hop)) - sp.cy;
            for (int y = std::max(0, -y0); y < sp.h && y0 + y < Side; ++y)
                for (int x = std::max(0, -x0); x < sp.w && x0 + x < Side; ++x) {
                    const size_t i = static_cast<size_t>(y * sp.w + x);
                    if (sp.rim[i] < 0.0f)
                        continue;
                    const RGB& c = sp.color[i];
                    buf_.at(x0 + x, y0 + y) = RGB{c.r * dusk.r, c.g * dusk.g, c.b * dusk.b} + wash + rim * sp.rim[i];
                }
            // The feet of the last rows leave the picture; nothing below may show the field.
            if (row == Rows - 1 && y0 + sp.h < Side)
                rect(buf_, x0 + sp.cx - static_cast<int>(2.0f * size), y0 + sp.h, x0 + sp.cx + static_cast<int>(2.0f * size), Side,
                     RGB{20, 14, 30});
        }
        if (row != flagRow)
            continue;
        // Tall flags above the middle of the crowd.
        struct Flag {
            float x;
            int top;
            RGB a, b;
        };
        static constexpr std::array<Flag, 3> Flags{{{20.0f, 73, {240, 98, 84}, {255, 206, 110}},
                                                    {101.0f, 70, {88, 196, 190}, {246, 236, 214}},
                                                    {118.0f, 78, {190, 110, 220}, {255, 170, 120}}}};
        for (const Flag& f : Flags) {
            const float sway = clock_.sway(f.x * 0.01f) * (0.8f + 1.2f * energy_);
            for (int y = f.top; y < 98; ++y) buf_.set(static_cast<int>(f.x + sway * (98 - y) / 26.0f), y, RGB{176, 136, 120});
            for (int x = 1; x < 12; ++x) {
                const float wave = std::sin(x * 0.65f - time_ * 4.5f + f.x) * 0.10f * x;
                for (int y = 0; y < 8; ++y) {
                    const float shade = 0.72f + 0.22f * std::cos(x * 0.65f - time_ * 4.5f + f.x);
                    buf_.set(static_cast<int>(f.x + sway) + x, f.top + y + static_cast<int>(std::lround(wave)),
                             (y < 3 || y > 5 ? f.a : f.b) * shade);
                }
            }
        }
        // A beach ball travels over the hands, one hop every two beats.
        const float hop = static_cast<float>(std::fmod(clock_.beats * 0.5, 1.0)),
                    way = static_cast<float>(std::fmod(clock_.beats * 3.2, 176.0)) - 24.0f;
        const float bx = way, by = 86.0f - 15.0f * 4.0f * hop * (1.0f - hop) * (0.45f + 0.55f * energy_);
        for (int y = -4; y <= 4; ++y)
            for (int x = -4; x <= 4; ++x) {
                const float d = len(static_cast<float>(x), static_cast<float>(y));
                if (d > 4.2f)
                    continue;
                const float a = std::atan2(static_cast<float>(y), static_cast<float>(x)) + time_ * 1.6f;
                const int gore = static_cast<int>(std::floor((a / Tau + 4.0f) * 6.0f)) % 3;
                const RGB c = gore == 0 ? RGB{255, 238, 214} : gore == 1 ? RGB{238, 84, 82} : RGB{70, 160, 200};
                buf_.set(static_cast<int>(bx) + x, static_cast<int>(by) + y, c * (0.92f - 0.05f * (x + y)));
            }
    }
}

void AudioFestivalScene::draw_confetti(float dt)
{
    // Two cannons beside the stage fire for a moment instead of all at once.
    burst_ = std::max(0.0f, burst_ - dt);
    if (burst_ > 0.0f)
        burstDebt_ += dt * 190.0f;
    while (burstDebt_ >= 1.0f) {
        burstDebt_ -= 1.0f;
        const float side = rnd() < 0.5f ? -1.0f : 1.0f, speed = 48.0f + rnd() * 34.0f, a = 0.10f + rnd() * 0.55f;
        if (confetti_.size() < 200)
            confetti_.push_back({64.5f + side * 41.0f, 62.0f, -side * std::sin(a) * speed * (rnd() < 0.3f ? -0.7f : 1.0f),
                                 -std::cos(a) * speed, rnd() * Tau, 0.0f, static_cast<int>(rnd() * 5.99f)});
    }
    for (auto& c : confetti_) {
        c.life += dt;
        c.vx *= std::exp(-dt * 1.3f);
        c.vy = c.vy < 0.0f ? c.vy + 46.0f * dt : c.vy + (10.0f + 3.0f * std::sin(c.spin) - c.vy) * std::min(1.0f, dt * 3.0f);
        c.x += (c.vx + std::sin(c.life * 3.2f + c.spin) * 7.0f) * dt;
        c.y += c.vy * dt;
        const float flip = std::sin(c.life * 6.0f + c.spin), bright = 0.55f + 0.45f * std::fabs(flip);
        const RGB col = Paper[static_cast<size_t>(c.color)] * bright;
        const int x = static_cast<int>(c.x), y = static_cast<int>(c.y);
        buf_.set(x, y, col);
        if (std::fabs(flip) > 0.45f)
            buf_.set(x + (c.color % 2), y + 1 - (c.color % 2), col * 0.85f);
    }
    std::erase_if(confetti_, [](const Confetti& c) { return c.y > Side + 2 || c.life > 10.0f; });
}

bool AudioFestivalScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    const bool keep = begin_or_rest(audio, dt);
    if (looks_.empty())
        init_world();
    if (crowdBuilt_ != crowdSize_->get())
        gather_crowd();
    spectrum_.update(audio, dt, 0.05f, 0.28f);
    clock_.update(audio, dt);

    const float kick = feature(audio, AudioProtocol::Feature::Kick);
    energy_ += (std::clamp(spectrum_.level * 2.0f, 0.0f, 1.0f) - energy_) * (1.0f - std::exp(-dt / 0.6f));
    if (events_.beatHit)
        beat_.hit(0.55f + 0.45f * kick);
    if (events_.onsetHit && kick > 0.35f)
        kick_.hit(0.5f + 0.5f * kick);
    if (events_.dropHit) {
        drop_.hit();
        if (confettiOn_->get())
            burst_ = 0.6f;
    }
    if (events_.dropHit || events_.sectionHit)
        palette_.next();
    beat_.decay(dt, 0.26f);
    kick_.decay(dt, 0.18f);
    drop_.decay(dt, 1.8f);
    palette_.update(dt, 1.4f);
    wheel_ += dt * (0.10f + 0.12f * energy_);
    for (size_t b = 0; b < wall_.size(); ++b) {
        const float n = static_cast<float>(wall_.size());
        wall_[b] += (spectrum_.band(b / n, (b + 1) / n) - wall_[b]) * (1.0f - std::exp(-dt / 0.05f));
        wallPeak_[b] = std::max(wall_[b], wallPeak_[b] - dt * 0.4f);
    }

    const int drift = static_cast<int>(time_ * 1.4f) % SkyW;
    for (int y = 0; y < SkyH; ++y)
        for (int x = 0; x < Side; ++x) buf_.at(x, y) = sky_.at((x + drift) % SkyW, y) + sunset_.at(x, y);
    const RGB tint = hsv(palette_.value, 0.62f, 1.0f);
    draw_beams(tint);
    overlay(buf_, set_);
    draw_wheel();
    draw_screen();
    // Lamps on the truss and bulbs along the canopy, a slow chase.
    for (int i = 0; i < 9; ++i) {
        const float v = spectrum_.band(i / 9.0f, (i + 1) / 9.0f);
        const RGB c = i % 2 ? lerp(tint, RGB{255, 240, 220}, 0.35f) : RGB{255, 214, 150};
        rect(buf_, 40 + i * 6, 29, 42 + i * 6, 31, c * (0.62f + 0.38f * v));
        glow(buf_, 41.0f + i * 6, 31.0f, 5.0f, c * (0.10f + 0.40f * v));
    }
    for (int x = 26; x <= 104; x += 6) {
        const float on = 0.62f + 0.38f * std::sin(time_ * 2.2f - x * 0.35f);
        buf_.set(x, static_cast<int>(roof_y(static_cast<float>(x))) + 6, RGB{255, 224, 150} * on);
    }
    // Speaker cones move with the bass.
    const float bass = spectrum_.band(0.0f, 0.15f);
    for (int s : {-1, 1})
        for (int k = 0; k < 7; ++k) {
            const int x = (s < 0 ? 31 : 96) + (s < 0 ? 1 : -1) * (k > 4 ? k - 4 : 0);
            rect(buf_, x, 33 + k * 4, x + 2, 34 + k * 4,
                 lerp(RGB{58, 50, 74}, RGB{196, 170, 190}, 0.15f + 0.85f * bass * (0.4f + 0.6f * kick_.v)));
        }
    draw_band(tint);
    // Footlights and the light the stage throws on the grass.
    for (int x = 30; x < 101; x += 7) glow(buf_, x + 0.5f, Deck + 1.0f, 4.0f, tint * (0.20f + 0.30f * beat_.v));
    draw_crowd(tint, dt);
    draw_confetti(dt);

    present_picture(canvas);
    return keep;
}

SceneDescriptor AudioFestivalScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "festival";
    d.tags = {"music", "festival", "concert", "sunset", "crowd", "spectrum", "audio-reactive", "beat-driven", "drop-reactive",
              "music-showcase", "style:rock", "style:party"};
    d.intensity = 0.62f;
    d.motion = 0.58f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.40f;
    return d;
}
}  // namespace Scenes
