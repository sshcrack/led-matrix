#include <array>

#include "GenreVistaScenes.h"
#include "kit/FigureKit.h"

namespace Scenes {
using namespace AudioKit;

namespace {
// Design space 128x128, seen from the rail at one end of the hall. World
// coordinates on the floor: X to the right, Z away from the viewer.
constexpr float Horizon = 30.0f, Depth = 96.0f, Width = 64.0f;
constexpr float WallY = 57.0f;       // where the floor meets the back wall
constexpr float FrontRail = 119.0f;  // top of the rail in front of us
constexpr float TrackZ = 2.12f, TrackRx = 1.75f, TrackRz = 0.98f;
constexpr float BallX = 64.0f, BallY = 17.0f, BallR = 10.5f;
constexpr float PersonH = 40.0f;  // height at Z = 1

Vec project(float x, float z)
{
    return {64.0f + x * Width / z, Horizon + Depth / z};
}

// The neon roller skate on the back wall, in design pixels around its centre.
struct Tube {
    float x0, y0, x1, y1;
    int part;  // 0 boot, 1 wheels
};
constexpr Tube Skate[] = {
    {-8, -11, 1, -11, 0}, {1, -11, 2, -3, 0}, {2, -3, 9, 0, 0},   {9, 0, 10, 5, 0},   {10, 5, -8, 5, 0},   {-8, 5, -8, -11, 0},
    {-8, -7, 1, -7, 0},   {-8, 9, -4, 9, 1},  {-8, 9, -8, 12, 1}, {-4, 9, -4, 12, 1}, {-8, 12, -4, 12, 1}, {5, 9, 9, 9, 1},
    {5, 9, 5, 12, 1},     {9, 9, 9, 12, 1},   {5, 12, 9, 12, 1},  {-6, 5, -6, 9, 1},  {7, 5, 7, 9, 1},
};
constexpr float SkateX = 21.0f, SkateY = 21.0f;
constexpr float StarX = 107.0f, StarY = 24.0f;

float tube_distance(float x, float y, const Tube& t)
{
    const float dx = t.x1 - t.x0, dy = t.y1 - t.y0;
    const float k = std::clamp(((x - t.x0) * dx + (y - t.y0) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
    return len(x - t.x0 - dx * k, y - t.y0 - dy * k);
}
// Distance to the outline of a five-pointed star of radius r.
float star_distance(float x, float y, float r)
{
    float best = 100.0f;
    for (int i = 0; i < 10; ++i) {
        const float a0 = i * Tau / 10.0f - Pi * 0.5f, a1 = (i + 1) * Tau / 10.0f - Pi * 0.5f;
        const float r0 = i % 2 ? r * 0.45f : r, r1 = i % 2 ? r : r * 0.45f;
        best = std::min(best, tube_distance(x, y, {std::cos(a0) * r0, std::sin(a0) * r0, std::cos(a1) * r1, std::sin(a1) * r1, 0}));
    }
    return best;
}

constexpr RGB Tops[] = {{255, 90, 60}, {250, 200, 50}, {60, 200, 230}, {255, 110, 190}, {120, 220, 90}, {240, 240, 250}, {170, 110, 255}};
constexpr RGB Trousers[] = {{70, 90, 210}, {240, 230, 220}, {200, 60, 130}, {60, 50, 110}, {230, 140, 40}};
constexpr RGB Skins[] = {{250, 200, 160}, {196, 130, 88}, {130, 82, 56}, {232, 170, 126}};
constexpr RGB Hairs[] = {{52, 28, 24}, {150, 76, 34}, {28, 20, 30}, {226, 176, 90}};
}  // namespace

void AudioRollerRinkScene::register_properties()
{
    add_property(sensitivity_);
    add_property(skaterCount_);
    add_property(lapSpeed_);
}

void AudioRollerRinkScene::init_world()
{
    const int W = matrix_width, H = matrix_height;
    const float sx = W / 128.0f, sy = H / 128.0f;
    const auto n = static_cast<size_t>(W * H);
    hall_.resize(W, H);
    neon_.assign(n, -1);
    neonLevel_.assign(n, 0.0f);
    dotAngle_.assign(n, 0.0f);
    dotFall_.assign(n, 0.0f);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float gx = (x + 0.5f) / sx, gy = (y + 0.5f) / sy;
            const int px = static_cast<int>(gx), py = static_cast<int>(gy);
            const auto i = static_cast<size_t>(y * W + x);
            RGB c;
            const auto light = [&](int which, float d, float reach) {
                // A tube with a bright core and a glow; the strongest one wins the pixel.
                const float v =
                    d < 0.75f ? 1.0f : 0.55f * std::max(0.0f, 1.0f - (d - 0.75f) / reach) * std::max(0.0f, 1.0f - (d - 0.75f) / reach);
                if (v > neonLevel_[i]) {
                    neonLevel_[i] = v;
                    neon_[i] = static_cast<int8_t>(which);
                }
            };
            if (gy < WallY) {
                c = lerp(RGB{30, 14, 58}, RGB{74, 30, 92}, gy / WallY);
                if (px % 16 == 0)
                    c = c * 0.8f;  // wall panels
                // Five retro stripes running along the wall and swooping up on the right.
                for (int s = 0; s < 5; ++s) {
                    const float bend = std::max(0.0f, (gx - 74.0f) / 54.0f), bendL = std::max(0.0f, (54.0f - gx) / 54.0f);
                    const float line = 38.0f + s * 2.6f - (bend * bend + bendL * bendL) * 3.0f;
                    if (std::fabs(gy - line) < 1.0f) {
                        neon_[i] = static_cast<int8_t>(4 + s);
                        neonLevel_[i] = 1.0f;
                    }
                }
                float boot = 100.0f, wheels = 100.0f;
                for (const auto& t : Skate) {
                    float& d = t.part == 0 ? boot : wheels;
                    d = std::min(d, tube_distance(gx - SkateX, gy - SkateY, t));
                }
                if (gy < 37.0f) {
                    light(0, boot, 5.0f);
                    light(1, wheels, 4.0f);
                    light(2, star_distance(gx - StarX, gy - StarY, 11.0f), 5.0f);
                    light(3, star_distance(gx - StarX, gy - StarY, 5.5f), 3.0f);
                }
                // Far rail in front of the wall.
                if (gy >= 51.0f) {
                    c = gy < 52.4f ? RGB{236, 214, 226} : RGB{128, 48, 96} * (px % 10 < 1 ? 1.5f : 0.9f);
                    neon_[i] = -1;
                    neonLevel_[i] = 0.0f;
                }
                // Mirror ball dots drift sideways over the wall.
                dotAngle_[i] = gx / 14.0f + (py / 7) * 0.5f;
                dotFall_[i] = py % 7 >= 2 && py % 7 < 4 && gy < 50.0f ? 0.30f : 0.0f;
            }
            else {
                const float z = Depth / (gy - Horizon), wx = (gx - 64.0f) * z / Width;
                // Maple planks running away from us, short boards with staggered joints.
                const float lane = (wx + 8.0f) * 5.0f;
                const int plank = static_cast<int>(lane);
                const float tone =
                    0.94f + 0.10f * hash(static_cast<uint32_t>(
                                        plank * 613 + static_cast<int>(z * 1.6f + hash(static_cast<uint32_t>(plank)) * 3.0f) * 71));
                c = RGB{168, 98, 54} * tone;
                if (lane - plank < 0.09f * z)
                    c = c * 0.86f;
                // Painted lines: the oval lane and the centre spot.
                const float oval = len(wx / TrackRx, (z - TrackZ) / TrackRz);
                if (std::fabs(oval - 0.42f) < 0.035f)
                    c = RGB{255, 214, 90};
                else if (std::fabs(oval - 0.51f) < 0.03f)
                    c = RGB{240, 84, 110};
                else if (oval < 0.385f)
                    c = lerp(c, RGB{74, 96, 200}, 0.55f);
                // Lamps are over the middle; the corners fall into shade.
                c = c * std::clamp(1.0f - 0.40f * oval * oval * 0.6f, 0.38f, 1.0f);
                // Varnish mirrors the wall close to it.
                c = c + RGB{120, 40, 110} * (0.55f * std::max(0.0f, 1.0f - (gy - WallY) / 13.0f));
                // Mirror ball dots in rings around the centre of the floor.
                const float ang = std::atan2((z - TrackZ) * 1.5f, wx), rad = len(wx, (z - TrackZ) * 1.5f) * 3.1f + 0.35f;
                const int ring = static_cast<int>(rad);
                const float per = 3.0f + 3.0f * ring;
                dotAngle_[i] = ang / Tau * per + ring * 0.37f + 64.0f;
                dotFall_[i] = rad - ring > 0.30f && rad - ring < 0.58f && ring < 9 ? 0.42f - 0.02f * ring : 0.0f;
            }
            hall_.at(x, y) = c;
        }

    skaters_.clear();
    const int count = skaterCount_->get();
    for (int i = 0; i < count; ++i) {
        // Everybody keeps the same pace, evenly spaced round the oval on
        // alternating lanes, so skaters never catch up and merge.
        const auto u = static_cast<uint32_t>(i);
        const int lanes = count > 14 ? 3 : 2;
        const float lane = lanes == 2 ? (i % 2 == 0 ? 1.06f : 0.76f) : 0.62f + 0.22f * (i % 3);
        skaters_.push_back({lane, Tau * (i + 0.16f * hash(u * 3u)) / static_cast<float>(count), 1.0f, hash(u * 29u) * Tau,
                            static_cast<int>(hash(u * 17u + 2u) * 997.0f)});
    }
    order_.resize(skaters_.size());
    builtFor_ = count;
}

void AudioRollerRinkScene::draw_skater(const Skater& s, const Vec& foot, float scale, float across, float shade)
{
    // across: -1..1, how much of the movement is sideways on screen.
    Pen pen(buf_);
    pen.light = {(64.0f - foot.x) / 90.0f, -0.8f};
    const float k = scale * PersonH / 40.0f;
    const float dir = across >= 0.0f ? 1.0f : -1.0f, side = std::fabs(across), front = 1.0f - side;
    const RGB top = Tops[s.look % 7] * shade, legs = Trousers[(s.look / 7) % 5] * shade;
    const RGB skin = Skins[(s.look / 5) % 4] * shade, hair = Hairs[(s.look / 11) % 4] * shade;
    const RGB rim = hsv(palette_.value, 0.45f, 0.42f);
    const float stride = std::sin(stride_ + s.offset);
    const float groove = beat_.v * 1.3f;
    const auto at = [&](float x, float y) -> Vec { return {foot.x + x * k, foot.y - y * k}; };

    // Long gliding pushes: one skate rolls, the other sweeps back and lifts.
    const float lean = dir * side * 3.0f;
    const float hipY = 19.0f - groove, bob = groove * 0.6f;
    const Vec hip = at(0.0f, hipY);
    const Vec chest = at(lean, hipY + 12.0f - bob * 0.4f);
    const auto leg = [&](float swing, float z, const RGB& cloth) {
        const float lift = std::max(0.0f, -swing) * 2.6f;
        const Vec ankle = at(dir * side * swing * 7.5f + z * (1.0f + 1.8f * front + 1.4f * front * std::fabs(swing)), 4.0f + lift);
        const Vec start = hip + Vec{z * 1.2f * k, 0.0f};
        const Vec knee = joint(start, ankle, 7.8f * k, 7.8f * k, -dir * side);
        pen.limb(start, knee, 2.6f * k, 2.0f * k, cloth, rim);
        // Flared trouser leg.
        const Vec d = ankle - knee;
        const float l = std::max(len(d.x, d.y), 0.1f);
        const Vec nrm{-d.y / l, d.x / l};
        pen.quad(knee + nrm * (1.9f * k), ankle + nrm * (3.4f * k), ankle - nrm * (3.4f * k), knee - nrm * (1.9f * k), cloth, rim);
        // Skate: white boot, bright wheels.
        const Vec heel = ankle + Vec{-dir * side * 1.6f * k, 1.4f * k}, toe = ankle + Vec{(dir * side * 3.0f + z * front) * k, 1.6f * k};
        pen.limb(heel, toe, 1.3f * k, 1.1f * k, RGB{250, 246, 250} * shade);
        pen.disc(heel + Vec{0.0f, 2.0f * k}, 1.0f * k, RGB{255, 100, 60} * shade);
        pen.disc(toe + Vec{0.0f, 1.9f * k}, 1.0f * k, RGB{255, 100, 60} * shade);
    };
    const auto arm = [&](float z, float swing, const RGB& cloth) {
        const Vec shoulder = chest + Vec{z * 3.0f * k * (0.4f + 0.6f * front), -0.5f * k};
        // Some dance with their arms up; the others swing them wide.
        const bool up = s.look % 4 == 1;
        const Vec hand =
            up ? shoulder + Vec{(z * 4.0f + 2.0f * std::sin(stride_ + s.offset + z)) * k, (-11.0f - 1.5f * groove) * k}
               : shoulder + Vec{(dir * side * swing * 9.0f + z * (3.0f + 3.0f * front)) * k, (7.0f - std::fabs(swing) * 4.0f) * k};
        const Vec elbow = joint(shoulder, hand, 5.8f * k, 5.8f * k, up ? z : dir);
        pen.limb(shoulder, elbow, 1.6f * k, 1.4f * k, cloth, rim);
        pen.limb(elbow, hand, 1.4f * k, 1.2f * k, skin);
    };
    // A dark edge first, so figures separate from each other and from the floor.
    for (int pass = 0; pass < 2; ++pass) {
        pen.outline = pass == 0 ? 0.45f + 0.65f * scale : 0.0f;
        arm(-dir, stride, top * 0.72f);
        leg(-stride, -1.0f, legs * 0.72f);
        leg(stride, 1.0f, legs);
        pen.limb(hip, chest, 3.0f * k, (3.2f + 1.0f * front) * k, top, rim);
        const Vec head = chest + Vec{(dir * side * 1.0f + 0.6f * stride) * k, (-7.2f + bob * 0.5f) * k};
        if (s.look % 3 == 0)
            pen.disc(head + Vec{-dir * side * 0.8f * k, -1.0f * k}, 4.9f * k, hair, rim);  // afro
        else
            pen.limb(head + Vec{-dir * side * 1.4f * k, -1.2f * k}, head + Vec{-dir * (side * 3.8f + 0.5f * stride) * k, 4.0f * k},
                     3.3f * k, 1.6f * k, hair, rim);
        pen.disc(head + Vec{dir * side * 1.0f * k, 0.6f * k}, 2.7f * k, skin);
        if (s.look % 3 != 0)
            pen.limb(head + Vec{-1.8f * k, -2.2f * k}, head + Vec{1.8f * k, -2.2f * k}, 1.4f * k, 1.4f * k, hair, rim);
        else
            pen.limb(head + Vec{(dir * side - 2.4f) * k, -1.6f * k}, head + Vec{(dir * side + 2.4f) * k, -1.6f * k}, 0.8f * k, 0.8f * k,
                     RGB{255, 240, 90} * shade);  // headband
        arm(dir, -stride, top);
    }
}

bool AudioRollerRinkScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    const int W = matrix_width, H = matrix_height;
    if (hall_.w != W || hall_.h != H || builtFor_ != skaterCount_->get())
        init_world();
    spectrum_.update(audio, dt, 0.05f, 0.3f);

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
    beat_.decay(dt, 0.25f);
    kick_.decay(dt, 0.2f);
    drop_.decay(dt, 2.5f);
    palette_.update(dt, 1.5f);
    const float energy = std::min(1.0f, spectrum_.level * 1.6f);
    float bpm = tempo(audio, 60.0f, 200.0f, 110.0f);
    if (bpm > 140.0f)
        bpm *= 0.5f;
    // One push per beat: a full stride is two beats.
    stride_ += dt * Pi * bpm / 60.0f;
    if (stride_ > Tau * 64.0f)
        stride_ -= Tau * 64.0f;
    ballSpin_ += dt * (0.55f + 0.5f * energy + 0.5f * drop_.v);
    if (ballSpin_ > 4096.0f)
        ballSpin_ -= 4096.0f;

