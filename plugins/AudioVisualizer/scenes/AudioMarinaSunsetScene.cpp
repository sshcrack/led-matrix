#include "GenreVistaScenes.h"
#include "kit/SceneryKit.h"

namespace Scenes {
using namespace AudioKit;
using namespace SceneryKit;

namespace {
constexpr int HorizonY = 60;
constexpr float SunX = 42.0f, SunY = 50.0f, SunR = 11.0f;
constexpr int CloudW = 256;  // the cloud strip tiles after two panel widths

struct Evening {
    std::array<RGB, 5> sky;  // zenith .. horizon
};
constexpr std::array<Evening, 4> Evenings{{
    {{RGB{34, 40, 98}, RGB{86, 58, 128}, RGB{184, 84, 122}, RGB{246, 134, 86}, RGB{255, 200, 112}}},     // classic
    {{RGB{44, 34, 104}, RGB{112, 52, 130}, RGB{212, 78, 118}, RGB{250, 122, 104}, RGB{255, 186, 132}}},  // rose
    {{RGB{28, 56, 106}, RGB{74, 84, 130}, RGB{188, 116, 104}, RGB{252, 162, 72}, RGB{255, 214, 116}}},   // gold
    {{RGB{36, 30, 94}, RGB{92, 48, 138}, RGB{170, 72, 146}, RGB{232, 110, 122}, RGB{255, 176, 120}}},    // violet
}};

int town_x(int k)
{
    return 80 + k * 6 - static_cast<int>(hash(static_cast<std::uint32_t>(k * 7 + 1)) * 3.0f);
}

bool in_jetty(int x, int y)
{
    return y >= 112 && x <= 74 - (y - 112) / 3;
}
}  // namespace

void AudioMarinaSunsetScene::register_properties()
{
    add_property(sensitivity_);
    add_property(boat_);
    add_property(gullRate_);
}

void AudioMarinaSunsetScene::paint_jetty()
{
    front_.resize(Side, Side);
    frontMask_.assign(Pixels, 0);
    const auto put = [&](int x, int y, const RGB& c) {
        if (!front_.inside(x, y))
            return;
        front_.at(x, y) = c;
        frontMask_[index(x, y)] = 1;
    };
    static constexpr std::array<RGB, 5> Wood{RGB{44, 26, 46}, RGB{74, 42, 56}, RGB{112, 66, 66}, RGB{156, 96, 76}, RGB{214, 144, 98}};
    // Deck: boards run away from the viewer, the far edge catches the sun.
    for (int y = 112; y < Side; ++y)
        for (int x = 0; x < Side; ++x) {
            if (!in_jetty(x, y))
                continue;
            const float t = static_cast<float>(y - 112) / 16.0f;
            const float board = (static_cast<float>(x) - 30.0f) / (5.0f + 3.5f * t) + 40.0f;
            const int plank = static_cast<int>(board);
            const float seam = board - static_cast<float>(plank);
            float v = 0.42f + 0.28f * hash(static_cast<std::uint32_t>(plank * 57)) - 0.12f * t;
            v += (noise(board * 3.0f, static_cast<float>(y) * 0.22f, 9) - 0.5f) * 0.25f;
            v += 0.30f * std::exp(-std::fabs(static_cast<float>(x) - SunX) / 16.0f) * (1.0f - t);
            if (seam < 0.16f)
                v = 0.05f;
            if (y == 112)
                v = 0.98f;
            if (y == 113)
                v = 0.55f;
            put(x, y, tone(Wood, v, x, y, 0.4f));
        }
    // Mooring posts, lit from the sun's side, and a rope slung between them.
    static constexpr std::array<int, 3> Posts{8, 34, 64};
    for (const int px : Posts) {
        const int top = 98;
        for (int y = top; y < 118; ++y)
            for (int x = 0; x < 5; ++x) {
                const float side = px < SunX ? static_cast<float>(x) / 4.0f : 1.0f - static_cast<float>(x) / 4.0f;
                put(px + x, y, tone(Wood, y == top ? 1.0f : 0.1f + 0.75f * side * side, px + x, y, 0.3f));
            }
        for (int x = -1; x < 6; ++x) put(px + x, top + 5, x % 2 == 0 ? RGB{230, 190, 150} : RGB{160, 112, 100});
        for (int x = -1; x < 6; ++x) put(px + x, top + 6, x % 2 != 0 ? RGB{200, 156, 126} : RGB{120, 78, 82});
    }
    for (std::size_t k = 0; k + 1 < Posts.size(); ++k)
        for (int x = Posts[k] + 5; x < Posts[k + 1]; ++x) {
            const float t = static_cast<float>(x - Posts[k] - 5) / static_cast<float>(Posts[k + 1] - Posts[k] - 5);
            put(x, 104 + static_cast<int>(6.5f * 4.0f * t * (1.0f - t)), x % 3 == 0 ? RGB{150, 100, 92} : RGB{226, 176, 134});
        }
    // A coil of rope on the deck.
    for (int y = -3; y <= 3; ++y)
        for (int x = -6; x <= 6; ++x) {
            const float d = len(static_cast<float>(x) / 6.3f, static_cast<float>(y) / 3.2f);
            if (d < 1.0f)
                put(52 + x, 121 + y, static_cast<int>(d * 4.9f) % 2 == 0 ? RGB{216, 164, 122} : RGB{122, 78, 78});
        }
    // A gull rests on the middle post.
    static constexpr std::array<const char*, 7> Resting{"....ww..", "...wwkw.", "...www.o", ".gwwww..", "ggggww..", "k.gww...", "...o...."};
    for (int y = 0; y < 7; ++y)
        for (int x = 0; x < 8; ++x) {
            const char c = Resting[static_cast<std::size_t>(y)][x];
            if (c != '.')
                put(62 + x, 91 + y,
                    c == 'w'   ? RGB{255, 232, 214}
                    : c == 'g' ? RGB{150, 126, 150}
                    : c == 'o' ? RGB{255, 150, 50}
                               : RGB{40, 28, 44});
        }
}

void AudioMarinaSunsetScene::init_world()
{
    art_.resize(Side, Side);
    sky_ = Evenings[palette_].sky;
    clouds_.assign(static_cast<std::size_t>(CloudW * HorizonY), {});
    for (int y = 0; y < HorizonY; ++y)
        for (int x = 0; x < CloudW; ++x) {
            const float fy = static_cast<float>(y), wrap = static_cast<float>(x) / CloudW;
            const auto field = [fy](float px) { return fbm(px * 0.030f, fy * (0.085f + 0.0012f * fy), 23, 5); };
            const float a = field(static_cast<float>(x)), b = field(static_cast<float>(x - CloudW));
            const float v = a + (b - a) * smoothstep(0.6f, 1.0f, wrap);
            const float below = field(static_cast<float>(x) + 1.0f) - noise(static_cast<float>(x) * 0.09f, (fy + 2.5f) * 0.2f, 24) * 0.12f;
            clouds_[static_cast<std::size_t>(y * CloudW + x)] = {
                smoothstep(0.50f, 0.58f, v) * (1.0f - 0.75f * smoothstep(44.0f, 58.0f, fy)),
                std::clamp(1.0f - (v - 0.50f) * 6.5f + (a - below) * 0.8f, 0.0f, 1.0f)};
        }
    // Two ranges of hills close the bay; a small town sits below the right one.
    land_.assign(static_cast<std::size_t>(HorizonY * Side), RGB{-1, 0, 0});
    for (int x = 0; x < Side; ++x) {
        const float fx = static_cast<float>(x);
        const float distant = 13.0f * smoothstep(58.0f, 112.0f, fx) + 9.0f * smoothstep(24.0f, 0.0f, fx) +
                              3.0f * noise(fx * 0.11f, 0.0f, 31) * smoothstep(52.0f, 70.0f, fx);
        const float nearby = 10.0f * smoothstep(84.0f, 128.0f, fx) + 1.6f * noise(fx * 0.22f, 0.0f, 32) * smoothstep(76.0f, 90.0f, fx);
        for (int y = 0; y < HorizonY; ++y) {
            const float up = static_cast<float>(HorizonY - y);
            const std::size_t i = index(x, y);
            if (up <= nearby)
                land_[i] = up > nearby - 1.0f ? RGB{120, 62, 92} : RGB{72, 40, 82};
            else if (up <= distant)
                land_[i] = up > distant - 1.0f ? RGB{206, 104, 104} : lerp(RGB{152, 78, 112}, RGB{124, 64, 108}, up / 14.0f);
        }
    }
    for (int k = 0; k < 9; ++k) {
        const int x = town_x(k), wide = 3 + k % 3, h = 2 + static_cast<int>(hash(static_cast<std::uint32_t>(k * 5 + 2)) * 3.0f);
        for (int y = HorizonY - h; y < HorizonY; ++y)
            for (int w = 0; w < wide && x + w < Side; ++w) land_[index(x + w, y)] = w == 0 ? RGB{236, 160, 124} : RGB{142, 86, 108};
        for (int w = 0; w < wide && x + w < Side; ++w)
            land_[index(x + w, HorizonY - h - 1)] = k % 2 == 0 ? RGB{176, 68, 74} : RGB{112, 52, 86};
    }
    paint_jetty();
    gulls_.clear();
    gulls_.reserve(8);
    gulls_.push_back({96.0f, 22.0f, -7.0f, 0.0f, 3.6f});
    gulls_.push_back({107.0f, 28.0f, -7.4f, 2.0f, 2.8f});
    sail_ = 0.30f;
}

// A pixel of something afloat, and its broken mirror image below the waterline.
void AudioMarinaSunsetScene::plot(int x, int y, int waterline, const RGB& c)
{
    art_.set(x, y, c);
    const int my = 2 * waterline - y + 1;
    if (y > waterline || my >= Side || my <= waterline)
        return;
    const int sx =
        x + static_cast<int>(std::lround(rowShift_[static_cast<std::size_t>(my)] * (0.35f + 0.022f * static_cast<float>(my - waterline))));
    if ((my * 5 + static_cast<int>(time_ * 2.0f)) % 7 != 0)
        art_.mix(sx, my, c * 0.8f, 0.62f - 0.0065f * static_cast<float>(my - waterline));
}

void AudioMarinaSunsetScene::draw_yacht(float fx, int waterline, float size, int mast, const RGB& hull, float phase, float light)
{
    const float bass = spectrum_.band(0.0f, 0.2f);
    const float roll = std::sin(bob_ * 0.8f + phase) * (0.022f + 0.022f * bass);
    const int wl = waterline + static_cast<int>(std::lround(std::sin(bob_ + phase) * (0.35f + 0.65f * bass)));
    const int half = static_cast<int>(13.0f * size), deep = static_cast<int>(5.0f * size);
    const int cx = static_cast<int>(fx);
    const RGB sun{255, 206, 146}, shade{72, 46, 84};
    // Hull: a raked bow to the left, lit by the low sun.
    for (int y = 0; y <= deep; ++y) {
        const int bow = half - (y * 5) / (deep + 1), stern = half - 2 - y / 3;
        for (int x = -bow; x <= stern; ++x) {
            const float t = static_cast<float>(x + bow) / static_cast<float>(bow + stern);
            RGB c = lerp(hull, shade, 0.12f + 0.62f * t);
            if (y == 0)
                c = lerp(sun, RGB{190, 130, 130}, t);
            else if (y == deep)
                c = RGB{54, 26, 50};
            else if (y == 2 && deep > 4)
                c = lerp(RGB{228, 92, 72}, RGB{120, 50, 80}, t);
            plot(cx + x, wl - deep + y, wl, c);
        }
    }
    // Cabin with two lit portholes.
    const int deck = wl - deep;
    const int roof = std::max(2, static_cast<int>(3.6f * size));
    for (int y = 1; y <= roof; ++y)
        for (int x = -half / 4 + y / 2; x <= half / 2; ++x)
            plot(cx + x, deck - y, wl,
                 y == roof ? RGB{255, 214, 170}
                           : lerp(RGB{232, 184, 160}, RGB{128, 88, 116}, static_cast<float>(x + half / 4) / static_cast<float>(half)));
    for (int k = 0; k < 2; ++k)
        for (int x = 0; x < 2; ++x)
            plot(cx + k * 4 + x, deck - std::max(1, roof - 2), wl, lerp(RGB{150, 84, 60}, RGB{255, 220, 120}, light));
    // Mast, boom with the furled sail, spreaders and stays.
    const int foot = deck - roof;
    const float mx = static_cast<float>(cx) - 1.0f, topX = mx + roll * static_cast<float>(mast), topY = static_cast<float>(foot - mast);
    const RGB rope{112, 66, 96};
    const auto stay = [&](int x, int y) { art_.mix(x, y, rope, 0.45f); };
    trace(topX, topY + 1.0f, static_cast<float>(cx - half), static_cast<float>(deck), stay);
    trace(topX, topY + 1.0f, static_cast<float>(cx + half - 3), static_cast<float>(deck), stay);
    trace(mx, static_cast<float>(foot), topX, topY, [&](int x, int y) {
        plot(x, y, wl, RGB{255, 198, 150});
        if (size > 0.9f)
            plot(x + 1, y, wl, RGB{104, 60, 86});
    });
    for (int x = -3; x <= 3; ++x)
        plot(static_cast<int>(mx + roll * static_cast<float>(mast) * 0.6f) + x, foot - mast * 3 / 5, wl, RGB{190, 122, 116});
    for (int x = 1; x <= half - 3; ++x) {
        plot(cx + x, foot - 2, wl, lerp(RGB{255, 226, 190}, RGB{180, 128, 146}, static_cast<float>(x) / static_cast<float>(half)));
        plot(cx + x, foot - 1, wl, x % 4 == 0 ? RGB{120, 70, 96} : RGB{206, 150, 144});
    }
    // Masthead light follows the music.
    glow(art_, topX + 0.5f, topY, 3.0f + 2.0f * light, RGB{255, 180, 90} * (0.35f + 0.5f * light));
    art_.set(static_cast<int>(topX), static_cast<int>(topY) - 1, RGB{255, 236, 180});
}

bool AudioMarinaSunsetScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (art_.px.empty())
        init_world();
    spectrum_.update(audio, dt, 0.08f, 0.40f);

