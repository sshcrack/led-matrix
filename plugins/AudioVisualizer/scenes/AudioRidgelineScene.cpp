#include "AmbientMusicScenes.h"
#include "kit/GenreVistaKit.h"
#include "kit/SceneryKit.h"

namespace Scenes {
using namespace AudioKit;

bool AmbientMusicScene::begin_frame(AudioState::Snapshot& audio, float& dt)
{
    dt = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.05f);
    audio = AudioState::snapshot();
    if (!audio.fresh())
        return false;
    const int width = art_canvas_ ? 128 : matrix_width, height = art_canvas_ ? 128 : matrix_height;
    if (buf_.w != width || buf_.h != height)
        buf_.resize(width, height);
    time_ += dt;
    events_.update(audio);
    // Sensitivity scales the incoming spectrum before auto-gain.
    if (sensitivity_->get() != 1.0f)
        for (auto& v : audio.spectrum) v = std::clamp(v * sensitivity_->get(), 0.0f, 1.0f);
    return true;
}

bool AmbientMusicScene::begin_or_rest(AudioState::Snapshot& audio, float& dt)
{
    if (begin_frame(audio, dt))
        return rest_.update(audio, dt);
    const int width = art_canvas_ ? 128 : matrix_width, height = art_canvas_ ? 128 : matrix_height;
    if (buf_.w != width || buf_.h != height)
        buf_.resize(width, height);
    time_ += dt;
    rest_.update(audio, dt);
    events_ = {};  // counters start over when the audio returns
    return rest_.keep;
}

namespace {
constexpr int Tile = 256;
constexpr int Shore = 86;  // first row of the lake
constexpr int Deep = 60;   // rows of rock painted below a crest
constexpr float SunX = 64.0f, SunY = 53.0f, SunR = 18.0f;

struct Range {
    float foot, still, lively, spacing, drift;  // foot row, own height, height the music adds, peak distance, px/s
};
// Far to near.
constexpr std::array<Range, 6> Land{{{84.0f, 27.0f, 10.0f, 25.0f, 0.10f},
                                     {85.0f, 25.0f, 18.0f, 30.0f, 0.18f},
                                     {86.0f, 20.0f, 27.0f, 34.0f, 0.30f},
                                     {87.0f, 14.0f, 31.0f, 38.0f, 0.46f},
                                     {87.0f, 9.0f, 26.0f, 30.0f, 0.70f},
                                     {87.0f, 5.0f, 14.0f, 24.0f, 1.00f}}};
constexpr int FirstForest = 4;
}  // namespace

const std::array<AudioRidgelineScene::Mood, 4>& AudioRidgelineScene::moods()
{
    static constexpr std::array<Mood, 4> All{{
        {{RGB{38, 26, 88}, RGB{92, 38, 122}, RGB{184, 58, 132}, RGB{250, 112, 116}, RGB{255, 188, 118}},
         {236, 122, 134},
         {255, 176, 128},
         {40, 24, 72}},  // magenta
        {{RGB{16, 34, 86}, RGB{26, 72, 124}, RGB{62, 128, 152}, RGB{180, 176, 150}, RGB{255, 214, 140}},
         {124, 164, 166},
         {255, 214, 158},
         {16, 38, 70}},  // teal
        {{RGB{24, 22, 82}, RGB{62, 44, 134}, RGB{126, 78, 172}, RGB{222, 118, 166}, RGB{255, 182, 152}},
         {176, 116, 176},
         {255, 184, 176},
         {30, 26, 78}},  // violet
        {{RGB{48, 24, 72}, RGB{122, 38, 86}, RGB{216, 68, 78}, RGB{255, 130, 74}, RGB{255, 206, 104}},
         {240, 134, 98},
         {255, 196, 112},
         {52, 24, 58}},  // ember
    }};
    return All;
}

void AudioRidgelineScene::register_properties()
{
    add_property(sensitivity_);
    add_property(scrollSpeed_);
    add_property(showSun_);
}

