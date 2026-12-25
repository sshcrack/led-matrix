#include <array>

#include "GenreVistaScenes.h"
#include "kit/FigureKit.h"

namespace Scenes {
using namespace AudioKit;

void AudioTeslaCoilScene::register_properties()
{
    add_property(sensitivity_);
    add_property(timing_.bpm);
    add_property(coils_);
    add_property(arcRate_);
}

void AudioTeslaCoilScene::spark(float x0, float y0, float x1, float y1, float hue)
{
    Arc a;
    a.pts = {{x0, y0}, {x1, y1}};
    a.life = 1.0f;
    a.hue = hue;
    arcs_.push_back(std::move(a));
    if (arcs_.size() > 14)
        arcs_.erase(arcs_.begin());
}

void AudioTeslaCoilScene::build_lab()
{
    const int W = matrix_width, H = matrix_height;
    lab_.resize(W, H);
    Pen pen(lab_);
    const float ground = 110.0f;
    // Brick wall, slightly uneven.
    pen.paint(0, 0, 128, ground, [](float x, float y, RGB& c) {
        const int row = static_cast<int>(y / 4.0f);
        const float bx = x + (row % 2 != 0 ? 4.5f : 0.0f);
        const bool joint = std::fmod(y, 4.0f) < 1.0f || std::fmod(bx, 9.0f) < 1.0f;
        const float tone = 0.72f + 0.5f * hash(static_cast<uint32_t>(row * 131 + static_cast<int>(bx / 9.0f)));
        c = joint ? RGB{40, 34, 42} : RGB{104, 58, 52} * tone;
        return 1.0f;
    });
    pen.paint(0, ground, 128, 128, [&](float x, float y, RGB& c) {
        const float d = (y - ground) / 18.0f, u = (x - 64.0f) / (0.55f + 0.8f * d);
        const bool seam = std::fabs(std::remainder(u, 26.0f)) < 0.6f || std::fabs(d - 0.38f) < 0.03f;
        c = (seam ? RGB{34, 34, 42} : RGB{78, 76, 88}) *
            (0.85f + 0.25f * hash(static_cast<uint32_t>(static_cast<int>(y) * 313 + static_cast<int>(x))));
        return 1.0f;
    });
    // Arched factory windows with the night outside.
    for (const float cx : {30.0f, 98.0f})
        pen.paint(cx - 15, 8, cx + 15, 62, [&](float x, float y, RGB& c) {
            const float ex = std::fabs(x - cx),
                        top = y < 22.0f ? std::sqrt(std::max(0.0f, 1.0f - (22.0f - y) * (22.0f - y) / 169.0f)) * 13.0f : 13.0f;
            const float in = std::min(top - ex, 60.0f - y);
            if (in < -1.8f)
                return 0.0f;
            const bool bar =
                in < 0.6f || std::fabs(std::remainder(x - cx, 8.6f)) < 0.6f || std::fabs(std::remainder(y - 22.0f, 12.6f)) < 0.6f;
            c = bar ? RGB{30, 30, 38} : lerp(RGB{26, 38, 92}, RGB{92, 84, 140}, y / 62.0f);
            return 1.0f;
        });
    // Pipes, a workbench with meters, and a rack of insulators.
    for (const float y : {3.0f, 6.5f}) pen.limb({-4.0f, y}, {132.0f, y}, 1.2f, 1.2f, RGB{92, 84, 78}, RGB{90, 84, 76});
    pen.rect(46, 66, 82, 110, RGB{44, 54, 60});
    pen.rect(47, 67, 81, 68, RGB{92, 108, 112});
    for (int i = 0; i < 3; ++i) {
        const float x = 53.0f + 11.0f * static_cast<float>(i);
        pen.disc({x, 75.0f}, 4.2f, RGB{30, 32, 36});
        pen.disc({x, 75.0f}, 3.3f, RGB{216, 206, 170});
    }
    for (int i = 0; i < 12; ++i)
        pen.rect(50.0f + 5.2f * static_cast<float>(i % 6), i < 6 ? 84.0f : 90.0f, 52.0f + 5.2f * static_cast<float>(i % 6),
                 i < 6 ? 86.0f : 92.0f, RGB{24, 26, 30});
}

bool AudioTeslaCoilScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    const int W = matrix_width, H = matrix_height;
    spectrum_.update(audio, dt, 0.03f, 0.14f);

    const int nc = coils_->get();
    const float ground = H * 0.86f;
    const float topY = H * 0.30f;
    auto coilX = [&](int i) { return W * (static_cast<float>(i) + 0.5f) / nc; };
    auto rodX = [&](int i) { return W * (static_cast<float>(i) + 1.0f) / nc; };  // rods sit between the coils

