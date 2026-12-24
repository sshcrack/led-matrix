#include "RainScene.h"

#include <algorithm>
#include <array>
#include <cmath>

using namespace AudioKit;

namespace AmbientScenes {
namespace {
constexpr float MAX_STEP = 0.1f;
constexpr float FALL_SPEED = 95.0f;  // design px/s for a near drop at speed 1
constexpr float RIPPLE_LIFE = 0.9f;
constexpr float DROPLET_LIFE = 0.35f;
constexpr float GRAVITY = 160.0f;
constexpr float WALK_SPEED = 6.5f;  // design px/s
constexpr float STRIDE = 12.0f;     // design px per pair of steps; feet on the ground stay put
constexpr float CAR_SPEED = 30.0f;
constexpr int WALKER_FOOT = 103, CAR_FOOT = 120;  // design rows
constexpr int MistW = 256, MistH = 64;
constexpr float FOG_RETURN = 9.0f;  // seconds until a wiped track has fogged over again

constexpr std::array<RGB, 3> Umbrellas{{{226, 48, 46}, {250, 182, 48}, {46, 176, 176}}};

float fract(float v)
{
    return v - std::floor(v);
}
uint32_t key(int a, int b)
{
    return static_cast<uint32_t>(a) * 2654435761u ^ static_cast<uint32_t>(b) * 40503u;
}

/// Averages (or repeats) design pixels so the artwork fits any panel.
template <typename T>
std::vector<T> resample(const std::vector<T>& in, int w, int h)
{
    constexpr int S = RainStreet::Size;
    if (w == S && h == S)
        return in;
    std::vector<T> out(static_cast<size_t>(w * h));
    for (int y = 0; y < h; ++y) {
        const int y0 = y * S / h, y1 = std::max(y0 + 1, (y + 1) * S / h);
        for (int x = 0; x < w; ++x) {
            const int x0 = x * S / w, x1 = std::max(x0 + 1, (x + 1) * S / w);
            T sum{};
            for (int j = y0; j < y1; ++j)
                for (int i = x0; i < x1; ++i) sum = sum + in[static_cast<size_t>(j * S + i)];
            out[static_cast<size_t>(y * w + x)] = sum * (1.0f / static_cast<float>((y1 - y0) * (x1 - x0)));
        }
    }
    return out;
}
}  // namespace

RainScene::RainScene() = default;

void RainScene::register_properties()
{
    density_->label("Density").description("Number of raindrops in view. A dense rain turns into a cloudburst.").group("Rain");
    speed_->label("Fall speed").description("How fast the rain falls.").group("Rain").step(0.05);
    wind_->label("Wind").description("Slant of the rain; negative leans left.").group("Rain").step(0.05);
    fog_->label("Fog").description("Soft mist that drifts through the street.").group("Rain").step(0.05);
    splashes_->label("Splashes").description("Drops splash and ripple on the wet street.").group("Rain");
    glass_drops_->label("Drops on glass").description("Shows the street through a fogged window with running drops.").group("Rain");
    look_palette_->label("Look palette").group("Appearance");
    look_brightness_->label("Look brightness").group("Appearance").step(0.05);
    add_property(density_);
    add_property(speed_);
    add_property(wind_);
    add_property(fog_);
    add_property(splashes_);
    add_property(glass_drops_);
    add_property(look_palette_);
    add_property(look_brightness_);
}

float RainScene::ground_y(float z) const
{
    return (RainStreet::Ground + 1 + z * (RainStreet::Size - RainStreet::Ground - 3)) * sy_;
}

RGB RainScene::grade(const RGB& c) const
{
    const auto palette = look_palette_->get().get();
    if (palette == Ambiance::Palette::ORIGINAL)
        return c * look_brightness_->get();
    // Tint the street with the palette, but let its lights keep some of their own colour.
    const float luma = std::min(1.0f, (0.3f * c.r + 0.55f * c.g + 0.15f * c.b) / 255.0f);
    const auto p = Ambiance::sample(palette, 0.15f + luma, 1.0f);
    const RGB tinted = RGB{static_cast<float>(p.r), static_cast<float>(p.g), static_cast<float>(p.b)} * (0.15f + 1.22f * luma);
    const float warm = std::clamp((c.r - c.b) / 150.0f, 0.0f, 1.0f);
    return lerp(tinted, c, 0.15f + 0.75f * warm) * std::sqrt(look_brightness_->get());
}

RGB RainScene::rain_color(float z, float lit) const
{
    return grade(lerp(lerp(RGB{96, 118, 160}, RGB{196, 212, 236}, z), RGB{255, 214, 158}, lit));
}

float RainScene::light_at(float x, float y) const
{
    const int ix = static_cast<int>(x), iy = static_cast<int>(y);
    if (ix < 0 || iy < 0 || ix >= matrix_width || iy >= matrix_height)
        return 0.0f;
    return light_[static_cast<size_t>(iy * matrix_width + ix)];
}

void RainScene::dot(int x, int y, const RGB& c, float alpha)
{
    if (sx_ == 1.0f && sy_ == 1.0f) {
        buf_.mix(x, y, c, alpha);
        return;
    }
    const int x0 = static_cast<int>(std::floor(x * sx_)), y0 = static_cast<int>(std::floor(y * sy_));
    const int x1 = std::max(x0 + 1, static_cast<int>(std::floor((x + 1) * sx_)));
    const int y1 = std::max(y0 + 1, static_cast<int>(std::floor((y + 1) * sy_)));
    // Several design pixels share one pixel of a small panel.
    const float cover = std::min(1.0f, 0.5f + 0.5f * sx_ * sy_);
    for (int j = y0; j < y1; ++j)
        for (int i = x0; i < x1; ++i) buf_.mix(i, j, c, alpha * cover);
}

void RainScene::spawn(Drop& d, bool anywhere)
{
    d.z = rnd();
    d.z *= d.z;  // more distant drops than near ones
    // Wind carries drops sideways, so start them upwind to keep the panel covered.
    const float slant = wind_->get() * 0.35f * ground_y(d.z);
    d.x = rnd() * (matrix_width + std::abs(slant)) - std::max(0.0f, slant);
    d.y = anywhere ? rnd() * ground_y(d.z) : -rnd() * 30.0f * sy_;
}

void RainScene::build_backdrop()
{
    const auto picture = RainStreet::paint({fog_->get(), storm_});
    backdrop_ = resample(picture.scene, matrix_width, matrix_height);
    reflection_ = resample(picture.reflection, matrix_width, matrix_height);
    light_ = resample(picture.light, matrix_width, matrix_height);
    if (glass_drops_->get()) {
        for (size_t i = 0; i < backdrop_.size(); ++i) backdrop_[i] = backdrop_[i] + reflection_[i];
        build_pane(backdrop_);
    }
    for (auto& c : backdrop_) c = grade(c);
    for (auto& c : reflection_) c = grade(c);
}

void RainScene::build_pane(const std::vector<RGB>& street)
{
    // Out of focus: a disc blur over linear light, so lit windows melt into bright spots.
    const int w = matrix_width, h = matrix_height;
    const float radius = std::max(1.2f, 3.3f * std::min(sx_, sy_));
    const int reach = static_cast<int>(std::ceil(radius));
    std::vector<RGB> linear(street.size());
    for (size_t i = 0; i < street.size(); ++i)
        linear[i] = {street[i].r * street[i].r, street[i].g * street[i].g, street[i].b * street[i].b};
    blurred_.assign(street.size(), {});
    clear_.assign(street.size(), 0.0f);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            RGB sum;
            float total = 0;
            for (int j = -reach; j <= reach; ++j)
                for (int i = -reach; i <= reach; ++i) {
                    if (static_cast<float>(i * i + j * j) > radius * radius + 0.5f)
                        continue;
                    sum = sum + linear[static_cast<size_t>(std::clamp(y + j, 0, h - 1) * w + std::clamp(x + i, 0, w - 1))];
                    total += 1.0f;
                }
            sum = sum * (1.0f / total);
            RGB c = RGB{std::sqrt(sum.r), std::sqrt(sum.g), std::sqrt(sum.b)} * 0.95f + RGB{8, 13, 22};
            // Fine spray on the glass: a bright dot with a dark one above it.
            const float speck = hash(key(x, y)), under = hash(key(x, y + 1));
            if (speck < 0.016f)
                c = c * 1.35f + RGB{10, 14, 20};
            else if (under < 0.016f)
                c = c * 0.8f;
            blurred_[static_cast<size_t>(y * w + x)] = grade(c);
        }

