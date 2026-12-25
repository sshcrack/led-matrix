#include "SkiingScene.h"

using namespace Hobbies;

namespace {
constexpr int Loop = 256;      // the painted layers repeat after this many columns
constexpr float Gate = 62.0f;  // columns between gates, half a turn
constexpr float LeaderX = 60.0f, FriendX = 24.0f;
constexpr int ValleyTop = 38;  // first row of the valley layer
constexpr float LiftPace = 0.35f;

// Shadows fall away from the sun: 1 to the right, -1 to the left.
float shadow_side(const Environment::Look& L)
{
    return L.sun_x < 0.5f ? 1.0f : -1.0f;
}
}  // namespace

SkiingScene::SkiingScene()
{
    Environment::Adapt adapt;
    adapt.season = false;  // always winter
    adapt.weather_allowed = {Environment::Weather::Clear, Environment::Weather::PartlyCloudy, Environment::Weather::Overcast,
                             Environment::Weather::Fog, Environment::Weather::Snow};
    use_environment({Environment::TimeOfDay::Day, Environment::Weather::Clear, Environment::Season::Winter, 22.0f, 0.70f}, adapt);
}

void SkiingScene::initialize(int width, int height)
{
    AudioHobbyScene::initialize(width, height);
    use_art_canvas();
    spray_.clear();
    sky_.clear();
    scroll_ = 400.0f * rnd();
    lift_ = 0.0f;
    jumpT_ = -1.0f;
    flight_ = {0, 0};
    kicker_ = scroll_ + LeaderX + 105.0f;
}

// Upper edge of the run at a column of the panel.
float SkiingScene::crest(float x) const
{
    const float wx = x + scroll_;
    return 58.0f + 0.19f * x + 1.6f * std::sin(wx * 0.052f) + 0.9f * std::sin(wx * 0.021f + 1.0f);
}
// The skiers' line: rows below the crest at a place on the run.
float SkiingScene::line(float wx)
{
    return 25.0f + 11.5f * std::sin(wx * kPi / Gate);
}

