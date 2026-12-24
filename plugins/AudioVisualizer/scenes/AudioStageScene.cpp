#include <array>

#include "AmbientMusicScenes.h"
#include "kit/FigureKit.h"

namespace Scenes {
using namespace AudioKit;

namespace {
// Design space 128x128, seen from the middle of the crowd.
constexpr float FloorBack = 80.0f, FloorFront = 95.0f;  // stage boards
constexpr float StageLip = 101.0f;
constexpr float TrussY = 6.0f;
constexpr float RiserX = 77.0f, RiserTop = 71.0f;

constexpr RGB Skin{214, 150, 112};
constexpr RGB Boot{26, 20, 34};
}  // namespace

void AudioStageScene::register_properties()
{
    add_property(sensitivity_);
    add_property(crowdSize_);
    add_property(strobe_);
}

void AudioStageScene::init_world()
{
    const int W = matrix_width, H = matrix_height;
    set_.resize(W, H);
    set_.fill({-1.0f, 0.0f, 0.0f});
    washA_.assign(static_cast<size_t>(W * H), 0.0f);
    washB_.assign(static_cast<size_t>(W * H), 0.0f);
    Pen pen(set_);
    pen.hard = true;

    // Haze: a bright cloud behind the band, a second colour from the wings.
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float gx = (x + 0.5f) / pen.sx, gy = (y + 0.5f) / pen.sy;
            const float puff = 0.88f + 0.12f * std::sin(gx * 0.11f + 2.0f * std::sin(gy * 0.07f)) * std::sin(gy * 0.13f + gx * 0.04f);
            const float dx = (gx - 64.0f) / 92.0f, dy = (gy - 50.0f) / 58.0f;
            const auto i = static_cast<size_t>(y * W + x);
            washA_[i] = std::exp(-(dx * dx + dy * dy) * 1.5f) * puff;
            washB_[i] = std::clamp(std::fabs(dx) * 1.5f - 0.25f, 0.0f, 1.0f) * std::exp(-dy * dy * 1.2f) * puff;
        }

    // Truss with diagonal bracing.
    for (int y = static_cast<int>((TrussY - 4.0f) * pen.sy); y < static_cast<int>((TrussY + 1.0f) * pen.sy); ++y)
        for (int x = 0; x < W; ++x) {
            const int gx = static_cast<int>(x / pen.sx), gy = static_cast<int>(y / pen.sy);
            if (gy == 2 || gy == 6)
                set_.set(x, y, RGB{112, 110, 136});
            else if ((gx + gy) % 8 == 0 || (gx - gy + 8) % 8 == 0)
                set_.set(x, y, RGB{70, 68, 92});
        }
    // Amp walls: two stacks a side, black tolex, silver trim, grey grille with the cones behind.
    const auto cab = [&](float x, float y, float w, float h, bool head) {
        pen.rect(x, y, x + w, y + h, {34, 28, 46});
        pen.rect(x, y, x + w, y + 1.0f, {150, 144, 170});
        if (head) {
            pen.rect(x + 1.0f, y + 2.0f, x + w - 1.0f, y + h - 1.0f, {186, 152, 84});  // brass panel
            for (float k = x + 2.0f; k < x + w - 2.0f; k += 2.0f) pen.rect(k, y + 3.0f, k + 1.0f, y + 4.0f, {50, 34, 30});
            return;
        }
        pen.rect(x + 1.0f, y + 2.0f, x + w - 1.0f, y + h - 1.0f, {76, 70, 94});
        for (float cy : {y + h * 0.31f, y + h * 0.75f})
            for (float cx : {x + w * 0.29f, x + w * 0.71f}) pen.ellipse(cx, cy, 3.0f, 3.0f, {48, 42, 64});
    };
    for (float x : {2.0f, 19.0f, 95.0f, 111.0f}) {
        cab(x, 47.0f, 15.0f, 6.0f, true);
        cab(x, 53.0f, 15.0f, 15.0f, false);
        cab(x, 68.0f, 15.0f, 15.0f, false);
    }
    // Boards.
    for (int y = static_cast<int>(FloorBack * pen.sy); y < static_cast<int>(StageLip * pen.sy); ++y)
        for (int x = 0; x < W; ++x) {
            const float gx = (x + 0.5f) / pen.sx, gy = (y + 0.5f) / pen.sy;
            if (gy < FloorFront) {
                const float t = (gy - FloorBack) / (FloorFront - FloorBack);
                const float board = (gx - 64.0f) / (0.75f + 0.25f * t) + 200.0f;
                const bool seam = static_cast<int>(board) % 9 == 0;
                set_.at(x, y) = lerp(RGB{74, 50, 74}, RGB{98, 66, 82}, t) * (seam ? 0.7f : 1.0f);
            }
            else
                set_.at(x, y) =
                    gy < FloorFront + 1.2f ? RGB{190, 160, 180} : RGB{36, 26, 48} * (static_cast<int>(gx) % 12 == 0 ? 1.5f : 1.0f);
        }
    // Drum riser.
    pen.rect(RiserX - 21.0f, RiserTop, RiserX + 21.0f, RiserTop + 1.5f, {190, 170, 200});
    pen.rect(RiserX - 21.0f, RiserTop + 1.5f, RiserX + 21.0f, FloorBack + 3.0f, {52, 40, 66});