    // The room is dark: an arched frame, with a thin edge of street light on the wood.
    frame_.clear();
    const auto outside = [](float x, float y) {
        constexpr float Arch = 64.0f, Side = 3.0f, Sill = 122.0f, Half = RainStreet::Size * 0.5f;
        const float across = (x - Half) / (Half - Side), up = std::max(0.0f, (Arch - y) / Arch);
        return y > Sill || across * across + up * up > 1.0f;
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float dx = (x + 0.5f) / sx_, dy = (y + 0.5f) / sy_;
            if (!outside(dx, dy))
                continue;
            const float in_x = dx < RainStreet::Size * 0.5f ? 1.6f : -1.6f;
            const bool rim = !outside(dx + in_x, dy) || !outside(dx, dy + 1.6f) || !outside(dx, dy - 1.6f);
            frame_.emplace_back(static_cast<size_t>(y * w + x), rim ? RGB{84, 54, 34} * look_brightness_->get() : RGB{});
        }
}

void RainScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    buf_.resize(width, height);
    sx_ = width / static_cast<float>(RainStreet::Size);
    sy_ = height / static_cast<float>(RainStreet::Size);
    storm_ = smoothstep(190.0f, 310.0f, static_cast<float>(density_->get()));
    time_ = 0;
    build_backdrop();

    drops_.assign(static_cast<size_t>(density_->get()), {});
    for (auto& d : drops_) spawn(d, true);
    droplets_.clear();
    droplets_.reserve(256);
    ripples_.clear();
    ripples_.reserve(128);
    // Somebody is already on the way when the scene opens.
    walker_ = {24.0f + 20.0f * rnd(), 1.0f, 0.0f, 0};
    car_ = {-24.0f, 1.0f, 2.5f, 0};

    mist_.assign(static_cast<size_t>(MistW * MistH), 0.0f);
    for (int y = 0; y < MistH; ++y)
        for (int x = 0; x < MistW; ++x) {
            const float u = Tau * x / MistW, v = Tau * y / MistH;
            const float n = std::sin(2 * u + 1.7f * std::sin(v)) + 0.7f * std::sin(5 * u + 2 * v + 1.3f * std::sin(2 * u + v)) +
                            0.5f * std::sin(9 * u - 3 * v + 1.1f * std::sin(3 * u - v));
            mist_[static_cast<size_t>(y * MistW + x)] = smoothstep(-1.4f, 1.8f, n);
        }

    beads_.clear();
    if (glass_drops_->get()) {
        beads_.assign(static_cast<size_t>(std::clamp(24 + density_->get() / 4, 30, 80)), {});
        for (auto& b : beads_) {
            respawn_bead(b);
            b.r = 0.8f + rnd() * (b.limit - 1.0f);
        }
        for (int i = 0; i < 120; ++i) move_beads(0.06f);  // tracks are already on the glass
    }
}

