#include "SportScenes.h"

#include <shared/matrix/painter/Painter.h>

using namespace Hobbies;

namespace {
// Fold a tempo into [lo, hi) by octaves.
float fold_bpm(float bpm, float lo, float hi)
{
    while (bpm >= hi) bpm *= 0.5f;
    while (bpm < lo) bpm *= 2.0f;
    return bpm;
}

struct Court {
    float k, floor, rimY, rimX0, rimX1, boardX, s, r, gravity;
    static Court of(float W, float H)
    {
        const float k = W / 128.0f;
        return {k, H * 0.86f, H * 0.43f, W * 0.775f, W * 0.835f, W * 0.845f, 1.9f * k, 2.3f * k, 80.0f * k};
    }
};

void draw_ball(Canvas& cv, float x, float y, float r, float spin, Rgb tint)
{
    cv.ellipse(x, y, r, r, 0, tint);
    const float ca = std::cos(spin) * r, sa = std::sin(spin) * r;
    const Rgb seam = scale(tint, 0.35f);
    cv.capsule(x - ca, y - sa, 0.25f, x + ca, y + sa, 0.25f, seam, 0.8f);
    cv.capsule(x + sa * 0.6f, y - ca * 0.6f, 0.2f, x - sa * 0.6f, y + ca * 0.6f, 0.2f, seam, 0.6f);
}
}  // namespace

// ================================================================ basketball
BasketballScene::BasketballScene()
{
    // On a court only winter (snow) looks different; it still follows the real season.
    Environment::Adapt adapt;
    adapt.season_variants = {Environment::Season::Winter};
    use_environment({Environment::TimeOfDay::Dusk, Environment::Weather::Clear, Environment::Season::Summer, -1.5f, 0.70f}, adapt);
}