    const float kickF = feature(audio, AudioProtocol::Feature::Kick);
    const float hat = feature(audio, AudioProtocol::Feature::Hihat);
    const float bass = spectrum_.band(0.0f, 0.2f);
    if (events_.beatHit)
        beat_.hit(0.5f + 0.5f * kickF);
    if (events_.onsetHit && kickF > 0.35f)
        kick_.hit(kickF);
    if (events_.onsetHit && hat > 0.3f && rnd() < 0.18f * gullRate_->get() && gulls_.size() < 6)
        gulls_.push_back({Side + 6.0f, 8.0f + 26.0f * rnd(), -(6.0f + 6.0f * rnd()), rnd() * Tau, 2.6f + 1.6f * rnd()});
    if (events_.dropHit)
        drop_.hit();
    if (events_.dropHit || events_.sectionHit)
        palette_ = (palette_ + 1) % Evenings.size();
    beat_.decay(dt, 0.45f);
    kick_.decay(dt, 0.35f);
    drop_.decay(dt, 2.5f);
    const float ease = 1.0f - std::exp(-dt / 4.0f);
    for (std::size_t k = 0; k < sky_.size(); ++k) sky_[k] = lerp(sky_[k], Evenings[palette_].sky[k], ease);
    bob_ += dt * (1.1f + bass * 1.2f);
    sail_ += dt * 0.0045f;  // the sailing boat needs almost four minutes to cross the bay
    if (sail_ > 1.0f)
        sail_ -= 1.0f;
    for (auto& g : gulls_) {
        g.x += g.vx * dt;
        g.flap += dt * (5.0f + 2.0f * spectrum_.level);
        g.y += std::sin(g.flap * 0.25f) * dt * 2.0f;
    }
    std::erase_if(gulls_, [](const Gull& g) { return g.x < -8.0f; });