    // --- hall, neon and the mirror ball's moving dots ----------------------------------------
    std::array<RGB, 9> tube;
    tube[0] = RGB{255, 70, 150} * (0.72f + 0.28f * beat_.v);
    tube[1] = RGB{70, 220, 255} * (0.72f + 0.28f * kick_.v);
    tube[2] = RGB{255, 206, 60} * (0.65f + 0.35f * spectrum_.band(0.5f, 0.8f));
    tube[3] = RGB{255, 90, 200} * (0.55f + 0.45f * beat_.v);
    constexpr RGB Stripe[] = {{255, 60, 90}, {255, 130, 40}, {255, 214, 60}, {50, 220, 170}, {80, 120, 255}};
    for (int s = 0; s < 5; ++s) tube[static_cast<size_t>(4 + s)] = Stripe[s] * (0.38f + 0.62f * spectrum_.band(s / 5.0f, (s + 1) / 5.0f));
    const RGB dotA = lerp(RGB{255, 250, 235}, hsv(palette_.value, 0.5f, 1.0f), 0.45f) * (0.34f + 0.16f * energy + 0.12f * drop_.v);
    for (size_t i = 0; i < buf_.px.size(); ++i) {
        RGB c = hall_.px[i];
        if (neon_[i] >= 0) {
            const float v = neonLevel_[i];
            const RGB& t = tube[static_cast<size_t>(neon_[i])];
            c = v >= 1.0f ? t : c + t * v;
        }
        if (dotFall_[i] > 0.0f) {
            const float u = dotAngle_[i] + ballSpin_;
            const float f = std::fabs(u - std::floor(u) - 0.5f);
            if (f < 0.17f)
                c = c + dotA * (dotFall_[i] * std::min(1.0f, (0.17f - f) * 12.0f));
        }
        buf_.px[i] = c;
    }