// ---------------------------------------------------------------- painting
void SkiingScene::paint_layers()
{
    const auto& L = env();
    Canvas sky;
    sky.resize(128, 128);
    const Environment::Surface s{sky.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, 66);
    Environment::paint_stars(s, L, 50, 2.3f, 19, 80);
    Environment::paint_sun(s, L, Environment::sun_point(L, 128, 60), 5.5f);
    Environment::paint_moon(s, L, Environment::moon_point(L, 128, 60), 4.5f);
    sky_ = std::move(sky.px);

    peaks_ = bake(Loop, 96, [&](Canvas& cv) {
        Painter p(cv, L);
        p.depth = 0.75f;
        RangeStyle distant;
        distant.loop = Loop;
        distant.snow_row = 62;
        distant.haze = 0.55f;
        distant.rock = {0.50f, 0.52f, 0.64f};
        distant.seed = 5;
        paint_range(p, {{30, 30, 0.8f, 0.6f}, {92, 25, 0.7f, 0.9f}, {150, 33, 0.8f, 0.7f}, {214, 24, 0.75f, 0.75f}}, 96, distant);
        p.depth = 0.45f;
        RangeStyle main;
        main.loop = Loop;
        main.snow_row = 45;
        main.haze = 0.50f;
        main.rock = {0.34f, 0.35f, 0.45f};
        main.seed = 11;
        paint_range(p,
                    {{104, 15, 1.10f, 0.95f}, {128, 28, 1.0f, 0.75f}, {58, 36, 0.8f, 0.8f}, {200, 33, 0.7f, 1.0f}, {240, 40, 0.8f, 0.7f}},
                    96, main);
    });

    // The wooded valley: rows of snow-laden firs with a few chalets.
    valley_ = bake(Loop, 128 - ValleyTop, [&](Canvas& cv) {
        Painter p(cv, L);
        const auto top = [](float x, int row) {
            return 14.0f + 6.0f * row + 5.0f * std::sin(x * kTau / Loop * 2 + 0.8f) + 3.0f * std::sin(x * kTau / Loop * 5 + row);
        };
        for (int row = 0; row < 7; ++row) {
            p.depth = 0.50f - 0.07f * row;
            for (int x = 0; x < Loop; ++x) {
                const int y0 = static_cast<int>(top(x + 0.5f, row));
                for (int y = y0; y < cv.h; ++y) {
                    const float n = loop_noise(x * 0.125f, y * 0.2f, Loop / 8, 21 + row);
                    p.dot(x, y, mix({0.60f, 0.70f, 0.90f}, {0.97f, 0.97f, 0.98f}, 0.35f + 0.7f * n));
                }
            }
            const float gap = 4.2f + 0.7f * row;
            for (int i = 0; i * gap < Loop; ++i) {
                const auto id = static_cast<uint32_t>(i * 37 + row * 911);
                const float x = i * gap + 2.5f * hash01(id);
                const bool clearing = (row == 3 && x > 40 && x < 76) || (row == 5 && x > 160 && x < 204);
                if (hash01(id + 1) < 0.16f || clearing)
                    continue;
                const float tall = (6.0f + 1.4f * row) * (0.75f + 0.55f * hash01(id + 2));
                const Rgb green = mix({0.12f, 0.27f, 0.24f}, {0.17f, 0.31f, 0.20f}, hash01(id + 3));
                for (float wrap : {-1.0f * Loop, 0.0f, 1.0f * Loop})
                    if (x + wrap > -9 && x + wrap < Loop + 9)
                        p.conifer(x + wrap, top(x, row) + 2.5f + 2 * hash01(id + 4), tall, id, green);
            }
            if (row == 3 || row == 5)
                for (int h = 0; h < 2; ++h) {
                    const int x = (row == 3 ? 46 : 167) + h * 17, foot = static_cast<int>(top(x + 5.0f, row)) + 5 + h;
                    p.wall(x, foot - 6, x + 10, foot, h ? Rgb{0.50f, 0.31f, 0.19f} : Rgb{0.42f, 0.25f, 0.16f}, Texture::Planks, 4 + h);
                    p.window(x + 2, foot - 4, 2, 2, {0.30f, 0.18f, 0.11f}, {1.0f, 0.74f, 0.36f}, 1.0f, false);
                    p.window(x + 7, foot - 4, 2, 2, {0.30f, 0.18f, 0.11f}, {1.0f, 0.68f, 0.30f}, h ? 1.0f : 0.8f, false);
                    p.box(x + 8, foot - 14, x + 9, foot - 9, {0.44f, 0.36f, 0.34f});
                    p.roof(foot - 11, x + 4, x + 6, foot - 6, x - 2, x + 12, {0.36f, 0.24f, 0.20f}, false, 6 + h);
                    p.snow_ledge(x - 2, x + 12, foot - 6, true);
                }
        }
    });

    // The run, sheared so that its upper edge is flat: soft humps, combed
    // snow, old tracks and blue hollows.
    run_ = bake(Loop, 76, [&](Canvas& cv) {
        Painter p(cv, L);
        const auto height = [](float x, float y) {
            return loop_noise(x / 16, y * 0.11f, Loop / 16, 31) + 0.45f * loop_noise(x / 8 + y * 0.05f, y * 0.25f, Loop / 8, 32);
        };
        const Rgb low = mix({1, 1, 1}, {1.10f, 0.78f, 0.66f}, 0.8f * L.twilight * (1 - L.overcast));
        for (int x = 0; x < Loop; ++x)
            for (int y = 0; y < cv.h; ++y) {
                const float slope =
                    (height(x + 1.5f, y) - height(x - 1.5f, y)) * p.side + 0.5f * (height(x, y - 1.0f) - height(x, y + 1.0f));
                float light = 0.68f - 0.0045f * y - slope * (0.9f + 1.1f * p.sun());
                light += 0.05f * (grain(x, y, 33) - 0.5f);
                light -= (x + 2 * y) % 6 < 2 && loop_noise(x / 32.0f, y * 0.06f, Loop / 32, 34) > 0.45f ? 0.055f : 0.0f;  // combed
                for (int k = 0; k < 4; ++k) {  // tracks of earlier skiers
                    const float at = 14.0f + 15.0f * k + 6.0f * std::sin(x * kTau / Loop * (3 + k % 2) + k * 1.9f);
                    const float off = y - at;
                    if (std::fabs(off) < 0.6f || std::fabs(off - 2.4f) < 0.5f)
                        light -= 0.20f;
                    else if (std::fabs(off - 1.2f) < 0.5f)
                        light += 0.07f;
                }
                if (y < 2)
                    light += 0.16f;
                if (grain(x, y, 35) > 0.988f)
                    light += 0.35f;  // crystals
                light = std::clamp(light, 0.0f, 1.0f);
                Rgb c = mix({0.46f, 0.59f, 0.88f}, {0.985f, 0.975f, 0.96f}, light);
                p.dot(x, y, mix(c, tinted(c, low), light));
            }
    });

    // Firs along the run with their shadows, and the tips of near ones.
    firs_.clear();
    shadows_.clear();
    for (uint32_t i = 0; i < 5; ++i) {
        const float tall = 17.0f + 5.0f * i;
        const int w = static_cast<int>(tall * 0.72f) + 5, h = static_cast<int>(tall) + 4;
        firs_.push_back(bake(w, h, [&](Canvas& cv) {
            Painter p(cv, L);
            p.conifer(w * 0.5f, h - 2.0f, tall, 50 + i * 7, i % 2 ? Rgb{0.11f, 0.29f, 0.22f} : Rgb{0.14f, 0.32f, 0.19f});
        }));
        const float lean = shadow_side(L);
        const int sw = w + static_cast<int>(tall * 0.8f), sh = static_cast<int>(tall * 0.42f) + 2;
        shadows_.push_back(bake(sw, sh, [&](Canvas& cv) {
            const Rgb blue = lit({0.36f, 0.48f, 0.80f});
            for (int y = 0; y < sh; ++y) {
                const float t = static_cast<float>(y) / sh, half = 0.27f * tall * (1 - t) * (0.75f + 0.35f * fract(t * 5));
                const float mid = (lean > 0 ? w * 0.5f : sw - w * 0.5f) + lean * t * tall * 0.8f;
                for (int x = static_cast<int>(mid - half); x <= static_cast<int>(mid + half); ++x) cv.blend(x, y, blue, 0.62f);
            }
        }));
    }
    near_ = bake(56, 60, [&](Canvas& cv) {
        Painter p(cv, L);
        p.conifer(20, 78, 66, 91, {0.07f, 0.19f, 0.16f});
        p.conifer(40, 76, 48, 97, {0.08f, 0.21f, 0.16f});
    });
}

