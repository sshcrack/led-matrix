#include "AmbientMusicScenes.h"
#include "kit/GenreVistaKit.h"
#include "kit/SceneryKit.h"

namespace Scenes {
using namespace AudioKit;
using namespace SceneryKit;

namespace {
constexpr int ShoreY = 50;  // waterline of the far shore
constexpr float MoonX = 82.0f, MoonY = 17.0f, MoonR = 8.5f;
// Dark plains on the moon: offset from its centre and radius.
constexpr std::array<std::array<float, 3>, 6> Maria{
    {{-3.2f, -2.6f, 2.5f}, {0.4f, -3.9f, 1.6f}, {-4.4f, 1.2f, 1.7f}, {2.9f, -0.6f, 1.5f}, {1.2f, 4.2f, 1.2f}, {-1.4f, 1.9f, 0.9f}}};
constexpr float Flat = 0.36f;  // circles on the water, seen from the bank

// Size of things on the water: small below the far shore, full at the bank.
float nearness(float y)
{
    return 0.28f + 0.72f * (y - ShoreY) / (Side - ShoreY);
}

RGB blend4(const Environment::Look& L, const RGB& spring, const RGB& summer, const RGB& autumn, const RGB& winter)
{
    return spring * L.spring + summer * L.summer + autumn * L.autumn + winter * L.winter;
}

// How much of the moon the weather hides.
float veil(const Environment::Look& L)
{
    return std::clamp(L.overcast * 0.95f + L.rain * 0.5f + L.snow * 0.5f, 0.0f, 1.0f);
}
}  // namespace

AudioPondScene::AudioPondScene()
{
    Environment::Adapt adapt;
    adapt.time = false;  // the moonlit reflection and the fireflies make it a night scene
    adapt.season_variants = {Environment::Season::Autumn, Environment::Season::Winter};
    adapt.weather_variants = {Environment::Weather::Rain, Environment::Weather::Snow, Environment::Weather::Fog};
    env_ = std::make_unique<Environment::SceneEnvironment>(
        Environment::Defaults{Environment::TimeOfDay::Night, Environment::Weather::Clear, Environment::Season::Summer}, adapt);
}

void AudioPondScene::register_properties()
{
    add_property(sensitivity_);
    add_property(rain_);
    add_property(damping_);
    for (const auto& p : env_->properties()) add_property(p);
}

void AudioPondScene::initialize(int width, int height)
{
    AmbientMusicScene::initialize(width, height);
    leaves_.clear();
    rings_.clear();
    builtFor_.fill(-1);
    env_->snap();
}

void AudioPondScene::plant()
{
    art_.resize(Side, Side);
    scene_.resize(Side, Side);
    bank_.resize(Side, Side);
    pads_ = {{31.0f, 69.0f, 9.0f, 0.4f, 0},   {47.0f, 74.0f, 10.0f, 2.4f, 2}, {20.0f, 80.0f, 11.0f, 5.2f, 0},
             {41.0f, 88.0f, 13.0f, 1.0f, 1},  {60.0f, 97.0f, 12.0f, 3.7f, 0}, {113.0f, 78.0f, 10.0f, 2.9f, 0},
             {104.0f, 91.0f, 13.0f, 0.2f, 1}, {118.0f, 98.0f, 12.0f, 4.2f, 0}};
    reeds_.clear();
    for (int k = 0; k < 21; ++k) {
        const std::uint32_t seed = static_cast<std::uint32_t>(k * 23 + 11);
        const bool left = k < 12;
        const float x =
            left ? static_cast<float>(k) * 2.5f - 1.0f + hash(seed) * 2.0f : 127.0f - static_cast<float>(k - 12) * 2.7f - hash(seed) * 2.0f;
        const float out = left ? x / 30.0f : (127.0f - x) / 26.0f;  // shorter towards the open water
        reeds_.push_back({x, (left ? 58.0f : 44.0f) * (1.0f - 0.55f * out) * (0.75f + 0.35f * hash(seed + 1)),
                          (left ? 1.0f : -1.0f) * (2.0f + 7.0f * hash(seed + 2)), hash(seed + 3) * Tau, k % 3 == 1});
    }
    flies_.clear();
    for (int i = 0; i < 9; ++i) flies_.push_back({rnd() * Side, 40.0f + rnd() * 60.0f, 0, 0, rnd() * Tau});
    rings_.reserve(96);
    leaves_.reserve(24);
    ripple(74.0f, 84.0f, 20.0f, 0.8f);  // open mid-performance
    rings_.back().age = 0.6f;
}

void AudioPondScene::paint_far_shore(const Environment::Look& L)
{
    // A wood on the far shore: a hazy back row, then single trees.
    const float grey = veil(L), snow = L.snow_cover;
    const RGB haze = lerp(blend4(L, RGB{40, 74, 100}, RGB{34, 68, 98}, RGB{92, 62, 92}, RGB{84, 116, 160}), RGB{74, 90, 104},
                          std::max(grey, L.fog) * 0.7f);
    const RGB dark = blend4(L, RGB{26, 62, 58}, RGB{16, 50, 56}, RGB{84, 38, 34}, RGB{40, 58, 88});
    const RGB bright = blend4(L, RGB{196, 134, 160}, RGB{58, 112, 84}, RGB{226, 126, 44}, RGB{120, 148, 186});
    const float bare = L.winter;
    for (int x = 0; x < Side; ++x) {
        const float fx = static_cast<float>(x);
        const int top = 33 + static_cast<int>(6.0f * std::sin(fx * 0.05f + 1.0f) - 6.0f * noise(fx * 0.2f, 0.0f, 3) +
                                              7.0f * std::exp(-std::pow((fx - MoonX) / 20.0f, 2.0f)));
        for (int y = top; y < ShoreY; ++y) scene_.at(x, y) = lerp(haze, haze * 0.72f, static_cast<float>(y - top) / 14.0f);
    }
    struct Tree {
        float x, height, spread;
        bool fir;
    };
    static constexpr std::array<Tree, 9> Trees{{{6, 37, 11, false},
                                                {22, 29, 9, false},
                                                {35, 24, 5, true},
                                                {46, 19, 7, false},
                                                {57, 15, 4, true},
                                                {100, 18, 5, true},
                                                {108, 23, 8, false},
                                                {120, 32, 10, false},
                                                {93, 13, 5, false}}};
    const RGB trunk{34, 28, 40};
    const float hide = L.fog * 0.55f;
    for (std::size_t k = 0; k < Trees.size(); ++k) {
        const auto& t = Trees[k];
        const float top = ShoreY - t.height;
        const auto put = [&](int x, int y, const RGB& c, float a = 1.0f) {
            if (y < ShoreY)
                scene_.mix(x, y, lerp(c, haze, hide), a);
        };
        if (t.fir) {
            for (int y = static_cast<int>(top); y < ShoreY - 1; ++y) {
                const float v = (static_cast<float>(y) - top) / t.height;
                const float half = t.spread * v * (0.72f + 0.28f * static_cast<float>((y - static_cast<int>(top)) % 4) / 3.0f) + 0.4f;
                for (int x = static_cast<int>(t.x - half); x <= static_cast<int>(t.x + half); ++x) {
                    const float light = noise(static_cast<float>(x) * 0.8f, static_cast<float>(y) * 0.8f, 9) +
                                        (static_cast<float>(x) - t.x) / t.spread * 0.25f;
                    RGB c = lerp(RGB{12, 38, 48}, RGB{36, 84, 82}, light);
                    if ((y - static_cast<int>(top)) % 4 >= 2)
                        c = lerp(c, RGB{196, 210, 236}, snow * 0.85f);
                    put(x, y, c);
                }
            }
            continue;
        }
        // Broadleaf: branches first, then leaf masses that thin out to nothing in winter.
        for (int y = static_cast<int>(top + t.height * 0.35f); y < ShoreY; ++y) {
            put(static_cast<int>(t.x), y, trunk);
            put(static_cast<int>(t.x) + 1, y, lerp(trunk, RGB{150, 160, 190}, 0.25f));
        }
        for (int b = 0; b < 9; ++b) {
            const float twig = hash(static_cast<std::uint32_t>(k * 31u + static_cast<std::size_t>(b) * 7u));
            const float side = b % 2 == 0 ? 1.0f : -1.0f,
                        from = top + t.height * (0.74f - 0.060f * static_cast<float>(b) + 0.10f * (twig - 0.5f));
            const float reach = t.spread * (0.95f - 0.07f * static_cast<float>(b)) * (0.7f + 0.5f * twig) * side;
            const bool laden = b % 3 == 0;  // snow only on a few boughs, so the wood stays one dark plane
            trace(t.x, from, t.x + reach, from - t.height * (0.16f + 0.24f * (1.0f - twig)), [&](int x, int y) {
                put(x, y, lerp(trunk, RGB{90, 96, 124}, 0.35f * bare));
                if (laden)
                    put(x, y - 1, RGB{150, 162, 194}, snow * 0.8f);
            });
        }
        const float leafy = 1.0f - bare * 1.05f;
        for (int y = static_cast<int>(top) - 1; y < ShoreY - 3; ++y)
            for (int x = static_cast<int>(t.x - t.spread) - 2; x <= static_cast<int>(t.x + t.spread) + 2; ++x) {
                const float dx = (static_cast<float>(x) + 0.5f - t.x) / t.spread,
                            dy = (static_cast<float>(y) - top - t.height * 0.42f) / (t.height * 0.44f);
                const float rough = noise(static_cast<float>(x) * 0.42f + static_cast<float>(k) * 7.0f, static_cast<float>(y) * 0.45f, 13);
                if (len(dx, dy) + (rough - 0.5f) * 0.75f > 0.98f * std::min(1.0f, leafy * 1.3f) || leafy < 0.1f)
                    continue;
                // Moonlight rests on the upper side facing the moon.
                const float face = (t.x < MoonX ? dx : -dx) * 0.28f - dy * 0.36f;
                RGB c = lerp(dark, bright, std::clamp(0.34f + face + (rough - 0.5f) * 0.9f, 0.0f, 1.0f));
                c = lerp(c, RGB{196, 208, 232}, snow * smoothstep(0.1f, -0.5f, dy + (rough - 0.5f)) * 0.9f);
                put(x, y, c);
            }
    }
    // The shore itself: grass or snow, a dark undercut above the water.
    for (int x = 0; x < Side; ++x) {
        const int h = 2 + static_cast<int>(2.0f * noise(static_cast<float>(x) * 0.18f, 0.0f, 15));
        const RGB grass =
            lerp(blend4(L, RGB{54, 104, 66}, RGB{40, 88, 66}, RGB{136, 88, 44}, RGB{92, 108, 132}), RGB{206, 218, 240}, snow * 0.9f);
        for (int y = ShoreY - h; y < ShoreY; ++y)
            scene_.at(x, y) =
                lerp(y == ShoreY - 1 ? grass * 0.45f : grass * (0.8f + 0.3f * hash(static_cast<std::uint32_t>(x * 7 + y))), haze, hide);
    }
}

void AudioPondScene::paint_bank(const Environment::Look& L)
{
    // The near bank rises in both bottom corners.
    bankMask_.assign(Pixels, 0);
    const RGB low = blend4(L, RGB{20, 48, 36}, RGB{16, 42, 38}, RGB{54, 34, 30}, RGB{38, 48, 70});
    const RGB high = blend4(L, RGB{76, 138, 70}, RGB{60, 118, 66}, RGB{168, 104, 46}, RGB{104, 118, 142});
    for (int x = 0; x < Side; ++x) {
        const float fx = static_cast<float>(x);
        const float left = 104.0f + 0.017f * fx * fx, right = 107.0f + 0.022f * (127.0f - fx) * (127.0f - fx);
        const float edge = std::min(left, right) + 2.0f * noise(fx * 0.3f, 0.0f, 19);
        for (int y = static_cast<int>(edge); y < Side; ++y) {
            const float d = static_cast<float>(y) - edge;
            const float blade = noise(fx * 0.8f, static_cast<float>(y) * 0.35f, 20);
            RGB c = d < 1.0f ? RGB{70, 92, 104} : lerp(low, high, std::clamp(0.62f - d * 0.03f + (blade - 0.5f) * 1.1f, 0.0f, 1.0f));
            const float cover = std::clamp(L.snow_cover * (1.35f - 0.5f * noise(fx * 0.25f, static_cast<float>(y) * 0.3f, 22)), 0.0f, 1.0f);
            c = lerp(c, lerp(RGB{140, 160, 204}, RGB{220, 230, 250}, std::clamp(1.0f - d * 0.05f + (blade - 0.5f) * 0.4f, 0.0f, 1.0f)),
                     cover);
            bank_.at(x, y) = c;
            bankMask_[index(x, y)] = 1;
        }
    }
}

void AudioPondScene::paint_scene(const Environment::Look& L)
{
    // Every weather and season has its own sky: teal summer nights, a violet
    // harvest-moon dusk, icy blue frost, slate rain, lilac snow clouds, pale fog.
    const float grey = veil(L);
    RGB zenith = blend4(L, RGB{16, 38, 84}, RGB{10, 32, 78}, RGB{44, 26, 78}, RGB{26, 52, 116});
    RGB low = blend4(L, RGB{66, 116, 142}, RGB{46, 108, 138}, RGB{186, 92, 92}, RGB{138, 176, 218});
    zenith = lerp(lerp(zenith, RGB{42, 66, 88}, grey), RGB{84, 82, 122}, L.snow * 0.85f);
    low = lerp(lerp(low, RGB{112, 146, 156}, grey), RGB{156, 152, 186}, L.snow * 0.85f);
    zenith = lerp(zenith, RGB{66, 88, 100}, L.fog * 0.85f);
    low = lerp(low, RGB{146, 164, 166}, L.fog * 0.85f);
    const RGB moon = blend4(L, RGB{250, 244, 214}, RGB{252, 244, 208}, RGB{255, 196, 104}, RGB{232, 242, 255});
    const float radius = MoonR + 2.0f * L.autumn;
    const float shown = 1.0f - grey;
    for (int y = 0; y < ShoreY; ++y)
        for (int x = 0; x < Side; ++x) {
            const float fx = static_cast<float>(x), fy = static_cast<float>(y), t = fy / 44.0f;
            RGB c = lerp(zenith, low, t * t * 0.6f + t * 0.4f);
            const float cloud = fbm(fx * 0.035f + 3.0f, fy * 0.11f, 25);
            const float cover = std::max(grey, 0.42f * (1.0f - L.fog));
            c = lerp(c, lerp(zenith, low, std::clamp(0.25f + (cloud - 0.42f) * 3.2f, 0.0f, 1.0f)) * (1.0f + 0.12f * grey),
                     smoothstep(0.50f, 0.62f, cloud) * cover);
            const float star = hash(static_cast<std::uint32_t>(x * 2741 + y * 9973));
            if (star > 0.991f && t < 0.75f)
                c = c + RGB{150, 156, 170} * ((1.0f - t) * shown * (1.0f - L.fog) * (0.5f + 60.0f * (star - 0.991f)));
            const float d = len(fx + 0.5f - MoonX, fy + 0.5f - MoonY);
            const float halo = std::max(0.0f, 1.0f - d / (34.0f + 14.0f * L.fog));
            c = c + moon * (halo * halo * (0.30f * shown + 0.10f) * (1.0f + 0.5f * L.fog));
            const float disc = std::clamp(radius + 0.5f - d, 0.0f, 1.0f) * (L.fog > 0.3f ? 0.62f : 1.0f) * shown;
            if (disc > 0.0f) {
                float grain = 1.0f - 0.08f * d / radius;
                for (const auto& m : Maria)
                    if (len(fx + 0.5f - MoonX - m[0], (fy + 0.5f - MoonY - m[1]) * 1.15f) < m[2])
                        grain = 0.84f;
                c = lerp(c, moon * grain, disc);
            }
            scene_.at(x, y) = c;
        }
    paint_far_shore(L);
    // Resting water: picks up the low sky far away and deepens towards the bank.
    const RGB distant = lerp(low, zenith, 0.35f) * 0.72f;
    const RGB deep = lerp(lerp(blend4(L, RGB{12, 44, 66}, RGB{8, 40, 64}, RGB{38, 26, 58}, RGB{24, 56, 104}), RGB{26, 58, 74}, grey),
                          RGB{62, 84, 94}, L.fog * 0.7f);
    for (int y = ShoreY; y < Side; ++y)
        for (int x = 0; x < Side; ++x) scene_.at(x, y) = lerp(distant, deep, std::sqrt(static_cast<float>(y - ShoreY) / 62.0f));
    // Ice reaches out from the near bank and the far shore in a hard frost.
    const float frost = L.winter * std::max(0.0f, 1.0f - 2.5f * L.snow) * (1.0f - L.rain);
    if (frost > 0.05f)
        for (int y = ShoreY; y < Side; ++y)
            for (int x = 0; x < Side; ++x) {
                const float fx = static_cast<float>(x), fy = static_cast<float>(y);
                const float lane = std::fabs(fx - 74.0f - 5.0f * std::sin(fy * 0.09f)) - (9.0f + 25.0f * (fy - ShoreY) / 78.0f);
                const float ice = lane + 9.0f * (fbm(fx * 0.09f, fy * 0.2f, 35) - 0.5f);
                if (ice < 0.0f)
                    continue;
                const float crack = std::fabs(fbm(fx * 0.06f, fy * 0.17f, 36) - 0.5f);
                RGB c = lerp(RGB{116, 150, 196}, RGB{176, 202, 232}, fbm(fx * 0.05f, fy * 0.3f, 37));
                if (crack < 0.012f)
                    c = RGB{84, 118, 172};
                if (ice < 1.6f)
                    c = RGB{226, 238, 252};
                scene_.at(x, y) = lerp(scene_.at(x, y), c, std::min(1.0f, frost * 1.2f));
            }
    paint_bank(L);
}

void AudioPondScene::ripple(float x, float y, float size, float strength)
{
    if (rings_.size() >= 90)
        return;
    // The old damping property still decides how long rings live.
    const float last = 0.55f + 0.45f * std::clamp((damping_->get() - 0.95f) / 0.035f, 0.0f, 1.3f);
    rings_.push_back({x, y, 0.0f, (0.7f + size * 0.075f) * last, size, strength, 1.0f});
}

void AudioPondScene::draw_water(const Environment::Look& L)
{
    const float shown = 1.0f - veil(L);
    const RGB moon = blend4(L, RGB{240, 238, 208}, RGB{240, 240, 206}, RGB{255, 190, 100}, RGB{214, 232, 255});
    const float frost = L.winter * std::max(0.0f, 1.0f - 2.5f * L.snow) * (1.0f - L.rain);
    const float rough = 1.0f + 1.2f * L.rain + 0.6f * std::fabs(L.wind);
    for (int y = ShoreY; y < Side; ++y) {
        const float t = static_cast<float>(y - ShoreY) / (Side - ShoreY), fy = static_cast<float>(y);
        // Mirror of the far shore, pulled sideways by slow wavelets.
        const float shift =
            (std::sin(fy * 1.31f - time_ * 1.1f) * (0.5f + 2.0f * t) + std::sin(fy * 0.47f + time_ * 0.6f) * 1.6f * t) * rough;
        rowShift_[static_cast<std::size_t>(y)] = shift;
        const int sx = static_cast<int>(std::lround(shift)),
                  sy = std::max(0, ShoreY - 1 - static_cast<int>(static_cast<float>(y - ShoreY) * 0.80f));
        const float mirror = (0.74f - 0.34f * t) * (1.0f - 0.45f * L.rain) * (1.0f - 0.35f * L.fog);
        const int run = 4 + static_cast<int>(t * 10.0f);
        const int slide = static_cast<int>(time_ * (0.6f + 1.4f * t) * (y % 2 == 0 ? 1.0f : -0.8f) +
                                           hash(static_cast<std::uint32_t>(y * 131)) * 64.0f + 512.0f);
        for (int x = 0; x < Side; ++x) {
            const RGB& w = scene_.at(x, y);
            const bool ice = frost > 0.05f && w.r > 80.0f;
            const RGB& m = scene_.at(std::clamp(x + sx, 0, Side - 1), sy);
            RGB c = ice ? lerp(w, m, 0.12f) : lerp(w, m, mirror);
            if (!ice) {
                const float h = hash(static_cast<std::uint32_t>((x + slide) / run) * 7349u + static_cast<std::uint32_t>(y) * 3571u);
                if (h > 0.88f)
                    c = c * 1.22f + RGB{5, 9, 12};
                else if (h < 0.10f)
                    c = c * 0.82f;
            }
            art_.at(x, y) = c;
        }
        // Moon path: single glints that come and go, wider towards the bank.
        if (shown * (1.0f - 0.6f * L.fog) < 0.08f)
            continue;
        const float level = spectrum_.value[static_cast<std::size_t>(4.0f + (1.0f - t) * 20.0f)];
        const float reach = 3.5f + 12.0f * t + 5.0f * t * level;
        for (int g = 0; g < 4; ++g) {
            const std::uint32_t cell = static_cast<std::uint32_t>(y * 67 + g * 193);
            const float tick = time_ * (0.40f + 0.3f * hash(cell + 5)) + hash(cell) * 9.0f;
            const std::uint32_t turn = static_cast<std::uint32_t>(tick);
            const float life = 1.0f - std::fabs(2.0f * (tick - static_cast<float>(turn)) - 1.0f);
            const float side = hash(cell + turn * 977u) + hash(cell + turn * 389u + 7u) - 1.0f;
            const int half = static_cast<int>((1.0f + 3.0f * t) * (1.2f - std::fabs(side)));
            const int cx = static_cast<int>(MoonX + shift * 0.5f + side * reach);
            const float a = std::min(1.0f, life * 2.0f) * (1.0f - 0.6f * std::fabs(side)) * (0.62f + 0.25f * level + 0.15f * beat_.v) *
                            (1.0f - 0.45f * t) * shown * (1.0f - 0.6f * L.fog);
            for (int x = cx - half; x <= cx + half; ++x) art_.mix(x, y, moon, a);
        }
    }
}

void AudioPondScene::draw_rings(const Environment::Look& L)
{
    // Flattened circles: a bright crest with a dark trough inside it.
    const RGB crest =
        lerp(blend4(L, RGB{170, 214, 226}, RGB{160, 214, 228}, RGB{255, 190, 140}, RGB{220, 236, 255}), RGB{190, 208, 214}, veil(L));
    // Rain and mist blur the surface: fainter crests, no fine inner circles.
    const float soft = std::clamp(std::max(L.rain, L.fog), 0.0f, 1.0f);
    const bool icy = L.winter * (1.0f - L.snow) * (1.0f - L.rain) > 0.05f;  // rings stay in the open channel
    for (const auto& r : rings_) {
        const float u = r.age / r.life, scale = nearness(r.y);
        const float fade = (1.0f - u) * (1.0f - u * 0.4f) * r.strength * r.dim * (1.0f - 0.48f * soft);
        const int waves = r.size <= 9.0f ? 1 : soft > 0.5f ? 2 : 3;
        for (int k = 0; k < waves; ++k) {
            const float radius = (r.size * (1.0f - (1.0f - u) * (1.0f - u)) - static_cast<float>(k) * 5.0f) * scale;
            if (radius < 0.7f)
                continue;
            const int n = 10 + static_cast<int>(radius * 5.0f);
            const float step = Tau / static_cast<float>(n), cs = std::cos(step), sn = std::sin(step);
            const float a = fade * (1.0f - 0.28f * static_cast<float>(k));
            float cx = 1.0f, cy = 0.0f;
            for (int i = 0; i < n; ++i) {
                const int x = static_cast<int>(std::floor(r.x + cx * radius)), y = static_cast<int>(std::floor(r.y + cy * radius * Flat));
                if (y > ShoreY && y < Side && x >= 0 && x < Side && !(icy && scene_.at(x, y).r > 80.0f)) {
                    art_.mix(x, y, crest, a * (cy > 0.0f ? 0.80f : 0.55f));
                    if (radius > 4.0f)
                        art_.mix(x, y + (cy > 0.0f ? -1 : 1), RGB{6, 22, 40}, a * 0.35f * (1.0f - soft));
                }
                const float nx = cx * cs - cy * sn;
                cy = cx * sn + cy * cs;
                cx = nx;
            }
        }
        if (r.age < 0.12f && !icy)
            art_.mix(static_cast<int>(r.x), static_cast<int>(r.y) - 1, crest, 0.9f * r.strength * (1.0f - 0.5f * soft));
    }
}

void AudioPondScene::draw_pads(const Environment::Look& L)
{
    const RGB light =
        lerp(blend4(L, RGB{112, 186, 92}, RGB{84, 168, 92}, RGB{204, 148, 52}, RGB{142, 132, 116}), RGB{96, 170, 104}, L.rain * 0.4f);
    const RGB dark = blend4(L, RGB{36, 92, 62}, RGB{24, 78, 62}, RGB{116, 58, 36}, RGB{78, 76, 84});
    const float bloom = std::clamp(L.summer + L.spring * 0.8f, 0.0f, 1.0f) * (1.0f - 0.9f * L.snow_cover);
    for (std::size_t k = 0; k < pads_.size(); ++k) {
        const auto& p = pads_[k];
        if (L.winter > 0.5f && k % 3 != 0)  // most pads die back in winter
            continue;
        const float rx = p.r * nearness(p.y) * 1.12f, ry = rx * Flat;
        const float cy = p.y + 0.5f * std::sin(time_ * 0.9f + p.turn) * (1.0f + beat_.v);
        const float nx = std::cos(p.turn), ny = std::sin(p.turn);
        const RGB own = lerp(light, k % 2 == 0 ? RGB{206, 84, 44} : RGB{176, 170, 60}, L.autumn * 0.55f);
        for (int y = static_cast<int>(cy - ry) - 1; y <= static_cast<int>(cy + ry) + 1; ++y)
            for (int x = static_cast<int>(p.x - rx) - 1; x <= static_cast<int>(p.x + rx) + 1; ++x) {
                const float dx = (static_cast<float>(x) + 0.5f - p.x) / rx, dy = (static_cast<float>(y) + 0.5f - cy) / ry;
                const float d = dx * dx + dy * dy;
                if (d > 1.0f) {
                    if (d < 1.5f && dy > 0.35f)
                        art_.mix(x, y, RGB{5, 18, 32}, 0.55f);  // shadow on the water
                    continue;
                }
                const float along = dx * nx + dy * ny, across = std::fabs(dy * nx - dx * ny);
                if (along > 0.05f && across < along * 0.30f)
                    continue;  // the notch
                RGB c = lerp(own, dark, std::clamp(0.45f + 0.38f * dy - 0.25f * dx * (p.x < MoonX ? 1.0f : -1.0f), 0.0f, 1.0f));
                if (across < 0.07f || (std::fabs(across - std::fabs(along) * 0.9f) < 0.07f && d > 0.08f))
                    c = c * 0.78f;
                if (d > 0.66f && dy < 0.1f)
                    c = lerp(c, RGB{214, 240, 200}, 0.34f);
                c = lerp(c, RGB{218, 228, 248}, L.snow_cover * (d < 0.72f ? 0.88f : 0.25f));
                art_.set(x, y, c);
            }
        if (p.flower == 0 || bloom < 0.1f)
            continue;
        // Lotus seen from the side: pointed petals round a golden heart.
        const float open = p.flower == 1 ? 1.0f : 0.45f;
        const float glowing = 0.82f + 0.10f * beat_.v + 0.12f * spectrum_.band(0.0f, 0.3f);
        const float size = 7.0f * nearness(p.y) + 2.0f;
        const float fx = p.x + rx * 0.15f, base = cy - 0.5f;
        for (int petal = 0; petal < 7; ++petal) {
            const int order = petal % 2 == 0 ? petal / 2 : 6 - petal / 2;  // outer petals first
            const float a = (static_cast<float>(order) - 3.0f) * 0.40f * open;
            const float reach = size * (1.0f - 0.10f * std::fabs(static_cast<float>(order) - 3.0f));
            const RGB pink =
                lerp(RGB{255, 214, 226}, RGB{226, 92, 150}, std::fabs(static_cast<float>(order) - 3.0f) / 3.6f) * (glowing * bloom);
            for (int s = 0; s <= static_cast<int>(reach); ++s) {
                const float t = static_cast<float>(s) / reach, wide = 1.15f * std::sin(std::min(1.0f, t * 1.05f) * Pi) * size / 8.0f;
                const float px = fx + std::sin(a) * reach * t, py = base - std::cos(a) * reach * t * 0.85f;
                for (int w = static_cast<int>(std::floor(px - wide)); w <= static_cast<int>(std::floor(px + wide)); ++w)
                    art_.set(w, static_cast<int>(py), lerp(pink * 0.8f, pink, t));
            }
        }
        if (open > 0.8f)
            for (int x = -1; x <= 1; ++x)
                art_.set(static_cast<int>(fx) + x, static_cast<int>(base - size * 0.30f), RGB{255, 206, 90} * glowing);
    }
}

void AudioPondScene::draw_heron(const Environment::Look& L)
{
    // A heron in the shallows on the right, its mirror image below it. Mostly it
    // stands and watches; now and then it looks round, fishes, preens or wades.
    static constexpr std::array<const char*, 15> Body{"......www..", ".....wwggg.", ".....wggggg", "....wwggggg", "....wggggdg",
                                                      "....wgggddg", ".....ggdddg", "......gddgg", ".......ddgd", ".......l..d",
                                                      ".......l.l.", ".......l.l.", ".......l.l.", ".......l.l.", ".......l.l."};
    using Neck = std::array<const char*, 9>;  // the rows above and beside the breast
    static constexpr Neck Watch{".....kk......", "...kwwww.....", "oooowbww.....", "......ww.....", "......ww.....",
                                ".....ww......", ".....ww......", "......ww.....", "......www...."};
    static constexpr Neck Front{"......k......", ".....www.....", ".....bwb.....", "......o......", "......ww.....",
                                ".....ww......", ".....ww......", "......ww.....", "......www...."};
    static constexpr Neck Round{"......kk.....", ".....wwwwk...", ".....wwbwoooo", ".....ww......", ".....ww......",
                                ".....ww......", ".....ww......", "......ww.....", "......www...."};
    static constexpr Neck Bend{".............", ".............", "...kkww......", "..kwwwww.....", "ooowb.ww.....",
                               "......ww.....", ".....ww......", "......ww.....", "......www...."};
    static constexpr Neck Fish{".............", ".............", ".............", "....wwww.....", "...ww..ww....",
                               "..kww...ww...", "..kbw...ww...", "..ow....ww...", ".oo....www..."};
    static constexpr Neck Preen{".............", ".............", "......www....", ".....wwwwk...", ".....wwbwk...",
                                ".....ww.oo...", ".....ww..o...", "......ww.....", "......www...."};
    enum Act { Still, LookRound, Fishing, Preening, Ruffle, WadeLeft, WadeRight, FacingRight };
    static constexpr std::array<Act, 12> Day{Still,    LookRound, Still,    Fishing, Fishing,   Still,
                                             WadeLeft, Ruffle,    Preening, Still,   WadeRight, FacingRight};
    constexpr float Slot = 3.2f;
    const float clock = time_ / Slot;
    const std::size_t turn = static_cast<std::size_t>(clock), slot = turn % Day.size();
    const float t = (clock - static_cast<float>(turn)) * Slot;
    const Act act = Day[slot], before = Day[(slot + Day.size() - 1) % Day.size()], after = Day[(slot + 1) % Day.size()];
    const bool entering = t < 0.35f && before != act, leaving = t > Slot - 0.35f && after != act;

    const Neck* neck = &Watch;
    if (act == LookRound)
        neck = entering || leaving ? &Front : &Round;
    else if (act == Fishing)
        neck = entering || leaving ? &Bend : &Fish;
    else if (act == Preening)
        neck = entering || leaving ? &Front : &Preen;
    const bool wading = act == WadeLeft || act == WadeRight, flip = act == WadeRight || act == FacingRight;
    if (flip && ((act == WadeRight && entering) || (act == FacingRight && leaving)))
        neck = &Front;

    // Three slow paces out and three back; a leg lifts before each one.
    const int paces = wading ? std::clamp(static_cast<int>((t + 0.1f) / 0.9f), 0, 3) : 3;
    const bool lifted = wading && paces < 3 && t + 0.1f - static_cast<float>(paces) * 0.9f > 0.42f;
    const int out = act == WadeLeft ? paces : act == WadeRight ? 3 - paces : slot > 6 && slot < 10 ? 3 : 0;
    const int left = 91 - 2 * out, foot = 79;
    if (left != heronX_) {
        if (heronX_ != 0)
            ripple(static_cast<float>(left + 11), static_cast<float>(foot), 7.0f, 0.5f);
        heronX_ = left;
    }

    constexpr int W = 19, H = 25;
    std::array<std::array<char, W>, H> grid;
    for (auto& row : grid) row.fill('.');
    const auto cell = [&](int x, int y, char k) { grid[static_cast<std::size_t>(y)][static_cast<std::size_t>(flip ? W - 1 - x : x)] = k; };
    for (int y = 0; y < 15; ++y)
        for (int x = 0; x < 11; ++x) {
            char k = Body[static_cast<std::size_t>(y)][x];
            if (lifted && y > 10 && x == 7)  // the front leg is folded up
                k = '.';
            if (k != '.')
                cell(x + 3, y + 9, k);
        }
    if (lifted) {
        cell(9, 20, 'l');
        cell(8, 21, 'l');
    }
    for (int y = 0; y < 9; ++y)
        for (int x = 0; x < 13; ++x)
            if (const char k = (*neck)[static_cast<std::size_t>(y)][x]; k != '.')
                cell(x + 3, y + 1, k);
    if (act == Ruffle && t > 0.4f && t < 2.2f) {
        // Loose feathers stand up along the back and settle again.
        const bool up = static_cast<int>(t * 5.0f) % 2 == 0;
        for (int k = 0; k < 4; ++k) {
            cell(11 + k - (up ? 0 : 1), 9 + k, 'g');
            cell(up ? 6 : 7, 11 + k, up ? 'w' : 'g');
            cell(14, 12 + k, (k + (up ? 1 : 0)) % 2 == 0 ? 'd' : '.');
        }
    }

    // Pale surroundings get a darker bird with a dark contour, night water a lit one.
    const float pale = std::clamp(std::max({L.winter, L.snow_cover, L.fog * 0.9f}), 0.0f, 1.0f);
    const float dim = 1.0f - 0.15f * veil(L);
    const RGB contour = lerp(RGB{18, 28, 56}, RGB{30, 52, 66}, L.fog);
    const auto body = [&](char k) {
        switch (k) {
            case 'w':
                return lerp(RGB{226, 234, 244} * dim, RGB{250, 252, 255}, pale);
            case 'g':
                return lerp(RGB{128, 152, 184} * dim, RGB{84, 104, 146}, pale);
            case 'd':
                return lerp(RGB{66, 82, 118}, RGB{38, 48, 84}, pale);
            case 'o':
                return RGB{250, 170, 56};
            case 'l':
                return lerp(RGB{190, 148, 92}, RGB{150, 92, 50}, pale);
            default:
                return RGB{26, 32, 52};
        }
    };
    const int top = foot - H + 1;
    if (pale > 0.05f)
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                if (grid[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] != '.')
                    continue;
                const auto solid = [&](int nx, int ny) {
                    if (nx < 0 || ny < 0 || nx >= W || ny >= H)
                        return false;
                    const char k = grid[static_cast<std::size_t>(ny)][static_cast<std::size_t>(nx)];
                    return k != '.' && k != 'l';
                };
                if (solid(x - 1, y) || solid(x + 1, y) || solid(x, y - 1) || solid(x, y + 1))
                    art_.mix(left + x, top + y, contour, 0.85f * pale);
            }
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const char k = grid[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
            if (k == '.')
                continue;
            const RGB c = body(k);
            const int py = top + y, my = 2 * foot - py + 1;
            art_.set(left + x, py, c);
            art_.mix(left + x + static_cast<int>(std::lround(rowShift_[static_cast<std::size_t>(my)])), my, c, 0.36f);
        }
}