    Pen pen(buf_);
    // Two broad spots drift over the boards. They tint the wood instead of
    // adding light, so the colour stays saturated and never washes out.
    for (int s = 0; s < 2; ++s) {
        const float a = ballSpin_ * 0.22f + s * Pi;
        const float z = TrackZ + 0.1f + std::sin(a * 1.3f + s) * 0.55f;
        const Vec p = project(std::cos(a) * 1.0f, z);
        const float lv = spectrum_.band(s * 0.5f, s * 0.5f + 0.5f), strength = 0.42f + 0.22f * lv + 0.06f * beat_.v;
        const RGB tint = hsv(palette_.value + s * 130.0f, 0.80f, 1.0f);
        const float rx = 62.0f / z, ry = 27.0f / z;
        const int x0 = std::max(0, static_cast<int>((p.x - rx) * pen.sx)), x1 = std::min(W, static_cast<int>((p.x + rx) * pen.sx) + 1);
        const int y0 = std::max(static_cast<int>(WallY * pen.sy), static_cast<int>((p.y - ry) * pen.sy)),
                  y1 = std::min(H, static_cast<int>((p.y + ry) * pen.sy) + 1);
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const float nx = ((x + 0.5f) / pen.sx - p.x) / rx, ny = ((y + 0.5f) / pen.sy - p.y) / ry;
                const float k = 1.0f - nx * nx - ny * ny;
                if (k <= 0.0f)
                    continue;
                RGB& c = buf_.at(x, y);
                const float luma = (0.40f * c.r + 0.45f * c.g + 0.15f * c.b) * (1.45f / 255.0f);
                c = lerp(c, tint * std::min(0.85f, luma), strength * k * (2.0f - k));
            }
    }

