#include "ActivityScenes.h"

#include "SceneryDraw.h"

using namespace Hobbies;

namespace {
// Two-bone IK: the joint between `a` and `b` with bone lengths l1, l2, bent
// towards `bend` (+1 / -1 picks the side).
Point knee(Point a, Point b, float l1, float l2, float bend)
{
    const float dx = b.x - a.x, dy = b.y - a.y;
    float d = std::sqrt(dx * dx + dy * dy);
    d = std::clamp(d, 0.01f, l1 + l2 - 0.01f);
    const float along = (l1 * l1 - l2 * l2 + d * d) / (2.0f * d);
    const float h = std::sqrt(std::max(0.0f, l1 * l1 - along * along));
    const float ux = dx / d, uy = dy / d;
    return {a.x + ux * along - uy * h * bend, a.y + uy * along + ux * h * bend};
}

void wheel(Canvas& cv, float cx, float cy, float r, float angle, Rgb tire, Rgb spoke, float k)
{
    const int steps = static_cast<int>(r * 7.0f) + 12;
    for (int i = 0; i < steps; ++i) {
        const float a = kTau * i / steps;
        cv.blend(static_cast<int>(cx + std::cos(a) * r), static_cast<int>(cy + std::sin(a) * r), tire, 0.95f);
        cv.blend(static_cast<int>(cx + std::cos(a) * (r - 0.8f * k)), static_cast<int>(cy + std::sin(a) * (r - 0.8f * k)), tire, 0.5f);
    }
    for (int sp = 0; sp < 4; ++sp) {
        const float a = angle + kPi * sp / 4.0f;
        cv.capsule(cx - std::cos(a) * r * 0.85f, cy - std::sin(a) * r * 0.85f, 0.2f * k, cx + std::cos(a) * r * 0.85f,
                   cy + std::sin(a) * r * 0.85f, 0.2f * k, spoke, 0.35f);
    }
    cv.ellipse(cx, cy, 0.8f * k, 0.8f * k, 0, spoke);
}
}  // namespace

// ================================================================ cycling
CyclingScene::CyclingScene()
{
    use_environment({Environment::TimeOfDay::Day, Environment::Weather::Clear, Environment::Season::Summer, 24.0f, 0.70f});
}

void CyclingScene::initialize(int width, int height)
{
    AudioHobbyScene::initialize(width, height);
    gulls_.clear();
    scroll_ = 0.0f;
    nextGulls_ = 2.0f;
}