    const float kickF = feature(audio, AudioProtocol::Feature::Kick);
    const float bass = spectrum_.band(0.0f, 0.2f);
    const float treble = spectrum_.band(0.5f, 1.0f);
    const float rate = arcRate_->get();
    if (events_.onsetHit && kickF > 0.3f) {
        kick_.hit(kickF);
        const int c = static_cast<int>(rnd() * nc);
        const int r = std::min(nc - 1, std::max(0, c + (rnd() < 0.5f ? -1 : 0)));
        spark(coilX(c), topY, rodX(r) + (rnd() - 0.5f) * 4.0f, ground - 10.0f, palette_.value);
    }
    if (timing_.hit(frame_context(), events_.beatHit)) {
        beat_.hit(0.5f + 0.5f * kickF);
        // Bridge one gap per strong beat, moving across the bank. Leave quiet passages to the streamers.
        if (nc > 1 && bass > 0.3f && feature(audio, AudioProtocol::Feature::Rms) > 0.6f && !events_.dropHit) {
            const int gap = static_cast<int>(nextGap_++ % (nc - 1));
            spark(coilX(gap), topY, coilX(gap + 1), topY, palette_.value);
            kick_.hit(bass);
        }
    }
    // Sustained bass keeps a fizzing arc going.
    if (rnd() < dt * 14.0f * bass * rate) {
        const int c = static_cast<int>(rnd() * nc);
        spark(coilX(c), topY, coilX(c) + (rnd() - 0.5f) * W * 0.36f, ground, palette_.value + 20.0f);
    }
    if (events_.dropHit) {
        drop_.hit();
        palette_.next();
        for (int i = 0; i + 1 < nc; ++i) spark(coilX(i), topY, coilX(i + 1), topY, palette_.value);
        for (int i = 0; i < nc; ++i) spark(coilX(i), topY, W * rnd(), H * 0.1f + H * 0.5f * rnd(), palette_.value + 40.0f);
    }
    if (events_.sectionHit)
        palette_.next();
    beat_.decay(dt, 0.2f);
    kick_.decay(dt, 0.12f);
    drop_.decay(dt, 1.6f);
    corona_.v += (treble - corona_.v) * (1.0f - std::exp(-dt / 0.08f));
    palette_.update(dt, 1.0f);
    for (auto& a : arcs_) a.life -= dt / 0.34f;
    std::erase_if(arcs_, [](const Arc& a) { return a.life <= 0.0f; });

    const RGB accent = hsv(palette_.value, 0.7f, 1.0f);
    // --- dark lab with a slightly lit concrete floor ------------------------------------------------------------
    if (lab_.w != W || lab_.h != H)
        build_lab();
    // The coils are the only lamps in the lab: the wall is lit from their tops and flashes with the arcs.
    float arcLight = 0.0f;
    for (const auto& a : arcs_) arcLight = std::max(arcLight, a.life);
    const RGB lamp = lerp(accent, RGB{255, 255, 255}, 0.35f) * ((0.20f + 0.16f * corona_.v + 0.30f * arcLight + 0.30f * drop_.v) / 255.0f);
    for (int x = 0; x < W; ++x) {
        float nearest = 1.0e6f;
        for (int i = 0; i < nc; ++i) nearest = std::min(nearest, std::fabs(x - coilX(i)));
        for (int y = 0; y < H; ++y) {
            const float dy = (y - topY) * (y < topY ? 1.4f : 0.62f), d2 = (nearest * nearest + dy * dy) / (W * W * 0.045f);
            const float k = 1.0f / (1.0f + d2);
            const RGB& wall = lab_.at(x, y);
            buf_.at(x, y) = {wall.r * (0.075f + lamp.r * k), wall.g * (0.075f + lamp.g * k), wall.b * (0.10f + lamp.b * k)};
        }
    }
    // Needles of the three meters follow lows, mids and highs; the switchboard lamps blink with the beat.
    {
        Pen pen(buf_);
        for (int i = 0; i < 3; ++i) {
            const float v = spectrum_.band(0.33f * static_cast<float>(i), 0.33f * static_cast<float>(i + 1)), a = -Pi * (0.85f - 0.70f * v);
            const Vec c{53.0f + 11.0f * static_cast<float>(i), 76.0f};
            pen.pool(c.x, 75.0f, 5.0f, 5.0f, RGB{70, 54, 24});
            pen.limb(c, {c.x + std::cos(a) * 3.2f, c.y + std::sin(a) * 3.2f}, 0.4f, 0.3f, RGB{190, 30, 20});
        }
        for (uint32_t i = 0; i < 12; ++i) {
            const float on = hash(i * 17u + static_cast<uint32_t>(audio.beat_counter) * 7u) < 0.5f ? 0.35f + 0.65f * beat_.v : 0.12f;
            const RGB c = (i % 3 == 0 ? RGB{255, 60, 40} : i % 3 == 1 ? RGB{60, 255, 110} : RGB{255, 190, 50}) * on;
            pen.pool(51.0f + 5.2f * static_cast<float>(i % 6), i < 6 ? 85.0f : 91.0f, 2.0f, 2.0f, c);
        }
    }
    glow(buf_, W * 0.5f, topY, W * 0.9f, accent * (0.05f + 0.10f * drop_.v + 0.07f * corona_.v));

