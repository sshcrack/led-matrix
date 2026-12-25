#include "WatermelonPlasmaScene.h"

#include <algorithm>
#include <cmath>
#include <vector>

using AudioKit::RGB;

void Scenes::WatermelonPlasmaScene::register_properties()
{
    speed_->label("Speed").description("How fast the plasma flows.").group("Motion").step(0.05);
    look_palette_->label("Look palette").description("Original keeps the red, white and green of a watermelon.").group("Appearance");
    look_brightness_->label("Look brightness").group("Appearance").step(0.05);
    add_property(speed_);
    add_property(look_palette_);
    add_property(look_brightness_);
}

namespace {
constexpr int Cell = 4;        // lattice spacing of the smooth fields, pixels at 128 wide
constexpr int GrainSize = 64;  // side of the repeating grain tile

// The layers of a melon from the skin to the heart, 0..255.
struct Melon {
    RGB skin_dark, skin, skin_light, rind, blush, flesh, heart, seed, glint;
    float heart_from = 15.0f, heart_to = 40.0f, heart_depth = 0.75f;  // where the flesh turns into the heart
    float stripe_to = -0.25f;                                         // how wide the light stripes run
};

Melon melon_colors(Ambiance::Palette palette, float brightness)
{
    if (palette == Ambiance::Palette::ORIGINAL) {
        Melon m{{10, 58, 28},  {26, 104, 42}, {92, 168, 70}, {226, 238, 186}, {248, 138, 128},
                {222, 44, 58}, {176, 16, 44}, {24, 10, 12},  {150, 96, 74}};
        for (RGB* c : {&m.skin_dark, &m.skin, &m.skin_light, &m.rind, &m.blush, &m.flesh, &m.heart, &m.seed, &m.glint})
            *c = *c * (0.88f * brightness);
        return m;
    }
    // The palette looks keep the same melon, cut from one family of colours.
    // The skin between the stripes and the heart sink to black, so only
    // the rind and its glow stand out: these looks are for quiet evenings.
    const auto at = [&](float position, float level) {
        const auto c = Ambiance::sample(palette, position, brightness * level);
        return RGB{static_cast<float>(c.r), static_cast<float>(c.g), static_cast<float>(c.b)};
    };
    return {
        {},   {},   at(0.40f, 0.70f), at(1.0f, 1.0f), at(0.85f, 0.95f), at(0.60f, 0.90f), {}, at(1.0f, 0.55f), at(1.0f, 0.8f), 4.8f, 12.5f,
        1.0f, -0.6f};
}

// Repeating smooth noise, 0..1, built once: grain and stripes cost one lookup.
const std::vector<float>& grain_tile()
{
    static const std::vector<float> tile = [] {
        std::vector<float> t(GrainSize * GrainSize);
        const auto octave = [](int x, int y, int cell, uint32_t seed) {
            const int cells = GrainSize / cell, cx = x / cell, cy = y / cell;
            const auto corner = [&](int i, int j) {
                return AudioKit::hash(static_cast<uint32_t>(i % cells) * 73856093u ^ static_cast<uint32_t>(j % cells) * 19349663u ^ seed);
            };
            const float u = AudioKit::smoothstep(0, 1, (x % cell) / static_cast<float>(cell));
            const float v = AudioKit::smoothstep(0, 1, (y % cell) / static_cast<float>(cell));
            const float top = corner(cx, cy) + (corner(cx + 1, cy) - corner(cx, cy)) * u;
            const float low = corner(cx, cy + 1) + (corner(cx + 1, cy + 1) - corner(cx, cy + 1)) * u;
            return top + (low - top) * v;
        };
        for (int y = 0; y < GrainSize; ++y)
            for (int x = 0; x < GrainSize; ++x)
                t[static_cast<size_t>(y * GrainSize + x)] =
                    0.55f * octave(x, y, 8, 11u) + 0.30f * octave(x, y, 4, 23u) + 0.15f * octave(x, y, 1, 5u);
        return t;
    }();
    return tile;
}
float grain(float x, float y)
{
    const int ix = static_cast<int>(std::floor(x)) & (GrainSize - 1), iy = static_cast<int>(std::floor(y)) & (GrainSize - 1);
    return grain_tile()[static_cast<size_t>(iy * GrainSize + ix)];
}
}  // namespace