// ---------------------------------------------------------------- drawing
void SkiingScene::draw_lift()
{
    const auto cable = [](float x) { return 17.0f + 0.21f * x; };
    const float shift = scroll_ * LiftPace;
    const Rgb steel = lit({0.26f, 0.28f, 0.36f}, 0.12f), gleam = lit({0.62f, 0.66f, 0.76f}, 0.12f);
    const float first = std::floor(shift / 74.0f) * 74.0f;
    for (float wx = first; wx < shift + 150; wx += 74) {
        const float x = wx - shift, y = cable(x);
        cv_.capsule(x, y - 1, 0.9f, x, 92, 1.3f, steel);
        cv_.capsule(x - 0.6f, y, 0.3f, x - 0.8f, 92, 0.3f, gleam, 0.7f);
        cv_.capsule(x - 4.5f, y - 1.6f, 0.6f, x + 4.5f, y - 0.6f, 0.6f, steel);
        for (float o : {-4.0f, 4.0f}) cv_.capsule(x + o - 1, y + 0.2f, 0.5f, x + o + 1, y + 0.4f, 0.5f, gleam);
    }
    for (int x = 0; x < 128; ++x) {
        const float in = fract((x + shift) / 74.0f), sag = 9.0f * in * (1 - in);
        cv_.blend(x, static_cast<int>(cable(x + 0.5f) + sag), steel, 0.85f);
    }
    // Chairs climb to the left, one loop of 25 columns after another.
    const float move = std::fmod(lift_ + shift, 25.0f);
    const int cycle = static_cast<int>(std::floor((lift_ + shift) / 25.0f));
    for (int i = -1; i < 7; ++i) {
        const float x = i * 25.0f - move + 12;
        const float in = fract((x + shift) / 74.0f), y = cable(x) + 9.0f * in * (1 - in), swing = 0.5f * std::sin(t_ * 1.3f + i + cycle);
        const float sx = x + swing;
        const auto id = static_cast<uint32_t>((i + cycle) * 7919);
        cv_.capsule(x, y, 0.35f, sx, y + 5, 0.35f, steel);
        cv_.capsule(sx - 3.2f, y + 5.2f, 0.4f, sx + 3.2f, y + 5.2f, 0.4f, steel);
        for (int k = 0; k < 2; ++k)
            if (hash01(id + k) < 0.72f) {  // riders with dangling skis
                static constexpr std::array<Rgb, 5> coats{
                    {{0.95f, 0.65f, 0.15f}, {0.30f, 0.75f, 0.60f}, {0.88f, 0.28f, 0.40f}, {0.35f, 0.55f, 0.95f}, {0.90f, 0.88f, 0.84f}}};
                const float px = sx - 1.6f + 3.2f * k;
                const Rgb coat = subject(coats[static_cast<size_t>(hash01(id + 9 + k) * 4.99f)]);
                cv_.ellipse(px, y + 6.4f, 0.95f, 0.95f, 0, subject({0.90f, 0.70f, 0.58f}));
                cv_.capsule(px, y + 8, 1.15f, px, y + 9.5f, 1.15f, coat);
                cv_.capsule(px - 0.5f, y + 11, 0.5f, px - 0.7f, y + 13, 0.4f, subject({0.16f, 0.18f, 0.30f}));
                cv_.capsule(px - 3, y + 13.6f, 0.35f, px + 1, y + 13.2f, 0.35f, coat);
            }
        cv_.capsule(sx - 3, y + 10.6f, 0.65f, sx + 3, y + 10.6f, 0.65f, lit({0.16f, 0.24f, 0.46f}, 0.1f));
    }
}

