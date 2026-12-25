#include "AmbientMusicScenes.h"
#include "kit/FigureKit.h"
#include "kit/GenreVistaKit.h"

namespace Scenes {
using namespace AudioKit;

namespace {
// Layout in a 128×128 design space.
constexpr float SunX = 64.0f, SunY = 49.0f, SunR = 19.5f;

float hill(float x, float centre, float width, float height)
{
    const float u = (x - centre) / width;
    return height * std::exp(-u * u);
}
float ground_line(float x)
{
    return 116.0f - hill(x, 22.0f, 26.0f, 7.0f) - hill(x, 98.0f, 30.0f, 9.0f) + 1.2f * std::sin(x * 0.19f);
}
float far_line(float x)
{
    return 107.0f - hill(x, 60.0f, 20.0f, 7.0f) - hill(x, 34.0f, 14.0f, 9.0f) - hill(x, 88.0f, 17.0f, 5.0f) - 1.5f * std::sin(x * 0.31f);
}
}  // namespace

void AudioPlanetScene::register_properties()
{
    corona_->label("Corona size").description("How far the light reaches out around the dark sun.").group("Appearance").step(0.05);
    add_property(sensitivity_);
    add_property(corona_);
}

void AudioPlanetScene::build()
{
    const int W = matrix_width, H = matrix_height;
    const float sx = W / 128.0f, sy = H / 128.0f;
    rays_.resize(static_cast<size_t>(W * H));
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float dx = (x + 0.5f) / sx - SunX, dy = (y + 0.5f) / sy - SunY;
            float a = std::atan2(dy, dx) / Tau;
            a -= std::floor(a);
            rays_[static_cast<size_t>(y * W + x)] = {std::min(a * Angles, Angles - 0.001f), len(dx, dy)};
        }
    for (int i = 0; i < Angles; ++i)
        filament_[static_cast<size_t>(i)] =
            0.45f * hash(static_cast<uint32_t>(i) * 91u) + 0.35f * hash(static_cast<uint32_t>(i / 3) * 57u + 9u) + 0.2f;

    // During totality the horizon glows like a sunset all around.
    Buffer art;
    art.resize(W, H);
    land_.assign(static_cast<size_t>(W * H), 0);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float t = (y + 0.5f) / sy / 107.0f;
            RGB c = lerp(RGB{5, 7, 24}, RGB{20, 24, 62}, t);
            c = lerp(c, RGB{104, 46, 82}, smoothstep(0.62f, 0.86f, t));
            c = lerp(c, RGB{238, 122, 52}, smoothstep(0.82f, 1.0f, t));
            art.at(x, y) = c;
        }
    for (uint32_t i = 0; i < 46; ++i) {
        const float px = hash(i * 7u + 3u) * W, py = hash(i * 13u + 1u) * 74.0f * sy;
        if (len(px / sx - SunX, py / sy - SunY) > SunR + 13.0f)
            art.add(static_cast<int>(px), static_cast<int>(py), RGB{150, 160, 200} * (0.2f + 0.6f * hash(i * 29u)));
    }
    glow(art, 24 * sx, 77 * sy, 4.0f * sx, RGB{190, 200, 230});  // Venus comes out
    Pen pen(art);
    const auto below = [&](float (*line)(float), const RGB& c, const RGB& edge) {
        for (int x = 0; x < W; ++x) {
            const float top = line((x + 0.5f) / sx) * sy;
            for (int y = std::max(0, static_cast<int>(top)); y < H; ++y) {
                art.at(x, y) = y < static_cast<int>(top) + 1 ? edge : c * (1.0f - 0.35f * (y - top) / (H - top + 1.0f));
                land_[static_cast<size_t>(y * W + x)] = 1;
            }
        }
    };
    below(far_line, {46, 24, 52}, {120, 58, 62});
    // Firs along the far ridge.
    for (float x = 2.0f; x < 126.0f; x += 3.1f) {
        const float h = 3.0f + 4.5f * hash(static_cast<uint32_t>(x * 10.0f));
        if (hash(static_cast<uint32_t>(x * 77.0f)) < 0.35f)
            continue;
        const float base = far_line(x) + 1.0f;
        pen.quad({x, base - h}, {x + 1.5f, base}, {x, base + 0.5f}, {x - 1.5f, base}, RGB{38, 20, 46});
    }
    below(ground_line, {15, 10, 24}, {70, 34, 44});

    // Onlookers on the hill, seen from behind: a couple, a father with a child on his shoulders, a stargazer.
    const RGB dark{13, 8, 20}, rim{190, 98, 66};
    const auto person = [&](float x, float h, float lean) {
        const float y = ground_line(x) + 2.0f;
        const Vec hip{x, y - h * 0.45f}, neck{x + lean, y - h * 0.80f};
        pen.limb({x - 1.9f, y}, {x - 0.8f, hip.y}, 1.0f, 1.3f, dark);
        pen.limb({x + 1.9f, y}, {x + 0.8f, hip.y}, 1.0f, 1.3f, dark);
        pen.limb(hip, {neck.x, neck.y + 1.6f}, 1.9f, 2.7f, dark, rim);
        pen.disc({neck.x + lean * 0.3f, y - h * 0.94f}, 2.0f, dark, rim);
        return neck;
    };
    const Vec a = person(82.0f, 19.0f, 0.5f), b = person(89.0f, 17.5f, -0.5f);
    pen.limb({a.x + 2.2f, a.y + 2.5f}, {b.x + 0.5f, b.y + 3.0f}, 0.9f, 0.9f, dark, rim);  // an arm around a shoulder
    {
        const Vec n = person(107.0f, 20.0f, 0.0f);
        pen.limb({107.0f, n.y - 3.6f}, {107.0f, n.y - 8.4f}, 1.5f, 1.8f, dark, rim);
        pen.disc({107.0f, n.y - 11.4f}, 1.7f, dark, rim);
        pen.limb({106.0f, n.y - 7.6f}, {101.4f, n.y - 12.4f}, 0.7f, 0.7f, dark, rim);  // pointing at the sun
        pen.limb({109.0f, n.y + 2.0f}, {109.2f, n.y - 4.0f}, 0.9f, 0.8f, dark, rim);
    }
    {
        const float x = 28.0f, y = ground_line(x) + 1.5f;
        for (const float foot : {-5.0f, 0.4f, 5.0f}) pen.limb({x + foot, y}, {x, y - 11.0f}, 0.6f, 0.7f, dark);
        pen.limb({x - 5.6f, y - 7.0f}, {x + 7.0f, y - 18.0f}, 1.4f, 2.2f, dark, rim);
        person(16.5f, 17.5f, 1.4f);
    }
    landscape_ = art.px;
}