void Scenes::WatermelonPlasmaScene::initialize(int width, int height)
{
    Scene::initialize(width, height);
    buf_.resize(width, height);
    time_ = 0.0f;
    cols_ = width / Cell + 3;
    rows_ = height / Cell + 3;
    lattice_.assign(static_cast<size_t>(cols_ * rows_), {});
    grain_tile();
}

// The plasma, evaluated on a coarse lattice: it is smooth, so everything in
// between is interpolated. `side` is above zero inside the fruit.
void Scenes::WatermelonPlasmaScene::update_field()
{
    const float t = time_;
    const float unit = 128.0f / static_cast<float>(std::max(1, std::min(matrix_width, matrix_height)));
    const float ax = 46.0f * std::sin(t * 0.31f), ay = 40.0f * std::cos(t * 0.27f);
    const float bx = 52.0f * std::cos(t * 0.23f + 1.0f), by = 48.0f * std::sin(t * 0.37f);
    for (int j = 0; j < rows_; ++j)
        for (int i = 0; i < cols_; ++i) {
            const float x = ((i - 1) * Cell) * unit - 64.0f, y = ((j - 1) * Cell) * unit - 64.0f;
            const float swirl = std::sin(x * 0.030f + 0.9f * t) + std::sin(y * 0.034f - 0.7f * t);
            const float a = std::sin(AudioKit::len(x + ax, y + ay) * 0.068f - 0.8f * t);
            const float b = std::sin(AudioKit::len(x + bx, y + by) * 0.058f + 0.6f * t + swirl);
            auto& n = lattice_[static_cast<size_t>(j * cols_ + i)];
            n.side = a + b + 0.45f * swirl + 0.12f;
            n.stripe = 0.085f * (x * 0.8f + y * 0.6f) + 1.3f * std::sin(0.021f * (y - x) + 0.5f * t) + 0.5f * swirl + 0.4f * t;
        }
    // Dividing by the slope turns the field into a distance, so the rind keeps
    // its thickness however fast the fruit melts.
    for (int j = 1; j + 1 < rows_; ++j)
        for (int i = 1; i + 1 < cols_; ++i) {
            const auto at = [&](int di, int dj) { return lattice_[static_cast<size_t>((j + dj) * cols_ + i + di)].side; };
            auto& n = lattice_[static_cast<size_t>(j * cols_ + i)];
            n.gx = (at(1, 0) - at(-1, 0)) / (2.0f * Cell * unit);
            n.gy = (at(0, 1) - at(0, -1)) / (2.0f * Cell * unit);
        }
}

Scenes::WatermelonPlasmaScene::Node Scenes::WatermelonPlasmaScene::field(float px, float py) const
{
    const float fx = std::clamp(px / Cell + 1.0f, 1.0f, cols_ - 2.001f), fy = std::clamp(py / Cell + 1.0f, 1.0f, rows_ - 2.001f);
    const int i = static_cast<int>(fx), j = static_cast<int>(fy);
    const float u = fx - i, v = fy - j;
    const Node &a = lattice_[static_cast<size_t>(j * cols_ + i)], &b = lattice_[static_cast<size_t>(j * cols_ + i + 1)];
    const Node &c = lattice_[static_cast<size_t>((j + 1) * cols_ + i)], &d = lattice_[static_cast<size_t>((j + 1) * cols_ + i + 1)];
    const float wa = (1 - u) * (1 - v), wb = u * (1 - v), wc = (1 - u) * v, wd = u * v;
    return {a.side * wa + b.side * wb + c.side * wc + d.side * wd, a.stripe * wa + b.stripe * wb + c.stripe * wc + d.stripe * wd,
            a.gx * wa + b.gx * wb + c.gx * wc + d.gx * wd, a.gy * wa + b.gy * wb + c.gy * wc + d.gy * wd};
}

namespace {
// Distance into the fruit in design pixels, from the field and its slope.
float depth_of(float side, float gx, float gy)
{
    return side / std::sqrt(gx * gx + gy * gy + 0.0009f);
}
}  // namespace