// Peaks with two faces each, a ragged edge between them, gullies and snow.
void AudioRidgelineScene::paint_ranges()
{
    using SceneryKit::noise;
    rock_.assign(static_cast<size_t>(Ranges * Tile * Deep), {});
    crest_.assign(static_cast<size_t>(Ranges * Tile), 0.0f);
    struct Peak {
        float x, h, left, right;
    };
    for (int k = 0; k < Ranges; ++k) {
        const Range& r = Land[static_cast<size_t>(k)];
        const auto seed = static_cast<uint32_t>(k * 131 + 17);
        const int count = static_cast<int>(std::lround(Tile / r.spacing));
        std::vector<Peak> peaks;
        for (int i = 0; i < count; ++i) {
            const uint32_t id = seed + static_cast<uint32_t>(i) * 7u;
            const float x = (i + 0.5f + 0.5f * (hash(id) - 0.5f)) * Tile / count, h = r.still * (0.62f + 0.38f * hash(id + 1u));
            for (float wrap : {-1.0f * Tile, 0.0f, 1.0f * Tile})
                peaks.push_back({x + wrap, h, r.still * (0.036f + 0.018f * hash(id + 2u)), r.still * (0.036f + 0.018f * hash(id + 3u))});
        }
        for (int x = 0; x < Tile; ++x) {
            const auto fx = static_cast<float>(x);
            auto edge = [&](float px) {  // rough stone or tree tops, tiles
                const float t = static_cast<float>(x) / Tile;
                const float a = noise(px * 0.45f, 3.0f, seed), b = noise((px - Tile) * 0.45f, 3.0f, seed);
                return a + (b - a) * smoothstep(0.85f, 1.0f, t);
            };
            float top = 0.0f;
            const Peak* own = &peaks.front();
            for (const Peak& p : peaks) {
                const float h = p.h - (fx < p.x ? (p.x - fx) * p.left : (fx - p.x) * p.right);
                if (h > top) {
                    top = h;
                    own = &p;
                }
            }
            top = std::max(top, r.still * 0.16f) + (edge(fx) - 0.5f) * 2.6f;
            if (k >= FirstForest) {  // conifers along the crest
                const int tree = x % 5, tall = 2 + static_cast<int>(3.0f * hash(seed + static_cast<uint32_t>(x / 5)));
                top += std::max(0.0f, tall - 1.5f * std::fabs(tree - 2.0f));
            }
            crest_[static_cast<size_t>(k * Tile + x)] = top;
            for (int d = 0; d < Deep; ++d) {
                Texel& t = rock_[static_cast<size_t>((k * Tile + x) * Deep + d)];
                const float fd = static_cast<float>(d);
                const float height = top - fd;  // above the foot
                const float below = std::max(0.0f, own->h - height);
                // The edge between the two faces wanders on its way down.
                const float spine = own->x + (noise(below * 0.24f, own->x * 0.1f, seed + 5u) - 0.5f) * (3.0f + below * 0.85f);
                const float u = fx - spine;
                float face = std::clamp(u * 0.9f, -1.0f, 1.0f);
                // Gullies: side ridges that turn small parts the other way.
                const float gully = noise((fx + (u < 0 ? -fd : fd) * 0.55f) * 0.28f, fd * 0.055f, seed + 9u);
                if (gully > 0.62f)
                    face *= -0.55f;
                float tone = (noise(fx * 0.5f, fd * 0.36f, seed + 11u) - 0.5f) * 1.1f + (gully - 0.5f) * 0.7f;
                if (d == 0)
                    tone += 0.35f;
                const float line = own->h * (0.30f + 0.30f * noise(fx * 0.34f, 1.0f, seed + 13u)) - 0.10f * std::fabs(u);
                t.snow = k < FirstForest && below < line && gully < 0.70f;
                if (k >= FirstForest) {  // a slope of trees, tier by tier
                    const int row = d / 4, shift = row % 2 ? 2 : 0;
                    const int tree = (x + shift) % 5, in = d % 4;
                    const bool crown = std::abs(tree - 2) * 2 <= in + 1;
                    tone = (crown ? 0.12f + 0.10f * in : -0.50f) +
                           0.5f * (hash(static_cast<uint32_t>((x + shift) / 5 * 31 + row * 977)) - 0.5f);
                    face = crown ? (tree < 2 ? -0.8f : tree > 2 ? 0.8f : 0.1f) : 0.0f;
                }
                t.face = static_cast<int8_t>(std::clamp(face, -1.0f, 1.0f) * 127.0f);
                t.tone = static_cast<int8_t>(std::clamp(tone, -1.0f, 1.0f) * 127.0f);
            }
        }
    }
    // Long evening clouds.
    cloud_.assign(static_cast<size_t>(Tile * Shore), 0.0f);
    cloudLit_.assign(cloud_.size(), 0.0f);
    for (int y = 0; y < Shore; ++y)
        for (int x = 0; x < Tile; ++x) {
            const float fy = static_cast<float>(y), t = static_cast<float>(x) / Tile;
            auto field = [&](float px, float py) {
                const float a = SceneryKit::fbm(px * 0.024f, py * 0.11f, 211, 5),
                            b = SceneryKit::fbm((px - Tile) * 0.024f, py * 0.11f, 211, 5);
                return a + (b - a) * smoothstep(0.6f, 1.0f, t);
            };
            const float v = field(static_cast<float>(x), fy), low = field(static_cast<float>(x), fy + 2.2f);
            const size_t i = static_cast<size_t>(y * Tile + x);
            cloud_[i] = smoothstep(0.48f, 0.57f, v) * 0.85f;
            cloudLit_[i] = std::clamp(
                0.30f + (v - low) * 6.0f + 0.5f * smoothstep(8.0f, 60.0f, fy) + 0.10f * (SceneryKit::bayer(x, y) - 0.5f), 0.0f, 1.0f);
        }
}