    // --- sky: layered dusk colours, slow clouds lit from below, the low sun ---
    swell_ += (0.10f * beat_.v + 0.16f * drop_.v - swell_) * (1.0f - std::exp(-dt / 0.35f));
    const RGB sunLight{255, 176, 96};
    const RGB shadow = lerp(sky_[1], sky_[2], 0.35f), lit = lerp(sky_[3], RGB{255, 226, 170}, 0.35f);
    const int drift = static_cast<int>(time_ * 0.7f);
    for (int y = 0; y < HorizonY; ++y) {
        const float t = static_cast<float>(y) / (HorizonY - 1);
        const RGB row = gradient(sky_, t);
        const float dy = (static_cast<float>(y) + 0.5f - SunY) / 40.0f;
        const float low = 0.35f + 0.65f * t;
        for (int x = 0; x < Side; ++x) {
            const std::size_t i = index(x, y);
            if (land_[i].r >= 0.0f) {
                art_.px[i] = land_[i];
                continue;
            }
            const float dx = (static_cast<float>(x) + 0.5f - SunX) / 56.0f;
            const float nearby = std::max(0.0f, 1.0f - dx * dx - dy * dy);
            const Cloud& c = clouds_[static_cast<std::size_t>(y * CloudW + ((x + drift) & (CloudW - 1)))];
            const RGB cloud = lerp(shadow, lit, c.light * low * (0.62f + 0.38f * nearby));
            const RGB p = lerp(row, cloud, c.cover * 0.85f);
            art_.px[i] = p + sunLight * (nearby * nearby * (0.24f + swell_));
        }
    }
    for (int y = static_cast<int>(SunY - SunR); y < HorizonY; ++y)
        for (int x = static_cast<int>(SunX - SunR); x <= static_cast<int>(SunX + SunR); ++x) {
            const float dx = static_cast<float>(x) + 0.5f - SunX, dy = static_cast<float>(y) + 0.5f - SunY;
            const float a = std::clamp(SunR + 0.5f - len(dx, dy), 0.0f, 1.0f);
            // A thin band of cloud crosses the disc.
            const bool bar = (y == 53 && x > 34) || (y == 57 && x < 49);
            if (a > 0.0f)
                art_.mix(x, y, bar ? sky_[3] : lerp(RGB{255, 246, 196}, RGB{255, 206, 112}, (dy + SunR) / (2.0f * SunR)), a);
        }
    // Town windows wink on with the middle of the spectrum.
    for (int k = 0; k < 9; ++k) {
        const int x = town_x(k) + 2;
        const float level = spectrum_.value[static_cast<std::size_t>(8 + k * 2)];
        art_.set(x, HorizonY - 2, lerp(RGB{190, 110, 80}, RGB{255, 236, 150}, 0.25f + 0.75f * level));
    }