void SkiingScene::draw_run()
{
    const auto& L = env();
    const int shift = static_cast<int>(std::floor(scroll_));
    for (int x = 0; x < 128; ++x) {
        const int top = static_cast<int>(std::floor(crest(x - (scroll_ - shift)))), wx = (x + shift) % Loop;
        for (int y = std::max(0, top); y < 128; ++y) {
            const float* c = &run_.px[static_cast<size_t>((std::min(run_.h - 1, y - top) * Loop + wx) * 4)];
            cv_.set(x, y, {c[0], c[1], c[2]});
        }
    }
    // Firs and lamps along the upper edge.
    const float frac = scroll_ - shift;
    for (int cell = (shift - 40) / 23; cell <= (shift + 170) / 23; ++cell) {
        const auto id = static_cast<uint32_t>(cell * 7919 + 3);
        const float wx = cell * 23.0f + 12 * hash01(id), x = wx - shift;
        if (cell % 5 == 0) {
            const float ground = crest(x - frac) + 2, lamp = L.lamp();
            if (lamp > 0.03f) {
                Painter p(cv_, L);
                p.shine(x + 8, ground + 14, 46, 26, {1.0f, 0.80f, 0.52f}, 0.55f * lamp);
                cv_.glow(x + 3, ground - 21, 11, {1.0f, 0.84f, 0.58f}, 0.55f * lamp);
            }
            cv_.capsule(x, ground, 0.8f, x, ground - 22, 0.6f, subject({0.24f, 0.26f, 0.34f}));
            cv_.capsule(x, ground - 22, 0.6f, x + 3, ground - 22, 0.9f, mix(subject({0.40f, 0.42f, 0.50f}), {1.0f, 0.95f, 0.78f}, lamp));
            continue;
        }
        if (hash01(id + 1) < 0.22f)
            continue;
        const auto kind = static_cast<size_t>(hash01(id + 2) * 4.99f);
        const auto& fir = firs_[kind];
        const auto& shade = shadows_[kind];
        const int foot = static_cast<int>(crest(x - frac) + 1 + 5 * hash01(id + 3)), left = static_cast<int>(x) - fir.w / 2;
        const float hard = L.daylight * (1 - L.overcast) * (1 - L.fog) + 0.5f * L.moon_light;
        shade.draw(cv_, shadow_side(L) > 0 ? left : left + fir.w - shade.w, foot - 1, std::min(1.0f, hard));
        fir.draw(cv_, left, foot - fir.h + 2);
    }
}