    // --- ground rods ----------------------------------------------------------------------------------------------
    for (int i = 0; i < nc; ++i) {
        const float x = rodX(i);
        for (int y = static_cast<int>(ground) - 10; y < static_cast<int>(ground); ++y) buf_.set(static_cast<int>(x), y, RGB{110, 110, 120});
        buf_.disc(x, ground - 10.0f, 1.5f, RGB{170, 170, 180}, false);
    }

    // --- coils ----------------------------------------------------------------------------------------------------
    for (int i = 0; i < nc; ++i) {
        const float x = coilX(i);
        // Base and winding with windings that glow warm as the coil works.
        rect(buf_, static_cast<int>(x) - 7, static_cast<int>(ground) - 5, static_cast<int>(x) + 8, static_cast<int>(ground), RGB{36, 36, 42});
        const int w0 = static_cast<int>(ground) - 6, w1 = static_cast<int>(topY) + 6;
        for (int y = w1; y < w0; ++y) {
            const float t = static_cast<float>(y - w1) / (w0 - w1);
            const float half = 3.5f + 3.0f * t;
            const bool ring = y % 2 == 0;
            const RGB cu = ring ? RGB{190, 105, 55} : RGB{90, 48, 28};
            for (int xx = static_cast<int>(x - half); xx <= static_cast<int>(x + half); ++xx)
                buf_.set(xx, y, cu * (0.5f + 0.5f * std::cos((xx - x) / half * 1.2f)) * (0.7f + 0.8f * (bass + kick_.v) * (1.0f - t)));
        }
        // Toroid on top.
        ellipse(buf_, x, topY, 9.0f, 4.5f, RGB{150, 155, 170});
        ellipse(buf_, x, topY + 0.5f, 5.0f, 2.0f, RGB{18, 18, 24});
        buf_.add(static_cast<int>(x - 4), static_cast<int>(topY - 3), RGB{230, 235, 255});
        // Corona and streamers fed by the treble.
        glow(buf_, x, topY, 12.0f + 10.0f * corona_.v, accent * (0.30f + 0.9f * corona_.v + 0.5f * kick_.v));
        const int streamers = static_cast<int>(3 + corona_.v * 12 * rate);
        for (int s = 0; s < streamers; ++s) {
            const float ang = -Pi * (0.05f + 0.9f * rnd());
            float px = x + std::cos(ang) * 8.0f, py = topY + std::sin(ang) * 4.0f;
            const float l = 4.0f + 10.0f * corona_.v * rnd();
            for (int k = 0; k < 4; ++k) {
                const float nx = px + std::cos(ang + (rnd() - 0.5f) * 1.2f) * l * 0.25f;
                const float ny = py + std::sin(ang + (rnd() - 0.5f) * 1.2f) * l * 0.25f;
                line(buf_, px, py, nx, ny, accent * (0.9f - 0.2f * k));
                px = nx;
                py = ny;
            }
        }
    }

    // --- main arcs: jagged midpoint-displaced bolts, re-jittered every frame so they crackle -------------
    for (const auto& a : arcs_) {
        const float fade = std::clamp(a.life, 0.0f, 1.0f);
        const RGB col = hsv(a.hue, 0.35f, 1.0f) * (1.5f * fade * fade);
        // Four bisections give 16 segments. Fill the gaps in place without heap traffic.
        std::array<std::pair<float, float>, 17> pts;
        pts.front() = a.pts.front();
        pts.back() = a.pts.back();
        float disp = len(pts.back().first - pts.front().first, pts.back().second - pts.front().second) * 0.18f;
        for (size_t step = pts.size() - 1; step > 1; step /= 2) {
            for (size_t i = 0; i + step < pts.size(); i += step) {
                pts[i + step / 2] = {(pts[i].first + pts[i + step].first) * 0.5f + (rnd() - 0.5f) * disp,
                                     (pts[i].second + pts[i + step].second) * 0.5f + (rnd() - 0.5f) * disp};
            }
            disp *= 0.55f;
        }
        for (size_t i = 1; i < pts.size(); ++i) line(buf_, pts[i - 1].first, pts[i - 1].second, pts[i].first, pts[i].second, col);
        glow(buf_, a.pts.back().first, a.pts.back().second, 9.0f, accent * (0.45f * fade));
    }
    if (drop_.v > 0.02f)
        for (auto& p : buf_.px) p = p + accent * (0.12f * drop_.v);
    buf_.blit(canvas);
    return true;
}

SceneDescriptor AudioTeslaCoilScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "tesla-coil";
    d.tags = {"music", "electro", "techno", "lightning", "lab", "audio-reactive", "beat-driven", "drop-reactive",
              "music-showcase", "style:edm", "style:rock"};
    d.intensity = 0.88f;
    d.motion = 0.78f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.55f;
    return d;
}
}  // namespace Scenes