bool Scenes::WatermelonPlasmaScene::render(rgb_matrix::FrameCanvas *canvas) {
    // Slow enough for the larger forms to linger on an ambient panel.
    time_ += std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f) * speed_->get() * 0.25f;
    const float t = time_;
    const float unit = 128.0f / static_cast<float>(std::max(1, std::min(matrix_width, matrix_height)));
    const Melon m = melon_colors(look_palette_->get().get(), look_brightness_->get());
    update_field();

    // The flesh drifts along with the plasma, seeds and grain together.
    const float drift_x = 26.0f * std::sin(t * 0.23f) + 9.0f * t, drift_y = 22.0f * std::cos(t * 0.19f);
    for (int y = 0; y < matrix_height; ++y)
        for (int x = 0; x < matrix_width; ++x) {
            const Node n = field(x + 0.5f, y + 0.5f);
            const float X = (x + 0.5f) * unit, Y = (y + 0.5f) * unit;
            const float fibre = grain(X + drift_x, Y + drift_y);
            const float d = depth_of(n.side, n.gx, n.gy);
            RGB c;
            if (d < 0.8f) {
                // The skin: dark, ragged bands over a lighter green, rounded
                // towards a lit side, with a thin dark edge along the cut.
                const float ragged = grain(X * 0.7f + drift_x, Y * 0.7f - drift_y) - 0.5f;
                const float band = std::sin(n.stripe * 3.0f + 3.4f * ragged);
                c = AudioKit::lerp(m.skin_light, m.skin, AudioKit::smoothstep(-0.95f, m.stripe_to, band));
                c = AudioKit::lerp(c, m.skin_dark, AudioKit::smoothstep(0.0f, 0.5f, band));
                const float light = 1.0f + std::clamp(-(n.gx + n.gy) * 5.0f, -0.28f, 0.34f);
                c = c * (light * (0.86f + 0.30f * fibre));
                c = AudioKit::lerp(c, m.skin_dark * 0.8f, 0.8f * AudioKit::smoothstep(-2.4f, -0.4f, d));
            }
            else {
                // Rind, then blush, then the grainy flesh around a deep heart.
                const float in = d + 2.2f * (fibre - 0.5f);
                c = AudioKit::lerp(m.skin_light, m.rind, AudioKit::smoothstep(0.8f, 2.4f, d));
                c = AudioKit::lerp(c, m.blush, AudioKit::smoothstep(3.4f, 5.4f, in));
                c = AudioKit::lerp(c, m.flesh, AudioKit::smoothstep(5.2f, 9.0f, in));
                c = AudioKit::lerp(c, m.heart, m.heart_depth * AudioKit::smoothstep(m.heart_from, m.heart_to, in));
                const float juicy = AudioKit::smoothstep(6.0f, 10.0f, d);
                c = c * (1.0f + juicy * (0.62f * (fibre - 0.5f)));
                if (fibre > 0.70f)  // sugary sparkle in the grain
                    c = AudioKit::lerp(c, m.blush, juicy * 1.6f * (fibre - 0.70f));
            }
            buf_.at(x, y) = c;
        }
    draw_seeds(m.seed, m.glint, m.heart, drift_x, drift_y);
    buf_.blit(canvas);

    wait_until_next_frame();
    return true;
}