    crowd_.clear();
    for (int r = 0; r < 3; ++r) {
        const int n = r == 0 ? 10 : r == 1 ? 7 : 4;
        for (int i = 0; i < n; ++i) {
            const auto u = static_cast<uint32_t>(r * 101 + i * 13 + 7);
            crowd_.push_back({(i + 0.5f + 0.85f * (hash(u) - 0.5f)) * 134.0f / n - 3.0f, r, hash(u * 3u), hash(u * 7u), hash(u * 11u)});
        }
    }
}

// One musician at the front of the stage. facing: -1 left, 1 right.
void AudioStageScene::draw_player(const Player& p)
{
    Pen pen(buf_);
    pen.origin = p.foot;
    pen.zoom = 1.16f;
    const RGB rim = p.rim;
    const float f = p.facing, nod = p.nod, sway = p.sway;
    const Vec foot = p.foot;
    // Weight shifts from foot to foot; the upper body follows further than the hips.
    const Vec hip = foot + Vec{-f * 0.6f + 2.4f * sway, -18.6f + 2.4f * nod + 0.8f * std::fabs(sway)};
    const Vec chest = hip + Vec{f * (0.8f + 3.6f * nod - 3.0f * p.lift) + 2.0f * sway, -11.5f + 1.4f * nod};
    const Vec head = chest + Vec{f * (1.0f + 4.4f * nod - 2.2f * p.lift) + 1.0f * sway, -6.6f + 3.2f * nod};
    const auto leg = [&](float side) {
        const Vec to = foot + Vec{side * p.stance, -1.0f};
        const Vec from = hip + Vec{side * 1.5f, 0.0f};
        const Vec knee = joint(from, to, 9.6f, 9.8f, -side);
        pen.limb(from, knee, 2.4f, 1.9f, p.trousers, rim);
        pen.limb(knee, to, 1.9f, 1.6f, p.trousers, rim);
        pen.limb(to, to + Vec{side * 2.2f, 0.4f}, 1.4f, 1.2f, Boot, rim * 0.7f);
    };
    // The first pass is a dark edge that keeps the figure clear of haze and amps.
    for (int pass = 0; pass < 2; ++pass) {
        pen.outline = pass == 0 ? 1.0f : 0.0f;
        leg(-1.0f);
        leg(1.0f);
        pen.limb(hip, chest, 3.0f, 3.9f, p.shirt, rim);
        if (pass == 1)
            pen.limb(chest, head, 1.5f, 1.5f, Skin * 0.7f);
        // Long hair flies on the beat.
        pen.limb(head + Vec{0.0f, -0.6f}, head + Vec{-f * (2.4f - 6.0f * nod) - 1.5f * sway, 5.6f - 1.5f * nod}, 3.4f, 2.0f, p.hair, rim);
        pen.disc(head + Vec{f * 1.2f, 0.5f}, 2.4f, Skin);
        pen.limb(head + Vec{-f * 0.6f, -1.9f}, head + Vec{f * 1.6f, -2.0f}, 1.7f, 1.4f, p.hair, rim);

        if (p.guitar) {
            // Guitar slung low; the neck swings up when the song lifts.
            const Vec body = hip + Vec{-f * 1.6f, -2.6f};
            const Vec neckEnd = body + Vec{f * ((p.bass ? 19.0f : 17.0f) - 5.0f * p.lift), -6.0f - 2.0f * nod - 11.0f * p.lift};
            const Vec shoulderF = chest + Vec{f * 3.0f, 0.4f}, shoulderB = chest + Vec{-f * 3.0f, 0.4f};
            const Vec fret = mix(body, neckEnd, 0.76f - 0.24f * p.slide);
            const Vec elbowF = joint(shoulderF, fret, 7.4f, 7.4f, f);
            pen.limb(body, neckEnd, 1.0f, 0.8f, {196, 140, 84});
            pen.limb(neckEnd, neckEnd + Vec{f * 2.4f, -1.2f}, 1.4f, 1.2f, p.instrument * 0.8f);
            pen.disc(body + Vec{-f * 3.0f, 1.4f}, 4.0f, p.instrument, {70, 60, 50});
            pen.disc(body + Vec{f * 2.4f, -0.4f}, 3.3f, p.instrument, {70, 60, 50});
            if (pass == 1)
                pen.limb(body + Vec{-f * 2.4f, 1.0f}, body + Vec{f * 2.4f, -0.8f}, 1.4f, 1.2f, {250, 244, 230});
            pen.limb(shoulderF, elbowF, 1.9f, 1.6f, p.shirt * 1.15f, rim);
            pen.limb(elbowF, fret, 1.5f, 1.4f, Skin);
            const Vec pick = body + Vec{f * 0.4f - f * 2.0f * p.strum, 3.4f - 8.0f * p.strum};
            const Vec elbowB = joint(shoulderB, pick, 7.6f, 7.2f, f);
            pen.limb(shoulderB, elbowB, 1.9f, 1.6f, p.shirt * 1.15f, rim);
            pen.limb(elbowB, pick, 1.5f, 1.4f, Skin);
        }
        else {
            // Singer: one hand on the mic, the stand leans along; the other arm goes up when the song lifts.
            const Vec mic = head + Vec{f * 4.6f, 1.6f};
            const Vec base = foot + Vec{f * 8.0f, 0.0f};
            pen.limb(mic, base, 0.55f, 0.55f, {210, 206, 224});
            pen.limb(base + Vec{-3.5f, 0.2f}, base + Vec{3.5f, 0.2f}, 0.8f, 0.8f, {130, 126, 150});
            const Vec shoulderF = chest + Vec{f * 3.0f, 0.2f}, shoulderB = chest + Vec{-f * 3.0f, 0.2f};
            const Vec grip = mic + Vec{f * 0.5f, 2.2f};
            const Vec elbowF = joint(shoulderF, grip, 6.6f, 6.6f, f);
            pen.limb(shoulderF, elbowF, 1.8f, 1.5f, p.shirt * 1.15f, rim);
            pen.limb(elbowF, grip, 1.4f, 1.3f, Skin);
            pen.disc(mic, 1.6f, {70, 66, 84}, {180, 180, 190});
            const Vec hand =
                mix(shoulderB + Vec{-f * (7.5f - 2.0f * sway), 8.0f}, shoulderB + Vec{-f * 6.5f + 2.0f * sway, -13.0f}, p.lift);
            const Vec elbowB = joint(shoulderB, hand, 7.4f, 7.4f, -f);
            pen.limb(shoulderB, elbowB, 1.8f, 1.5f, p.shirt * 1.15f, rim);
            pen.limb(elbowB, hand, 1.4f, 1.3f, Skin, rim);
        }
    }
}