void RainScene::draw_ground()
{
    // Reflections waver row by row, more towards the viewer.
    const int w = matrix_width, h = matrix_height;
    const int top = static_cast<int>(RainStreet::Ground * sy_);
    for (int y = top; y < h; ++y) {
        const float row = y / sy_;
        const float closeness = (row - RainStreet::Ground) / (RainStreet::Size - RainStreet::Ground);
        const float wave = std::sin(row * 2.3f + time_ * 1.9f) + 0.8f * std::sin(row * 0.9f - time_ * 1.3f);
        const int shift = static_cast<int>(std::lround((0.35f + 1.5f * closeness) * wave * sx_));
        const float gain = 1.0f + 0.14f * std::sin(row * 1.3f - time_ * 1.6f);
        const RGB* src = &reflection_[static_cast<size_t>(y * w)];
        RGB* dst = &buf_.at(0, y);
        for (int x = 0; x < w; ++x) dst[x] = dst[x] + src[std::clamp(x + shift, 0, w - 1)] * gain;
    }
}

void RainScene::draw_running_water()
{
    // A cloudburst runs along the kerb and down the road in bright, broken threads.
    if (storm_ < 0.05f)
        return;
    const float flow = wind_->get() < 0 ? -1.0f : 1.0f;
    for (int y = RainStreet::Kerb; y < RainStreet::Size; y += y < RainStreet::Kerb + 3 ? 1 : 2) {
        const bool gutter = y < RainStreet::Kerb + 3;
        const float closeness = static_cast<float>(y - RainStreet::Kerb) / (RainStreet::Size - RainStreet::Kerb);
        const int threads = gutter ? 6 : 1;
        for (int n = 0; n < threads; ++n) {
            const float seed = hash(key(y, n + 7));
            const float speed = gutter ? 0.11f + 0.04f * seed : 0.03f + 0.04f * closeness + 0.02f * seed;
            const float at = fract(seed * 7.3f + time_ * speed * flow) * 164.0f - 18.0f;
            const int length = static_cast<int>(gutter ? 6 + 9 * seed : 5 + 13 * closeness * (0.4f + seed));
            const RGB color = rain_color(0.5f, 0.7f * light_at((at + length * 0.5f) * sx_, (RainStreet::Ground - 4) * sy_));
            for (int i = 0; i < length; ++i) {
                const float a = std::sin(Pi * (i + 0.5f) / length) * storm_ * (gutter ? 0.45f : 0.24f);
                const int x = static_cast<int>(at) + i;
                dot(x, y, color, a);
            }
        }
    }
}

void RainScene::advance(Passer& p, float speed, float margin, float min_wait, float extra_wait, float dt)
{
    if (p.wait > 0) {
        p.wait -= dt;
        return;
    }
    p.x += p.dir * speed * dt;
    if (p.x > -margin && p.x < RainStreet::Size + margin)
        return;
    p.dir = rnd() < 0.5f ? 1.0f : -1.0f;
    p.x = p.dir > 0 ? -margin + 1 : RainStreet::Size + margin - 1;
    p.look = (p.look + 1) % static_cast<int>(Umbrellas.size());
    p.wait = min_wait + extra_wait * rnd();
}