bool AudioPlanetScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    const int W = matrix_width, H = matrix_height;
    const float sx = W / 128.0f, sy = H / 128.0f;
    if (rays_.size() != static_cast<size_t>(W * H))
        build();
    spectrum_.update(audio, dt, 0.05f, 0.32f);

    const float kick = feature(audio, AudioProtocol::Feature::Kick);
    if (events_.beatHit) {
        beat_.hit(0.5f + 0.5f * kick);
        if (flames_.size() < 7)
            flames_.push_back({rnd() * Tau, 2.2f + 3.4f * kick + 1.5f * rnd(), 1.0f});
    }
    if (events_.dropHit) {
        drop_.hit();
        diamond_.hit();
        diamondAngle_ = -Pi * (0.15f + 0.7f * rnd());
        palette_.next();
    }
    else if (events_.sectionHit) {
        diamond_.hit(0.7f);
        diamondAngle_ = -Pi * (0.15f + 0.7f * rnd());
        palette_.next();
    }
    beat_.decay(dt, 0.24f);
    drop_.decay(dt, 1.6f);
    diamond_.decay(dt, 1.1f);
    palette_.update(dt, 2.5f);
    turn_ += dt * (1.6f + 2.0f * spectrum_.level);

    // Bass stretches the corona sideways, treble feeds the short plumes at the poles.
    const float bass = spectrum_.band(0.0f, 0.2f);
    for (int i = 0; i < Angles; ++i) {
        const float a = Tau * static_cast<float>(i) / Angles;
        const float pole = std::fabs(std::sin(a));  // 0 at the equator, 1 at the poles
        const float bin = pole * 27.0f;
        const auto b0 = static_cast<size_t>(bin);
        const float level = spectrum_.value[b0] + (spectrum_.value[b0 + 1] - spectrum_.value[b0]) * (bin - static_cast<float>(b0));
        const float drift = 0.5f + 0.5f * std::sin(a * 5.0f + turn_ * 0.21f) * std::sin(a * 3.0f - turn_ * 0.13f);
        const float target = 3.6f + (5.0f + 15.0f * level) * (1.25f - 0.65f * pole) * (0.55f + 0.75f * drift) + 7.0f * drop_.v;
        auto& s = streamer_[static_cast<size_t>(i)];
        s = s <= 0.0f ? target : s + (target - s) * (1.0f - std::exp(-dt / (target > s ? 0.06f : 0.28f)));
    }

    const float hue = palette_.value, size = corona_->get();
    const RGB pearl = lerp(RGB{255, 250, 238}, hsv(hue, 0.35f, 1.0f), 0.35f), outer = hsv(hue, 0.72f, 1.0f);
    const float bright = 0.72f + 0.20f * beat_.v + 0.35f * drop_.v;
    const float edge = SunR + 0.35f * beat_.v;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const auto i = static_cast<size_t>(y * W + x);
            auto& out = buf_.px[i];
            out = landscape_[i];
            if (land_[i])
                continue;
            const auto& ray = rays_[i];
            const float away = ray.dist - edge;
            if (away < -1.0f) {
                out = RGB{2, 2, 6};
                continue;
            }
            const int a0 = static_cast<int>(ray.angle), a1 = (a0 + 1) % Angles;
            const float f = ray.angle - static_cast<float>(a0);
            const float reach = (streamer_[static_cast<size_t>(a0)] * (1.0f - f) + streamer_[static_cast<size_t>(a1)] * f) * size;
            const float grain = filament_[static_cast<size_t>(a0)] * (1.0f - f) + filament_[static_cast<size_t>(a1)] * f;
            const float r = std::max(0.0f, away);
            const float inner = 1.0f / (1.0f + r * r * 0.16f);
            const float plume = reach / (reach + r * (0.6f + r / reach));
            const float fall = plume * plume * (0.55f + 0.75f * grain);
            const RGB light = pearl * (0.62f * inner) + lerp(pearl, outer, std::min(1.0f, r / 13.0f)) * (0.95f * fall);
            const float cover = std::clamp(away + 0.5f, 0.0f, 1.0f);
            out = lerp(RGB{2, 2, 6}, out + light * bright, cover);
        }

    // The thin pink rim of the sun and its prominences.
    for (int i = 0; i < 180; ++i) {
        const float a = Tau * static_cast<float>(i) / 180.0f;
        const float c = 0.10f + 0.16f * std::max(0.0f, std::sin(a * 2.0f + turn_ * 0.05f)) + 0.20f * bass;
        buf_.splat((SunX + std::cos(a) * edge) * sx - 0.5f, (SunY + std::sin(a) * edge) * sy - 0.5f, RGB{255, 70, 110} * c);
    }
    for (auto& flame : flames_) {
        const float grow = std::sin(Pi * std::clamp(1.0f - flame.life, 0.0f, 1.0f));
        for (int k = 0; k <= 12; ++k) {  // a loop of glowing gas
            const float u = static_cast<float>(k) / 12.0f;
            const float a = flame.angle + (u - 0.5f) * 0.24f, r = edge + std::sin(Pi * u) * flame.size * grow;
            buf_.splat((SunX + std::cos(a) * r) * sx - 0.5f, (SunY + std::sin(a) * r) * sy - 0.5f, RGB{255, 84, 96} * (0.85f * grow));
        }
        flame.life -= dt * 0.75f;
    }
    std::erase_if(flames_, [](const Flame& f) { return f.life <= 0.0f; });

    // The diamond ring: the first sunlight past the edge.
    if (diamond_.v > 0.02f) {
        const float px = (SunX + std::cos(diamondAngle_) * SunR) * sx, py = (SunY + std::sin(diamondAngle_) * SunR) * sy;
        glow(buf_, px, py, 26.0f * sx, RGB{255, 240, 215} * (0.75f * diamond_.v));
        buf_.disc(px, py, 4.2f * diamond_.v * sx, RGB{255, 255, 250} * 1.2f);
        for (int k = 1; k < 30; ++k) {
            const float fade = diamond_.v * (1.0f - k / 30.0f) * (1.0f - k / 30.0f);
            for (const float dir : {-1.0f, 1.0f}) {
                buf_.splat(px + dir * k * sx, py, RGB{255, 240, 220} * (0.7f * fade));
                if (k < 18)
                    buf_.splat(px, py + dir * k * sy, RGB{255, 240, 220} * (0.5f * fade));
            }
        }
    }
    buf_.blit(canvas);
    return true;
}

void AudioPlanetScene::paint_halo(Halo::Layer& layer) const
{
    const auto c = hsv(palette_.value, 0.5f, 1.0f);
    layer.glow({static_cast<uint8_t>(c.r), static_cast<uint8_t>(c.g), static_cast<uint8_t>(c.b)},
               0.05f + 0.10f * beat_.v + 0.30f * drop_.v);
    layer.light_near({(SunX + std::cos(diamondAngle_) * SunR) / 128.0f, (SunY + std::sin(diamondAngle_) * SunR) / 128.0f}, 0.7f,
                     {255, 240, 215}, 0.45f * diamond_.v);
}

SceneDescriptor AudioPlanetScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "eclipse";
    d.tags = {"music",          "space", "eclipse",     "sun",       "spectrum",     "audio-reactive",
              "music-showcase", "calm",  "style:chill", "style:edm", "drop-reactive"};
    d.intensity = 0.48f;
    d.motion = 0.40f;
    d.music_affinity = 0.95f;
    d.performance_cost = 0.40f;
    return d;
}
}  // namespace Scenes