// Teardrop seeds sit in the flesh at fixed spots of the drifting pattern and
// point at the heart. They grow in as the flesh opens around them.
void Scenes::WatermelonPlasmaScene::draw_seeds(const RGB& seed, const RGB& glint, const RGB& hollow, float drift_x, float drift_y)
{
    constexpr float Spacing = 13.0f;
    const float px = std::max(1, std::min(matrix_width, matrix_height)) / 128.0f;
    const float w = matrix_width / px, h = matrix_height / px;
    for (int j = static_cast<int>(std::floor(drift_y / Spacing)) - 1; j * Spacing < drift_y + h + Spacing; ++j)
        for (int i = static_cast<int>(std::floor(drift_x / Spacing)) - 1; i * Spacing < drift_x + w + Spacing; ++i) {
            const uint32_t id = static_cast<uint32_t>(i + 4096) * 73856093u ^ static_cast<uint32_t>(j + 4096) * 19349663u;
            if (AudioKit::hash(id) < 0.16f)
                continue;
            const float x = ((i + 0.5f * (j & 1)) + 0.20f + 0.6f * AudioKit::hash(id + 1u)) * Spacing - drift_x;
            const float y = (j + 0.20f + 0.6f * AudioKit::hash(id + 2u)) * Spacing - drift_y;
            if (x < -4 || y < -4 || x > w + 4 || y > h + 4)
                continue;
            const Node n = field(x * px, y * px);
            const float ripe = AudioKit::smoothstep(8.0f, 13.0f, depth_of(n.side, n.gx, n.gy));
            if (ripe <= 0.02f)
                continue;
            const float slope = AudioKit::len(n.gx, n.gy) + 0.004f;
            const float lean = 0.9f * (AudioKit::hash(id + 3u) - 0.5f);
            float dx = n.gx / slope + lean * 0.5f, dy = n.gy / slope + 0.35f;
            const float len = AudioKit::len(dx, dy) + 1e-3f;
            dx /= len;
            dy /= len;
            const float half = (2.5f + 0.7f * AudioKit::hash(id + 4u)) * (0.4f + 0.6f * ripe), wide = 0.62f * half;
            const int reach = static_cast<int>(std::ceil((half + 1.6f) * px));
            const int cx = static_cast<int>(x * px), cy = static_cast<int>(y * px);
            for (int yy = cy - reach; yy <= cy + reach; ++yy)
                for (int xx = cx - reach; xx <= cx + reach; ++xx) {
                    if (!buf_.inside(xx, yy))
                        continue;
                    const float ox = (xx + 0.5f) / px - x, oy = (yy + 0.5f) / px - y;
                    const float along = (ox * dx + oy * dy) / half, across = (oy * dx - ox * dy) / wide;
                    // Narrow towards the tip, round at the other end.
                    const float taper = 1.0f - 0.55f * std::clamp(along, -0.2f, 1.0f);
                    const float r = AudioKit::len(along, across / taper);
                    buf_.mix(xx, yy, hollow, 0.55f * ripe * std::clamp((1.75f - r) * 1.4f, 0.0f, 1.0f));
                    buf_.mix(xx, yy, seed, ripe * std::clamp((1.08f - r) * 3.0f, 0.0f, 1.0f));
                    if (r < 0.75f && ox + oy < -0.8f)
                        buf_.mix(xx, yy, glint, 0.8f * ripe);
                }
        }
}

string Scenes::WatermelonPlasmaScene::get_name() const {
    return "watermelon_plasma";
}

Scenes::SceneDescriptor Scenes::WatermelonPlasmaScene::get_descriptor() const {
    auto d = Scene::get_descriptor();
    d.automatic_eligible = false;
    d.family = "plasma";
    d.tags = {"ambient", "generative", "plasma", "flow", "vivid"};
    d.intensity = 0.58f;
    d.motion = 0.64f;
    d.music_affinity = 0.28f;
    d.performance_cost = 0.40f;
    d.variants = {
        {"slow", "Slow melon", "The watermelon plasma at half speed", {{"speed", 0.5f}}, {"calm", "plasma"}, 0.42f, 0.38f, 0.18f, 0.40f},
        {"ember",
         "Ember plasma",
         "A dim amber melon flowing slowly",
         {{"look_palette", "EMBER"}, {"look_brightness", 0.5f}, {"speed", 0.6f}},
         {"calm", "warm", "amber"},
         0.32f,
         0.36f,
         0.12f,
         0.40f},
        {"deep_sea",
         "Deep sea plasma",
         "A cool blue melon flowing slowly",
         {{"look_palette", "RAIN"}, {"look_brightness", 0.55f}, {"speed", 0.6f}},
         {"calm", "blue"},
         0.32f,
         0.36f,
         0.12f,
         0.40f},
        {"deep_space",
         "Indigo plasma",
         "A slow violet and indigo melon",
         {{"look_palette", "SPACE"}, {"look_brightness", 0.55f}, {"speed", 0.45f}},
         {"calm", "space", "indigo"},
         0.26f,
         0.30f,
         0.10f,
         0.40f},
    };
    Scenes::set_off_by_default(d, {"ember", "deep_sea", "deep_space"});
    return d;
}


std::unique_ptr<Scenes::Scene> Scenes::WatermelonPlasmaSceneWrapper::create() {
    return std::make_unique<WatermelonPlasmaScene>();
}