void AudioPondScene::draw_reeds(const Environment::Look& L)
{
    const float mid = spectrum_.band(0.25f, 0.6f);
    const RGB root = blend4(L, RGB{22, 58, 40}, RGB{16, 52, 44}, RGB{78, 50, 34}, RGB{74, 72, 80});
    const RGB tip = blend4(L, RGB{128, 190, 94}, RGB{96, 164, 92}, RGB{226, 160, 66}, RGB{176, 164, 146});
    for (std::size_t k = 0; k < reeds_.size(); ++k) {
        const auto& r = reeds_[k];
        const float sway = std::sin(time_ * 1.1f + r.phase) * (1.0f + mid * 3.0f) + L.wind * 3.0f;
        const float inv = 1.0f / r.height;
        for (int s = 0; s < static_cast<int>(r.height); ++s) {
            const float t = static_cast<float>(s) * inv;
            const int x = static_cast<int>(std::floor(r.x + (r.lean + sway) * t * t)), y = Side - 6 - s;
            const RGB c = lerp(root, tip, t * 0.85f + 0.15f * static_cast<float>(k % 2));
            art_.set(x, y, c);
            if (t < 0.6f)
                art_.set(x + 1, y, c * 0.68f);
            if (r.cattail && t > 0.76f && t < 0.93f) {
                art_.set(x - 1, y, RGB{122, 72, 44});
                art_.set(x, y, RGB{168, 104, 60});
                art_.set(x + 1, y, RGB{84, 46, 36});
                if (t > 0.89f)
                    for (int w = -1; w <= 1; ++w) art_.mix(x + w, y, RGB{232, 240, 255}, L.snow_cover);
            }
            else if (!r.cattail && t > 0.94f)
                art_.mix(x, y, RGB{214, 226, 248}, L.snow_cover * 0.8f);
        }
        // A blade that bends over half way up.
        if (!r.cattail) {
            const float side = k % 2 == 0 ? 1.0f : -1.0f, from = r.height * 0.55f;
            const float bx = r.x + (r.lean + sway) * 0.3f;
            for (int s = 0; s < 11; ++s) {
                const float t = static_cast<float>(s) / 10.0f;
                art_.set(static_cast<int>(bx + side * 9.0f * t), Side - 6 - static_cast<int>(from + 8.0f * t - 9.0f * t * t),
                         lerp(root, tip, 0.35f + 0.5f * t));
            }
        }
    }
}