void RainScene::draw_walker()
{
    if (walker_.wait > 0)
        return;
    const int cx = static_cast<int>(std::floor(walker_.x));
    const int face = walker_.dir > 0 ? 1 : -1;
    const RGB cloth = Umbrellas[static_cast<size_t>(walker_.look)];
    const float step = fract(walker_.x * static_cast<float>(face) / STRIDE);
    // The body rises over the standing leg and sinks when both feet are down.
    const int bob = std::cos(2.0f * Tau * step) < -0.1f ? 1 : 0;
    // The side towards the street lamp is lit.
    const int lamp = walker_.x < RainStreet::LampX ? 1 : -1;

    if (glass_drops_->get()) {
        // Through the fogged pane only soft patches of colour are left.
        const auto patch = [&](float x, float y, float rx, float ry, const RGB& c, float strength) {
            for (int j = static_cast<int>(-ry * 1.6f); j <= static_cast<int>(ry * 1.6f); ++j)
                for (int i = static_cast<int>(-rx * 1.6f); i <= static_cast<int>(rx * 1.6f); ++i) {
                    const float d = (i * i) / (rx * rx) + (j * j) / (ry * ry);
                    dot(static_cast<int>(x) + i, static_cast<int>(y) + j, c, strength * smoothstep(2.2f, 0.4f, d));
                }
        };
        patch(static_cast<float>(cx), WALKER_FOOT + 9.0f, 6, 7, grade(cloth * 0.6f), 0.35f);
        patch(static_cast<float>(cx), WALKER_FOOT - 7.0f, 4, 9, grade({30, 34, 60}), 0.85f);
        patch(static_cast<float>(cx), WALKER_FOOT - 22.0f, 9, 5, grade(cloth), 0.9f);
        return;
    }

    // Mist softens the figure, more towards the feet, but leaves the umbrella its colour.
    const float fog = std::max(0.0f, fog_->get() - 0.2f);
    const auto haze = [&](const RGB& c, int y) {
        return fog > 0.0f ? lerp(c, {150, 146, 172}, fog * (0.10f + 0.40f * smoothstep(WALKER_FOOT - 20.0f, WALKER_FOOT + 4.0f, y))) : c;
    };
    // One pass paints the figure, the other its reflection on the road.
    const auto figure = [&](auto&& put) {
        const RGB coat{44, 50, 92}, boot{232, 176, 62}, skin{214, 156, 118}, hair{62, 38, 36};
        for (int leg = 0; leg < 2; ++leg) {
            // Half of the cycle a foot stands and drifts back under the body, then it swings forward.
            const float p = fract(step + 0.5f * static_cast<float>(leg));
            const float swing = std::max(0.0f, p * 2.0f - 1.0f);
            const float offset = p < 0.5f ? STRIDE * 0.25f - STRIDE * p : STRIDE * (-0.25f + 0.5f * smoothstep(0.0f, 1.0f, swing));
            const int lift = static_cast<int>(std::lround(2.0f * std::sin(Pi * swing)));
            const float tone = leg == 0 ? 0.55f : 1.0f;  // the leg on the other side is darker
            for (int j = 0; j <= 7; ++j) {
                const float down = 1.0f - static_cast<float>(j) / 7.0f;
                const float knee = lift * 0.8f * (1.0f - std::fabs(2.0f * down - 1.0f));
                const int x = cx + face * static_cast<int>(std::lround(offset * down + knee));
                const int y = WALKER_FOOT - j - (j < 4 ? lift : 0);
                const RGB c = (j < 3 ? boot : RGB{104, 104, 150}) * tone;
                put(x, y, c);
                put(x - face, y, c * 0.8f);
                if (j == 0)
                    put(x + face, y, c);
            }
        }
        for (int j = 7; j <= 14; ++j) {
            const int half = j < 9 ? 3 : 2;
            for (int i = -half; i <= half; ++i) put(cx + i, WALKER_FOOT - j - bob, i == lamp * half ? RGB{150, 108, 98} : coat);
        }
        for (int j = 15; j <= 18; ++j)
            for (int i = -1; i <= 1; ++i) put(cx + i, WALKER_FOOT - j - bob, i == -face || j == 18 ? hair : skin);
        for (int j = 10; j < 24; ++j) put(cx + face * 3, WALKER_FOOT - j - bob, {120, 104, 104});
        put(cx + face * 2, WALKER_FOOT - 11 - bob, skin);
        // The umbrella: a ribbed dome with a lit edge and a scalloped rim.
        static constexpr std::array<int, 7> Half{10, 10, 9, 8, 7, 5, 2};
        for (int j = 0; j < 7; ++j)
            for (int i = -Half[static_cast<size_t>(j)]; i <= Half[static_cast<size_t>(j)]; ++i) {
                if (j == 0 && (i + 10) % 5 == 2)
                    continue;
                const float across = static_cast<float>(i * lamp) / 10.0f;
                float shade = 0.80f + 0.22f * across + 0.035f * j;
                if (j < 6 && (i == Half[static_cast<size_t>(j)] / 2 || i == -Half[static_cast<size_t>(j)] / 2))
                    shade *= 0.72f;
                if (j == 0)
                    shade *= 0.62f;
                RGB c = cloth * shade;
                if (i * lamp >= Half[static_cast<size_t>(j)] - 1 && j > 0)
                    c = lerp(c, {255, 226, 186}, 0.55f);
                put(cx + face + i, WALKER_FOOT - 20 - j - bob, c);
            }
        put(cx + face, WALKER_FOOT - 27 - bob, cloth);
    };
    figure([&](int x, int y, const RGB& c) {
        const int down = WALKER_FOOT + 1 + (WALKER_FOOT - y) * 4 / 5;
        const int wave = static_cast<int>(std::lround(1.1f * std::sin(down * 1.7f + time_ * 2.2f)));
        dot(x + wave, down, grade(haze(c, down)), 0.36f);
    });
    figure([&](int x, int y, const RGB& c) { dot(x, y, grade(haze(c, y)), 1.0f); });
}