// The near shore: pines at both ends, a cabin with a lit window, a jetty.
void AudioRidgelineScene::paint_shore()
{
    using namespace Painting;
    using Painting::Rgb;
    const auto look = studio(Environment::Look{});
    Canvas art;
    art.resize(128, 128);
    std::fill(art.px.begin(), art.px.end(), -1.0f);
    Painter p(art, look);
    auto bank = [](int x) {
        const float l = 119.0f + std::max(0, x - 6) * 0.32f, r = 113.0f + std::max(0, 118 - x) * 0.33f;
        return std::min(l, r) + 1.2f * soft_noise(x * 0.3f, 2.0f, 91);
    };
    for (int x = 0; x < 128; ++x)
        for (int y = static_cast<int>(bank(x)); y < 128; ++y) {
            const float t = y - bank(x);
            const float n = 0.7f + 0.5f * soft_noise(x * 0.35f, y * 0.7f, 92) + 0.25f * grain(x, y, 93);
            art.set(x, y, scale(t < 1.0f ? Rgb{0.46f, 0.32f, 0.36f} : Rgb{0.13f, 0.13f, 0.17f}, n));
        }
    // Pines, dark, with a warm edge on the side of the sun.
    struct Pine {
        float x, base, h;
    };
    static constexpr Pine pines[] = {{17, 122, 20},  {-1, 122, 38},  {9, 125, 32},  {27, 127, 14},
                                     {126, 116, 40}, {117, 118, 29}, {110, 121, 16}};
    uint32_t seed = 40;
    for (const Pine& t : pines) {
        const float side = t.x < 64 ? 1.0f : -1.0f;
        for (int y = static_cast<int>(t.base - 3); y <= static_cast<int>(t.base); ++y)
            art.set(static_cast<int>(t.x), y, {0.16f, 0.10f, 0.12f});
        conifer_shape(t.x, t.base - 1, t.h, ++seed, side, [&](int x, int y, float f, float) {
            const float u = (x + 0.5f - t.x) * side;
            const Rgb c = mix({0.055f, 0.10f, 0.13f}, {0.20f, 0.20f, 0.20f}, Painting::smoothstep(0.0f, t.h * 0.22f, u));
            art.set(x, y, scale(c, 0.55f + 0.75f * f));
        });
    }
    // The cabin.
    for (int y = 106; y < 117; ++y)
        for (int x = 93; x < 107; ++x)
            art.set(x, y, scale({0.34f, 0.20f, 0.18f}, (y % 3 == 2 ? 0.6f : 1.0f) * (x < 95 ? 1.5f : 1.0f - 0.02f * (x - 93))));
    for (int k = 0; k < 6; ++k)
        for (int x = 91 + k; x <= 108 - k; ++x)
            art.set(x, 105 - k, scale({0.30f, 0.19f, 0.27f}, (k == 5 ? 1.8f : k % 2 ? 0.85f : 1.1f) * (x < 93 + k ? 1.6f : 1.0f)));
    for (int y = 97; y < 102; ++y)
        for (int x = 103; x < 105; ++x) art.set(x, y, {0.26f, 0.18f, 0.24f});
    for (int x : {96, 102})
        for (int y = 109; y < 113; ++y)
            for (int i = 0; i < 3; ++i) art.set(x + i, y, scale({1.0f, 0.76f, 0.36f}, y == 110 || i == 1 ? 0.75f : 1.0f));
    for (int x = 72; x < 93; ++x) {
        art.set(x, 117, {0.52f, 0.36f, 0.34f});
        art.set(x, 118, {0.20f, 0.13f, 0.18f});
        if (x % 6 == 0)
            for (int y = 119; y < 123; ++y) art.set(x, y, {0.15f, 0.10f, 0.15f});
    }
    shore_.resize(128, 128);
    for (size_t i = 0; i < shore_.px.size(); ++i)
        shore_.px[i] = art.px[i * 3] < 0.0f ? RGB{-1, 0, 0} : RGB{art.px[i * 3], art.px[i * 3 + 1], art.px[i * 3 + 2]} * 255.0f;
}