void BasketballScene::build_background()
{
    const auto& L = env();
    const int w = cv_.w, h = cv_.h;
    const float W = static_cast<float>(w), H = static_cast<float>(h);
    const Court c = Court::of(W, H);
    const float k = c.k;
    Canvas bg;
    bg.resize(w, h);
    const Environment::Surface surf{bg.px.data(), w, h, 1.0f};
    const float horizon = c.floor - 22 * k;
    Environment::paint_sky(surf, L, horizon);
    Environment::paint_stars(surf, L, horizon * 0.8f, 0.0f, 31, 50);
    Environment::paint_sun(surf, L, Environment::sun_point(L, W, horizon), 7.0f * k);
    Environment::paint_moon(surf, L, Environment::moon_point(L, W, horizon), 4.0f * k);
    const float lamp = L.lamp();

    Painter p(bg, L);
    const float dusk = std::min(1.0f, lamp * 1.4f);
    // Towers far away in the haze.
    p.depth = 0.9f;
    int x = -2;
    for (uint32_t id = 17; x < 128; id += 5) {
        const int bw = 7 + static_cast<int>(9 * hash01(id)), top = 74 - static_cast<int>(8 + 30 * hash01(id + 1));
        const Rgb col = mix({0.42f, 0.44f, 0.56f}, {0.56f, 0.46f, 0.50f}, hash01(id + 2));
        for (int yy = top; yy < 90; ++yy)
            for (int xx = x; xx < x + bw; ++xx) {
                const float edge = xx == (p.side < 0 ? x : x + bw - 1) ? 1.25f : 1.0f - 0.10f * (xx - x) / bw;
                p.dot(xx, yy, yy == top ? p.snowy(scale(col, 1.2f), 1.0f) : scale(col, edge * (0.94f + 0.08f * grain(xx, yy, 3))));
                if ((xx - x) % 3 == 1 && (yy - top) % 3 == 2 && xx < x + bw - 1) {
                    if (hash01(static_cast<uint32_t>(xx * 131 + yy * 7919)) > 1.0f - 0.42f * dusk)
                        p.lamp(xx, yy, {1.0f, 0.76f, 0.42f}, 0.75f * dusk);
                    else
                        p.dot(xx, yy, {0.26f, 0.32f, 0.44f});
                }
            }
        if (id % 3 == 0)
            p.box(x + bw / 2, top - 6, x + bw / 2, top - 1, scale(col, 0.7f));
        x += bw;
    }
    p.mist(58, 92, 0.30f, 5);
    // Brick houses behind the court: windows with sills, a water tank, a
    // fire escape, and a sunburst painted on the end wall.
    p.depth = 0.22f;
    p.wall(-1, 52, 33, 109, {0.62f, 0.36f, 0.28f}, Texture::Brick, 4);
    p.box(-1, 50, 34, 51, {0.72f, 0.60f, 0.52f});
    p.wall(34, 66, 75, 109, {0.50f, 0.42f, 0.42f}, Texture::Brick, 6);
    p.box(34, 64, 76, 65, {0.64f, 0.56f, 0.54f});
    p.wall(104, 60, 128, 109, {0.58f, 0.34f, 0.30f}, Texture::Brick, 8);
    p.box(103, 58, 128, 59, {0.70f, 0.56f, 0.50f});
    for (int xx : {-1, 34, 104}) p.snow_ledge(xx, xx + (xx < 0 ? 34 : xx == 34 ? 41 : 24), xx < 0 ? 50 : xx == 34 ? 64 : 58);
    p.box(9, 47, 10, 49, {0.34f, 0.26f, 0.22f});
    p.box(19, 47, 20, 49, {0.34f, 0.26f, 0.22f});
    p.wall(8, 36, 21, 46, {0.52f, 0.36f, 0.26f}, Texture::Planks, 9);
    p.roof(31, 14, 15, 35, 7, 22, {0.36f, 0.30f, 0.32f}, false, 10);
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < 4; ++i)
            p.window(2 + i * 8, 56 + row * 13, 4, 6, {0.80f, 0.70f, 0.60f}, {1.0f, 0.76f, 0.42f},
                     hash01(row * 7u + i) > 0.35f ? 1.0f : 0.0f);
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 3; ++i)
            p.window(107 + i * 7, 64 + row * 13, 4, 6, {0.80f, 0.70f, 0.60f}, {1.0f, 0.80f, 0.50f}, (row + i) % 3 ? 1.0f : 0.0f);
    for (int row = 0; row < 3; ++row) {  // fire escape
        p.box(1, 63 + row * 13, 15, 63 + row * 13, {0.20f, 0.19f, 0.22f});
        for (int j = 0; j < 12; ++j) p.dot(3 + j, 64 + row * 13 + j, {0.22f, 0.21f, 0.24f});
        for (int i = 1; i < 16; i += 2) p.dot(i, 62 + row * 13, {0.24f, 0.23f, 0.26f});
    }
    for (int yy = 68; yy < 106; ++yy)  // the mural
        for (int xx = 37; xx < 73; ++xx) {
            const float mx = xx - 55.0f, my = yy - 106.0f, r = std::hypot(mx, my), a = std::atan2(-my, mx);
            Rgb paint = static_cast<int>(a / kPi * 11.0f) % 2 ? Rgb{1.0f, 0.86f, 0.40f} : Rgb{0.94f, 0.42f, 0.26f};
            if (r < 13)
                paint = {0.98f, 0.86f, 0.52f};
            else if (r < 15)
                paint = {0.16f, 0.52f, 0.62f};
            else if (r > 32)
                paint = {0.16f, 0.52f, 0.62f};
            p.dot(xx, yy, scale(paint, 0.72f + 0.34f * Painter::texture(Texture::Brick, xx, yy, 6)));
        }
    // A garden wall closes the gap between the houses.
    p.wall(76, 88, 103, 109, {0.56f, 0.50f, 0.48f}, Texture::Stone, 13);
    p.box(76, 87, 103, 87, p.snowy({0.72f, 0.66f, 0.62f}, 1.0f));
    // Street trees between houses and fence.
    p.depth = 0.12f;
    p.tree(84, 109, 40, 3);
    p.tree(97, 109, 31, 8);
    p.foliage(30, 106, 7, 4, p.leaves({0.24f, 0.40f, 0.18f}), 12, 1.0f - 0.8f * L.winter);
    // Chain-link fence, its posts and the floodlight poles.
    p.depth = 0.05f;
    const int fenceTop = static_cast<int>(c.floor - 30 * k);
    for (int yy = fenceTop; yy < static_cast<int>(c.floor); ++yy)
        for (int xx = 0; xx < w; ++xx)
            if ((xx + yy) % 4 == 0 || (xx - yy + 1000) % 4 == 0)
                p.dot(xx, yy, {0.80f, 0.82f, 0.88f}, 0.15f);
    p.box(0, fenceTop, 127, fenceTop, {0.62f, 0.62f, 0.68f});
    for (int xx = 11; xx < 128; xx += 26) {
        p.box(xx, fenceTop, xx, static_cast<int>(c.floor), {0.50f, 0.50f, 0.56f});
        p.box(xx + 1, fenceTop, xx + 1, static_cast<int>(c.floor), {0.24f, 0.24f, 0.28f});
    }
    for (int lx : {static_cast<int>(W * 0.05f), static_cast<int>(W * 0.55f)}) {
        p.box(lx, 15, lx, static_cast<int>(c.floor), {0.44f, 0.44f, 0.50f});
        p.box(lx + 1, 15, lx + 1, static_cast<int>(c.floor), {0.22f, 0.22f, 0.27f});
    }
    p.shine(20, 82, 34, 34, {1.0f, 0.70f, 0.40f}, 0.45f * dusk);
    p.shine(112, 80, 26, 30, {1.0f, 0.70f, 0.40f}, 0.40f * dusk);
    // The court: painted asphalt with worn paint, lines and a few cracks.
    p.depth = 0.0f;
    for (int yy = static_cast<int>(c.floor); yy < h; ++yy)
        for (int xx = 0; xx < w; ++xx) {
            const float d = (yy - c.floor) / (H - c.floor);
            const float toLeft = 84.0f - 14.0f * d;  // the key widens towards us
            Rgb col = xx > toLeft ? Rgb{0.80f, 0.36f, 0.26f} : Rgb{0.24f, 0.46f, 0.52f};
            const float worn = soft_noise(xx * 0.10f, yy * 0.40f, 21);
            col = mix(col, {0.36f, 0.36f, 0.40f}, smoothstep(0.55f, 0.85f, worn) * 0.8f);
            if (std::fabs(xx - toLeft) < 0.9f || yy == static_cast<int>(c.floor) || (xx > 8 - 6 * d && xx < 10 - 6 * d))
                col = mix({0.95f, 0.94f, 0.90f}, col, worn * 0.5f);
            col = scale(mix(col, scale(col, 0.55f), L.wetness), (1.02f - 0.30f * d) * (0.88f + 0.20f * grain(xx, yy, 22)));
            if (std::fabs(xx - 46 - 3 * std::sin(yy * 0.9f) - yy * 0.4f) < 0.6f)
                col = scale(col, 0.6f);
            p.dot(xx, yy, p.snowy(col, 0.2f));
        }
    // Snow: banks shovelled against the fence and on the top rail.
    if (L.snow_cover > 0.05f) {
        // Snow stays bright under city light and dusk alike.
        const Rgb snowC = mix(lit({0.95f, 0.97f, 1.0f}), {0.86f, 0.89f, 0.97f}, 0.4f), snowShade = mix(lit({0.74f, 0.80f, 0.94f}), {0.62f, 0.66f, 0.80f}, 0.4f);
        for (int xx = 0; xx < w; ++xx) {
            // Banks against the fence, behind the court edge: the player's
            // feet stay on the swept court line.
            const float bank = (3.0f + 2.5f * (0.5f + 0.5f * std::sin(xx / k * 0.09f)) + 1.2f * std::sin(xx / k * 0.31f)) * k * L.snow_cover;
            for (int yy = static_cast<int>(c.floor - 1.5f * k - bank); yy < static_cast<int>(c.floor - 1.5f * k); ++yy)
                bg.blend(xx, yy, yy < c.floor - bank * 0.5f ? snowC : snowShade, 0.95f);
        }
        bg.capsule(0, fenceTop - 0.8f * k, 0.5f * k, W, fenceTop - 0.8f * k, 0.5f * k, snowShade, 0.55f * L.snow_cover);
        for (float lx : {W * 0.05f, W * 0.55f})
            bg.ellipse(lx, H * 0.12f - 1.2f * k, 1.8f * k, 0.8f * k, 0, snowC, L.snow_cover);
    }
    // Wet asphalt mirrors the lit windows and the floodlights.
    if (L.wetness > 0.05f)
        for (int yy = static_cast<int>(c.floor) + 1; yy < h; ++yy)
            for (int xx = 0; xx < w; ++xx) {
                const int my = static_cast<int>(2 * c.floor - yy);
                if (my < 0)
                    continue;
                const float* src = bg.at(xx, my);
                bg.blend(xx, yy, {src[0], src[1], src[2]}, 0.35f * L.wetness * (1.0f - (yy - c.floor) / (H - c.floor)));
            }
    // Hoop: a padded pole, a braced arm and the backboard, seen almost edge-on.
    const float poleX = W * 0.93f;
    const Rgb steel = p.lit({0.40f, 0.42f, 0.50f}), bright = p.lit({0.72f, 0.74f, 0.80f});
    bg.capsule(poleX, c.floor + 1, 1.3f, poleX, c.rimY - 12, 1.1f, steel);
    bg.capsule(poleX + p.side * 0.8f, c.floor, 0.35f, poleX + p.side * 0.8f, c.rimY - 12, 0.3f, bright);
    bg.capsule(poleX, c.floor - 1, 2.3f, poleX, c.floor - 22, 2.3f, p.lit({0.86f, 0.52f, 0.16f}));
    bg.capsule(poleX, c.rimY - 11, 0.8f, c.boardX, c.rimY - 9, 0.8f, steel);
    bg.capsule(poleX, c.rimY - 2, 0.6f, c.boardX, c.rimY - 7, 0.6f, steel);
    p.box(static_cast<int>(c.boardX) - 1, static_cast<int>(c.rimY) - 16, static_cast<int>(c.boardX) + 1, static_cast<int>(c.rimY) + 3,
          {0.94f, 0.95f, 0.98f});
    p.box(static_cast<int>(c.boardX) - 1, static_cast<int>(c.rimY) - 9, static_cast<int>(c.boardX) - 1, static_cast<int>(c.rimY) - 3,
          {0.90f, 0.36f, 0.20f});
    p.box(static_cast<int>(c.boardX) + 1, static_cast<int>(c.rimY) - 16, static_cast<int>(c.boardX) + 1, static_cast<int>(c.rimY) + 3,
          {0.52f, 0.54f, 0.60f});
    if (L.snow_cover > 0.05f)
        bg.ellipse(c.boardX, c.rimY - 16.8f, 2.0f, 0.9f, 0, lit({0.95f, 0.96f, 1.0f}), L.snow_cover);
    background_ = std::move(bg.px);
}