void SkiingScene::draw_gates(bool front)
{
    // One gate at the inside of every turn; the pole bends as they pass.
    for (int i = static_cast<int>((scroll_ - 20) / Gate); i <= static_cast<int>((scroll_ + 150) / Gate) + 1; ++i) {
        const float wx = (i + 0.5f) * Gate, x = wx - scroll_;
        const bool low = i % 2 == 0;  // the line swings low here
        if (low == front)
            continue;
        const float y = crest(x) + line(wx) + (low ? -9.0f : 9.0f);
        const Rgb cloth = subject(low ? Rgb{0.95f, 0.18f, 0.16f} : Rgb{0.16f, 0.42f, 0.98f});
        const float hit = std::exp(-std::pow((x - LeaderX + 3) / 4.0f, 2.0f)) - 0.5f * std::exp(-std::pow((x - LeaderX + 13) / 5.0f, 2.0f));
        const float bend = 5.0f * hit, flutter = 0.6f * std::sin(t_ * 7 + i);
        cv_.capsule(x - 5, y + 1, 0.6f, x + 6, y + 2, 0.5f, lit({0.40f, 0.52f, 0.84f}), 0.5f);
        for (float o : {-3.5f, 3.5f}) cv_.capsule(x + o, y, 0.55f, x + o + bend, y - 12, 0.5f, scale(cloth, 0.75f));
        for (int k = 0; k <= 7; ++k)
            for (int j = 0; j < 6; ++j) {
                const float up = 6.0f + j;
                cv_.set(static_cast<int>(std::floor(x - 3.5f + bend * up / 12)) + k, static_cast<int>(y - up + flutter * k / 7),
                        scale(cloth, (k + j) % 5 == 0 ? 0.82f : 1.0f));
            }
    }
}

