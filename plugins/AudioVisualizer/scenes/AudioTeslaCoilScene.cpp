#include <array>

#include "GenreVistaScenes.h"
#include "kit/FigureKit.h"

// A vaulted laboratory at night with one giant Tesla coil. A professor conducts
// the lightning; the bolts are the only strong light and fall on everything.

namespace Scenes {
using namespace AudioKit;

namespace {
// Pinhole camera in the hall: x right, y up from the eye, z into the picture.
constexpr float EyeX = 60.0f, EyeY = 82.0f, Focal = 100.0f;
constexpr float FloorY = -1.7f, HallHalf = 5.4f, Spring = 3.0f, EndZ = 19.0f, Bay = 2.9f;
constexpr float CoilX = 73.0f, CoilTop = 37.0f, CoilBase = 114.0f;
constexpr float TorusRx = 25.0f, TorusRy = 7.5f;
constexpr Vec Light3{0.65f, 2.3f};
constexpr float LightZ = 5.2f;

struct Target {
    float x, y;
    int coil;  // needs this many coils in the hall
};
constexpr std::array<Target, 8> Targets{{{119.0f, 58.0f, 0},
                                         {12.0f, 45.0f, 0},
                                         {36.0f, 9.0f, 0},
                                         {105.0f, 10.0f, 0},
                                         {101.0f, 117.0f, 0},
                                         {41.0f, 72.0f, 2},
                                         {98.0f, 71.0f, 3},
                                         {57.0f, 73.0f, 4}}};
constexpr RGB Copper{236, 128, 62}, Brass{232, 178, 84}, Steel{176, 184, 206};
}  // namespace

void AudioTeslaCoilScene::register_properties()
{
    add_property(sensitivity_);
    add_property(timing_.bpm);
    coils_->description("One big coil; every further one is a smaller coil at the back of the hall.");
    add_property(coils_);
    add_property(arcRate_);
}

// Paints a coil into both pictures. size 1 is the big one.
void AudioTeslaCoilScene::paint_coil(float cx, float base, float size)
{
    const bool hero = size > 0.9f;
    auto put = [&](int x, int y, const RGB& c, float lamp, float light) {
        if (!hall_.inside(x, y))
            return;
        hall_.at(x, y) = RGB{c.r * 0.92f, c.g * 0.90f, c.b * 1.08f} * lamp;
        lit_.at(x, y) = c * light;
    };
    auto disc = [&](float px, float py, float rx, float ry, auto&& shade) {
        for (int y = static_cast<int>(py - ry) - 1; y <= static_cast<int>(py + ry) + 1; ++y)
            for (int x = static_cast<int>(px - rx) - 1; x <= static_cast<int>(px + rx) + 1; ++x) {
                const float u = (x + 0.5f - px) / rx, v = (y + 0.5f - py) / ry;
                if (u * u + v * v <= 1.0f)
                    shade(x, y, u, v);
            }
    };
    const float height = (CoilBase - CoilTop) * size, top = base - height;
    // Plinth: a round oak drum with brass bands.
    const float prx = 27.0f * size, pry = 6.0f * size, ph = 9.0f * size;
    for (int y = static_cast<int>(base - ph); y <= static_cast<int>(base + pry); ++y)
        for (int x = static_cast<int>(cx - prx); x <= static_cast<int>(cx + prx); ++x) {
            const float u = (x + 0.5f - cx) / prx;
            if (std::fabs(u) > 1.0f)
                continue;
            const float bow = std::sqrt(1.0f - u * u) * pry, down = y + 0.5f - (base - ph + bow);
            if (down < 0.0f || down > ph)
                continue;
            const bool band = down < 1.6f * size || down > ph - 1.6f * size;
            const float round = 0.35f + 0.65f * std::sqrt(std::max(0.0f, 1.0f - (u + 0.35f) * (u + 0.35f)));
            const bool joint = hero && static_cast<int>(std::asin(u) * 12.0f + 40.0f) !=
                                           static_cast<int>(std::asin(std::max(-1.0f, u - 0.03f)) * 12.0f + 40.0f);
            put(x, y, band ? Brass : RGB{146, 78, 46}, (joint && !band ? 0.18f : 0.34f) * round, (joint && !band ? 0.25f : 0.55f) * round);
        }
    disc(cx, base - ph, prx, pry, [&](int x, int y, float u, float v) {
        const float r = len(u, v);
        put(x, y, r > 0.93f ? Brass : RGB{168, 96, 58}, 0.34f, 0.80f - 0.25f * v);
    });
    // Primary: a flat cone of thick copper pipe on ceramic posts.
    if (hero)
        for (const float px : {-20.0f, -7.0f, 7.0f, 20.0f})
            for (int y = static_cast<int>(base) - 19; y < static_cast<int>(base) - 6; ++y)
                for (int x = -1; x <= 1; ++x)
                    put(static_cast<int>(cx + px) + x, y + (std::fabs(px) < 10.0f ? 3 : 0), RGB{236, 226, 214}, y % 3 == 0 ? 0.2f : 0.42f,
                        y % 3 == 0 ? 0.4f : 0.8f);
    const int turns = hero ? 5 : 3;
    for (int t = 0; t < turns; ++t) {
        const float r = (22.0f - 2.3f * static_cast<float>(t)) * size, cy = base - (13.0f + 2.4f * static_cast<float>(t)) * size;
        const float thick = std::max(0.62f, 1.05f * size);
        for (int x = static_cast<int>(cx - r); x <= static_cast<int>(cx + r); ++x) {
            const float u = (x + 0.5f - cx) / r;
            if (std::fabs(u) > 1.0f)
                continue;
            const float bow = std::sqrt(1.0f - u * u) * r * 0.24f;
            const float shine =
                0.45f + 0.55f * std::exp(-(u + 0.4f) * (u + 0.4f) * 9.0f) + 0.3f * std::exp(-(u - 0.55f) * (u - 0.55f) * 20.0f);
            for (int y = static_cast<int>(std::floor(cy + bow - thick)); y <= static_cast<int>(std::floor(cy + bow + thick)); ++y) {
                const float v = (y + 0.5f - cy - bow) / thick;
                if (std::fabs(v) <= 1.0f)
                    put(x, y, Copper, 0.42f * shine * (0.8f - 0.4f * v), 0.95f * shine * (0.85f - 0.45f * v));
            }
        }
    }
    // Secondary: a tall winding of fine wire, brighter towards the top.
    const float hw = 8.4f * size, w0 = top + 5.0f * size, w1 = base - 20.0f * size;
    for (int y = static_cast<int>(w0); y < static_cast<int>(w1); ++y)
        for (int x = static_cast<int>(cx - hw); x <= static_cast<int>(cx + hw); ++x) {
            const float u = (x + 0.5f - cx) / hw, t = (y - w0) / (w1 - w0);
            if (std::fabs(u) > 1.0f)
                continue;
            const float bow = std::sqrt(1.0f - u * u) * 1.6f * size;
            const float shade =
                0.30f + 0.55f * std::exp(-(u + 0.42f) * (u + 0.42f) * 5.0f) + 0.24f * std::exp(-(u - 0.7f) * (u - 0.7f) * 18.0f);
            const int row = static_cast<int>(y + 0.5f - bow);
            const bool collar = hero && (t < 0.045f || t > 0.95f || std::fabs(t - 0.5f) < 0.022f);
            const float wire = hero ? (row % 3 == 0 ? 0.52f : row % 3 == 1 ? 1.10f : 0.88f) : (y % 2 ? 1.0f : 0.72f);
            put(x, y, collar ? Brass : Copper, (0.50f - 0.12f * t) * shade * (collar ? 1.0f : wire),
                (1.18f - 0.62f * t) * shade * (collar ? 1.1f : wire));
        }
    // Neck and the polished torus.
    for (int y = static_cast<int>(top); y < static_cast<int>(w0) + 1; ++y)
        for (int x = static_cast<int>(cx - 3 * size); x <= static_cast<int>(cx + 3 * size); ++x) put(x, y, Steel, 0.2f, 0.4f);
    const float rx = TorusRx * size, ry = TorusRy * size;
    disc(cx, top, rx, ry, [&](int x, int y, float u, float v) {
        // Horizon of a chrome ring: bright sky half, dark band, floor light below.
        const float edge = std::sqrt(1.0f - u * u), h = v / std::max(0.05f, edge);
        float s = h < -0.55f ? 0.75f : h < -0.1f ? 1.0f : h < 0.18f ? 0.34f : h < 0.62f ? 0.56f : 0.36f;
        s *= 0.72f + 0.28f * edge;
        if (h < 0.1f)
            s += 0.65f * std::max(0.0f, 1.0f - std::fabs(u + 0.5f) * 7.0f);
        put(x, y, Steel, 0.46f * s, 1.05f * s);
        if (hero && h > 0.2f && h < 0.7f)  // copper mirrored in its belly
            hall_.at(x, y) = hall_.at(x, y) + Copper * (0.16f * (1.0f - u * u));
    });
    if (hero)
        disc(cx, top - 3.4f, rx * 0.48f, ry * 0.30f,
             [&](int x, int y, float, float v) { put(x, y, Steel, v < -0.2f ? 0.14f : 0.24f, v < -0.2f ? 0.25f : 0.5f); });
}

void AudioTeslaCoilScene::build_hall()
{
    hall_.resize(128, 128);
    lit_.resize(128, 128);
    plasma_.assign(128 * 128, 0.0f);
    for (int py = 0; py < 128; ++py)
        for (int px = 0; px < 128; ++px) {
            const float dx = (px + 0.5f - EyeX) / Focal, dy = (EyeY - py - 0.5f) / Focal;
            // Nearest of floor, side walls, barrel vault and end wall.
            float z = EndZ;
            enum { End, Floor, Wall, Vault } part = End;
            if (dy < 0.0f && FloorY / dy < z)
                z = FloorY / dy, part = Floor;
            if (dx != 0.0f) {
                const float t = HallHalf / std::fabs(dx);
                if (t < z && dy * t <= Spring)
                    z = t, part = Wall;
            }
            {
                const float a = dx * dx + dy * dy, b = -2.0f * dy * Spring, c = Spring * Spring - HallHalf * HallHalf;
                const float t = (-b + std::sqrt(b * b - 4.0f * a * c)) / (2.0f * a);
                if (t < z && dy * t > Spring)
                    z = t, part = Vault;
            }
            const float wx = dx * z, wy = dy * z;
            const auto id = static_cast<uint32_t>(py * 128 + px);
            RGB albedo{}, extra{};
            float nx = 0, ny = 0, nz = 0, lamp = 0.16f;
            const float along = z + 0.4f, bay = along - Bay * std::floor(along / Bay), rib = std::min(bay, Bay - bay);
            if (part == Floor) {
                ny = 1;
                const int tx = static_cast<int>(std::floor(wx * 1.15f + 40.0f)), tz = static_cast<int>(std::floor(z * 1.15f));
                const float ju = fract(wx * 1.15f + 40.0f), jz = fract(z * 1.15f);
                albedo = (tx + tz) % 2 ? RGB{196, 184, 190} : RGB{92, 84, 112};
                albedo = albedo * (0.86f + 0.2f * hash(static_cast<uint32_t>(tx * 71 + tz * 913)));
                if (z < 9.0f && (ju < 0.05f || jz < 0.05f))
                    albedo = albedo * 0.55f;
                lamp = 0.19f;
            }
            else if (part == Wall) {
                nx = dx > 0 ? -1.0f : 1.0f;
                const float up = wy - FloorY;
                const int row = static_cast<int>(up * 5.0f), brick = static_cast<int>(z * 3.0f + (row % 2) * 0.5f);
                albedo = RGB{188, 96, 78} * (0.78f + 0.40f * hash(static_cast<uint32_t>(row * 517 + brick * 31 + (dx > 0 ? 7 : 0))));
                // Tall arched windows with the night behind them.
                const float c = std::fabs(bay - Bay * 0.5f), head = up - 3.3f;
                const float half = head > 0.0f ? std::sqrt(std::max(0.0f, 0.62f - head * head)) : 0.79f;
                if (up > 1.5f && c < half && head < 0.79f) {
                    const bool frame = c > half - 0.10f || std::fabs(c) < 0.05f || std::fabs(fract(up * 1.35f) - 0.5f) > 0.44f;
                    albedo = frame ? RGB{66, 60, 78} : RGB{40, 52, 90};
                    if (!frame)
                        extra = lerp(RGB{66, 86, 176}, RGB{26, 34, 96}, (up - 1.5f) / 2.4f);
                }
                else if (up > 4.35f)
                    albedo = Brass * 0.72f;  // the crane rail under the vault
                else if (up < 0.9f)
                    albedo = RGB{70, 104, 112} * (up > 0.8f ? 1.5f : 1.0f);  // tiled dado
                if (rib < 0.22f)
                    albedo = RGB{128, 134, 158} * (rib < 0.07f ? 1.2f : 0.8f);
                // An oil lamp on every pillar.
                const float ly = (up - 2.35f) * 1.0f, d2 = rib * rib + ly * ly;
                extra = extra + RGB{255, 150, 60} * (0.30f / (1.0f + 7.0f * d2));
                if (d2 < 0.035f)
                    extra = RGB{255, 214, 132};
            }
            else if (part == Vault) {
                nx = -wx / HallHalf;
                ny = -(wy - Spring) / HallHalf;
                const float turn = std::atan2(wy - Spring, wx) / Pi * 14.0f;
                const bool beam = rib < 0.16f, slat = std::fabs(turn - std::round(turn)) < 0.10f;
                albedo = beam ? RGB{140, 146, 172} : slat ? RGB{104, 84, 96} : RGB{78, 62, 92};
                // A strip of roof glass along the ridge.
                if (!beam && std::fabs(turn - 7.0f) < 1.6f) {
                    albedo = RGB{40, 46, 80};
                    extra = slat ? RGB{8, 8, 18} : RGB{30, 40, 108};
                    if (!slat && hash(id * 7u) > 0.985f)
                        extra = RGB{170, 180, 230};
                }
            }
            else {
                nz = -1;
                const float up = wy - FloorY;
                const int row = static_cast<int>(up * 3.4f);
                albedo =
                    RGB{164, 86, 84} *
                    (0.8f + 0.3f * hash(static_cast<uint32_t>(row * 517 + static_cast<int>(wx * 2.0f + 50.0f + (row % 2) * 0.5f) * 31)));
                // The great clock window in the end wall.
                const float d = len(wx - 0.2f, wy - 3.6f), a = std::atan2(wy - 3.6f, wx - 0.2f) / Tau * 12.0f;
                if (d < 3.3f) {
                    const bool frame = d > 2.95f || std::fabs(d - 2.0f) < 0.16f || (d > 2.0f && std::fabs(a - std::round(a)) < 0.10f);
                    albedo = frame ? RGB{84, 72, 96} : RGB{50, 60, 100};
                    if (!frame)
                        extra = lerp(RGB{112, 128, 214}, RGB{44, 54, 140}, 0.5f + (wy - 3.6f) / 5.0f);
                }
                else if (up < 2.4f && std::fabs(wx) < 1.1f) {
                    const bool gap = std::fabs(wx) < 0.09f || std::fabs(wx) > 0.98f || up > 2.2f;
                    albedo = gap ? RGB{50, 34, 40} : RGB{130, 74, 50};
                    extra = RGB{34, 16, 10};
                }
            }
            // Light from the torus, softened by the vault around it.
            const float lx = Light3.x - wx, ly = Light3.y - wy, lz = LightZ - z, d2 = lx * lx + ly * ly + lz * lz,
                        inv = 1.0f / std::sqrt(d2);
            const float facing = std::max(0.0f, (nx * lx + ny * ly + nz * lz) * inv);
            float light = (0.22f + 0.78f * facing) * 1.55f / (1.0f + d2 * 0.055f);
            if (part == Floor) {
                // Soft shadow of the plinth, and a polished streak towards us.
                const float sx = (wx - Light3.x) / 1.9f, sz = (z - LightZ) / 1.7f;
                light *= smoothstep(0.55f, 1.25f, len(sx, sz));
                light += 0.30f * std::exp(-(wx - Light3.x) * (wx - Light3.x) * 1.2f) * smoothstep(5.0f, 3.6f, z);
            }
            const float grainy = 0.94f + 0.12f * hash(id * 13u + 5u);
            hall_.at(px, py) = RGB{albedo.r * 0.86f, albedo.g * 0.84f, albedo.b * 1.25f} * (lamp * grainy) + extra;
            lit_.at(px, py) = albedo * (light * grainy);
        }
    // Smaller coils far down the hall.
    const int count = coils_->get();
    if (count >= 4)
        paint_coil(57.0f, 92.5f, 0.26f);
    if (count >= 3)
        paint_coil(98.0f, 101.0f, 0.39f);
    if (count >= 2)
        paint_coil(41.0f, 100.0f, 0.36f);
    // Lightning rods: a ball on a mast, one on a wall bracket.
    Pen pen(hall_), glow_pen(lit_);
    auto both = [&](auto&& paint) {
        paint(pen, 0.34f);
        paint(glow_pen, 0.95f);
    };
    both([](Pen& p, float k) {
        p.limb({119, 62}, {119, 112}, 0.9f, 1.3f, Steel * (k * 0.6f));
        p.limb({113, 113}, {125, 113}, 1.0f, 1.0f, Steel * (k * 0.5f));
        p.disc({119, 58}, 5.4f, Steel * (k * 0.62f), Steel * k);
        p.limb({0, 53}, {11, 49}, 0.9f, 0.8f, Steel * (k * 0.6f));
        p.disc({12, 45}, 3.6f, Brass * (k * 0.66f), Brass * k);
    });
    paint_coil(CoilX, CoilBase, 1.0f);
    // The control desk in front, with dials and a row of glowing valves.
    both([](Pen& p, float k) {
        p.quad({92, 112}, {128, 108}, {128, 128}, {90, 128}, RGB{112, 62, 48} * k);
        p.quad({90, 111}, {128, 106.5f}, {128, 109.5f}, {91, 114}, Brass * (k * 0.9f));
        for (int i = 0; i < 3; ++i) {
            const Vec c{98.0f + 11.5f * static_cast<float>(i), 121.0f - 0.8f * static_cast<float>(i)};
            p.disc(c, 4.7f, Brass * (k * 0.9f));
            p.disc(c, 3.7f, RGB{255, 240, 206} * (k * 1.5f));
        }
    });
    builtFor_ = count;
}

void AudioTeslaCoilScene::strike(size_t target, float power)
{
    auto& s = strikes_[nextStrike_++ % strikes_.size()];
    s = {target, 1.0f, power, static_cast<uint32_t>(rng_())};
    lastTarget_ = target;
}

// Lights the air around a line. The strongest light wins, so joints stay even.
void AudioTeslaCoilScene::stroke(float x0, float y0, float x1, float y1, float reach, float power)
{
    const float dx = x1 - x0, dy = y1 - y0, inv = 1.0f / std::max(dx * dx + dy * dy, 0.001f), r2 = reach * reach;
    const int ax = std::max(0, static_cast<int>(std::min(x0, x1) - reach)), bx = std::min(127, static_cast<int>(std::max(x0, x1) + reach));
    const int ay = std::max(0, static_cast<int>(std::min(y0, y1) - reach)), by = std::min(127, static_cast<int>(std::max(y0, y1) + reach));
    for (int y = ay; y <= by; ++y)
        for (int x = ax; x <= bx; ++x) {
            const float qx = x + 0.5f - x0, qy = y + 0.5f - y0, t = std::clamp((qx * dx + qy * dy) * inv, 0.0f, 1.0f);
            const float ex = qx - dx * t, ey = qy - dy * t, d2 = ex * ex + ey * ey;
            if (d2 >= r2)
                continue;
            const float f = 1.0f - d2 / r2, v = power * (d2 < 0.36f ? 1.0f : 0.42f * f * f);
            float& p = plasma_[static_cast<size_t>(y * 128 + x)];
            p = std::max(p, v);
        }
}

void AudioTeslaCoilScene::bolt(float x0, float y0, float x1, float y1, float power, uint32_t seed, int forks)
{
    constexpr size_t Steps = 16;
    std::array<Vec, Steps + 1> p;
    p.front() = {x0, y0};
    p.back() = {x1, y1};
    const float length = len(x1 - x0, y1 - y0);
    float wild = length * 0.17f;
    uint32_t n = seed;
    for (size_t step = Steps; step > 1; step /= 2, wild *= 0.56f)
        for (size_t i = 0; i < Steps; i += step) {
            const Vec mid = mix(p[i], p[i + step], 0.5f);
            n += 2;
            p[i + step / 2] = {mid.x + (hash(n) - 0.5f) * 2.0f * wild, mid.y + (hash(n + 1) - 0.5f) * 2.0f * wild};
        }
    for (size_t i = 0; i < Steps; ++i) stroke(p[i].x, p[i].y, p[i + 1].x, p[i + 1].y, forks > 0 ? 4.2f : 2.4f, power);
    if (forks <= 0 || length < 9.0f)
        return;
    const float angle = std::atan2(y1 - y0, x1 - x0);
    for (int f = 0; f < forks; ++f) {
        const size_t at = 2 + static_cast<size_t>(hash(++n) * 10.0f);
        n += 2;
        const float turn = angle + (hash(n) < 0.5f ? -1.0f : 1.0f) * (0.35f + 0.75f * hash(n + 1));
        ++n;
        const float reach = length * (0.20f + 0.26f * hash(++n));
        bolt(p[at].x, p[at].y, p[at].x + std::cos(turn) * reach, p[at].y + std::sin(turn) * reach, power * 0.55f, n * 2654435761u,
             forks - 2);
    }
}

// Seen from behind on the left, both arms conducting. The coat takes the colour of the arcs.
void AudioTeslaCoilScene::draw_professor(const RGB& light)
{
    Pen pen(buf_);
    pen.light = {0.80f, -0.60f};
    const auto shade = [&](const RGB& c, float lamp, float k) {
        return RGB{c.r * (lamp + light.r * k), c.g * (lamp + light.g * k), c.b * (lamp * 1.25f + light.b * k)};
    };
    const RGB cloth{236, 232, 240}, coat = shade(cloth, 0.24f, 0.30f), fold = shade(cloth, 0.16f, 0.16f), rim = shade(cloth, 0.0f, 0.75f);
    const RGB trousers = shade({70, 62, 92}, 0.3f, 0.3f), boot = shade({70, 44, 40}, 0.3f, 0.4f);
    const RGB skin = shade({232, 164, 124}, 0.3f, 0.5f), hair = shade({246, 240, 250}, 0.34f, 0.5f);
    const float sway = std::sin(wave_ * Pi), up = std::max(beat_.v * 0.75f, std::min(1.0f, drop_.v * 1.6f)), dip = 1.2f * beat_.v;
    const Vec hip{21.0f + 0.8f * sway, 103.0f + dip * 0.5f}, neck{22.0f + 1.4f * sway, 86.5f + dip};
    const Vec head{neck.x + 1.0f, neck.y - 5.6f};
    // Shadow falls away from the coil.
    pen.paint(-4, 117, 30, 127, [&](float x, float y, RGB& c) {
        c = RGB{8, 6, 18};
        const float u = (x - 12.0f) / 17.0f, v = (y - 122.0f - (x - 20.0f) * -0.12f) / 3.2f;
        return std::clamp((1.0f - u * u - v * v) * 1.4f, 0.0f, 0.62f);
    });
    const Vec right{neck.x + 12.5f + 1.5f * sway, neck.y + 3.0f - 15.0f * up},
        left{neck.x - 9.0f + sway, neck.y + 9.0f - 17.0f * up * (0.5f + 0.5f * drop_.v)};
    for (int pass = 0; pass < 2; ++pass) {
        pen.outline = pass == 0 ? 0.9f : 0.0f;
        pen.outlineColor = {12, 8, 26};
        for (const float s : {-1.0f, 1.0f}) {
            pen.limb({hip.x + s * 2.2f, hip.y + 4}, {21.0f + s * 3.4f, 118.5f}, 2.0f, 1.7f, trousers);
            pen.limb({21.0f + s * 3.4f - 0.6f, 119.6f}, {21.0f + s * 3.4f + 2.0f, 120.0f}, 1.5f, 1.3f, boot, rim * 0.3f);
        }
        const Vec shoulderL{neck.x - 4.2f, neck.y + 2.2f}, shoulderR{neck.x + 4.2f, neck.y + 2.2f};
        const Vec elbowL = joint(shoulderL, left, 7.4f, 7.2f, left.y < shoulderL.y ? 1.0f : 1.0f);
        const Vec elbowR = joint(shoulderR, right, 7.6f, 7.4f, 1.0f);
        pen.limb(shoulderL, elbowL, 2.0f, 1.8f, fold, rim * 0.4f);
        pen.limb(elbowL, left, 1.8f, 1.6f, fold, rim * 0.4f);
        pen.disc(left, 1.5f, skin);
        // Coat: narrow waist, wide swinging hem.
        pen.quad({neck.x - 4.4f, neck.y + 1.6f}, {neck.x + 4.6f, neck.y + 1.6f}, {hip.x + 4.2f, hip.y}, {hip.x - 4.2f, hip.y}, coat, rim);
        pen.quad({hip.x - 4.2f, hip.y - 1}, {hip.x + 4.2f, hip.y - 1}, {hip.x + 7.4f - 1.4f * sway, hip.y + 10.5f},
                 {hip.x - 6.8f - 1.4f * sway, hip.y + 11.0f}, coat, rim);
        if (pass == 1) {
            pen.limb({neck.x - 0.2f, neck.y + 3}, {hip.x - 0.4f, hip.y + 10}, 0.45f, 0.5f, fold);
            pen.limb({hip.x - 3.6f, hip.y - 0.5f}, {hip.x + 3.6f, hip.y - 0.5f}, 0.6f, 0.6f, fold);
        }
        pen.limb(shoulderR, elbowR, 2.1f, 1.9f, coat, rim);
        pen.limb(elbowR, right, 1.9f, 1.6f, coat, rim);
        pen.disc(right, 1.7f, skin, rim * 0.4f);
        pen.limb({neck.x, neck.y + 1.0f}, head, 1.5f, 1.5f, skin);
        pen.disc({head.x + 0.8f, head.y + 0.4f}, 3.2f, skin, rim * 0.3f);
        // Hair stands on end around a strap of goggles.
        for (int i = 0; i < 7; ++i) {
            const float a = -Pi * (0.18f + 0.155f * static_cast<float>(i)) - 0.35f, l = 5.2f + 1.2f * light_ + (i % 2 == 0 ? 0.9f : 0.0f);
            pen.limb({head.x - 0.4f, head.y - 0.4f}, {head.x - 0.4f + std::cos(a) * l, head.y - 0.4f + std::sin(a) * l}, 2.6f, 0.5f, hair,
                     rim * 0.5f);
        }
        if (pass == 1)
            pen.limb({head.x - 3.2f, head.y - 0.2f}, {head.x + 3.4f, head.y + 0.2f}, 0.7f, 0.9f, RGB{44, 30, 40});
    }
}

bool AudioTeslaCoilScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    if (hall_.w != 128 || builtFor_ != coils_->get())
        build_hall();
    spectrum_.update(audio, dt, 0.03f, 0.16f);
    const float kick = feature(audio, AudioProtocol::Feature::Kick), rate = arcRate_->get();
    const float bass = spectrum_.band(0.0f, 0.2f), treble = spectrum_.band(0.5f, 1.0f);

