#include "GenreVistaScenes.h"

namespace Scenes {
using namespace AudioKit;

void AudioCassetteScene::register_properties()
{
    add_property(sensitivity_);
    add_property(spoolSpeed_);
    add_property(ledBars_);
}

namespace {
// The cassette lies in the bay of a wooden tape deck; its window shows the
// reels, the two meters below follow bass and treble.
constexpr float HubA = 45.5f, HubB = 82.5f, HubY = 47.5f;
constexpr int WindowX0 = 32, WindowX1 = 95, WindowY0 = 39, WindowY1 = 56;
constexpr int MeterX[2] = {14, 50}, MeterY = 83, MeterW = 33, MeterH = 20;
constexpr int BarsX = 88, BarsY = 92;

bool in_window(int x, int y)
{
    if (x < WindowX0 || x > WindowX1 || y < WindowY0 || y > WindowY1)
        return false;
    const int side = std::min(x - WindowX0, WindowX1 - x), up = std::min(y - WindowY0, WindowY1 - y);
    return side + up >= 3;
}
}  // namespace

void AudioCassetteScene::paint_deck()
{
    using namespace Painting;
    using Painting::Rgb;
    deck_.resize(128, 128);
    Environment::Look day;
    const auto look = studio(day);
    Painter p(deck_, look);
    p.side = -1.0f;
    // Wallpaper, a shelf edge and the wooden table.
    for (int y = 0; y < 112; ++y)
        for (int x = 0; x < 128; ++x) {
            const int u = ((x % 12) + 12) % 12, v = (y + (x / 12 % 2) * 6) % 12;
            const bool leaf = (std::abs(u - 6) + std::abs(v - 6) == 3) || (u == 6 && v > 5 && v < 11);
            p.dot(x, y, scale(leaf ? Rgb{0.34f, 0.36f, 0.30f} : Rgb{0.21f, 0.27f, 0.27f}, 0.93f + 0.12f * grain(x, y, 3)));
        }
    for (int y = 112; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float ring = 0.5f + 0.5f * std::sin(y * 1.9f + 2.2f * soft_noise(x * 0.045f, y * 0.3f, 8) * 3.0f);
            p.dot(x, y, scale({0.46f, 0.27f, 0.15f}, (y == 112 ? 1.35f : 0.80f) + 0.22f * ring));
        }
    // Cabinet: walnut with a rounded top edge.
    for (int y = 16; y < 113; ++y)
        for (int x = 5; x < 123; ++x) {
            if ((y == 16 || y == 112) && (x == 5 || x == 122))
                continue;
            const float g = soft_noise(x * 0.06f, y * 0.55f, 14) + 0.35f * soft_noise(x * 0.16f, y * 1.3f, 15);
            float f = 0.68f + 0.42f * g;
            if (y == 16)
                f *= 1.55f;
            else if (x == 5)
                f *= 1.3f;
            else if (x == 122 || y == 112)
                f *= 0.5f;
            p.dot(x, y, scale({0.50f, 0.27f, 0.14f}, f));
        }
    for (int x = 3; x < 126; ++x) deck_.blend(x, 113, {0.05f, 0.03f, 0.02f}, 0.7f), deck_.blend(x, 114, {0.05f, 0.03f, 0.02f}, 0.35f);
    // Brushed metal face.
    for (int y = 20; y < 109; ++y)
        for (int x = 10; x < 118; ++x) {
            const float brush = 0.92f + 0.10f * grain(x / 9, y, 21) + 0.05f * grain(x, y, 22);
            const float edge = y == 20 || x == 10 ? 1.25f : y == 108 || x == 117 ? 0.60f : 1.0f;
            const float sheen = 1.0f + 0.16f * std::sin((x + y * 0.5f) * 0.045f + 0.4f);
            p.dot(x, y, scale({0.66f, 0.61f, 0.53f}, brush * edge * sheen));
        }
    // The bay: a dark recess with a bright lower lip.
    p.box(13, 23, 114, 79, {0.07f, 0.06f, 0.06f});
    for (int x = 13; x <= 114; ++x) p.dot(x, 80, {0.92f, 0.86f, 0.76f});
    for (int y = 24; y <= 79; ++y) p.dot(114, y, {0.34f, 0.30f, 0.26f});

    // --- the cassette ---
    for (int y = 26; y <= 76; ++y)
        for (int x = 17; x <= 110; ++x) {
            if ((x < 19 || x > 108) && (y < 28 || y > 74) && std::min(x - 17, 110 - x) + std::min(y - 26, 76 - y) < 2)
                continue;
            float f = 0.90f + 0.16f * grain(x, y, 31);
            if (y == 26)
                f = 1.9f;
            else if (x == 17)
                f = 1.5f;
            else if (y == 76 || x == 110)
                f = 0.45f;
            p.dot(x, y, scale({0.17f, 0.18f, 0.22f}, f));
        }
    // Paper label with a printed sunset: warm bands around the window.
    static constexpr Rgb bands[] = {
        {0.98f, 0.76f, 0.34f}, {0.95f, 0.55f, 0.24f}, {0.85f, 0.32f, 0.24f}, {0.55f, 0.20f, 0.30f}, {0.16f, 0.40f, 0.44f}};
    for (int y = 29; y <= 61; ++y)
        for (int x = 22; x <= 105; ++x) {
            if ((x == 22 || x == 105) && (y == 29 || y == 61))
                continue;
            Rgb c{0.93f, 0.86f, 0.70f};
            if (y >= 39 && y < 59)
                c = bands[(y - 39) / 4];
            c = scale(c, (0.94f + 0.08f * grain(x, y, 33)) * (y == 29 ? 1.08f : y == 61 ? 0.75f : 1.0f));
            if (y >= 39 && y < 59 && (y - 39) % 4 == 3)
                c = scale(c, 0.84f);
            p.dot(x, y, c);
        }
    // A pen squiggle and a small heart instead of a title.
    for (int x = 34; x < 92; ++x) {
        p.dot(x, 37, {0.66f, 0.52f, 0.42f}, 0.7f);
        const float pen = std::sin(x * 0.85f) + 0.8f * std::sin(x * 0.43f + 1.0f);
        if (x < 78 && soft_noise(x * 0.16f, 0.0f, 5) > 0.30f)
            p.dot(x, 34 + static_cast<int>(std::lround(pen * 0.9f)), {0.16f, 0.20f, 0.42f}, 0.85f);
    }
    for (const auto& [x, y] :
         {std::pair{83, 32}, {85, 32}, {82, 33}, {83, 33}, {84, 33}, {85, 33}, {86, 33}, {83, 34}, {84, 34}, {85, 34}, {84, 35}})
        p.dot(x, y, {0.80f, 0.20f, 0.20f});
    p.box(26, 32, 29, 36, {0.85f, 0.32f, 0.24f});
    // The window frame; its inside is drawn every frame.
    for (int y = WindowY0 - 1; y <= WindowY1 + 1; ++y)
        for (int x = WindowX0 - 1; x <= WindowX1 + 1; ++x) {
            if (in_window(x, y))
                p.dot(x, y, {0.06f, 0.05f, 0.06f});
            else if (in_window(x - 1, y) || in_window(x + 1, y) || in_window(x, y - 1) || in_window(x, y + 1))
                p.dot(x, y, in_window(x, y - 1) ? Rgb{0.52f, 0.52f, 0.56f} : Rgb{0.12f, 0.12f, 0.15f});
        }
    // The thicker foot with its holes, and the screws.
    for (int y = 65; y <= 76; ++y) {
        const int in = (76 - y) / 4;
        for (int x = 35 + in; x <= 92 - in; ++x)
            p.dot(x, y, scale({0.23f, 0.24f, 0.29f}, y == 65 ? 1.8f : x == 35 + in ? 1.4f : 0.95f + 0.1f * grain(x, y, 35)));
    }
    for (int x : {42, 54, 72, 84}) {
        deck_.ellipse(x + 0.5f, 71.5f, 1.9f, 1.9f, 0, {0.02f, 0.02f, 0.03f});
        deck_.set(x, 73, {0.42f, 0.43f, 0.48f});
    }
    p.box(60, 70, 67, 73, {0.05f, 0.04f, 0.05f});
    p.box(61, 72, 66, 73, {0.62f, 0.44f, 0.24f});  // pressure pad
    for (int x : {20, 107})
        for (int y : {29, 73}) {
            deck_.ellipse(x + 0.5f, y + 0.5f, 1.6f, 1.6f, 0, {0.62f, 0.62f, 0.66f});
            deck_.set(x, y, {0.16f, 0.16f, 0.18f});
        }

    // --- meters, a small display and knobs ---
    for (int m : MeterX)
        for (int y = -1; y <= MeterH; ++y)
            for (int x = -1; x <= MeterW; ++x) {
                const bool frame = x < 0 || y < 0 || x == MeterW || y == MeterH;
                if (frame) {
                    p.dot(m + x, MeterY + y, y == MeterH || x == MeterW ? Rgb{0.90f, 0.84f, 0.74f} : Rgb{0.16f, 0.13f, 0.11f});
                    continue;
                }
                const float d = std::hypot((x - MeterW * 0.5f) / MeterW, (y - MeterH * 0.9f) / MeterH);
                Rgb c = scale({1.0f, 0.80f, 0.46f}, 1.02f - 0.42f * d);
                const float a = std::atan2(MeterH + 3.0f - y, x + 0.5f - MeterW * 0.5f),
                            r = std::hypot(x + 0.5f - MeterW * 0.5f, MeterH + 3.0f - y);
                const float at = (kPi * 0.80f - a) / (kPi * 0.60f);
                if (at > 0 && at < 1 && std::fabs(r - 17.0f) < 0.6f)
                    c = at > 0.70f ? Rgb{0.80f, 0.12f, 0.08f} : Rgb{0.24f, 0.13f, 0.08f};
                if (at > 0 && at < 1 && r > 17 && r < 19.8f && Painting::fract(at * 8.0f) < 0.22f)
                    c = at > 0.70f ? Rgb{0.80f, 0.12f, 0.08f} : Rgb{0.24f, 0.13f, 0.08f};
                deck_.set(m + x, MeterY + y, c);
            }
    p.box(BarsX - 2, MeterY - 1, BarsX + 26, BarsY + 1, {0.06f, 0.05f, 0.05f});
    for (int x = BarsX - 2; x <= BarsX + 26; ++x) p.dot(x, BarsY + 2, {0.90f, 0.84f, 0.74f});
    for (int k = 0; k < 2; ++k) {
        const float cx = 94.0f + 14.5f * k, cy = 101.0f;
        deck_.ellipse(cx + 1.0f, cy + 1.2f, 6.0f, 6.0f, 0, {0.20f, 0.16f, 0.13f}, 0.7f);
        for (int y = -6; y <= 6; ++y)
            for (int x = -6; x <= 6; ++x) {
                const float r = std::hypot(static_cast<float>(x), static_cast<float>(y));
                if (r > 5.6f)
                    continue;
                const float light = 1.0f - 0.07f * (x + y);
                p.dot(
                    static_cast<int>(cx) + x, static_cast<int>(cy) + y,
                    scale(r > 4.2f ? Rgb{0.30f, 0.26f, 0.24f} : Rgb{0.80f, 0.74f, 0.66f}, light * (r > 4.2f && (x + y) % 2 ? 0.7f : 1.0f)));
            }
        deck_.capsule(cx + 0.5f, cy + 0.5f, 0.4f, cx + (k ? 3.2f : -2.2f), cy - 3.0f, 0.4f, {0.70f, 0.18f, 0.12f});
    }

    // --- on top: cassette cases, a trailing plant ---
    static constexpr Rgb cases[] = {{0.75f, 0.30f, 0.22f}, {0.88f, 0.70f, 0.36f}, {0.22f, 0.44f, 0.46f}};
    for (int i = 0; i < 3; ++i) {
        const int x0 = 14 + (i * 5) % 7, y0 = 12 - 4 * i;
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 27; ++x)
                p.dot(x0 + x, y0 + y,
                      y == 0                      ? scale(cases[i], 1.35f)
                      : y == 3                    ? scale(cases[i], 0.5f)
                      : x > 3 && x < 21 && y == 1 ? Rgb{0.90f, 0.84f, 0.70f}
                                                  : cases[i]);
    }
    p.box(98, 8, 110, 15, {0.70f, 0.38f, 0.26f});
    p.box(97, 7, 111, 8, {0.84f, 0.48f, 0.33f});
    for (int i = 0; i < 9; ++i) {
        const float out = (i - 4) * 2.4f, len = 5.0f + 12.0f * hash01(i * 7u + 3u) * (std::abs(i - 4) > 2 ? 1.0f : 0.3f);
        float x = 104.5f + out * 0.5f, y = 6.0f;
        for (int j = 0; j < static_cast<int>(len + 5); ++j) {
            const float t = j / (len + 5);
            x += (out > 0 ? 1.0f : -1.0f) * (1 - t) * (std::fabs(out) > 3 ? 1.5f : 0.4f);
            y += t < 0.25f ? -0.9f : 1.3f;
            const Rgb leaf = scale({0.30f, 0.52f, 0.26f}, 0.65f + 0.6f * grain(static_cast<int>(x), static_cast<int>(y), 41));
            p.dot(static_cast<int>(x), static_cast<int>(y), scale(leaf, 0.6f));
            if (j % 2)
                deck_.ellipse(x + (j % 4 == 1 ? 1.4f : -0.6f), y, 1.4f, 1.0f, 0.5f, leaf);
        }
    }