void AudioRidgelineScene::init_world()
{
    paint_ranges();
    paint_shore();
    sky_.resize(128, Shore);
    memory_.assign(Memory, {});
    mood_ = moods()[moodIndex_];
    spectrum_.resize(Bins);
}

void AudioRidgelineScene::compose_sky()
{
    const RGB shade = lerp(mood_.sky[0], mood_.sky[1], 0.7f), bright = lerp(mood_.sky[3], mood_.light, 0.6f);
    for (int y = 0; y < Shore; ++y) {
        const RGB air = SceneryKit::gradient(mood_.sky, y / 74.0f);
        for (int x = 0; x < 128; ++x) {
            const size_t i = static_cast<size_t>(y * Tile + (x + skyShift_) % Tile);
            const float lit = std::floor(cloudLit_[i] * 5.0f) / 4.0f;
            RGB c = lerp(air, lerp(shade, bright, lit), cloud_[i]);
            const float d = len((x - SunX) / 1.5f, y - SunY - 4.0f);
            c = c + mood_.light * (0.34f * std::exp(-d / 17.0f));
            sky_.at(x, y) = c;
        }
    }
    for (int i = 0; i < 46; ++i) {
        const int x = static_cast<int>(hash(i * 7u + 1u) * 128.0f), y = static_cast<int>(hash(i * 13u + 5u) * 34.0f);
        const size_t at = static_cast<size_t>(y * Tile + (x + skyShift_) % Tile);
        sky_.add(x, y, RGB{170, 160, 190} * ((1.0f - y / 34.0f) * (1.0f - cloud_[at]) * (0.35f + 0.65f * hash(i * 3u))));
    }
}

// The low sun with its slowly sinking bands.
void AudioRidgelineScene::draw_sun()
{
    const float r = SunR + 1.6f * beat_.v + 2.0f * drop_.v, slide = std::fmod(time_ * 1.6f, 6.0f);
    const RGB high{255, 236, 170}, low = lerp(mood_.sky[2], RGB{255, 90, 110}, 0.45f);
    for (int y = static_cast<int>(SunY - r - 1); y < static_cast<int>(SunY + r + 1) && y < Shore; ++y)
        for (int x = static_cast<int>(SunX - r - 1); x <= static_cast<int>(SunX + r + 1); ++x) {
            const float d = len(x + 0.5f - SunX, y + 0.5f - SunY);
            const float a = std::clamp(r - d + 0.5f, 0.0f, 1.0f);
            if (a <= 0.0f)
                continue;
            const float v = (y - SunY + r) / (2.0f * r);
            if (v > 0.45f && std::fmod(y - slide + 60.0f, 6.0f) < (v - 0.45f) * 5.5f)
                continue;
            buf_.mix(x, y, lerp(high, low, smoothstep(0.1f, 0.95f, v)), a);
        }
}