void RainScene::draw_car(float dt)
{
    if (storm_ < 0.5f)
        return;
    advance(car_, CAR_SPEED, 46.0f, 5.0f, 8.0f, dt);
    if (car_.wait > 0)
        return;
    const int cx = static_cast<int>(std::floor(car_.x));
    const int face = car_.dir > 0 ? 1 : -1;
    const auto X = [&](int i) { return cx + face * i; };

    // Headlights reach ahead through the rain and lie on the road.
    for (int i = 0; i < 34; ++i) {
        const float fade = (1.0f - i / 34.0f) * (1.0f - i / 34.0f);
        const int half = 1 + i / 5;
        for (int j = -half; j <= half + i / 6; ++j) {
            const int x = X(19 + i), y = CAR_FOOT - 7 + j;
            dot(x, y, grade({255, 230, 170}), 0.42f * fade * (1.0f - std::fabs(static_cast<float>(j)) / (half + i / 6 + 1.0f)));
        }
    }
    const auto body = [&](auto&& put) {
        const RGB paint{208, 156, 78}, low{146, 98, 58}, glass{66, 84, 122}, chrome{236, 224, 200}, dark{20, 20, 34};
        for (int j = 3; j <= 9; ++j)
            for (int i = -18 + (j > 7); i <= 18 - (j > 7) - (j == 9); ++i)
                put(X(i), CAR_FOOT - j, j == 9 ? lerp(paint, chrome, 0.45f) : j < 5 ? low : paint);
        for (int j = 10; j <= 16; ++j) {
            const int in = (j - 10) * 2 / 3;
            for (int i = -13 + in; i <= 9 - in; ++i) {
                const bool frame = j == 16 || i <= -12 + in || i >= 8 - in || i == -2;
                put(X(i), CAR_FOOT - j,
                    frame ? (j == 16 ? lerp(paint, chrome, 0.35f) : paint) : lerp(glass, {180, 150, 130}, j > 13 ? 0.45f : 0.1f));
            }
        }
        for (const int wheel : {-11, 11})
            for (int j = 0; j < 7; ++j)
                for (int i = -3; i <= 3; ++i) {
                    const int d = i * i + (j - 3) * (j - 3);
                    if (d <= 11)
                        put(X(wheel + i), CAR_FOOT - j, d <= 2 ? chrome * 0.7f : dark);
                }
        for (int j = 6; j <= 7; ++j) {
            put(X(18), CAR_FOOT - j, {255, 246, 212});
            put(X(17), CAR_FOOT - j, {255, 236, 180});
            put(X(-18), CAR_FOOT - j, {255, 50, 36});
        }
        for (int i = -18; i <= 18; ++i) put(X(i), CAR_FOOT - 5, chrome * 0.62f);
    };
    body([&](int x, int y, const RGB& c) {
        const int down = CAR_FOOT + 1 + (CAR_FOOT - y);
        dot(x + static_cast<int>(std::lround(std::sin(down * 1.9f + time_ * 3.0f))), down, grade(c), 0.32f);
    });
    body([&](int x, int y, const RGB& c) { dot(x, y, grade(c), 1.0f); });

    // Water thrown up behind the wheels.
    for (const int wheel : {-11, 11})
        for (int n = 0; n < 2; ++n)
            if (droplets_.size() < 240 && rnd() < dt * 26.0f)
                droplets_.push_back({(X(wheel) - face * 4.0f) * sx_, (CAR_FOOT - 1.0f) * sy_, -face * (14.0f + 30.0f * rnd()) * sx_,
                                     -(22.0f + 34.0f * rnd()) * sy_, DROPLET_LIFE, 0.9f});
}

void RainScene::draw_eaves()
{
    // Water drips off the awnings; in a cloudburst it falls as a curtain.
    const int step = storm_ > 0.5f ? 2 : 7;
    const float rate = storm_ > 0.5f ? 2.1f : 0.75f;
    for (const auto& e : RainStreet::Eaves)
        for (int x = e.x0 + 1; x <= e.x1; x += step) {
            const float seed = hash(key(x, e.y));
            const float t = fract(time_ * rate * (0.8f + 0.4f * seed) + seed);
            const float fall = t * t * (RainStreet::Ground - e.y);
            const int length = storm_ > 0.5f ? 3 : 2;
            for (int j = 0; j < length; ++j)
                if (fall - j >= 0)
                    dot(x, e.y + static_cast<int>(fall) - j, grade({214, 224, 240}), (0.62f - 0.18f * j) * std::min(1.0f, t * 5.0f));
        }
    if (storm_ < 0.5f)
        return;
    // Gutter pipes between the houses gush onto the pavement.
    for (const int x : {36, 100}) {
        for (int y = 64; y < RainStreet::Ground; ++y) {
            const float n = hash(key(y - static_cast<int>(time_ * 60.0f), x));
            dot(x, y, grade({186, 206, 236}), 0.35f + 0.45f * n);
        }
        for (int n = 0; n < 9; ++n) {
            const float t = fract(time_ * 1.9f + n * 0.37f);
            const float side = (hash(key(n, x)) - 0.5f) * 13.0f;
            dot(x + static_cast<int>(std::lround(side * t)), RainStreet::Ground - static_cast<int>(std::lround(14.0f * t * (1.0f - t))),
                grade({220, 230, 246}), 0.75f * (1.0f - t));
        }
    }
}