void AudioPondScene::draw_weather(const Environment::Look& L)
{
    // Snow in two depths and thin rain streaks. Every flake keeps its own lane
    // and falls through the picture again and again.
    const auto lane = [this](std::uint32_t seed, float speed) { return hash(seed) * Side + time_ * speed; };
    const int flakes = static_cast<int>(110.0f * L.snow * render_quality_scale());
    for (int k = 0; k < flakes; ++k) {
        const std::uint32_t seed = static_cast<std::uint32_t>(k * 37 + 3);
        const bool nearby = k % 3 == 0;
        const float fall = lane(seed, nearby ? 15.0f + 5.0f * hash(seed + 1) : 8.0f + 4.0f * hash(seed + 1));
        const float drift = hash(seed + 2) * Side + time_ * L.wind * 7.0f + 3.0f * std::sin(time_ * 0.8f + static_cast<float>(k));
        const int x = static_cast<int>(drift) & (Side - 1), y = static_cast<int>(fall) & (Side - 1);
        const RGB white{236, 240, 255};
        art_.mix(x, y, white, nearby ? 1.0f : 0.7f);
        if (nearby) {
            art_.mix(x + 1, y, white, 0.75f);
            art_.mix(x, y + 1, white, 0.6f);
        }
    }
    const int streaks = static_cast<int>(52.0f * std::max(L.rain, L.storm) * render_quality_scale());
    for (int k = 0; k < streaks; ++k) {
        const std::uint32_t seed = static_cast<std::uint32_t>(k * 53 + 7);
        const float fall = lane(seed, 105.0f + 40.0f * hash(seed + 1));
        const int pass = static_cast<int>(fall / Side), y = static_cast<int>(fall) & (Side - 1);
        const int x = static_cast<int>(hash(seed + static_cast<std::uint32_t>(pass) * 911u) * Side);
        const int length = 4 + k % 4;
        for (int s = 0; s < length; ++s)
            art_.mix(x + static_cast<int>(static_cast<float>(s) * L.wind * 0.5f), y + s, RGB{170, 204, 220},
                     0.20f + 0.07f * static_cast<float>(s));
    }
}