    // A bolt jumps to another target on every beat, and to all of them on a drop.
    const auto reachable = [&](size_t t) { return Targets[t].coil <= coils_->get(); };
    const auto pick = [&] {
        for (int tries = 0; tries < 12; ++tries) {
            const auto t = static_cast<size_t>(rnd() * static_cast<float>(Targets.size())) % Targets.size();
            if (t != lastTarget_ && reachable(t))
                return t;
        }
        return size_t{0};
    };
    if (timing_.hit(frame_context(), events_.beatHit)) {
        beat_.hit();
        strike(pick(), 0.80f + 0.20f * kick);
        if (bass > 0.55f)
            strike(pick(), 0.7f);
    }
    else if (events_.onsetHit && rnd() < 0.45f * rate)
        strike(pick(), 0.62f);
    if (events_.dropHit) {
        drop_.hit();
        palette_.next();
        for (size_t t = 0; t < Targets.size(); ++t)
            if (reachable(t))
                strike(t, 1.0f);
    }
    else if (events_.sectionHit)
        palette_.next();
    beat_.decay(dt, 0.24f);
    drop_.decay(dt, 1.4f);
    palette_.update(dt, 0.7f);
    wave_ = std::fmod(wave_ + dt * tempo(audio, 60.0f, 180.0f, 110.0f) / 60.0f, 2.0f);
    const RGB arc = hsv(palette_.value, 0.62f, 1.0f);