void SkiingScene::draw_skier(float x, bool leader)
{
    const float wx = x + scroll_, y = crest(x) + line(wx);
    const float drift = 11.5f * kPi / Gate * std::cos(wx * kPi / Gate);  // rows per column
    const float turn = std::sin(wx * kPi / Gate);                        // 1 low, -1 high
    const float fall = std::atan((crest(x + 3) - crest(x - 3)) / 6 + drift);
    const float s = 1.12f + 0.012f * line(wx);
    const float edge = std::fabs(turn), high = leader ? jumpHigh_ : 0.0f;
    const bool air = high > 0.8f;
    // The track: two grooves back along the way they came.
    if (leader) {
        const Rgb groove = lit({0.40f, 0.52f, 0.84f}), rim = lit({1.0f, 0.99f, 0.97f});
        for (int px = 0; px < static_cast<int>(x) - 2; ++px) {
            const float at = px + 0.5f, ty = crest(at) + line(at + scroll_);
            if (at + scroll_ > flight_.x && at + scroll_ < flight_.y)
                continue;  // they flew over this part
            const int row = static_cast<int>(ty);
            cv_.blend(px, row, groove, 0.75f);
            cv_.blend(px, row + 1, rim, 0.5f);
            cv_.blend(px, row + 2, groove, 0.55f);
        }
    }
    cv_.ellipse(x - 2 + high * 0.2f, y + 1, (8.5f - 0.12f * high) * s, 1.7f * s, fall, lit({0.34f, 0.46f, 0.78f}), 0.60f);
    // Skis along the line, tips curved up.
    const float pitch = air ? 0.12f - 0.5f * jumpT_ : fall;
    const float feet = y - high;
    const Rgb ski = subject(leader ? Rgb{1.0f, 0.80f, 0.10f} : Rgb{0.98f, 0.36f, 0.62f});
    const bool split = air && trick_ == 1;
    for (int i = 0; i < 2; ++i) {
        const float off = (i ? 1.1f : -0.9f) * s, spread = split ? (i ? 0.45f : -0.55f) * std::sin(jumpT_ * kPi) : 0.0f;
        const float a = pitch + spread, cx = std::cos(a), sy = std::sin(a);
        const Rgb c = i ? ski : scale(ski, 0.7f);
        cv_.capsule(x - 6.5f * s * cx, feet + off - 6.5f * s * sy, 0.55f, x + 7.0f * s * cx, feet + off + 7.0f * s * sy, 0.55f, c);
        cv_.capsule(x + 7.0f * s * cx, feet + off + 7.0f * s * sy, 0.55f, x + 8.6f * s * cx, feet + off + 8.6f * s * sy - 1.6f, 0.45f, c);
    }
    // Deep in the knees through the turn, tall in between; tucked in the air.
    const float bend = std::clamp(0.35f + 0.50f * edge + crouch_ + (air ? 0.3f * std::sin(jumpT_ * kPi) : 0.0f), 0.0f, 1.15f);
    Pose p;
    p.lean = 0.30f + 0.38f * bend;
    p.thigh[0] = 0.55f + 0.75f * bend;
    p.thigh[1] = 0.40f + 0.75f * bend;
    p.shin[0] = -0.05f - 0.45f * bend;
    p.shin[1] = -0.20f - 0.45f * bend;
    if (split) {
        const float u = std::sin(jumpT_ * kPi);
        p.thigh[0] += 0.5f * u;
        p.thigh[1] -= 1.1f * u;
        p.shin[1] -= 0.3f * u;
    }
    p.headTilt = 0.1f;
    // The pole on the inside is planted as the turn begins.
    const float plant = std::max(0.0f, std::cos(wx * kPi / Gate * 2.0f));
    p.upperArm[0] = 0.75f + 0.45f * plant + (air ? 1.0f : 0.0f);
    p.foreArm[0] = 1.45f + (air ? 0.5f : 0.0f);
    p.upperArm[1] = 0.45f + 0.40f * plant + (air ? 0.9f : 0.0f);
    p.foreArm[1] = 1.25f + (air ? 0.5f : 0.0f);
    Outfit o;
    o.top = subject(leader ? Rgb{0.94f, 0.17f, 0.15f} : Rgb{0.10f, 0.66f, 0.68f});
    o.bottom = subject(leader ? Rgb{0.15f, 0.19f, 0.36f} : Rgb{0.92f, 0.72f, 0.20f});
    o.shoes = subject({0.22f, 0.24f, 0.32f});
    o.skin = subject({0.92f, 0.68f, 0.52f});
    o.hair = subject({0.24f, 0.14f, 0.09f});
    o.hat = leader ? Outfit::Hat::Helmet : Outfit::Hat::Beanie;
    o.hat_color = subject(leader ? Rgb{0.95f, 0.95f, 0.97f} : Rgb{0.92f, 0.30f, 0.44f});
    o.goggles = true;
    o.rim = 0.60f;
    const float face = 1.0f - 0.35f * edge;  // towards us in the low turn, away in the high one
    const FigureOut out = person(cv_, x - 0.5f * s, feet, s, face, p, o);
    const Rgb pole = subject({0.26f, 0.28f, 0.36f});
    for (int i = 0; i < 2; ++i) {
        const float back = air ? 10.0f : 9.0f - 9.0f * plant * (i == (turn > 0 ? 1 : 0));
        cv_.capsule(out.hand[i].x, out.hand[i].y - 0.8f, 0.45f, out.hand[i].x - back * s, out.hand[i].y + (air ? 3.0f : 7.5f) * s, 0.4f,
                    pole, i ? 1.0f : 0.7f);
    }
    // Edges throw snow outwards, most where the turn is tightest.
    if (!air)
        for (int i = 0; i < 6; ++i)
            if (rnd() < 0.10f + 0.90f * edge * edge)
                spray_.push_back({x - (5 - 6 * rnd()) * s, y + 1, -(5 + 20 * rnd()), (turn > 0 ? 2.0f : -13.0f) - 20 * rnd() * edge, 0.0f});
}

void SkiingScene::draw_spray(float dt)
{
    const Rgb white = subject({1.0f, 1.0f, 1.0f}), blue = subject({0.72f, 0.82f, 1.0f});
    for (auto& f : spray_) {
        f.life += dt;
        f.vy += 42.0f * dt;
        f.x += (f.vx - 12.0f) * dt;
        f.y += f.vy * dt;
        const float a = 0.95f * (1 - f.life / 0.75f);
        cv_.blend(static_cast<int>(f.x), static_cast<int>(f.y), white, a);
        cv_.blend(static_cast<int>(f.x) - 1, static_cast<int>(f.y), blue, 0.6f * a);
        cv_.blend(static_cast<int>(f.x), static_cast<int>(f.y) + 1, blue, 0.5f * a);
    }
    std::erase_if(spray_, [](const Flake& f) { return f.life > 0.75f; });
}