void BasketballScene::initialize(int width, int height)
{
    AudioHobbyScene::initialize(width, height);
    use_art_canvas();
    background_.clear();
    px_ = pTarget_ = cv_.w * 0.32f;
    state_ = State::Dribble;
    stateT_ = 0.0f;
    bouncesLeft_ = 5;
    swish_ = rattle_ = 0.0f;
    onFire_ = false;
}

void BasketballScene::release(float handX, float handY)
{
    const Court c = Court::of(static_cast<float>(cv_.w), static_cast<float>(cv_.h));
    make_ = onFire_ || rnd() < 0.75f;
    const float tx = make_ ? (c.rimX0 + c.rimX1) * 0.5f : c.rimX0 + 0.6f * c.k;
    const float ty = make_ ? c.rimY - 0.5f * c.k : c.rimY - c.r * 0.5f;
    bx_ = handX;
    by_ = handY - c.r;
    const float dist = std::fabs(tx - bx_);
    flightDur_ = 0.85f + dist / (cv_.w * 1.6f);
    bvx_ = (tx - bx_) / flightDur_;
    bvy_ = (ty - by_ - 0.5f * c.gravity * flightDur_ * flightDur_) / flightDur_;
    flightT_ = 0.0f;
    shotX0_ = bx_;
    shotY0_ = by_;
    shotVx0_ = bvx_;
    shotVy0_ = bvy_;
    for (auto& p : trail_) p = {bx_, by_};
}