    // --- people watching from behind the far rail ---------------------------------------------
    const int step = render_quality_scale() < 0.75f ? 2 : 1;  // fewer onlookers when the Pi is busy
    for (int i = 0; i < 9; i += step) {
        const float hx = 7.0f + i * 14.3f + 4.0f * hash(static_cast<uint32_t>(i * 7 + 1));
        const float nod = beat_.v * (0.5f + hash(static_cast<uint32_t>(i * 5)));
        const RGB top = Tops[(i * 3 + 1) % 7] * 0.62f;
        pen.limb({hx, 49.6f + nod}, {hx, 52.0f}, 2.7f, 2.9f, top, {60, 30, 60});
        pen.disc({hx, 44.6f + nod}, 2.1f, Skins[i % 4] * 0.72f);
        pen.limb({hx - 1.3f, 43.2f + nod}, {hx + 1.3f, 43.2f + nod}, 1.3f, 1.3f, Hairs[(i * 5) % 4] * 0.9f, {60, 30, 60});
    }

    pen.rect(0.0f, 51.0f, 128.0f, 52.4f, {236, 214, 226});

    // --- mirror ball ----------------------------------------------------------------------------
    pen.pool(BallX, BallY, 34.0f, 26.0f,
             lerp(RGB{255, 240, 255}, hsv(palette_.value, 0.6f, 1.0f), 0.5f) * (0.30f + 0.10f * beat_.v + 0.12f * drop_.v));
    pen.rect(BallX - 0.5f, 0.0f, BallX + 0.5f, BallY - BallR + 1.0f, {150, 140, 170});
    const RGB tintL = hsv(palette_.value, 0.55f, 1.0f), tintR = hsv(palette_.value + 150.0f, 0.55f, 1.0f);
    pen.paint(BallX - BallR - 1.0f, BallY - BallR - 1.0f, BallX + BallR + 1.0f, BallY + BallR + 1.0f, [&](float x, float y, RGB& out) {
        const float nx = (x - BallX) / BallR, ny = (y - BallY) / BallR, d2 = nx * nx + ny * ny;
        if (d2 > 1.2f)
            return 0.0f;
        const float nz = std::sqrt(std::max(0.0f, 1.0f - d2));
        const int row = static_cast<int>((ny + 1.0f) * 4.6f);
        const float half = std::sqrt(std::max(0.05f, 1.0f - ny * ny));
        // nx / half is the sine of the longitude; a cubic is a close enough arcsine here.
        const float s = std::clamp(nx / half, -1.0f, 1.0f);
        const float turn = (s + 0.22f * s * s * s) * 3.2f + ballSpin_ * 1.4f + 64.0f;
        const int col = static_cast<int>(std::floor(turn));
        const float tile = hash(static_cast<uint32_t>((col & 15) * 131 + row * 17));
        const float body = 0.30f + 0.5f * std::clamp(0.6f * nz - 0.5f * nx - 0.5f * ny, 0.0f, 1.0f);
        out = lerp(tintL, tintR, 0.5f + 0.5f * nx) * (body * (0.55f + 0.6f * tile)) + RGB{24, 24, 34};
        if (tile > 0.80f)
            out = out + RGB{255, 255, 255} * (0.7f * nz);
        if (turn - col < 0.18f || (ny + 1.0f) * 4.6f - row < 0.16f)
            out = out * 0.62f;
        return std::clamp((1.0f - std::sqrt(d2)) * BallR + 0.5f, 0.0f, 1.0f);
    });