    // --- the glowing air -----------------------------------------------------------------
    const float keep = std::exp(-dt / 0.045f);
    for (auto& p : plasma_) p *= keep;
    const auto beat = static_cast<uint32_t>(time_ * 16.0f);  // bolts take a new path 16 times a second
    // Streamers feel their way out of the torus, one for each band.
    const int streamers = std::max(5, static_cast<int>(11.0f * std::min(1.5f, 0.6f + 0.4f * rate) * render_quality_scale()));
    for (int i = 0; i < streamers; ++i) {
        const float u = (i + 0.5f) / static_cast<float>(streamers), level = spectrum_.band(u * 0.9f, u * 0.9f + 0.1f);
        const float a =
            Pi * (1.12f - 1.24f * u) + 0.20f * std::sin(time_ * (0.7f + 0.13f * static_cast<float>(i % 4)) + static_cast<float>(i) * 2.0f);
        const float reach = 8.0f + (24.0f * level + 9.0f * drop_.v) * std::min(1.4f, 0.5f + 0.5f * rate);
        const float x = CoilX + std::cos(a) * TorusRx, y = CoilTop - std::sin(a) * TorusRy;
        const uint32_t seed = (beat + static_cast<uint32_t>(i) * 3u) / 2u * 7919u + static_cast<uint32_t>(i) * 104729u;
        bolt(x, y, x + std::cos(a) * reach, y - std::sin(a) * reach, 0.42f + 0.30f * level, seed, level > 0.35f ? 2 : 1);
    }
    float flash = 0.0f;
    for (auto& s : strikes_) {
        if (s.life <= 0.0f)
            continue;
        s.life -= dt / 0.34f;
        const float power = s.power * std::min(1.0f, s.life * 2.2f);
        if (power <= 0.0f)
            continue;
        flash = std::max(flash, power);
        const auto& t = Targets[s.target];
        const float dx = t.x - CoilX, dy = t.y - CoilTop, l = 1.0f / len(dx / TorusRx, dy / TorusRy);
        bolt(CoilX + dx * l, CoilTop + dy * l, t.x, t.y, power, s.seed + beat * 9973u, 3);
        stroke(t.x, t.y, t.x, t.y, 11.0f, power);
    }
    // The room follows the arcs softly, so it breathes instead of flashing.
    const float want = 0.36f + 0.22f * treble + 0.20f * bass + 0.34f * flash + 0.12f * drop_.v;
    light_ += (want - light_) * (1.0f - std::exp(-dt / (want > light_ ? 0.06f : 0.28f)));