    // --- water: the sky upside down in darker tones, crossed by flat wavelets ---
    for (int y = HorizonY; y < Side; ++y) {
        const float t = static_cast<float>(y - HorizonY) / (Side - HorizonY), fy = static_cast<float>(y);
        rowShift_[static_cast<std::size_t>(y)] =
            std::sin(fy * 1.7f - time_ * 1.3f) * (0.8f + 1.8f * t) + std::sin(fy * 0.71f + time_ * 0.8f) * 1.4f * t;
        const RGB distant = lerp(sky_[3], RGB{90, 50, 90}, 0.30f), mid = lerp(sky_[2], RGB{40, 32, 84}, 0.52f),
                  deep = lerp(sky_[1], RGB{16, 22, 62}, 0.62f);
        const std::array<RGB, 3> stops{distant, mid, deep};
        const RGB base = gradient(stops, std::sqrt(t) * 0.9f + t * 0.1f);
        const RGB crest = lerp(base, sky_[3], 0.34f - 0.12f * t), trough = base * 0.80f;
        // Wavelets: runs of light and dark whose length grows towards the viewer.
        const int run = 3 + static_cast<int>(t * 9.0f);
        const float slide =
            time_ * (0.5f + 1.5f * t) * (y % 2 == 0 ? 1.0f : -0.7f) + hash(static_cast<std::uint32_t>(y * 911)) * 64.0f + 256.0f;
        const int offset = static_cast<int>(slide);
        for (int x = 0; x < Side; ++x) {
            const float h = hash(static_cast<std::uint32_t>((x + offset) / run) * 2654435u + static_cast<std::uint32_t>(y) * 7919u);
            art_.px[index(x, y)] = h > 0.80f ? crest : h < 0.20f ? trough : base;
        }
        // Sun path: separate glints, dense below the sun, scattered further out.
        // Every distance listens to its own part of the spectrum.
        const float level = spectrum_.value[static_cast<std::size_t>((1.0f - t) * 23.0f)];
        const float reach = 6.0f + 15.0f * t + (3.0f + 9.0f * t) * level;
        const int glints = 5 + static_cast<int>(3.0f * t);
        for (int g = 0; g < glints; ++g) {
            const std::uint32_t cell = static_cast<std::uint32_t>(y * 53 + g * 211);
            const float tick = time_ * (0.45f + 0.35f * hash(cell + 5)) + hash(cell) * 9.0f;
            const std::uint32_t turn = static_cast<std::uint32_t>(tick);
            const float life = 1.0f - std::fabs(2.0f * (tick - static_cast<float>(turn)) - 1.0f);
            const float side = hash(cell + turn * 977u) + hash(cell + turn * 389u + 7u) - 1.0f;  // gathers in the middle
            const float off = std::fabs(side);
            const int half = static_cast<int>((1.0f + 3.6f * t) * (1.25f - 0.8f * off));
            const int cx = static_cast<int>(SunX + side * reach);
            const float a =
                std::min(1.0f, life * 2.0f) * (1.0f - 0.55f * off) * (0.72f + 0.20f * kick_.v + 0.2f * level) * (1.0f - 0.25f * t);
            const RGB c = lerp(RGB{255, 238, 176}, sky_[3], off * 0.8f + 0.25f * t);
            for (int x = cx - half; x <= cx + half; ++x) art_.mix(x, y, c, a);
        }
    }
    for (int x = 0; x < Side; ++x) art_.mix(x, HorizonY, lerp(sky_[4], sky_[3], 0.4f), 0.45f);