    // --- light: a lamp from the upper left, warm; the corners fall into dusk ---
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x) {
            const float d = std::hypot(x - 26.0f, y - 2.0f), pool = std::exp(-d * d / 7800.0f);
            const float f = 0.40f + 0.72f * pool;
            float* c = deck_.at(x, y);
            c[0] *= f * 1.08f;
            c[1] *= f * 0.90f;
            c[2] *= f * 0.72f + 0.09f * (1 - pool);
        }
    // The meters are lit from behind.
    for (int m : MeterX)
        for (int y = 0; y < MeterH; ++y)
            for (int x = 0; x < MeterW; ++x) {
                float* c = deck_.at(m + x, MeterY + y);
                const float lift =
                    1.0f / (0.40f + 0.72f * std::exp(-(std::pow(m + x - 26.0f, 2.0f) + std::pow(MeterY + y - 2.0f, 2.0f)) / 7800.0f));
                c[0] = std::min(1.0f, c[0] * lift * 0.95f);
                c[1] = std::min(1.0f, c[1] * lift * 0.98f);
                c[2] = std::min(1.0f, c[2] * lift * 0.90f);
            }
    p.shine(38, 81, 40, 14, {1.0f, 0.62f, 0.25f}, 0.45f);
}

bool AudioCassetteScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (deck_.w == 0)
        paint_deck();
    spectrum_.update(audio, dt, 0.03f, 0.18f);

    const float kickF = feature(audio, AudioProtocol::Feature::Kick);
    if (events_.beatHit)
        beat_.hit(0.5f + 0.5f * kickF);
    if (events_.onsetHit && kickF > 0.35f)
        kick_.hit(kickF);
    if (events_.dropHit) {
        drop_.hit();
        palette_.next();
    }
    if (events_.sectionHit)
        palette_.next();
    beat_.decay(dt, 0.2f);
    kick_.decay(dt, 0.12f);
    drop_.decay(dt, 1.6f);
    palette_.update(dt, 1.2f);

    // The tape slowly moves from the left reel to the right one, then flips (side B).
    tape_ += dt / 90.0f;
    if (tape_ > 1.0f)
        tape_ = 0.0f;
    const float speed = spoolSpeed_->get() * (1.0f + 0.35f * spectrum_.level + 0.5f * drop_.v);
    const float rA = 10.0f + 11.0f * (1.0f - tape_), rB = 10.0f + 11.0f * tape_;
    reelA_ += dt * speed * 2.4f * (17.0f / rA);  // a nearly empty reel turns faster
    reelB_ += dt * speed * 2.4f * (17.0f / rB);
    wobble_ += dt * 11.0f;

    show(deck_);
    // --- reels behind the window ---
    for (int y = WindowY0; y <= WindowY1; ++y)
        for (int x = WindowX0; x <= WindowX1; ++x) {
            if (!in_window(x, y))
                continue;
            RGB c{20, 14, 13};
            for (int k = 0; k < 2; ++k) {
                const float dx = x + 0.5f - (k ? HubB : HubA), dy = y + 0.5f - HubY, r = len(dx, dy);
                if (r > (k ? rB : rA))
                    continue;
                const float a = std::atan2(dy, dx), turn = k ? reelB_ : reelA_;
                if (r > 7.4f) {  // wound tape: fine rings and a sheen that stays put
                    const float ring = 0.86f + 0.14f * std::sin(r * 3.1f + 0.25f * std::sin(a + turn));
                    const float sheen = std::pow(std::fabs(std::cos(a + 0.9f)), 10.0f);
                    c = RGB{92, 54, 34} * ring + RGB{110, 76, 50} * (sheen * 0.8f);
                }
                else if (r > 5.4f)
                    c = RGB{206, 196, 178} * (0.86f + 0.14f * std::cos(a + 2.3f));
                else {
                    const float tooth = std::cos((a - turn) * 6.0f);
                    c = tooth > 0.35f && r > 2.6f ? RGB{236, 226, 206} : RGB{26, 20, 20};
                }
            }
            // Glass: a slanted reflection of the lamp.
            const int slant = x + y - WindowX0 - WindowY0;
            if ((slant > 14 && slant < 21) || slant == 24)
                c = c + RGB{34, 27, 18};
            buf_.at(x, y) = c;
        }
    // The deck's own light falls on the cassette and breathes with the beat.
    const float bay = 0.05f + 0.20f * beat_.v + 0.25f * drop_.v;
    const RGB accent = lerp(RGB{255, 190, 110}, hsv(palette_.value, 0.6f, 1.0f), 0.35f);
    for (int y = 24; y < 79; ++y)
        for (int x = 14; x < 114; ++x) {
            RGB& c = buf_.at(x, y);
            const float f = bay * (1.0f - 0.55f * (y - 24) / 55.0f);
            c = RGB{c.r * (1 + f * accent.r / 200.0f), c.g * (1 + f * accent.g / 200.0f), c.b * (1 + f * accent.b / 200.0f)};
        }

    // --- meters: needles with some weight ---
    const float left = std::min(1.0f, spectrum_.band(0.0f, 0.35f) * 1.15f + 0.12f * kick_.v),
                right = std::min(1.0f, spectrum_.band(0.35f, 1.0f) * 1.35f + 0.10f * beat_.v);
    needleL_ += (left - needleL_) * (1.0f - std::exp(-dt / 0.09f));
    needleR_ += (right - needleR_) * (1.0f - std::exp(-dt / 0.09f));
    for (int m = 0; m < 2; ++m) {
        const float v = m ? needleR_ : needleL_, a = Pi * 0.80f - Pi * 0.60f * std::clamp(v, 0.02f, 1.0f);
        const float px = MeterX[m] + MeterW * 0.5f, py = MeterY + MeterH + 3.0f;
        for (float r = 4.0f; r < 19.5f; r += 0.5f) {
            const int x = static_cast<int>(std::floor(px + std::cos(a) * r)), y = static_cast<int>(std::floor(py - std::sin(a) * r));
            if (y >= MeterY && y < MeterY + MeterH) {
                buf_.mix(x + 1, y + 1 < MeterY + MeterH ? y + 1 : y, RGB{120, 70, 30}, 0.35f);
                buf_.set(x, y, RGB{38, 18, 12});
            }
        }
        for (int y = MeterY; y < MeterY + MeterH; ++y)
            for (int x = MeterX[m]; x < MeterX[m] + MeterW; ++x) buf_.at(x, y) = buf_.at(x, y) * (0.80f + 0.22f * v + 0.06f * beat_.v);
    }
    // --- small spectrum display above the knobs ---
    if (ledBars_->get())
        for (int b = 0; b < 9; ++b) {
            const float v = spectrum_.value[static_cast<size_t>(b * spectrum_.value.size() / 9)];
            const int on = static_cast<int>(v * 5 + 0.5f);
            for (int s = 0; s < 5; ++s) {
                const RGB c = s == 4 ? RGB{255, 86, 48} : s == 3 ? RGB{255, 160, 60} : RGB{255, 205, 110};
                const int x = BarsX - 1 + b * 3, y = BarsY - s * 2;
                rect(buf_, x, y, x + 2, y + 1, c * (s < on ? 0.95f : 0.10f));
            }
        }
    present_picture(canvas);
    return true;
}

SceneDescriptor AudioCassetteScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "cassette";
    d.tags = {"music", "retro", "mixtape", "tape", "spectrum", "audio-reactive", "beat-driven", "music-showcase", "style:acoustic",
              "style:party"};
    d.intensity = 0.45f;
    d.motion = 0.45f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.40f;
    return d;
}
}  // namespace Scenes