bool SkiingScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt, raw;
    begin_audio_frame(dt, raw);
    const auto& L = env();
    const float am = std::min(1.0f, audio_.amount);
    if (environment_changed(key_) || sky_.empty())
        paint_layers();
    scroll_ += 33.0f * dt;
    lift_ += 4.5f * dt;
    crouch_ += (0.30f * audio_.beat * am - crouch_) * (1.0f - std::exp(-raw * 14.0f));

    // Over the kicker, or a hop when the music drops.
    const float wx = scroll_ + LeaderX;
    if (jumpT_ < 0 && (wx > kicker_ + 9 || (audio_.dropHit && am > 0.2f))) {
        if (wx > kicker_ + 9)
            kicker_ = wx + 340 + 260 * rnd();
        jumpT_ = 0;
        flight_ = {wx, wx + 1e6f};
        trick_ = rnd() < 0.5f ? 1 : 0;
    }
    if (jumpT_ >= 0) {
        jumpT_ += dt / 1.05f;
        jumpHigh_ = 17.0f * 4 * jumpT_ * (1 - jumpT_) + 4 * (1 - jumpT_);
        if (jumpT_ >= 1) {
            jumpT_ = -1;
            flight_.y = wx;
            for (int i = 0; i < 26; ++i)
                spray_.push_back(
                    {LeaderX + 14 * (rnd() - 0.5f), crest(LeaderX) + line(wx), 30 * (rnd() - 0.6f), -26 * rnd(), 0.2f * rnd()});
        }
    }
    if (jumpT_ < 0)
        jumpHigh_ = 0;

    cv_.px = sky_;
    Environment::paint_clouds(surface(), L, t_, 3, 30, scroll_ * 0.02f);
    peaks_.draw_loop(cv_, scroll_ * 0.045f + 34, 0);
    valley_.draw_loop(cv_, scroll_ * 0.16f, ValleyTop);
    if (L.fog > 0.02f)
        Environment::paint_fog(surface(), L, t_, 24, 100, 0.0f);
    draw_lift();
    draw_run();

    const float ramp = kicker_ - scroll_;
    if (ramp > -30 && ramp < 150)  // the kicker: a packed ramp with a blue lip
        for (int i = -16; i <= 9; ++i) {
            const float x = ramp + i, up = 4.5f * std::pow((i + 16) / 25.0f, 2.0f), y = crest(x) + line(x + scroll_);
            for (int j = 0; j < 9; ++j)
                cv_.blend(static_cast<int>(x), static_cast<int>(y - up + j),
                          i == 9 ? subject({0.20f, 0.42f, 0.95f}) : lit(mix({1, 1, 1}, {0.60f, 0.72f, 0.95f}, j / 6.0f)),
                          j == 8 ? 0.5f : 1.0f);
        }
    draw_gates(false);
    draw_skier(FriendX, false);
    draw_skier(LeaderX, true);
    draw_gates(true);
    draw_spray(raw);

    // The snow sparkles in the sun and with the treble.
    const float glitter = L.daylight * (1 - L.overcast) * (1 - L.fog) * (0.5f + 1.2f * audio_.treble * am);
    if (glitter > 0.05f)
        for (uint32_t i = 0; i < 26; ++i) {
            const float x = std::fmod(Loop * hash01(i * 3 + 1) - scroll_ + 1e4f * Loop, Loop),
                        tw = std::sin(t_ * (2 + 2 * hash01(i)) + 9 * hash01(i + 60));
            if (x < 127 && tw > 0.6f)
                cv_.add(static_cast<int>(x), static_cast<int>(crest(x) + 8 + 50 * hash01(i * 3 + 2)), {1, 1, 0.95f},
                        glitter * (tw - 0.6f) * 2.2f);
        }
    // Tips of firs close to us slide past faster than the run.
    const float close = std::fmod(scroll_ * 1.7f, 330.0f);
    near_.draw(cv_, static_cast<int>(210 - close), 78);

    paint_weather(raw, 60, [&](float x) { return crest(x) + 12 + 40 * hash01(static_cast<uint32_t>(x * 53)); });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor SkiingScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "activities";
    d.tags = {"skiing", "sport", "winter", "snow", "mountains", "fits:winter", "fits:day", "scenery", "audio-reactive"};
    d.intensity = 0.35f;
    d.motion = 0.6f;
    d.music_affinity = 0.3f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    return d;
}