void AudioStageScene::draw_drummer(const RGB& rim, const RGB& accent)
{
    Pen pen(buf_);
    const float x = RiserX;
    const Vec chest{x, 49.0f + 0.8f * kick_.v}, head{x + 0.8f * std::sin(sweep_), 41.5f + 1.6f * beat_.v};
    pen.limb({x, 62.0f}, chest, 3.6f, 4.2f, {56, 44, 80}, rim);
    pen.limb(head, head + Vec{0.0f, 3.0f}, 3.5f, 2.6f, {120, 54, 30}, rim);
    pen.disc(head + Vec{0.0f, 0.8f}, 2.3f, Skin);
    // Arms and sticks: the left comes down on the snare, the right rides the cymbal.
    const float lift[2] = {1.0f - snare_.v, 1.0f - beat_.v};
    for (int s = 0; s < 2; ++s) {
        const float d = s == 0 ? -1.0f : 1.0f;
        const Vec shoulder = chest + Vec{d * 3.8f, 0.0f};
        const Vec hand{x + d * 10.5f, 54.0f - 6.5f * lift[s]};
        const Vec elbow = joint(shoulder, hand, 5.8f, 5.8f, d);
        pen.limb(shoulder, elbow, 1.6f, 1.4f, Skin, rim);
        pen.limb(elbow, hand, 1.3f, 1.2f, Skin, rim);
        pen.limb(hand, {x + d * 15.0f, 55.0f - 11.0f * lift[s]}, 0.6f, 0.5f, {250, 226, 170});
    }
    // Kit: toms, bass drum facing us, cymbals out wide.
    const RGB shell{206, 34, 50}, chrome{226, 224, 240};
    for (float d : {-1.0f, 1.0f}) {
        pen.limb({x + d * 18.0f, 70.0f}, {x + d * 17.0f, 46.0f}, 0.5f, 0.5f, {150, 146, 170});
        const float dip = d * (d < 0.0f ? 1.4f + 1.6f * drop_.v : 1.2f + 1.4f * beat_.v);
        pen.limb({x + d * 17.0f - 6.0f, 45.6f - dip}, {x + d * 17.0f + 6.0f, 45.6f + dip}, 0.9f, 0.9f, {255, 206, 84}, {60, 60, 60});
        pen.rect(x + d * 13.0f - 5.0f, 60.0f, x + d * 13.0f + 5.0f, 70.0f, shell * 0.75f);  // snare and floor tom
        pen.rect(x + d * 13.0f - 5.0f, 59.0f, x + d * 13.0f + 5.0f, 60.4f, chrome);
        pen.rect(x + d * 5.5f - 4.2f, 53.4f, x + d * 5.5f + 4.2f, 59.0f, shell);
        pen.rect(x + d * 5.5f - 4.2f, 52.4f, x + d * 5.5f + 4.2f, 53.6f, chrome);
    }
    pen.disc({x, 64.0f}, 8.2f, chrome);
    pen.disc({x, 64.0f}, 7.2f, lerp(RGB{58, 44, 78}, accent, 0.35f + 0.5f * kick_.v));
    pen.disc({x, 64.0f}, 3.0f + 0.7f * kick_.v, RGB{250, 240, 230});
}