bool AudioPondScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (art_.px.empty())
        plant();
    spectrum_.update(audio, dt, 0.07f, 0.32f);
    const auto& L = env_->update(dt);

    // Repaint the still picture only when the weather or season has moved on.
    const auto step = [](float v) { return static_cast<int>(v * 24.0f + 0.5f); };
    const std::array<int, 12> key{step(L.spring),
                                  step(L.summer),
                                  step(L.autumn),
                                  step(L.winter),
                                  step(L.overcast),
                                  step(L.rain),
                                  step(L.snow),
                                  step(L.fog),
                                  step(L.snow_cover),
                                  0,
                                  0,
                                  0};
    if (key != builtFor_) {
        builtFor_ = key;
        paint_scene(L);
    }

    const float kick = feature(audio, AudioProtocol::Feature::Kick);
    const float onset = feature(audio, AudioProtocol::Feature::OnsetStrength);
    const float hihat = feature(audio, AudioProtocol::Feature::Hihat);
    const float amount = rain_->get(), louder = std::min(1.3f, 0.55f + 0.45f * amount);
    const auto place = [&](float& x, float& y) {  // on open water, clear of the reeds
        y = ShoreY + 12.0f + rnd() * 54.0f;
        x = 74.0f + (rnd() - 0.5f) * (44.0f + 40.0f * (y - ShoreY) / 78.0f);
    };
    // Beat rings keep apart, so they stay circles instead of weaving a mesh.
    const auto place_apart = [&](float& x, float& y) {
        for (int attempt = 0; attempt < 5; ++attempt) {
            place(x, y);
            bool free = true;
            for (const auto& r : rings_) free = free && (r.size < 9.0f || len(x - r.x, (y - r.y) / Flat) > 34.0f);
            if (free)
                return;
        }
    };
    float x = 0, y = 0;
    if (amount > 0.0f) {
        if (events_.beatHit) {
            beat_.hit(0.5f + 0.5f * kick);
            place_apart(x, y);
            ripple(x, y, 15.0f + 12.0f * kick, (0.60f + 0.35f * kick) * louder);
        }
        else if (events_.onsetHit && onset > 0.25f) {
            place(x, y);
            ripple(x, y, 5.0f + 5.0f * onset, 0.55f * louder);
        }
        // A drop sends one wide ring across the whole pond.
        if (events_.dropHit) {
            drop_.hit();
            ripple(74.0f, 88.0f, 62.0f, 1.0f);
        }
        drizzle_ += dt * amount * (0.35f + hihat * 2.2f + spectrum_.band(0.6f, 1.0f) * 1.5f);
        while (drizzle_ >= 1.0f) {
            drizzle_ -= 1.0f;
            place(x, y);
            ripple(x, y, 3.0f + rnd() * 2.0f, 0.42f);
        }
    }
    beat_.decay(dt, 0.45f);
    drop_.decay(dt, 2.0f);
    // Real rain patters on the whole pond, big rings stay for the beats.
    patter_ += dt * (L.rain * 24.0f + L.storm * 10.0f) * render_quality_scale();
    while (patter_ >= 1.0f) {
        patter_ -= 1.0f;
        if (rings_.size() < 64)
            ripple(rnd() * Side, ShoreY + 3.0f + rnd() * 70.0f, 3.0f + rnd() * 3.0f, 0.62f);
    }
    // Only the newest large rings stay clear, older ones ease back.
    int large = 0;
    const int clear = std::max(L.rain, L.fog) > 0.5f ? 2 : 4;
    for (std::size_t k = rings_.size(); k-- > 0;) {
        auto& r = rings_[k];
        r.age += dt;
        if (r.size > 9.0f && ++large > clear)
            r.dim += (0.25f - r.dim) * (1.0f - std::exp(-dt / 0.3f));
    }
    std::erase_if(rings_, [](const Ring& r) { return r.age >= r.life; });

    std::copy_n(scene_.px.begin(), static_cast<std::size_t>(ShoreY * Side), art_.px.begin());
    draw_water(L);
    draw_rings(L);

    // Autumn leaves ride the surface.
    leafClock_ += dt * L.autumn * 0.6f;
    static constexpr std::array<RGB, 4> LeafTones{RGB{240, 132, 44}, RGB{232, 178, 62}, RGB{206, 70, 44}, RGB{186, 110, 60}};
    if (L.autumn > 0.5f && leaves_.empty())
        for (int k = 0; k < 14; ++k)
            leaves_.push_back({rnd() * Side, 58.0f + rnd() * 56.0f, rnd() * Tau, LeafTones[static_cast<std::size_t>(k % 4)]});
    if (leafClock_ >= 1.0f) {
        leafClock_ -= 1.0f;
        if (leaves_.size() < 20)
            leaves_.push_back({-3.0f, 58.0f + rnd() * 56.0f, rnd() * Tau, LeafTones[static_cast<std::size_t>(rnd() * 3.99f)]});
    }
    if (L.autumn < 0.05f)
        leaves_.clear();
    for (auto& l : leaves_) {
        const float scale = nearness(l.y);
        l.x += dt * (0.8f + 1.4f * scale);
        l.phase += dt * 0.5f;
        const int half = scale > 0.6f ? 2 : 1, ly = static_cast<int>(l.y + 0.6f * std::sin(l.phase));
        for (int k = -half; k <= half; ++k) {
            art_.set(static_cast<int>(l.x) + k, ly, l.color * (k < 0 ? 0.8f : 1.0f));
            if (half == 2 && std::abs(k) < 2)
                art_.set(static_cast<int>(l.x) + k, ly - 1, l.color * 1.1f);
            art_.mix(static_cast<int>(l.x) + k, ly + 1, RGB{14, 12, 30}, 0.45f);
        }
    }
    std::erase_if(leaves_, [](const Leaf& l) { return l.x > Side + 4.0f; });

    draw_heron(L);
    draw_pads(L);

    // A thin veil over the far shore, and long low banks of mist that drift by.
    if (L.fog > 0.02f) {
        const RGB mist{172, 192, 192};
        for (int by = 22; by < 90; ++by) {
            const float v = 1.0f - std::fabs(static_cast<float>(by) - 50.0f) / 40.0f;
            const float veiled = L.fog * 0.30f * std::max(0.0f, v);
            for (int bx = 0; bx < Side; ++bx) art_.mix(bx, by, mist, veiled);
        }
        struct Bank {
            float start, y, rx, ry, speed;
        };
        static constexpr std::array<Bank, 6> Banks{{{10.0f, 42.0f, 34.0f, 6.0f, 3.2f},
                                                    {105.0f, 47.0f, 42.0f, 7.0f, 4.0f},
                                                    {60.0f, 54.0f, 38.0f, 5.0f, 5.0f},
                                                    {150.0f, 62.0f, 44.0f, 6.0f, 6.2f},
                                                    {30.0f, 73.0f, 40.0f, 5.0f, 7.4f},
                                                    {118.0f, 88.0f, 46.0f, 6.0f, 9.0f}}};
        constexpr float Lap = Side + 96.0f;
        for (std::size_t k = 0; k < Banks.size(); ++k) {
            const auto& b = Banks[k];
            const float cx = fract((b.start + time_ * b.speed) / Lap) * Lap - 48.0f;
            const float cy = b.y + std::sin(time_ * 0.3f + static_cast<float>(k)) * 1.2f;
            // Three overlapping humps make one ragged bank.
            for (int h = -1; h <= 1; ++h) {
                const float hx = cx + static_cast<float>(h) * b.rx * 0.45f, hy = cy + (h == 0 ? -1.5f : 1.0f);
                const float rx = b.rx * (h == 0 ? 0.62f : 0.55f), ry = b.ry * (h == 0 ? 1.15f : 0.8f);
                for (int by = static_cast<int>(hy - ry); by <= static_cast<int>(hy + ry); ++by)
                    for (int bx = std::max(0, static_cast<int>(hx - rx)); bx <= std::min(Side - 1, static_cast<int>(hx + rx)); ++bx) {
                        const float dx = (static_cast<float>(bx) + 0.5f - hx) / rx, dy = (static_cast<float>(by) + 0.5f - hy) / ry;
                        const float a = 1.0f - dx * dx - dy * dy;
                        if (a > 0.0f)
                            art_.mix(bx, by, mist, L.fog * 0.50f * a);
                    }
            }
        }
    }
    for (std::size_t i = static_cast<std::size_t>(100 * Side); i < Pixels; ++i)
        if (bankMask_[i])
            art_.px[i] = bank_.px[i];
    draw_reeds(L);

    draw_weather(L);

    // Fireflies on warm, dry nights; they glow with the high notes.
    const float treble = spectrum_.band(0.55f, 1.0f);
    const float warm = std::clamp(L.summer + L.spring * 0.4f, 0.0f, 1.0f) * (1.0f - L.rain) * (1.0f - L.snow) * (1.0f - 0.7f * L.fog);
    if (warm > 0.05f)
        for (auto& f : flies_) {
            f.vx += (std::sin(time_ * 0.7f + f.phase * 3.0f) * 6.0f - f.vx) * dt;
            f.vy += (std::cos(time_ * 0.5f + f.phase * 2.0f) * 4.0f - f.vy) * dt;
            f.x += f.vx * dt;
            f.x -= Side * std::floor(f.x / Side);
            f.y = std::clamp(f.y + f.vy * dt, 34.0f, 108.0f);
            const float pulse = std::clamp(0.35f + treble * 0.8f + 0.4f * std::sin(time_ * 1.8f + f.phase * 5.0f), 0.0f, 1.0f) * warm;
            glow(art_, f.x, f.y, 4.0f, RGB{140, 200, 60} * (0.5f * pulse));
            art_.mix(static_cast<int>(f.x), static_cast<int>(f.y), RGB{240, 255, 150}, pulse);
        }
    if (L.flash > 0.01f)
        for (auto& p : art_.px) p = p + RGB{60, 66, 80} * L.flash;

    present(art_, buf_, canvas);
    return true;
}

SceneDescriptor AudioPondScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "pond";
    d.tags = {"music",          "water", "nature",         "night",       "fits:dusk",      "fits:night",   "fits:rain",
              "audio-reactive", "calm",  "music-showcase", "style:chill", "style:acoustic", "drop-reactive"};
    d.intensity = 0.35f;
    d.motion = 0.45f;
    d.music_affinity = 0.9f;
    d.performance_cost = 0.35f;
    env_->add_variants(d);
    return d;
}
}  // namespace Scenes