    // --- the sailing boat out in the bay ---
    if (boat_->get()) {
        const int bx = static_cast<int>(-14.0f + sail_ * (Side + 28.0f));
        const int wl = 68 + static_cast<int>(std::lround(std::sin(bob_ * 0.7f) * 0.6f));
        for (int y = 0; y < 21; ++y) {
            const int main = 1 + y / 2, jib = y > 4 ? (y - 4) * 7 / 16 : 0;
            for (int x = 1; x <= main; ++x)
                plot(bx + x, wl - 24 + y, wl,
                     lerp(RGB{255, 214, 158}, RGB{206, 104, 96}, static_cast<float>(x) / 11.0f + (y % 6 == 0 ? 0.25f : 0.0f)));
            for (int x = 1; x <= jib; ++x)
                plot(bx - x, wl - 24 + y, wl, lerp(RGB{236, 130, 98}, RGB{255, 224, 170}, static_cast<float>(x) / 8.0f));
            plot(bx, wl - 24 + y, wl, RGB{84, 42, 66});
        }
        for (int y = 0; y < 3; ++y)
            for (int x = -9 + y * 2; x <= 11 - y; ++x) plot(bx + x, wl - 2 + y, wl, y == 0 ? RGB{240, 170, 126} : RGB{70, 34, 62});
    }