bool AudioStageScene::render(rgb_matrix::FrameCanvas* canvas)
{
    AudioState::Snapshot audio;
    float dt = 0;
    canvas->Clear();
    if (!begin_frame(audio, dt))
        return false;
    const int W = matrix_width, H = matrix_height;
    if (set_.w != W || set_.h != H)
        init_world();
    spectrum_.update(audio, dt, 0.05f, 0.3f);
    if (lightLevel_.empty())
        lightLevel_.assign(Lights, 0.0f);

    const float kickF = feature(audio, AudioProtocol::Feature::Kick);
    const float snareF = feature(audio, AudioProtocol::Feature::Snare);
    const float energy = std::min(1.0f, spectrum_.level * 1.6f);
    if (events_.beatHit) {
        beat_.hit();
        ++beats_;
    }
    if (events_.onsetHit) {
        if (kickF > 0.35f)
            kick_.hit(0.5f + 0.5f * kickF);
        if (snareF > 0.35f)
            snare_.hit(0.5f + 0.5f * snareF);
        strumDown_ = !strumDown_;
    }
    if (events_.dropHit) {
        drop_.hit();
        palette_.next();
    }
    if (events_.sectionHit)
        palette_.next();
    beat_.decay(dt, 0.22f);
    kick_.decay(dt, 0.18f);
    snare_.decay(dt, 0.16f);
    drop_.decay(dt, 2.5f);
    swell_ += (drop_.v - swell_) * (1.0f - std::exp(-dt / 0.25f));  // light swells in, it never jumps
    palette_.update(dt, 1.5f);
    strum_ += ((strumDown_ ? 1.0f : 0.0f) - strum_) * (1.0f - std::exp(-dt / 0.05f));
    raise_ += (std::max(drop_.v > 0.2f ? 1.0f : 0.0f, smoothstep(0.55f, 0.85f, energy)) - raise_) * (1.0f - std::exp(-dt / 0.25f));
    const float bpm = tempo(audio, 60.0f, 180.0f, 110.0f);
    // The band rocks from foot to foot, one side per beat (per two when the song is fast).
    groove_ += dt * Pi * bpm / (bpm > 135.0f ? 120.0f : 60.0f);
    if (groove_ > Tau * 64.0f)
        groove_ -= Tau * 64.0f;
    nod_ += (beat_.v - nod_) * (1.0f - std::exp(-dt / 0.07f));
    sweep_ += dt * (bpm / 60.0f) * (0.16f + energy * 0.14f);
    if (sweep_ > Tau * 100.0f)
        sweep_ -= Tau * 100.0f;

    // --- haze: the band stands in front of a glowing cloud, so its outline always reads ------
    const RGB main = hsv(palette_.value, 0.80f, 1.0f), second = hsv(palette_.value + 55.0f, 0.80f, 1.0f);
    const RGB a = main * (0.30f + 0.09f * energy + 0.03f * beat_.v + 0.05f * swell_), b = second * (0.26f + 0.08f * energy);
    for (size_t i = 0; i < buf_.px.size(); ++i) {
        if (set_.px[i].r >= 0.0f)
            continue;  // covered by the set below
        const float ka = washA_[i], kb = washB_[i];
        buf_.px[i] = {14.0f + a.r * ka + b.r * kb, 8.0f + a.g * ka + b.g * kb, 26.0f + a.b * ka + b.b * kb};
    }

    // --- moving heads: one light per band --------------------------------------------------------
    struct Beam {
        float lx, dx, dy, inv;
        RGB col;
    };
    std::array<Beam, Lights> beams{};
    std::array<RGB, Lights> lamp;
    Pen pen(buf_);
    for (int i = 0; i < Lights; ++i) {
        const auto n = static_cast<size_t>(i);
        const float target = spectrum_.band(static_cast<float>(i) / Lights, static_cast<float>(i + 1) / Lights);
        lightLevel_[n] += (target - lightLevel_[n]) * (1.0f - std::exp(-dt / 0.12f));
        const float lv = lightLevel_[n];
        const float lx = (i + 0.5f) / Lights * 128.0f;
        const float side = i < Lights / 2 ? 1.0f : -1.0f;
        // Mirrored sweeps; on a drop the beams open into a wide fan and leave the centre clear.
        const float t = i < Lights / 2 ? static_cast<float>(i) : static_cast<float>(Lights - 1 - i);
        const float fan = smoothstep(0.1f, 0.6f, swell_);
        const float angle = std::sin(sweep_ + t * 0.9f) * 0.42f * side * (1.0f - fan) + (lx - 64.0f) / 128.0f * 0.8f * fan;
        const RGB col = i % 2 == 0 ? hsv(palette_.value + 150.0f, 0.72f, 1.0f) : hsv(palette_.value + 20.0f, 0.68f, 1.0f);
        beams[n] = {lx, std::sin(angle), std::cos(angle), 1.0f, col * (0.18f + 0.30f * lv + 0.05f * swell_)};
        lamp[n] = lerp(col, RGB{255, 255, 255}, 0.5f) * (0.7f + 0.3f * lv);
        beams[n].inv = 1.0f / (0.125f + 0.03f * lv);
    }
    // Only the pixels inside each cone, and none that the amps or the boards cover.
    const float ux = 1.0f / pen.sx, uy = 1.0f / pen.sy;
    for (int y = static_cast<int>((TrussY + 2.0f) * pen.sy); y < static_cast<int>(FloorBack * pen.sy); ++y) {
        const float py = (y + 0.5f) * uy - TrussY;
        for (const auto& bm : beams) {
            const float from = -(py * bm.dy + 9.0f - bm.inv * py * bm.dx) / (bm.inv * bm.dy + bm.dx);
            const float to = (py * bm.dy + 9.0f + bm.inv * py * bm.dx) / (bm.inv * bm.dy - bm.dx);
            const int x0 = std::max(0, static_cast<int>((bm.lx + from) * pen.sx)),
                      x1 = std::min(W, static_cast<int>((bm.lx + to) * pen.sx) + 1);
            for (int x = x0; x < x1; ++x) {
                const auto i = static_cast<size_t>(y * W + x);
                if (set_.px[i].r >= 0.0f)
                    continue;
                const float px = (x + 0.5f) * ux - bm.lx;
                const float along = px * bm.dx + py * bm.dy, reach = along + 9.0f;
                const float edge = reach - std::fabs(px * bm.dy - py * bm.dx) * bm.inv;
                if (edge <= 0.0f)
                    continue;
                const float k = edge / reach, v = k * k * (1.0f - 0.0062f * along);
                auto& p = buf_.px[i];
                p.r += bm.col.r * v;
                p.g += bm.col.g * v;
                p.b += bm.col.b * v;
            }
        }
    }
    overlay(buf_, set_);
    for (int i = 0; i < Lights; ++i) {
        const float lx = beams[static_cast<size_t>(i)].lx;
        pen.rect(lx - 2.5f, TrussY - 1.0f, lx + 2.5f, TrussY + 2.0f, {30, 26, 42});
        pen.disc({lx, TrussY + 2.5f}, 1.9f, lamp[static_cast<size_t>(i)]);
        pen.pool(lx, TrussY + 2.5f, 7.0f, 6.0f, lamp[static_cast<size_t>(i)] * 0.35f);
    }

    // --- amps breathe with the bass, light falls on the boards --------------------------------------
    const float bass = spectrum_.band(0.0f, 0.2f);
    for (float x : {2.0f, 19.0f, 95.0f, 111.0f})
        for (float y : {57.6f, 64.2f, 72.6f, 79.2f})
            for (float cx : {x + 4.35f, x + 10.65f})
                pen.disc({cx, y}, 1.0f + 0.7f * kick_.v, lerp(RGB{104, 96, 124}, main, 0.3f + 0.4f * bass));
    pen.pool(64.0f, 88.0f, 62.0f, 10.0f, main * (0.20f + 0.06f * beat_.v));
    pen.pool(30.0f, 90.0f, 22.0f, 6.0f, second * 0.24f);
    pen.pool(100.0f, 90.0f, 22.0f, 6.0f, second * 0.24f);

    // --- the band ---------------------------------------------------------------------------------------
    const RGB rim = lerp(main, RGB{255, 255, 255}, 0.35f) * (0.78f + 0.12f * beat_.v);
    draw_drummer(rim, main);
    const float sway = std::sin(groove_);
    Player guitar{{17.0f, 92.0f}, 1.0f, nod_, strum_, 0.5f + 0.5f * std::sin(sweep_ * 1.7f)};
    guitar.sway = sway;
    guitar.lift = raise_;
    guitar.stance = 6.4f;
    guitar.shirt = {112, 24, 44};
    guitar.trousers = {38, 34, 62};
    guitar.hair = {70, 34, 26};
    guitar.instrument = {250, 196, 50};
    guitar.rim = rim;
    guitar.guitar = true;
    draw_player(guitar);
    Player bassist{
        {110.0f, 92.0f}, -1.0f, nod_ * (beats_ % 2 == 0 ? 0.8f : 0.5f), 1.0f - strum_, 0.5f + 0.5f * std::sin(sweep_ * 1.1f + 1.0f)};
    bassist.sway = std::sin(groove_ * 0.5f + 1.0f);  // slower and out of step with the guitar
    bassist.lift = 0.55f * raise_;
    bassist.stance = 5.6f;
    bassist.shirt = {40, 62, 96};
    bassist.trousers = {30, 26, 44};
    bassist.hair = {30, 20, 34};
    bassist.instrument = {232, 240, 250};
    bassist.rim = rim;
    bassist.guitar = bassist.bass = true;
    draw_player(bassist);
    Player singer{{48.0f, 94.0f}, 1.0f, 0.30f * nod_, 0.0f, 0.0f};
    singer.sway = 1.5f * std::sin(groove_ * 0.5f);
    singer.shirt = {222, 218, 232};
    singer.trousers = {52, 40, 84};
    singer.hair = {214, 156, 70};
    singer.rim = rim;
    singer.lift = raise_;
    draw_player(singer);
    // Wedge monitors along the front edge.
    for (float x : {36.0f, 62.0f, 88.0f})
        pen.quad({x - 5.0f, 95.5f}, {x - 3.5f, 91.5f}, {x + 3.5f, 91.5f}, {x + 5.0f, 95.5f}, {42, 34, 58}, {90, 80, 110});

    // --- crowd: three rows, darker and bigger towards us ---------------------------------------------------
    const float density = crowdSize_->get();
    const float lift = std::max(energy * 0.75f, smoothstep(0.1f, 0.5f, drop_.v));
    pen.rimWidth = 1.1f;
    const bool thin = render_quality_scale() < 0.75f;  // fewer heads far back when the Pi is busy
    for (const auto& c : crowd_) {
        if (c.pick > 0.55f * density + 0.45f * std::min(1.0f, density * 2.0f) || density <= 0.0f)
            continue;
        if (thin && c.row == 0 && c.phase > 0.5f)
            continue;
        const float s = (c.row == 0 ? 0.74f : c.row == 1 ? 1.08f : 1.55f) * (0.90f + 0.2f * c.phase);
        const float jump = beat_.v * (0.3f + 0.7f * c.phase) * (1.4f + 1.2f * drop_.v) * s;
        const float y = (c.row == 0 ? 104.0f : c.row == 1 ? 111.5f : 120.5f) + (c.pick - 0.5f) * 5.0f * s - jump;
        const float x = c.x + std::sin(sweep_ * 0.8f + c.phase * Tau) * 1.2f * s;
        const RGB body = c.row == 0 ? lerp(RGB{46, 26, 60}, main, 0.09f) : c.row == 1 ? lerp(RGB{28, 15, 42}, main, 0.04f) : RGB{13, 7, 24};
        const RGB edge = rim * (c.row == 0 ? 0.50f : c.row == 1 ? 0.70f : 0.85f);
        pen.light = {(64.0f - x) / 100.0f, -0.9f};
        // Lit shoulders, the body below stays dark.
        pen.rect(x - 4.4f * s, y + 8.0f * s, x + 4.4f * s, 128.0f, body * 0.62f);
        pen.limb({x - 2.9f * s, y + 7.6f * s}, {x + 2.9f * s, y + 7.6f * s}, 2.4f * s, 2.4f * s, body, edge);
        pen.limb({x, y + 2.0f * s}, {x, y + 5.0f * s}, 1.6f * s, 1.8f * s, body);
        // Most people just watch and nod; a few throw a hand up, more when the song lifts.
        if (c.hand < 0.12f + 0.24f * lift) {
            const float d = c.phase > 0.5f ? 1.0f : -1.0f;
            const float wave = std::sin(sweep_ * 0.9f + c.phase * Tau) * 2.4f * s, reach = 4.0f + 5.0f * c.pick;
            const auto raised = [&](float dir) {
                const Vec shoulder{x + dir * 4.2f * s, y + 6.0f * s}, hand{x + dir * 7.0f * s + wave, y - reach * s};
                const Vec elbow = joint(shoulder, hand, 6.9f * s, 6.6f * s, dir);
                pen.limb(shoulder, elbow, 1.6f * s, 1.4f * s, body, edge);
                pen.limb(elbow, hand, 1.4f * s, 1.2f * s, body, edge);
                pen.disc(hand, 1.7f * s, body, edge);
            };
            raised(d);
            if (c.hand < 0.05f)
                raised(-d);
        }
        pen.limb({x, y - 0.4f * s}, {x, y + 0.6f * s}, 3.1f * s, 2.9f * s, body, edge);
        // Different hair, so no two heads are alike.
        switch (static_cast<int>(c.pick * 50.0f) % 5) {
            case 0:  // bun
                pen.disc({x + 0.6f * s, y - 4.0f * s}, 1.6f * s, body, edge);
                break;
            case 1:  // long hair
                pen.limb({x - 2.2f * s, y}, {x - 2.8f * s, y + 5.5f * s}, 1.7f * s, 1.3f * s, body, edge);
                pen.limb({x + 2.2f * s, y}, {x + 2.8f * s, y + 5.5f * s}, 1.7f * s, 1.3f * s, body, edge);
                break;
            case 2:  // afro
                pen.disc({x, y - 1.2f * s}, 4.4f * s, body, edge);
                break;
            case 3:  // ponytail
                pen.limb({x + 2.6f * s, y - 1.6f * s}, {x + 4.6f * s, y + 3.0f * s}, 1.3f * s, 0.7f * s, body, edge);
                break;
            default:
                break;
        }
    }

    // --- blinder on drops: one warm swell that fades out. No flicker:
    // fast strobing (3-30 Hz) is a photosensitivity risk in a room.
    if (strobe_->get() && swell_ > 0.05f) {
        const float glowUp = swell_ * swell_;
        for (float x : {20.0f, 108.0f}) pen.pool(x, 12.0f, 34.0f, 30.0f, RGB{255, 170, 90} * (0.20f * glowUp));
    }

    buf_.blit(canvas);
    return true;
}

SceneDescriptor AudioStageScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "stage";
    d.tags = {"music", "concert", "stage", "night", "spectrum", "audio-reactive", "beat-driven", "music-showcase", "style:rock",
              "style:party", "drop-reactive"};
    d.intensity = 0.72f;
    d.motion = 0.70f;
    d.music_affinity = 1.0f;
    d.performance_cost = 0.45f;
    return d;
}
}  // namespace Scenes