    // --- the hall under that light -----------------------------------------------------------
    const RGB lamp = lerp(arc, RGB{255, 255, 255}, 0.24f) * (light_ / 255.0f);
    for (size_t i = 0; i < buf_.px.size(); ++i) {
        const RGB &h = hall_.px[i], &l = lit_.px[i];
        buf_.px[i] = {h.r + l.r * lamp.r, h.g + l.g * lamp.g, h.b + l.b * lamp.b};
    }
    Pen pen(buf_);
    // Where a bolt lands it lights the wall or floor around it.
    for (const auto& s : strikes_)
        if (s.life > 0.0f) {
            const auto& t = Targets[s.target];
            const float r = 24.0f, k = 0.0030f * s.power * std::min(1.0f, s.life * 2.0f);
            for (int y = std::max(0, static_cast<int>(t.y - r)); y < std::min(128, static_cast<int>(t.y + r)); ++y)
                for (int x = std::max(0, static_cast<int>(t.x - r)); x < std::min(128, static_cast<int>(t.x + r)); ++x) {
                    const float ex = x + 0.5f - t.x, ey = y + 0.5f - t.y, f = 1.0f - (ex * ex + ey * ey) / (r * r);
                    if (f <= 0.0f)
                        continue;
                    const auto i = static_cast<size_t>(y * 128 + x);
                    const RGB& l = lit_.px[i];
                    RGB& c = buf_.px[i];
                    c.r += (l.r + 14.0f) * arc.r * (k * f * f);
                    c.g += (l.g + 14.0f) * arc.g * (k * f * f);
                    c.b += (l.b + 14.0f) * arc.b * (k * f * f);
                }
        }
    // Dials follow lows, mids and highs; the valves glow with the bands.
    for (int i = 0; i < 3; ++i) {
        const float v = spectrum_.band(0.3f * static_cast<float>(i), 0.3f * static_cast<float>(i + 1)), a = -Pi * (0.90f - 0.80f * v);
        const Vec c{98.0f + 11.5f * static_cast<float>(i), 122.0f - 0.8f * static_cast<float>(i)};
        pen.pool(c.x, c.y - 1.0f, 5.0f, 5.0f, RGB{120, 84, 30});
        pen.limb(c, {c.x + std::cos(a) * 3.4f, c.y + std::sin(a) * 3.4f}, 0.45f, 0.35f, RGB{170, 20, 24});
    }
    for (size_t i = 0; i < tubes_.size(); ++i) {
        const float x = 97.0f + 6.8f * static_cast<float>(i), y = 110.2f - 0.75f * static_cast<float>(i);
        const float u = static_cast<float>(i) / 5.0f;
        tubes_[i] += (spectrum_.band(u, u + 0.2f) - tubes_[i]) * (1.0f - std::exp(-dt / 0.09f));
        const float v = 0.35f + 0.65f * tubes_[i];
        pen.limb({x, y - 5.5f}, {x, y - 1.5f}, 2.1f, 2.1f, lerp(RGB{58, 34, 46}, RGB{255, 128, 40}, 0.25f + 0.5f * v),
                 arc * (0.5f * light_));
        pen.limb({x, y - 5.0f}, {x, y - 2.0f}, 0.7f, 0.7f, RGB{255, 226, 150} * (0.4f + 0.6f * v));
        pen.pool(x, y - 3.5f, 7.0f, 7.0f, RGB{120, 54, 14} * v);
    }
    draw_professor(lamp);

    // --- plasma on top: coloured air, white-hot core ------------------------------------------
    for (size_t i = 0; i < buf_.px.size(); ++i) {
        const float v = plasma_[i];
        if (v < 0.012f)
            continue;
        const float hot = std::max(0.0f, v - 0.42f) * 1.9f;
        RGB& c = buf_.px[i];
        c.r += arc.r * v * 1.15f + 255.0f * hot;
        c.g += arc.g * v * 1.15f + 255.0f * hot;
        c.b += arc.b * v * 1.15f + 255.0f * hot;
    }
    present_picture(canvas);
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