void AudioRidgelineScene::draw_ranges()
{
    std::array<int, 128> covered;  // rows from here down already belong to a nearer range
    covered.fill(Shore);
    // Nearest first, so hidden rock is never painted.
    for (int k = Ranges - 1; k >= 0; --k) {
        const Range& r = Land[static_cast<size_t>(k)];
        const float far = static_cast<float>(Ranges - 1 - k) / (Ranges - 1);
        // The far ranges repeat what the near ones did a moment ago.
        const int lag = std::min(Memory - 1, static_cast<int>((Ranges - 1 - k) * 5.0f * 14.0f / scrollSpeed_->get()));
        const auto& heard = memory_[static_cast<size_t>((head_ + lag) % Memory)];
        const RGB haze = lerp(mood_.haze, mood_.sky[3], 0.3f);
        const float air = 0.76f * std::pow(far, 0.85f);
        const RGB dark = lerp(k >= FirstForest ? lerp(mood_.rock, RGB{14, 34, 48}, 0.6f) * 0.8f : mood_.rock, haze, air);
        const RGB lit = lerp(lerp(mood_.rock * 1.9f, mood_.light, k >= FirstForest ? 0.18f : 0.42f), lerp(haze, mood_.light, 0.45f), air);
        const RGB snowDark = lerp(lerp(mood_.sky[1], RGB{170, 170, 220}, 0.45f), haze, air * 0.8f),
                  snowLit = lerp(RGB{255, 238, 224}, mood_.light, 0.25f + 0.3f * far);
        const auto shift = static_cast<int>(time_ * r.drift * 1.2f);
        for (int x = 0; x < 128; ++x) {
            const float out = std::fabs(x + 0.5f - SunX) / 64.0f;  // 0 in the valley, 1 at the sides
            const float valley = 0.22f + 0.78f * smoothstep(0.08f, 0.72f, out);
            // Bass lifts the outer mountains, treble the ones around the sun.
            const float pos = std::clamp((1.0f - out) * 1.15f, 0.0f, 1.0f) * (Bins - 1);
            const int b = std::min(Bins - 2, static_cast<int>(pos));
            const float f = smoothstep(0.0f, 1.0f, pos - b);
            const float v = heard[static_cast<size_t>(b)] + (heard[static_cast<size_t>(b + 1)] - heard[static_cast<size_t>(b)]) * f;
            const int tx = (x + shift) % Tile;
            const float height =
                crest_[static_cast<size_t>(k * Tile + tx)] * (0.45f + 0.55f * valley) + v * r.lively * (0.45f + 0.55f * valley);
            const int top = std::max(0, static_cast<int>(std::lround(r.foot - height)));
            int& end = covered[static_cast<size_t>(x)];
            const float toSun = std::clamp((SunX - x) / 22.0f, -1.0f, 1.0f) / 127.0f;  // faces turned to the sun light up
            const Texel* column = &rock_[static_cast<size_t>((k * Tile + tx) * Deep)];
            for (int y = top; y < end; ++y) {
                const Texel& t = column[std::min(Deep - 1, y - top)];
                const float light =
                    std::clamp(0.34f + 0.42f * t.face * toSun + 0.34f * t.tone / 127.0f + 0.10f * beat_.v * t.snow, 0.0f, 1.0f);
                RGB c = t.snow ? lerp(snowDark, snowLit, light * 1.25f) : lerp(dark, lit, light);
                const float mist = smoothstep(r.foot - 17.0f, r.foot, static_cast<float>(y)) * (0.18f + 0.50f * far);
                buf_.at(x, y) = lerp(c, haze, mist);
            }
            end = std::min(end, top);
        }
    }
}

// Everything above the shore again, stretched, rippled and a little darker.
void AudioRidgelineScene::draw_lake()
{
    const RGB water = lerp(mood_.sky[0], mood_.rock, 0.4f);
    for (int y = Shore; y < 128; ++y) {
        const float near = (y - Shore) / 42.0f;
        const int from = std::max(0, Shore - 1 - static_cast<int>((y - Shore) * 1.55f));
        const float wave = std::sin(y * 1.9f - time_ * 1.7f) * (0.4f + 1.8f * near) + std::sin(y * 0.8f + time_ * 1.1f) * 1.4f * near;
        const int shift = static_cast<int>(std::lround(wave));
        for (int x = 0; x < 128; ++x) {
            const RGB seen = buf_.at(std::clamp(x + shift, 0, 127), from);
            buf_.at(x, y) = lerp(seen * 0.80f, water, 0.20f + 0.26f * near);
        }
    }
    for (int x = 0; x < 128; ++x) buf_.at(x, Shore) = lerp(buf_.at(x, Shore), mood_.haze, 0.22f);
    // Glints: short strokes that come and go, most of them below the sun.
    const float shine = 0.35f + 0.35f * spectrum_.band(0.5f, 1.0f) + 0.35f * beat_.v;
    for (int i = 0; i < 74; ++i) {
        const auto id = static_cast<uint32_t>(i);
        const float t = time_ * (0.35f + 0.4f * hash(id * 3u)) + hash(id * 5u) * 7.0f, age = t - std::floor(t);
        const auto turn = static_cast<uint32_t>(std::floor(t));
        const float near = std::sqrt(hash(id * 17u + turn * 31u)), spread = 5.0f + 14.0f * near;
        const bool path = showSun_->get() && i < 50;
        const float x =
            path ? SunX + (hash(id * 11u + turn * 7u) + hash(id * 13u + turn * 3u) - 1.0f) * spread : hash(id * 11u + turn * 7u) * 128.0f;
        const int y = Shore + 1 + static_cast<int>(near * 40.0f), wide = 1 + static_cast<int>(1.0f + 5.0f * near * hash(id * 19u + turn));
        const RGB c = lerp(mood_.light, RGB{255, 244, 214}, 0.4f);
        for (int k = 0; k < wide; ++k)
            buf_.mix(static_cast<int>(x) + k - wide / 2, y, c, std::sin(age * Pi) * shine * (path ? 1.0f : 0.35f));
    }
}