    // --- skaters, far to near -------------------------------------------------------------------
    const float lap = dt * Tau / 17.0f * lapSpeed_->get() * (0.75f + 0.4f * energy + 0.35f * drop_.v);
    for (size_t i = 0; i < skaters_.size(); ++i) {
        auto& s = skaters_[i];
        s.phase += lap * s.speed;
        if (s.phase > Tau)
            s.phase -= Tau;
        s.z = TrackZ + std::sin(s.phase) * TrackRz * s.lane;
        order_[i] = static_cast<uint8_t>(i);
        for (size_t j = i; j > 0 && skaters_[order_[j - 1]].z < skaters_[order_[j]].z; --j) std::swap(order_[j - 1], order_[j]);
    }
    for (const uint8_t idx : order_) {
        const auto& s = skaters_[idx];
        const float cx = std::cos(s.phase), sn = std::sin(s.phase);
        const Vec foot = project(cx * TrackRx * s.lane, s.z);
        const float scale = 1.0f / s.z;
        if (foot.x < -14.0f || foot.x > 142.0f)
            continue;
        // Shadow and a soft reflection in the varnish.
        const float half = 9.0f * scale;
        pen.paint(foot.x - half, foot.y - 1.5f * scale, foot.x + half, foot.y + 3.0f * scale, [&](float x, float y, RGB& out) {
            out = {44, 18, 30};
            const float nx = (x - foot.x) / half, ny = (y - foot.y - 0.7f * scale) / (2.2f * scale);
            return 0.6f * std::clamp((1.0f - nx * nx - ny * ny) * 1.6f, 0.0f, 1.0f);
        });
        const float vx = -sn * TrackRx, vz = cx * TrackRz;
        const float across = vx / std::max(0.01f, len(vx, vz * 0.9f));
        draw_skater(s, foot, scale, across, 0.72f + 0.28f * std::clamp((3.1f - s.z) / 1.6f, 0.0f, 1.0f));
    }

    // --- the rail in front of us ------------------------------------------------------------------
    for (float x = 12.0f; x < 128.0f; x += 26.0f) pen.rect(x, FrontRail, x + 3.0f, 128.0f, {92, 36, 78});
    pen.rect(0.0f, FrontRail, 128.0f, FrontRail + 1.2f, lerp(RGB{255, 236, 244}, hsv(palette_.value, 0.5f, 1.0f), 0.4f));
    pen.rect(0.0f, FrontRail + 1.2f, 128.0f, FrontRail + 4.0f, RGB{176, 62, 116});
    pen.rect(0.0f, FrontRail + 4.0f, 128.0f, FrontRail + 5.0f, RGB{84, 28, 66});
    buf_.blit(canvas);
    return true;
}

SceneDescriptor AudioRollerRinkScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "roller-rink";
    d.tags = {"music", "roller-disco", "dance", "party", "retro", "spectrum", "audio-reactive", "beat-driven", "drop-reactive",
              "music-showcase", "style:party", "style:edm"};
    d.intensity = 0.72f;
    d.motion = 0.70f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.40f;
    return d;
}
}  // namespace Scenes