bool CyclingScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt, rdt;
    begin_audio_frame(dt, rdt);
    const auto& L = env();
    const float W = static_cast<float>(cv_.w), H = static_cast<float>(cv_.h), k = W / 128.0f;
    // Rides a little faster to music with a steady tempo.
    const float tempo = audio_.bpm > 0.0f ? std::clamp(audio_.bpm / 120.0f, 0.75f, 1.35f) : 1.0f;
    const float speed = 24.0f * k * (1.0f + (tempo - 1.0f) * std::min(1.0f, audio_.amount));
    scroll_ += speed * dt;

    const float horizon = std::floor(H * 0.52f);
    paint_sky_layers(horizon, scroll_ * 0.02f, 6.0f, 0.04f, 0.45f);

    // Far headland with a lighthouse, barely moving.
    const float head = std::fmod(scroll_ * 0.03f + W * 0.75f, W * 2.2f);
    const float hx = W * 1.4f - head;
    const Rgb landFar = terrain({0.38f, 0.52f, 0.30f}, 0.6f, 0.6f), chalk = lit({0.86f, 0.80f, 0.72f}, 0.6f);
    for (int x = 0; x < cv_.w; ++x) {
        const float u = (x + 0.5f - hx) / (W * 0.45f);
        if (u < -1.0f || u > 1.0f)
            continue;
        // Chalk cliffs under a green top; the coast bends away to both sides.
        const float ux = u * W * 0.45f / k;
        const float top = horizon - (15.0f * k) * std::pow(std::max(0.0f, 1.0f - u * u), 0.7f) *
                                        (0.72f + 0.22f * std::sin(u * 5.0f) + 0.16f * soft_noise(ux * 0.14f, 0.0f, 31));
        for (int y = static_cast<int>(top); y < static_cast<int>(horizon); ++y) {
            const float d = (y - top) / k, fold = soft_noise(ux * 0.45f, d * 0.12f, 32);
            const float cliff = smoothstep(3.0f, 5.0f, d + 3.0f * fold);
            cv_.blend(x, y, scale(mix(landFar, chalk, cliff), 0.80f + 0.38f * fold), y == static_cast<int>(top) ? 0.6f : 1.0f);
        }
    }
    const float lhx = hx + W * 0.16f, lhb = horizon - 11.0f * k;
    if (lhx > -10 && lhx < W + 10) {
        cv_.capsule(lhx, lhb, 1.1f * k, lhx, lhb - 8 * k, 0.8f * k, lit({0.92f, 0.90f, 0.86f}, 0.8f));
        cv_.capsule(lhx, lhb - 2.5f * k, 1.15f * k, lhx, lhb - 4 * k, 0.95f * k, lit({0.80f, 0.20f, 0.18f}, 0.8f));
        if (L.lamp() > 0.05f) {
            const float a = t_ * 1.6f;
            const float len = 30.0f * k * std::fabs(std::cos(a));
            const float dir = std::sin(a) > 0 ? 1.0f : -1.0f;
            for (int i = 0; i < static_cast<int>(len); ++i)
                cv_.add(static_cast<int>(lhx + dir * i), static_cast<int>(lhb - 8 * k + i * 0.04f), {1.0f, 0.92f, 0.65f},
                        0.35f * L.lamp() * (1.0f - i / len));
            cv_.glow(lhx, lhb - 8.5f * k, 4 * k, {1.0f, 0.9f, 0.6f}, 0.8f * L.lamp());
        }
    }

    // Sea with a glitter path under the sun (or moon).
    const float seaBottom = H * 0.66f;
    const Rgb deep = lit({0.10f, 0.30f, 0.46f}, 0.5f);
    const Rgb seaFar = mix(from_env(L.sky(0.95f)), deep, 0.45f);
    const auto sp = Environment::sun_point(L, W, horizon);
    const float glitter = std::clamp(L.daylight * (1.0f - L.overcast) * (1.0f - L.fog), 0.0f, 1.0f);
    const float moonGlit = L.moon_light * (1.0f - L.overcast) * 0.7f;
    const auto mp = Environment::moon_point(L, W, horizon);
    for (int y = static_cast<int>(horizon); y < static_cast<int>(seaBottom); ++y) {
        const float v = (y - horizon) / (seaBottom - horizon);
        const Rgb base = mix(seaFar, deep, std::sqrt(v));
        for (int x = 0; x < cv_.w; ++x) {
            const float wave = std::sin(x * 0.35f + y * 1.7f + t_ * 1.6f) * std::sin(x * 0.13f - t_ * 0.9f + y);
            Rgb c = scale(base, 1.0f + 0.10f * wave);
            const float glint = std::exp(-std::pow((x - sp.x) / ((3.0f + 12.0f * v) * k), 2.0f));
            if (wave > 0.35f)
                c = mix(c, from_env(L.sun_color), glint * glitter * 0.8f);
            const float nearM = std::exp(-std::pow((x - mp.x) / ((2.0f + 8.0f * v) * k), 2.0f));
            if (wave > 0.45f)
                c = mix(c, {0.85f, 0.88f, 0.95f}, nearM * moonGlit);
            cv_.set(x, y, c);
        }
    }

    // Two sails far out, crossing slowly.
    for (int i = 0; i < 2; ++i) {
        const float x = W - std::fmod(scroll_ * (0.05f + 0.03f * i) + (i * 71 + 34) * k + t_ * 0.8f, W * 1.25f) + W * 0.12f,
                    y = horizon + (5.0f + 5.0f * i) * k, z = (0.8f + 0.5f * i) * k;
        const Rgb sail = lit({0.97f, 0.94f, 0.88f}, 0.3f);
        for (int j = 0; j < static_cast<int>(8 * z); ++j) {
            const int half = static_cast<int>((8 * z - j) * 0.5f);
            for (int q = 0; q <= half; ++q) cv_.set(static_cast<int>(x) + q, static_cast<int>(y) - 2 - j, scale(sail, 1.0f - 0.05f * q));
        }
        cv_.capsule(x - 3 * z, y - 0.5f, 0.6f * z, x + 4 * z, y - 0.5f, 0.6f * z, lit({0.52f, 0.22f, 0.18f}, 0.2f));
    }

    // Dunes with marram grass, then the road and the verge.
    const Rgb dune = terrain({0.78f, 0.70f, 0.52f}, 0.3f, 0.8f), duneGrass = meadow({0.46f, 0.56f, 0.30f}, 0.3f, 0.8f);
    scroll_land(cv_, scroll_ * 0.45f, seaBottom - 3.0f * k, 5.0f * k, 3.3f, cv_.h, dune, scale(dune, 0.72f), L.sun_x < 0.5f ? -1.0f : 1.0f);
    for (int x = 0; x < cv_.w; ++x) {
        const float wx = x + scroll_ * 0.45f;
        const float top = seaBottom - 3.0f * k - hill(wx, 3.3f) * 5.0f * k;
        const uint32_t id = static_cast<uint32_t>(std::floor(wx));
        if (hash01(id) < 0.55f) {
            const float sway = std::sin(t_ * 1.5f + wx * 0.2f) * (0.5f + std::fabs(L.wind));
            cv_.capsule(x, top + 1, 0.3f * k, x + sway * k, top - (2.0f + 3.0f * hash01(id + 3)) * k, 0.2f * k, duneGrass, 0.8f);
        }
    }
    const float roadTop = H * 0.76f, roadBot = H * 0.88f;
    const Rgb verge = meadow({0.34f, 0.50f, 0.22f}, 0.15f);
    for (int y = static_cast<int>(seaBottom); y < static_cast<int>(roadTop); ++y)
        for (int x = 0; x < cv_.w; ++x)
            if (y > seaBottom + 2.0f * k - hill(x + scroll_ * 0.45f, 3.3f) * 2.0f * k)
                cv_.set(x, y,
                        scale(verge, 0.66f + 0.50f * soft_noise((x + scroll_ * 0.8f) * 0.11f, y * 0.35f, 33) +
                                         0.24f * hash01(static_cast<uint32_t>(y * 977 + static_cast<int>(x + scroll_ * 0.8f)))));
    // Roadside trees on the verge: they carry the season (blossom, autumn
    // gold, bare winter branches).
    {
        const float par = 0.8f, spacing = 46.0f * k, sc = scroll_ * par;
        for (int i = static_cast<int>(std::floor((sc - 20 * k) / spacing)); i * spacing < sc + W + 20 * k; ++i) {
            const uint32_t id = static_cast<uint32_t>(i) * 2654435761u;
            if (hash01(id) < 0.3f)
                continue;
            const float x = i * spacing + hash01(id + 1) * 14 * k - sc;
            Environment::paint_tree(surface(), L, x, roadTop - 1.0f * k, (30.0f + 12.0f * hash01(id + 2)) * k, id % 97u, t_, 0.25f);
        }
    }
    // Asphalt: wet roads darken and mirror the sky.
    const Rgb asphalt = lit({0.26f, 0.26f, 0.28f});
    for (int y = static_cast<int>(roadTop); y < static_cast<int>(roadBot); ++y) {
        const float v = (y - roadTop) / (roadBot - roadTop);
        for (int x = 0; x < cv_.w; ++x) {
            Rgb c = scale(asphalt, 0.74f + 0.34f * soft_noise((x + scroll_) * 0.05f, v * 3.0f, 34) +
                                       0.24f * hash01(static_cast<uint32_t>(y * 131 + static_cast<int>(x + scroll_))) +
                                       (y == static_cast<int>(roadTop) ? 0.35f : 0.0f));
            if (L.wetness > 0.02f)
                c = mix(scale(c, 0.7f), from_env(L.sky(0.6f + 0.4f * v)), L.wetness * 0.35f);
            cv_.set(x, y, c);
        }
    }
    // Snow piled at the road edges.
    if (L.snow_cover > 0.05f)
        for (int x = 0; x < cv_.w; ++x) {
            cv_.blend(x, static_cast<int>(roadTop), lit({0.9f, 0.92f, 0.96f}), L.snow_cover * 0.7f);
            cv_.blend(x, static_cast<int>(roadBot) - 1, lit({0.9f, 0.92f, 0.96f}), L.snow_cover * 0.5f);
        }
    // Centre dashes.
    const float dashY = (roadTop + roadBot) * 0.5f - 0.5f * k;
    for (int x = 0; x < cv_.w; ++x)
        if (std::fmod(x + scroll_, 16.0f * k) < 8.0f * k)
            cv_.blend(x, static_cast<int>(dashY), lit({0.92f, 0.90f, 0.80f}), 0.85f);
    // A dry-stone wall along the far edge, with gaps grown over.
    {
        const int foot = static_cast<int>(roadTop), rows = static_cast<int>(6 * k);
        const Rgb stone = lit({0.62f, 0.58f, 0.52f}), cap = terrain({0.74f, 0.70f, 0.62f}, 0.0f, 1.0f);
        for (int x = 0; x < cv_.w; ++x) {
            const int wx = static_cast<int>(std::floor(x + scroll_));
            if (soft_noise(wx * 0.03f / k, 3.0f, 35) < 0.30f)
                continue;
            for (int j = 0; j < rows; ++j)
                cv_.set(x, foot - 1 - j,
                        j == rows - 1 ? scale(cap, 0.9f + 0.2f * grain(wx / 3, 1, 36))
                                      : scale(stone, Painter::texture(Texture::Stone, wx, 40 + j, 37)));
            cv_.blend(x, foot, {0.05f, 0.05f, 0.08f}, 0.35f);
        }
    }

    // Seagulls on clear days.
    nextGulls_ -= dt;
    if (nextGulls_ <= 0.0f && L.daylight > 0.4f && L.rain < 0.3f && L.snow < 0.3f) {
        nextGulls_ = 12.0f + rnd() * 12.0f;
        for (int i = 0; i < 2 + static_cast<int>(rnd() * 2); ++i)
            gulls_.push_back({W + (4 + i * 7) * k, H * (0.18f + 0.1f * rnd()), rnd() * kTau, (5.0f + 2.0f * rnd()) * k});
    }
    for (auto& g : gulls_) {
        g.x -= g.speed * dt;
        g.phase += dt * 4.0f;
        const float flap = std::sin(g.phase) * 1.4f * k;
        const Rgb gc = lit({0.95f, 0.95f, 0.95f}, 0.2f);
        cv_.capsule(g.x - 2.4f * k, g.y - flap, 0.3f * k, g.x, g.y, 0.35f * k, gc);
        cv_.capsule(g.x, g.y, 0.35f * k, g.x + 2.4f * k, g.y - flap, 0.3f * k, gc);
    }
    std::erase_if(gulls_, [&](const Gull& g) { return g.x < -10 * k; });

    // Fog over the coast, before the rider so he stays crisp in front of it.
    Environment::paint_fog(surface(), L, t_, horizon - 8 * k, H, 0.0f);

    // ---- the cyclist ----
    const float bk = 1.35f * k;  // rider scale
    const float wheelR = 5.2f * bk, groundY = H * 0.855f, cx = W * 0.40f;
    const float bob = std::sin(crank_ * 2.0f) * 0.25f * bk;
    wheel_ += speed * dt / wheelR;
    crank_ += speed * dt / (wheelR * 2.4f);
    const Point rear{cx - 7.6f * bk, groundY - wheelR}, front{cx + 7.6f * bk, groundY - wheelR};
    const Point bb{cx - 1.0f * bk, groundY - wheelR + 0.6f * bk};
    const Point seat{cx - 3.6f * bk, groundY - wheelR - 8.0f * bk}, headTube{cx + 5.0f * bk, groundY - wheelR - 7.6f * bk};
    // Contact shadow.
    cv_.ellipse(cx, groundY + 0.5f * bk, 12 * bk, 1.0f * bk, 0, lit({0.10f, 0.10f, 0.12f}), 0.4f);
    // Reflective sidewalls catch the light at night, so the wheels stay round.
    const Rgb tire = subject(mix({0.08f, 0.08f, 0.09f}, {0.80f, 0.82f, 0.88f}, 0.8f * std::max(env().night, 0.7f * env().storm)));
    const Rgb spokes = subject({0.75f, 0.75f, 0.78f});
    const bool rainGear = L.rain > 0.3f || L.storm > 0.2f;
    const Rgb frame = subject({0.15f, 0.55f, 0.75f});
    const Rgb jersey = subject(rainGear ? Rgb{0.98f, 0.82f, 0.10f} : L.winter > 0.5f ? Rgb{0.55f, 0.12f, 0.16f} : Rgb{0.90f, 0.30f, 0.20f});
    const Rgb shorts = subject({0.10f, 0.10f, 0.14f}), skin = subject({0.82f, 0.60f, 0.46f}), helmet = subject({0.95f, 0.95f, 0.95f});
    const Rgb legFar = scale(L.winter > 0.5f || rainGear ? shorts : skin, 0.72f), legNear = L.winter > 0.5f || rainGear ? shorts : skin;
    const float crankR = 2.6f * bk;
    const Point pedal[2] = {{bb.x + std::cos(crank_ + kPi) * crankR, bb.y + std::sin(crank_ + kPi) * crankR},
                            {bb.x + std::cos(crank_) * crankR, bb.y + std::sin(crank_) * crankR}};
    const Point hip{seat.x + 0.4f * bk, seat.y - 1.2f * bk + bob};
    const float thigh = 6.4f * bk, shin = 6.2f * bk;
    // Far leg behind the bike.
    {
        const Point kn = knee(hip, pedal[0], thigh, shin, -1.0f);
        cv_.capsule(hip.x, hip.y, 1.1f * bk, kn.x, kn.y, 0.85f * bk, scale(shorts, 0.75f));
        cv_.capsule(kn.x, kn.y, 0.8f * bk, pedal[0].x, pedal[0].y, 0.6f * bk, legFar);
        cv_.capsule(pedal[0].x - 0.6f * bk, pedal[0].y, 0.5f * bk, pedal[0].x + 1.4f * bk, pedal[0].y, 0.5f * bk, scale(tire, 1.5f));
    }
    wheel(cv_, rear.x, rear.y, wheelR, wheel_, tire, spokes, k);
    wheel(cv_, front.x, front.y, wheelR, wheel_, tire, spokes, k);
    auto tube = [&](Point a, Point b, float r) { cv_.capsule(a.x, a.y, r * bk, b.x, b.y, r * bk, frame); };
    tube(rear, bb, 0.45f);
    tube(rear, seat, 0.4f);
    tube(seat, bb, 0.5f);
    tube(bb, headTube, 0.55f);
    tube(seat, {headTube.x, headTube.y + 0.6f * bk}, 0.45f);
    tube(headTube, front, 0.45f);
    cv_.capsule(seat.x - 1.6f * bk, seat.y - 0.8f * bk, 0.5f * bk, seat.x + 1.2f * bk, seat.y - 0.8f * bk, 0.45f * bk, tire);
    const Point bar{headTube.x + 1.2f * bk, headTube.y - 1.6f * bk};
    cv_.capsule(headTube.x, headTube.y, 0.4f * bk, bar.x, bar.y, 0.4f * bk, tire);
    cv_.capsule(bar.x, bar.y, 0.45f * bk, bar.x + 1.2f * bk, bar.y + 1.4f * bk, 0.4f * bk, tire);
    cv_.capsule(bb.x, bb.y, 0.4f * bk, pedal[1].x, pedal[1].y, 0.4f * bk, spokes);
    // Torso leaning to the bars, near arm, head with helmet.
    const Point shoulder{hip.x + 7.2f * bk, hip.y - 5.4f * bk};
    cv_.capsule(hip.x, hip.y, 1.4f * bk, shoulder.x, shoulder.y, 1.5f * bk, jersey);
    const Point headC{shoulder.x + 2.3f * bk, shoulder.y - 2.0f * bk};
    cv_.ellipse(headC.x, headC.y, 1.7f * bk, 1.7f * bk, 0, skin);
    cv_.ellipse(headC.x - 0.3f * bk, headC.y - 0.9f * bk, 2.3f * bk, 1.3f * bk, -0.25f, helmet);
    {
        const Point kn = knee(hip, pedal[1], thigh, shin, -1.0f);
        cv_.capsule(hip.x, hip.y, 1.15f * bk, kn.x, kn.y, 0.9f * bk, shorts);
        cv_.capsule(kn.x, kn.y, 0.85f * bk, pedal[1].x, pedal[1].y, 0.65f * bk, legNear);
        cv_.capsule(pedal[1].x - 0.6f * bk, pedal[1].y, 0.55f * bk, pedal[1].x + 1.5f * bk, pedal[1].y, 0.5f * bk, scale(tire, 1.5f));
    }
    const Point grip{bar.x + 0.6f * bk, bar.y + 0.4f * bk};
    const Point elbow = knee(shoulder, grip, 3.0f * bk, 3.0f * bk, 1.0f);
    cv_.capsule(shoulder.x, shoulder.y, 0.75f * bk, elbow.x, elbow.y, 0.65f * bk, jersey);
    cv_.capsule(elbow.x, elbow.y, 0.6f * bk, grip.x, grip.y, 0.55f * bk, L.winter > 0.5f || rainGear ? jersey : skin);
    // Lights after dark: headlight beam on the road, red tail light.
    if (L.lamp() > 0.05f) {
        const float a = L.lamp();
        cv_.glow(bar.x + 1.0f * bk, bar.y + 0.6f * bk, 3 * bk, {1.0f, 0.95f, 0.8f}, 0.9f * a);
        for (int i = 0; i < static_cast<int>(26 * k); ++i) {
            const float f = i / (26.0f * k);
            const float y = bar.y + (groundY - bar.y) * std::min(1.0f, f * 1.6f);
            for (int j = -static_cast<int>(f * 3 * bk); j <= static_cast<int>(f * 3 * bk); ++j)
                cv_.add(static_cast<int>(bar.x + 2 * bk + i), static_cast<int>(y + j), {1.0f, 0.95f, 0.8f}, 0.10f * a * (1.0f - f));
        }
        cv_.glow(seat.x - 2.0f * bk, seat.y + 1.5f * bk, 2.5f * bk, {1.0f, 0.1f, 0.05f}, 0.9f * a);
    }

    // Foreground verge with flowers or snow.
    const Rgb vergeNear = meadow({0.24f, 0.40f, 0.16f});
    for (int y = static_cast<int>(roadBot); y < cv_.h; ++y)
        for (int x = 0; x < cv_.w; ++x) {
            const int wx = static_cast<int>(x + scroll_ * 1.25f);
            cv_.set(x, y,
                    scale(vergeNear,
                          0.62f + 0.55f * soft_noise(wx * 0.12f, y * 0.4f, 38) + 0.24f * hash01(static_cast<uint32_t>(y * 733 + wx))));
            const float bloom = (L.spring + L.summer) * (1.0f - L.snow_cover);
            if (bloom > 0.1f && hash01(static_cast<uint32_t>(y * 1931 + wx * 7)) < 0.03f * bloom)
                cv_.set(x, y, lit(hash01(static_cast<uint32_t>(wx)) < 0.5f ? Rgb{1.0f, 0.85f, 0.3f} : Rgb{0.95f, 0.45f, 0.6f}));
        }

    scroll_grass(cv_, scroll_ * 1.45f, H + 1.0f, 12.0f * k, scale(meadow({0.14f, 0.24f, 0.09f}, 0.0f, 0.4f), 0.8f),
                 meadow({0.58f, 0.68f, 0.28f}, 0.0f, 0.4f), std::sin(t_ * 1.3f) + 2.0f * L.wind - 0.8f, L.snow_cover);

    paint_weather(rdt, horizon, [&](float) { return H * (0.70f + 0.28f * rnd()); });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor CyclingScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "activities";
    d.tags = {"cycling", "sport", "coast", "sea", "fits:spring", "fits:summer", "fits:autumn", "fits:day", "fits:clear", "fits:cloudy", "scenery", "landscape", "calm", "audio-reactive"};
    d.intensity = 0.3f;
    d.motion = 0.55f;
    d.music_affinity = 0.3f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    return d;
}