bool AudioRidgelineScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    const bool keep = begin_or_rest(audio, dt);
    if (rock_.empty())
        init_world();
    spectrum_.update(audio, dt, 0.12f, 0.42f);
    const float kick = feature(audio, AudioProtocol::Feature::Kick);
    if (events_.beatHit)
        beat_.hit(0.5f + 0.5f * kick);
    if (events_.dropHit) {
        drop_.hit();
        star_ = 1.0f;
    }
    if (events_.dropHit || events_.sectionHit) {
        moodIndex_ = (moodIndex_ + 1) % moods().size();
        moodLeft_ = 2.5f;
    }
    beat_.decay(dt, 0.26f);
    drop_.decay(dt, 1.4f);

    // Neighbouring bands share a slope, so the crest stays a mountain.
    memoryClock_ += dt * 60.0f;
    while (memoryClock_ >= 1.0f) {
        memoryClock_ -= 1.0f;
        head_ = (head_ + Memory - 1) % Memory;
        auto& now = memory_[static_cast<size_t>(head_)];
        for (int b = 0; b < Bins; ++b) {
            auto at = [&](int i) { return spectrum_.value[static_cast<size_t>(std::clamp(i, 0, Bins - 1))]; };
            now[static_cast<size_t>(b)] = 0.5f * at(b) + 0.25f * (at(b - 1) + at(b + 1));
        }
    }

    // Clouds and light change slowly; the sky is only composed again when they did.
    const int drift = static_cast<int>(time_ * 0.8f) % Tile;
    if (moodLeft_ > 0.0f || drift != skyShift_) {
        const Mood& to = moods()[moodIndex_];
        const float a = moodLeft_ > 0.0f ? 1.0f - std::exp(-dt / 0.6f) : 1.0f;
        for (size_t i = 0; i < mood_.sky.size(); ++i) mood_.sky[i] = lerp(mood_.sky[i], to.sky[i], a);
        mood_.haze = lerp(mood_.haze, to.haze, a);
        mood_.light = lerp(mood_.light, to.light, a);
        mood_.rock = lerp(mood_.rock, to.rock, a);
        moodLeft_ -= dt;
        skyShift_ = drift;
        compose_sky();
    }
    std::copy(sky_.px.begin(), sky_.px.end(), buf_.px.begin());
    if (star_ > 0.0f) {  // a shooting star marks the drop
        star_ -= dt / 1.1f;
        const float t = 1.0f - star_, x = 104.0f - 58.0f * t, y = 5.0f + 22.0f * t;
        for (int i = 0; i < 16; ++i)
            buf_.splat(x + i * 0.94f, y - i * 0.36f, RGB{255, 244, 226} * (std::sin(std::clamp(t, 0.0f, 1.0f) * Pi) * (1.0f - i / 16.0f)));
    }
    if (showSun_->get())
        draw_sun();
    draw_ranges();
    draw_lake();
    overlay(buf_, shore_);
    // Light from the cabin on its porch and on the water, smoke from the chimney.
    const float warm = 0.85f + 0.15f * beat_.v;
    glow(buf_, 97.5f, 111.0f, 8.0f, RGB{120, 70, 24} * warm);
    glow(buf_, 103.5f, 111.0f, 8.0f, RGB{120, 70, 24} * warm);
    for (int i = 0; i < 9; ++i) {
        const float t = std::fmod(time_ * 0.22f + i / 9.0f, 1.0f);
        buf_.disc(104.0f - 9.0f * t * t + 1.2f * std::sin(t * 7.0f + time_ * 0.5f), 96.0f - 20.0f * t, 0.7f + 1.6f * t,
                  mood_.haze * (0.20f * (1.0f - t)));
    }
    present_picture(canvas);
    return keep;
}

SceneDescriptor AudioRidgelineScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "ridgeline";
    d.tags = {"music",          "landscape", "mountains",      "lake",      "sunset",      "spectrum",
              "audio-reactive", "calm",      "music-showcase", "style:edm", "style:party", "drop-reactive"};
    d.intensity = 0.55f;
    d.motion = 0.5f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.3f;
    return d;
}
}  // namespace Scenes