bool BasketballScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt, rdt;
    begin_audio_frame(dt, rdt);
    const float W = static_cast<float>(cv_.w), H = static_cast<float>(cv_.h);
    const Court c = Court::of(W, H);
    const float k = c.k, s = c.s;
    const float am = std::min(1.0f, audio_.amount);
    const auto& L = env();
    if (environment_changed(backgroundKey_) || background_.empty())
        build_background();
    cv_.px = background_;
    Environment::paint_clouds(surface(), L, t_, H * 0.04f, H * 0.30f, 0.0f, 13);
    if (audio_.dropHit)
        onFire_ = true;

    // Fog hangs over the city and the fence; the player in front stays clear.
    Environment::paint_fog(surface(), L, t_, c.floor - 70.0f * k, c.floor + 2.0f * k);

    // Floodlights come on at dusk (and in gloomy weather) and pump with the bass.
    const float on = L.lamp();
    const float lamp = (0.55f + 0.35f * audio_.bass * am + 0.5f * audio_.drop * am) * on;
    for (float lx : {W * 0.05f, W * 0.55f}) {
        cv_.glow(lx, H * 0.12f, 26 * k, {1.0f, 0.90f, 0.70f}, 0.20f * lamp);
        cv_.ellipse(lx, H * 0.12f, 2.2f * k, 1.2f * k, 0, mix(lit({0.55f, 0.55f, 0.55f}), mix({0.9f, 0.85f, 0.7f}, {1, 1, 1}, lamp - 0.5f), on));
        // Rain and snow sparkle in the beams.
        if (L.rain + L.snow > 0.05f && on > 0.1f)
            cv_.glow(lx + 4 * k, H * 0.30f, 22 * k, {0.75f, 0.78f, 0.85f}, 0.06f * on * (L.rain + L.snow));
    }
    // A soft cone from each lamp down to the court, and the pool it lights.
    for (float lx : {W * 0.05f, W * 0.55f}) {
        for (int i = 1; i <= 8; ++i) {
            const float u = i / 8.0f;
            const float y = H * 0.12f + (c.floor - H * 0.12f) * u;
            cv_.glow(lx + 9.0f * k * u, y, (3.0f + 11.0f * u) * k, {1.0f, 0.92f, 0.75f}, 0.035f * lamp);
        }
        cv_.ellipse(lx + 12 * k, c.floor + 5 * k, 32 * k, 6 * k, 0, {0.62f, 0.58f, 0.52f}, 0.20f * lamp * (1.0f + L.wetness));
    }

    // Dribble tempo: one floor contact per beat while music plays.
    float period = 0.55f;
    if (audio_.bpm > 0.0f)
        period = 60.0f / fold_bpm(audio_.bpm, 85.0f, 170.0f);
    const float catchOffset = 4.5f * s;

    stateT_ += dt;
    Pose pose;
    Look look;
    look.shirt = {0.95f, 0.95f, 0.98f};
    look.pants = {0.20f, 0.30f, 0.75f};
    look.shoes = {0.95f, 0.30f, 0.20f};
    look.skin = {0.45f, 0.29f, 0.20f};
    look.hair = {0.08f, 0.05f, 0.04f};
    if (L.winter > 0.5f || L.snow_cover > 0.5f)
        look.shirt = {0.88f, 0.26f, 0.16f};  // a red puffer jacket in the cold, bright against the city
    light_look(look);
    // The floodlights still light the player at night.
    if (lamp > 0.0f) {
        auto boost = [&](Rgb& col, Rgb base) { col = mix(col, scale(base, 0.75f), 0.55f * on); };
        boost(look.shirt, L.winter > 0.5f || L.snow_cover > 0.5f ? Rgb{0.88f, 0.26f, 0.16f} : Rgb{0.95f, 0.95f, 0.98f});
        boost(look.pants, {0.20f, 0.30f, 0.75f});
        boost(look.skin, {0.45f, 0.29f, 0.20f});
        boost(look.shoes, {0.95f, 0.30f, 0.20f});
    }
    float lift = 0.0f;
    float handAboveHead = 0.0f;

    Pose crouch;
    crouch.lean = 0.22f;
    crouch.thigh[0] = 0.55f;
    crouch.thigh[1] = 0.35f;
    crouch.shin[0] = -0.35f;
    crouch.shin[1] = -0.45f;
    crouch.upperArm[0] = 0.9f;
    crouch.foreArm[0] = 1.6f;  // guard arm out front
    Pose shoot;
    shoot.lean = 0.02f;
    shoot.thigh[0] = 0.15f;
    shoot.thigh[1] = 0.05f;
    shoot.shin[0] = -0.1f;
    shoot.shin[1] = -0.05f;
    shoot.upperArm[0] = 2.5f;
    shoot.foreArm[0] = 2.9f;
    shoot.upperArm[1] = 2.75f;
    shoot.foreArm[1] = 3.05f;

    float dribbleU = 0.0f;
    switch (state_) {
    case State::Dribble: {
        const float before = dribble_;
        dribble_ += dt / period;
        if (audio_.bpm > 0.0f && am > 0.2f) {
            // Ease the floor contact (u = 0.5) onto the beat.
            const float target = fract(audio_.beatPhase + 0.5f);
            const float err = std::remainder(target - fract(dribble_), 1.0f);
            dribble_ += err * std::min(1.0f, rdt * 4.0f) * am;
        }
        if (std::floor(dribble_) > std::floor(before))
            --bouncesLeft_;
        dribbleU = fract(dribble_);
        pose = crouch;
        const float d = 1.0f - std::fabs(1.0f - 2.0f * dribbleU);
        pose.upperArm[1] = 0.55f;
        pose.foreArm[1] = 0.35f + 0.45f * (1.0f - d);
        if (bouncesLeft_ <= 0 && dribbleU < 0.08f) {
            state_ = State::Gather;
            stateT_ = 0.0f;
        }
        break;
    }
    case State::Gather: {
        const float g = std::min(1.0f, stateT_ / 0.55f);
        pose = blend(crouch, shoot, smoothstep(0.0f, 0.7f, g));
        // Dip, then jump.
        if (g < 0.3f) {
            pose.thigh[0] += 0.4f * g / 0.3f;
            pose.thigh[1] += 0.4f * g / 0.3f;
            pose.shin[0] -= 0.4f * g / 0.3f;
            pose.shin[1] -= 0.4f * g / 0.3f;
        }
        lift = g > 0.35f ? 5.5f * std::sin((g - 0.35f) / 0.65f * kPi * 0.5f) : 0.0f;
        handAboveHead = g;
        break;
    }
    case State::Flight:
    case State::Loose: {
        // Land after the release, then walk to a new spot.
        const float land = std::min(1.0f, stateT_ / 0.35f);
        if (state_ == State::Flight && land < 1.0f) {
            pose = shoot;
            pose.foreArm[1] = 3.45f;  // follow-through
            lift = 5.5f * (1.0f - land * land);
        }
        else {
            const float dx = pTarget_ - px_;
            if (std::fabs(dx) > 0.5f * k) {
                facing_ = dx > 0 ? 1.0f : -1.0f;
                const float step = std::min(std::fabs(dx), dt * 22.0f * k);
                px_ += facing_ * step;
                walk_ += step / (13.0f * s);
                pose = walk_pose(fract(walk_), 0.42f, 0.08f);
            }
            else {
                facing_ = 1.0f;
                pose = crouch;
                pose.upperArm[1] = 0.9f;
                pose.foreArm[1] = 1.3f;  // hands ready
            }
        }
        break;
    }
    }

    // Draw the player first so the ball passes in front.
    const float groundX = px_;
    const FigureOut fig = figure(cv_, groundX, c.floor + 0.5f * k, s, facing_, pose, look, lift);
    const Point hand = fig.hand[1];

    // Ball.
    float ballX = bx_, ballY = by_;
    Rgb ballCol = {0.92f, 0.45f, 0.14f};
    if (state_ == State::Dribble) {
        const float d = 1.0f - std::fabs(1.0f - 2.0f * dribbleU);
        ballX = hand.x + 0.4f * k;
        ballY = hand.y + c.r + (c.floor - c.r - (hand.y + c.r)) * std::pow(d, 0.85f);
        spin_ += rdt * 3.0f;
    }
    else if (state_ == State::Gather) {
        ballX = hand.x + 0.4f * k;
        ballY = hand.y - c.r * (0.4f + 0.6f * handAboveHead);
        if (stateT_ >= 0.55f) {
            release(hand.x, hand.y);
            state_ = State::Flight;
            stateT_ = 0.0f;
            pTarget_ = W * (0.16f + rnd() * 0.30f);
            ballX = bx_;
            ballY = by_;
        }
    }
    else {
        if (state_ == State::Flight) {
            // Evaluate the arc analytically so the ball reaches exactly the
            // rim point release() aimed at, whatever the frame rate or speed.
            flightT_ = std::min(flightT_ + dt, flightDur_);
            bx_ = shotX0_ + shotVx0_ * flightT_;
            by_ = shotY0_ + shotVy0_ * flightT_ + 0.5f * c.gravity * flightT_ * flightT_;
            bvx_ = shotVx0_;
            bvy_ = shotVy0_ + c.gravity * flightT_;
        }
        else {
            bvy_ += c.gravity * dt;
            bx_ += bvx_ * dt;
            by_ += bvy_ * dt;
        }
        spin_ += (bvx_ >= 0 ? 1.0f : -1.0f) * rdt * 7.0f;
        if (state_ == State::Flight) {
            if (flightT_ >= flightDur_) {
                if (make_) {
                    bvx_ *= 0.08f;
                    bvy_ = std::max(bvy_ * 0.5f, 20.0f * k);
                    swish_ = 1.0f;
                }
                else {
                    bvx_ = -std::fabs(bvx_) * 0.45f - 8.0f * k;
                    bvy_ = -std::fabs(bvy_) * 0.40f;
                    rattle_ = 1.0f;
                }
                state_ = State::Loose;
                onFire_ = false;
            }
        }
        if (state_ == State::Loose) {
            const float catchX = pTarget_ + catchOffset;
            if (by_ + c.r >= c.floor) {
                by_ = c.floor - c.r;
                bvy_ = -std::fabs(bvy_) * 0.62f;
                if (std::fabs(bvy_) < 14.0f * k)
                    bvy_ = -32.0f * k;  // keep it bouncing toward the player
                bvx_ = std::clamp((catchX - bx_) / 0.9f, -60.0f * k, 60.0f * k);
            }
            const bool arrived = std::fabs(px_ - pTarget_) < 1.0f * k;
            if ((arrived && std::fabs(bx_ - (px_ + catchOffset)) < 3.0f * k && by_ > c.floor - 14 * k && bvy_ < 0) || stateT_ > 6.0f) {
                state_ = State::Dribble;
                facing_ = 1.0f;
                px_ = pTarget_;
                dribble_ = std::floor(dribble_) + 0.25f;
                bouncesLeft_ = audio_.bpm > 0.0f && am > 0.3f ? 8 : 4 + static_cast<int>(rnd() * 4);
                stateT_ = 0.0f;
            }
        }
        ballX = bx_;
        ballY = by_;
    }
    if (onFire_) {
        trail_[static_cast<size_t>(trailHead_)] = {ballX, ballY};
        trailHead_ = (trailHead_ + 1) % static_cast<int>(trail_.size());
        for (size_t i = 0; i < trail_.size(); ++i) {
            const float age = static_cast<float>((static_cast<size_t>(trailHead_) + trail_.size() - i - 1) % trail_.size()) / trail_.size();
            cv_.glow(trail_[i].x, trail_[i].y, c.r * (2.2f - age), {1.0f, 0.45f + 0.3f * age, 0.1f}, 0.35f * (1.0f - age));
        }
        ballCol = {1.0f, 0.55f, 0.18f};
    }
    // Shadow, then the ball.
    const float height = std::max(0.0f, c.floor - ballY);
    cv_.ellipse(ballX, c.floor + 1.0f * k, c.r * (1.2f - std::min(0.6f, height / H)), 0.7f * k, 0, {0.05f, 0.05f, 0.08f}, 0.5f);

    // Rim and net; the ball goes through between the back and front strands.
    swish_ = std::max(0.0f, swish_ - rdt * 1.6f);
    rattle_ = std::max(0.0f, rattle_ - rdt * 3.0f);
    const float shake = rattle_ * std::sin(t_ * 60.0f) * 0.6f * k;
    const float netLen = 9.0f * k * (1.0f + 0.35f * swish_);
    const float sway = std::sin(t_ * 1.7f) * 0.4f * k + std::sin(t_ * 9.0f) * swish_ * 1.2f * k;
    auto strand = [&](float u, float a) {
        const float top = c.rimX0 + (c.rimX1 - c.rimX0) * u;
        const float bottom = c.rimX0 + (c.rimX1 - c.rimX0) * (0.25f + 0.5f * u) + sway;
        cv_.capsule(top, c.rimY + shake, 0.25f, bottom, c.rimY + netLen, 0.25f, {0.95f, 0.95f, 0.95f}, a);
    };
    for (float u : {0.15f, 0.5f, 0.85f}) strand(u, 0.45f);
    draw_ball(cv_, ballX, ballY, c.r, spin_, ballCol);
    for (float u : {0.0f, 0.33f, 0.67f, 1.0f}) strand(u, 0.85f);
    for (int i = 1; i <= 2; ++i) {
        const float y = c.rimY + netLen * i / 3.0f;
        const float n = 1.0f - 0.25f * i;
        const float cx = (c.rimX0 + c.rimX1) * 0.5f + sway * i / 3.0f;
        const float hw = (c.rimX1 - c.rimX0) * 0.5f * n;
        cv_.capsule(cx - hw, y, 0.2f, cx + hw, y, 0.2f, {0.9f, 0.9f, 0.9f}, 0.6f);
    }
    cv_.capsule(c.rimX0, c.rimY + shake, 0.55f * k, c.rimX1, c.rimY + shake, 0.55f * k, {0.95f, 0.38f, 0.10f});
    if (swish_ > 0.0f)
        cv_.glow((c.rimX0 + c.rimX1) * 0.5f, c.rimY + 3 * k, 12 * k, {1.0f, 0.75f, 0.35f}, 0.25f * swish_ * (0.4f + am));

    paint_weather(rdt, c.floor - 22 * k, [&](float) { return c.floor + 1.0f; });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor BasketballScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.family = "sports";
    d.tags = {"sports", "basketball", "streetball", "dusk", "city", "audio-reactive"};
    d.intensity = 0.45f;
    d.motion = 0.6f;
    d.music_affinity = 0.5f;
    d.performance_cost = 0.3f;
    environment_->add_variants(d);
    return d;
}