void RainScene::draw_mist()
{
    // Two sheets of mist drift past each other, thickest over the road.
    const float fog = fog_->get();
    if (fog < 0.25f)
        return;
    const int w = matrix_width, h = matrix_height;
    const RGB cool = grade({150, 148, 176}), warm = grade({255, 206, 156});
    // Mist is soft: one value per 2 × 2 pixels looks the same and costs a quarter.
    const int step = render_quality_scale() < 0.8f ? 3 : 2;
    const float near_drift = time_ * 4.2f, far_drift = time_ * -1.7f + 90.0f;
    const int a0 = static_cast<int>(std::floor(near_drift)), b0 = static_cast<int>(std::floor(far_drift));
    const float af = near_drift - a0, bf = far_drift - b0;
    for (int y = 0; y < h; y += step) {
        const float row = y / sy_;
        const float low = smoothstep(52.0f, 88.0f, row) * smoothstep(134.0f, 100.0f, row);
        const float high = smoothstep(46.0f, 0.0f, row);
        const float ka = fog * (0.62f * low + 0.10f), kb = fog * (0.40f * high + 0.30f * low + 0.08f);
        const float* a = &mist_[static_cast<size_t>((static_cast<int>(row * 0.55f) % MistH) * MistW)];
        const float* b = &mist_[static_cast<size_t>((static_cast<int>(row * 0.4f + 23.0f) % MistH) * MistW)];
        for (int x = 0; x < w; x += step) {
            const int i = static_cast<int>(x / sx_);
            const float na = a[(i - a0) & (MistW - 1)] + (a[(i - a0 - 1) & (MistW - 1)] - a[(i - a0) & (MistW - 1)]) * af;
            const float nb = b[(i - b0) & (MistW - 1)] + (b[(i - b0 - 1) & (MistW - 1)] - b[(i - b0) & (MistW - 1)]) * bf;
            const float amount = std::min(0.8f, ka * na + kb * nb);
            const RGB c = lerp(cool, warm, 0.75f * light_[static_cast<size_t>(y * w + x)]);
            const RGB veil = c * amount;
            const float keep = 1.0f - amount;
            for (int j = 0; j < step; ++j)
                for (int k = 0; k < step; ++k)
                    if (buf_.inside(x + k, y + j)) {
                        RGB& p = buf_.at(x + k, y + j);
                        p = p * keep + veil;
                    }
        }
    }
}

void RainScene::draw_rain(float dt)
{
    const size_t wanted = static_cast<size_t>(std::max(1.0f, density_->get() * (0.55f + 0.45f * render_quality_scale())));
    if (drops_.size() != wanted) {
        const size_t old = drops_.size();
        drops_.resize(wanted);
        for (size_t i = old; i < drops_.size(); ++i) spawn(drops_[i], true);
    }
    const bool pane = glass_drops_->get();
    const float speed = speed_->get();
    // Now and then a gust leans the rain further for a few seconds.
    const float swell = 0.5f + 0.5f * std::sin(time_ * 0.21f);
    const float slant = wind_->get() * 0.35f * (1.0f + 0.8f * swell * swell * swell * swell);
    // Streaks grow with speed, like a camera shutter would smear them.
    const float smear = std::max(0.85f, std::sqrt(speed)) * sy_;
    // Dense rain would sparkle all over the road; let only the nearest drops splash.
    const float splash_depth = 0.12f + 0.46f * storm_;
    const int most = 1;
    int splashes_this_frame = 0;
    const std::array<RGB, 2> cold{rain_color(0, 0), rain_color(1, 0)}, warm{rain_color(0, 1), rain_color(1, 1)};
    for (auto& d : drops_) {
        const float v = FALL_SPEED * sy_ * speed * (0.45f + 0.8f * d.z);
        d.y += v * dt;
        d.x += v * slant * dt;
        const float gy = ground_y(d.z);
        if (d.y >= gy) {
            if (!pane && splashes_->get() && d.z > splash_depth && splashes_this_frame++ < most && d.x >= 0 && d.x < matrix_width &&
                droplets_.size() < 240 && ripples_.size() < 120) {
                const int n = d.z > 0.6f ? 4 : 2;
                for (int i = 0; i < n; ++i) {
                    const float side = (i % 2 ? 1.0f : -1.0f) * (0.4f + rnd() * 0.6f);
                    // Droplets jump up more than sideways, so a splash reads as a small crown.
                    droplets_.push_back({d.x, gy - 0.5f, side * (8.0f + 14.0f * d.z) * sx_ + v * slant * 0.3f,
                                         -(26.0f + 34.0f * d.z) * (0.6f + rnd() * 0.5f) * sy_, DROPLET_LIFE, d.z});
                }
                ripples_.push_back({d.x, gy, 0.0f, d.z});
            }
            spawn(d, false);
            continue;
        }
        const float lit = light_at(d.x, d.y);
        const RGB color = lerp(lerp(cold[0], cold[1], d.z), lerp(warm[0], warm[1], d.z), lit);
        const float length = (2.5f + 4.0f * storm_ + 12.0f * d.z * d.z) * smear;
        if (pane) {
            // Out of focus behind the glass: short, wide and faint.
            const float gain = 0.05f + 0.07f * d.z + 0.10f * lit;
            for (int j = 0; j < static_cast<int>(length * 0.7f); ++j)
                for (int i = -1; i <= 1; ++i)
                    buf_.add(static_cast<int>(d.x) + i, static_cast<int>(d.y) - j, color * (i ? gain * 0.5f : gain));
            continue;
        }
        // Streak: bright head, tail fading upwards. Rain in the lamp light stands out.
        const float brightness = (0.16f + 0.16f * storm_ + 0.42f * d.z) * (1.0f + 0.9f * lit);
        const int samples = std::max(2, static_cast<int>(length * 1.2f));
        const float inv = 1.0f / static_cast<float>(samples - 1);
        for (int i = 0; i < samples; ++i) {
            const float t = static_cast<float>(i) * inv;
            const float y = d.y - t * length;
            if (y < 0)
                break;
            buf_.splat(d.x - t * length * slant - 0.5f, y - 0.5f, color * (brightness * (1.0f - t) * (1.0f - 0.4f * t)));
        }
    }
}