    // --- yachts at the pontoon ---
    const auto lamp = [&](float a, float b) { return std::clamp(0.35f + 0.65f * spectrum_.band(a, b) + 0.2f * beat_.v, 0.0f, 1.0f); };
    draw_yacht(117.0f, 77, 0.75f, 34, RGB{196, 82, 86}, 0.0f, lamp(0.45f, 0.65f));
    draw_yacht(91.0f, 84, 1.0f, 46, RGB{252, 226, 206}, 1.9f, lamp(0.2f, 0.4f));
    draw_yacht(115.0f, 98, 1.3f, 58, RGB{92, 116, 168}, 3.7f, lamp(0.0f, 0.2f));

    // --- gulls ---
    for (const auto& g : gulls_) {
        const float w = std::sin(g.flap) * g.size * 0.45f;
        const RGB wing{84, 48, 84};
        stroke(art_, g.x, g.y, g.x - g.size, g.y - w - 0.6f, wing);
        stroke(art_, g.x, g.y, g.x + g.size, g.y - w - 0.6f, wing);
    }

    // --- jetty in the foreground ---
    for (std::size_t i = static_cast<std::size_t>(88 * Side); i < Pixels; ++i)
        if (frontMask_[i])
            art_.px[i] = front_.px[i];
    present(art_, buf_, canvas);
    return true;
}

SceneDescriptor AudioMarinaSunsetScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "marina";
    d.tags = {"music", "sunset", "sea", "fits:dawn", "fits:dusk", "calm", "scenery", "audio-reactive", "beat-driven", "music-showcase", "style:chill",
              "style:acoustic"};
    d.intensity = 0.30f;
    d.motion = 0.30f;
    d.music_affinity = 0.9f;
    d.performance_cost = 0.40f;
    return d;
}
}  // namespace Scenes