void RainScene::draw_splashes(float dt)
{
    const float near_ground = (RainStreet::Ground - 1) * sy_;
    for (auto& d : droplets_) {
        d.life -= dt;
        if (d.life <= 0)
            continue;
        d.vy += GRAVITY * sy_ * dt;
        d.x += d.vx * dt;
        d.y += d.vy * dt;
        // Fade in over the first frames so a splash spreads instead of flashing.
        const float a = d.life / DROPLET_LIFE * std::min(1.0f, (DROPLET_LIFE - d.life) / 0.08f);
        buf_.splat(d.x - 0.5f, d.y - 0.5f,
                   rain_color(d.z, light_at(d.x, near_ground)) * (a * (0.42f + 0.4f * d.z) * (1.0f - 0.4f * storm_)));
    }
    std::erase_if(droplets_, [](const Droplet& d) { return d.life <= 0; });

    // Ripples: flat rings that widen and fade.
    static const std::array<std::pair<float, float>, 24> Circle = [] {
        std::array<std::pair<float, float>, 24> c{};
        for (size_t i = 0; i < c.size(); ++i) c[i] = {std::cos(Tau * i / c.size()), std::sin(Tau * i / c.size())};
        return c;
    }();
    // A cloudburst leaves wide, slow rings instead of a sparkle of small ones.
    const float ripple_life = RIPPLE_LIFE * (1.0f + 0.8f * storm_);
    for (auto& r : ripples_) {
        r.age += dt;
        const float k = r.age / ripple_life;
        if (k >= 1.0f)
            continue;
        const float rx = (1.0f + k * (3.0f + 5.0f * r.z)) * sx_, ry = rx * (0.24f + 0.12f * r.z);
        const RGB c = rain_color(r.z, light_at(r.x, near_ground)) * ((1.0f - k) * (1.0f - k) * (0.10f + 0.16f * r.z));
        for (const auto& [ux, uy] : Circle) buf_.splat(r.x + ux * rx - 0.5f, r.y + uy * ry - 0.5f, c);
    }
    std::erase_if(ripples_, [ripple_life](const Ripple& r) { return r.age >= ripple_life; });
}

void RainScene::respawn_bead(Bead& b)
{
    b = {rnd() * RainStreet::Size, rnd() * (RainStreet::Size - 6.0f), 0.6f + 0.5f * rnd(), 2.5f + 2.0f * rnd(), Tau * rnd()};
    // Some drops are round, others hang long or lean where they met the glass.
    b.tall = 0.85f + 0.95f * rnd() * rnd() + 0.15f * rnd();
    b.lean = (rnd() - 0.5f) * 0.9f;
}

void RainScene::move_beads(float dt)
{
    for (auto& c : clear_) c = std::max(0.0f, c - dt / FOG_RETURN);
    const float rate = speed_->get() / 0.55f;
    for (auto& b : beads_) {
        if (!b.running) {
            // Rain and smaller drops feed it until its weight tears it loose.
            b.r += dt * rate * (0.085f + 0.05f * std::sin(b.sway));
            // Heavy drops creep before they let go.
            b.y += dt * rate * 1.6f * smoothstep(0.55f, 1.0f, b.r / b.limit);
            b.running = b.r > b.limit;
            continue;
        }
        // Drops run in fits and starts and never quite straight.
        b.sway += dt * 2.6f;
        const float pull = 0.35f + 0.65f * smoothstep(-0.6f, 0.7f, std::sin(b.sway * 1.3f));
        const float step = (6.0f + 7.0f * b.r) * pull * rate * dt;
        const float from = b.y;
        b.y += step;
        b.x += std::sin(b.sway * 0.8f + b.limit * 9.0f) * step * 0.16f;
        b.r -= step * 0.011f;
        const float half = std::max(0.6f, b.r * 0.62f) * sx_;
        for (int y = std::max(0, static_cast<int>(from * sy_)); y <= std::min(matrix_height - 1, static_cast<int>(b.y * sy_)); ++y)
            for (int x = static_cast<int>(std::floor(b.x * sx_ - half)); x <= static_cast<int>(std::floor(b.x * sx_ + half)); ++x)
                if (x >= 0 && x < matrix_width)
                    clear_[static_cast<size_t>(y * matrix_width + x)] = 1.0f;
        for (auto& o : beads_) {
            if (&o == &b || o.running)
                continue;
            const float dx = o.x - b.x, dy = o.y - b.y, touch = o.r + b.r * 0.9f;
            if (dx * dx + dy * dy > touch * touch)
                continue;
            b.r = std::min(5.0f, std::cbrt(b.r * b.r * b.r + o.r * o.r * o.r));
            respawn_bead(o);
            if (rnd() < 0.4f) {  // a crumb of water stays behind on the track
                o.x = b.x + rnd() - 0.5f;
                o.y = b.y - b.r * 2.6f - 3.0f * rnd();
            }
        }
        if (b.r < 1.5f) {
            b.running = false;
            b.limit = 2.5f + 2.0f * rnd();
        }
        if (b.y > RainStreet::Size + 6.0f)
            respawn_bead(b);
    }
}

void RainScene::draw_pane(float dt)
{
    move_beads(dt);
    const int w = matrix_width, h = matrix_height;
    const float k = std::min(sx_, sy_);
    const RGB glint = grade({236, 244, 255});
    for (const auto& b : beads_) {
        const float cx = b.x * sx_, cy = b.y * sy_;
        const float rx = std::max(0.7f, b.r * k), ry = rx * (b.running ? std::max(1.45f, b.tall) : b.tall);
        const float narrow = b.running ? 0.45f : 0.22f, lean = b.running ? b.lean * 0.3f : b.lean;
        const float side = rx * (1.0f + std::fabs(lean));
        for (int y = std::max(0, static_cast<int>(cy - ry - 1)); y <= std::min(h - 1, static_cast<int>(cy + ry + 1)); ++y)
            for (int x = std::max(0, static_cast<int>(cx - side - 1)); x <= std::min(w - 1, static_cast<int>(cx + side + 1)); ++x) {
                const float ey = (y + 0.5f - cy) / ry;
                const float ex = ((x + 0.5f - cx) / rx - lean * ey) / (1.0f - narrow * std::max(0.0f, -ey));  // narrower at the top
                const float d = len(ex, ey);
                const float cover = std::clamp((1.0f - d) * rx + 0.6f, 0.0f, 1.0f);
                if (cover <= 0)
                    continue;
                // A drop is a tiny wide-angle lens: the whole street, upside down.
                // It reads the blurred street, so the tiny picture stays smooth.
                const int ix = std::clamp(static_cast<int>(cx - ex * 16.0f * sx_), 0, w - 1);
                const int iy = std::clamp(static_cast<int>((64.0f - ey * 30.0f) * sy_), 0, h - 1);
                const RGB seen = blurred_[static_cast<size_t>(iy * w + ix)] * 1.35f;
                // Dark towards the top edge, bright where it gathers the sky at the bottom.
                const float shade = 0.95f - 0.60f * smoothstep(0.0f, 0.95f, -ey) + 0.35f * smoothstep(0.2f, 1.0f, ey);
                RGB c = seen * shade + glint * (0.03f + 0.30f * smoothstep(0.35f, 1.0f, ey));
                buf_.mix(x, y, c, cover);
            }
        if (b.r > 1.3f)
            buf_.mix(static_cast<int>(cx - rx * 0.35f), static_cast<int>(cy - ry * 0.4f), glint, 0.8f);
    }
}

bool RainScene::render(rgb_matrix::FrameCanvas* canvas)
{
    const float dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, MAX_STEP);
    time_ += dt;
    advance(walker_, WALK_SPEED, 12.0f, 3.0f, 6.0f, dt);

    if (glass_drops_->get()) {
        std::copy(blurred_.begin(), blurred_.end(), buf_.px.begin());
        draw_rain(dt);
        for (size_t i = 0; i < clear_.size(); ++i)
            if (clear_[i] > 0.0f)
                buf_.px[i] = lerp(buf_.px[i], backdrop_[i], 0.85f * std::min(1.0f, clear_[i] * 1.6f));
        draw_walker();
        draw_pane(dt);
        for (const auto& [i, c] : frame_) buf_.px[i] = c;
    }
    else {
        std::copy(backdrop_.begin(), backdrop_.end(), buf_.px.begin());
        draw_ground();
        draw_running_water();
        draw_mist();
        draw_walker();
        draw_eaves();
        draw_car(dt);
        draw_rain(dt);
        draw_splashes(dt);
    }

    buf_.blit(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor RainScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "rain";
    d.tags = {"ambient", "rain", "calm", "fits:rain", "fits:storm", "fits:cloudy", "flow"};
    d.intensity = 0.36f;
    d.motion = 0.62f;
    d.music_affinity = 0.18f;
    d.performance_cost = 0.30f;
    d.variants = {
        {"mist",
         "Misty evening",
         "Light rain and soft layers of fog between the houses",
         {{"density", 70}, {"speed", 0.7f}, {"wind", 0.08f}, {"fog", 0.85f}},
         {"calm", "flow"},
         0.24f,
         0.44f,
         0.10f,
         0.26f},
        {"downpour",
         "Downpour",
         "A cloudburst: splashes, streaming gutters and cars throwing up spray",
         {{"density", 330}, {"speed", 1.6f}, {"wind", 0.4f}, {"fog", 0.12f}},
         {"dense", "energetic"},
         0.62f,
         0.84f,
         0.24f,
         0.40f},
        {"window",
         "Rainy window",
         "The street seen through a fogged window, with drops that gather and run",
         {{"look_palette", "RAIN"}, {"look_brightness", 0.55f}, {"density", 90}, {"speed", 0.55f}, {"wind", 0.12f}, {"glass_drops", true}},
         {"calm", "rain", "blue"},
         0.22f,
         0.32f,
         0.0f,
         0.26f},
    };
    Scenes::set_off_by_default(d, {"downpour", "window"});
    return d;
}

std::unique_ptr<Scenes::Scene> RainSceneWrapper::create()
{
    return std::make_unique<RainScene>();
}

}  // namespace AmbientScenes
