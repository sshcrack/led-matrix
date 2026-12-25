#include "SoccerScene.h"

#include "LandscapeKit.h"

using namespace Hobbies;

namespace {
// The pitch in its own units (one unit is one pixel at the far touchline):
// x runs along it, d from the far touchline towards the viewer.
constexpr float Left = 24.0f, Right = 232.0f, Deep = 98.0f, Mid = Deep * 0.5f;
constexpr int World = 256;
constexpr float Mouth = 15.0f, Bar = 17.0f, NetDeep = 9.0f;   // the goals
constexpr float FarRow = 59.0f, Rows = 60.0f, Widen = 0.45f;  // perspective
constexpr int StandTop = 22, Tiers = 5, TierRows = 5, Boards = 50;

struct Spot {
    float x, y, s;
};
float row_scale(float y)
{
    return 1.0f + Widen * (y - FarRow) / Rows;
}
float depth_of(float y)
{
    const float t = (y - FarRow) / Rows;
    return Deep * (1.0f + Widen) * t / (1.0f + Widen * t);
}
Spot project(float camera, float x, float d, float height = 0.0f)
{
    const float q = d / (Deep * (1.0f + Widen)), t = q / (1.0f - Widen * q);
    const float s = 1.0f + Widen * t;
    return {64.0f + (x - camera) * s, FarRow + Rows * t - height * s, s};
}
float length(Point a)
{
    return std::sqrt(a.x * a.x + a.y * a.y);
}
Point toward(Point from, Point to)
{
    const Point d{to.x - from.x, to.y - from.y};
    const float l = std::max(0.001f, length(d));
    return {d.x / l, d.y / l};
}
float distance(Point a, Point b)
{
    return length({a.x - b.x, a.y - b.y});
}
constexpr std::array<Rgb, 2> Shirts{{{0.93f, 0.15f, 0.13f}, {0.20f, 0.42f, 0.98f}}};
constexpr std::array<Rgb, 2> Keepers{{{1.0f, 0.80f, 0.10f}, {0.20f, 0.90f, 0.45f}}};
}  // namespace

SoccerScene::SoccerScene()
{
    // A floodlit night match: the weather and season follow reality, the
    // time stays night (the floodlights are the scene).
    Environment::Adapt adapt;
    adapt.time = false;
    adapt.season_variants = {Environment::Season::Winter};
    adapt.weather_variants = {Environment::Weather::Rain, Environment::Weather::Fog, Environment::Weather::Snow};
    use_environment({Environment::TimeOfDay::Night, Environment::Weather::Clear, Environment::Season::Summer}, adapt);
}

// ---------------------------------------------------------------- painting
void SoccerScene::paint_lines()
{
    const auto on_line = [](float x, float d) {
        const float wide = 0.62f, tall = 0.95f;
        const bool inside = x > Left - wide && x < Right + wide && d > -tall && d < Deep + tall;
        if (!inside)
            return false;
        if (std::fabs(x - Left) < wide || std::fabs(x - Right) < wide || std::fabs(d) < tall || std::fabs(d - Deep) < tall)
            return true;
        const float cx = 0.5f * (Left + Right), from_mid = std::hypot(x - cx, d - Mid);
        if (std::fabs(x - cx) < wide || std::fabs(from_mid - 19.0f) < 0.75f || from_mid < 1.6f)
            return true;
        const float in = std::min(x - Left, Right - x), off = std::fabs(d - Mid);
        if ((std::fabs(in - 34.0f) < wide && off < 33.0f) || (std::fabs(off - 33.0f) < tall && in < 34.0f))
            return true;
        if ((std::fabs(in - 13.0f) < wide && off < 21.0f) || (std::fabs(off - 21.0f) < tall && in < 13.0f))
            return true;
        const float from_spot = std::hypot(in - 24.0f, d - Mid);
        return from_spot < 1.2f || (in > 34.0f && std::fabs(from_spot - 17.0f) < 0.75f);
    };
    lines_.assign(static_cast<size_t>(World * 128), 0.0f);
    for (int y = static_cast<int>(FarRow) - 1; y < 128; ++y)
        for (int x = 0; x < World; ++x) {
            int hits = 0;
            for (int j = 0; j < 4; ++j)
                for (int i = 0; i < 3; ++i) hits += on_line(x + (i + 0.5f) / 3.0f, depth_of(y + (j + 0.5f) / 4.0f));
            lines_[static_cast<size_t>(y * World + x)] = hits / 12.0f;
        }
}

void SoccerScene::paint_stadium()
{
    const auto& L = env();
    Canvas sky;
    sky.resize(128, 128);
    const Environment::Surface s{sky.px.data(), 128, 128, 1.0f};
    Environment::paint_sky(s, L, 40);
    Environment::paint_stars(s, L, 26, 1.7f, 41, 60);
    Environment::paint_moon(s, L, {92, 6}, 3.5f);
    Environment::paint_clouds(s, L, 20.0f, 0, 16, 0, 9);
    // The town glows behind the stand.
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 128; ++x)
            sky.add(x, y, mix({0.46f, 0.24f, 0.30f}, {0.40f, 0.42f, 0.48f}, L.overcast), 0.55f * (y / 40.0f) * (y / 40.0f) * 4.0f);
    sky_ = std::move(sky.px);

    Canvas bg;
    bg.resize(World, 128);
    const Rgb nothing{-1, -1, -1};
    for (int i = 0; i < World * 128; ++i) bg.set(i % World, i / World, nothing);
    const auto day = studio(L);
    Painter p(bg, day);
    // Roof of the far stand: a bright edge, ribs and lamps under it.
    const auto roof_row = [](int x) { return 13 + static_cast<int>(2.6f * std::pow(std::fabs(x - 128) / 128.0f, 2.0f)); };
    for (int x = 0; x < World; ++x) {
        const int top = roof_row(x);
        for (int y = top; y < StandTop; ++y) {
            const float v = static_cast<float>(y - top) / (StandTop - top);
            Rgb c = mix({0.40f, 0.45f, 0.58f}, {0.15f, 0.17f, 0.27f}, v);
            if (x % 16 == 0)
                c = scale(c, 1.5f);
            else if (x % 16 == 1)
                c = scale(c, 0.6f);
            c = scale(c, 0.88f + 0.2f * grain(x, y, 3));
            if (y <= top + 1)
                c = mix({0.62f, 0.68f, 0.82f}, {0.94f, 0.96f, 1.0f}, L.snow_cover);
            bg.set(x, y, c);
        }
        bg.set(x, StandTop - 1, x % 16 > 4 && x % 16 < 13 ? Rgb{1.0f, 0.93f, 0.74f} : Rgb{0.22f, 0.22f, 0.30f});
    }
    if (L.snow_cover > 0.05f)
        for (int x = 0; x < World; ++x)
            if (soft_noise(x * 0.2f, 1, 5) > 0.35f)
                bg.set(x, roof_row(x) - 1, scale({0.86f, 0.90f, 1.0f}, 0.6f + 0.4f * L.snow_cover));
    // Tiers of seats: the crowd is drawn on them every frame.
    for (int y = StandTop; y < Boards; ++y)
        for (int x = 0; x < World; ++x) {
            const int in = (y - StandTop) % TierRows;
            const float v = static_cast<float>(y - StandTop) / (Boards - StandTop);
            Rgb c = in == 4 ? Rgb{0.24f, 0.25f, 0.36f} : in == 0 ? Rgb{0.075f, 0.08f, 0.15f} : Rgb{0.12f, 0.13f, 0.22f};
            c = scale(c, 0.65f + 0.55f * v);
            const int aisle = x % 52;
            if (aisle < 4)
                c = scale(Rgb{0.46f, 0.46f, 0.54f}, (in % 2 ? 0.52f : 0.80f) * (0.6f + 0.5f * v));
            if (aisle >= 24 && aisle < 32 && y > StandTop + 12 && y < StandTop + 20)  // a lit way out
                c = aisle == 24 || aisle == 31 || y == StandTop + 13
                        ? Rgb{0.36f, 0.36f, 0.46f}
                        : mix({0.98f, 0.70f, 0.36f}, {0.42f, 0.22f, 0.14f}, (y - StandTop - 13) / 9.0f);
            bg.set(x, y, c);
        }
    // Boards along the pitch: coloured panels with plain shapes.
    static constexpr std::array<std::array<Rgb, 2>, 5> panels{{{{{0.10f, 0.26f, 0.62f}, {0.60f, 0.85f, 1.0f}}},
                                                               {{{0.86f, 0.58f, 0.10f}, {1.0f, 0.92f, 0.62f}}},
                                                               {{{0.06f, 0.42f, 0.36f}, {0.62f, 1.0f, 0.78f}}},
                                                               {{{0.68f, 0.14f, 0.16f}, {1.0f, 0.78f, 0.62f}}},
                                                               {{{0.36f, 0.16f, 0.52f}, {0.90f, 0.70f, 1.0f}}}}};
    for (int x = 0; x < World; ++x)
        for (int y = Boards; y < Boards + 7; ++y) {
            const int panel = x / 32, in = x % 32, j = y - Boards;
            const auto& [ground, mark] = panels[static_cast<size_t>(panel % 5)];
            bool shape = false;
            if (panel % 4 == 0)
                shape = (in + (j < 3 ? j : 5 - j) * 1) % 8 < 3 && j > 0 && j < 6;  // chevrons
            else if (panel % 4 == 1)
                shape = std::hypot((in % 11) - 5.0f, j - 3.0f) < 2.3f;  // discs
            else if (panel % 4 == 2)
                shape = (in + j) % 7 < 2;  // slants
            else
                shape = j == 2 + static_cast<int>(std::lround(1.4f * std::sin(in * 0.55f))) + 1;  // a wave
            Rgb c = shape && in > 1 && in < 30 ? mark : scale(ground, 1.12f - 0.05f * j);
            if (in == 0)
                c = {0.07f, 0.08f, 0.12f};
            if (j == 0)
                c = mix(scale(c, 1.3f), {0.95f, 0.97f, 1.0f}, 0.35f + 0.6f * L.snow_cover);
            bg.set(x, y, scale(c, 0.90f));
        }
    // Floodlight masts behind the stand.
    for (int mx : {40, 128, 216}) {
        const int top = mx == 128 ? 2 : 1;
        for (int y = top; y < roof_row(mx); ++y) {
            bg.set(mx, y, {0.42f, 0.46f, 0.58f});
            if (y % 3 == 0)
                bg.set(mx + 1, y, {0.30f, 0.34f, 0.46f});
        }
        for (int j = 0; j < 6; ++j)
            for (int i = -7; i <= 7; ++i)
                bg.set(mx + i, top + j, (i + 7) % 3 != 2 && j % 3 != 2 ? Rgb{1.0f, 0.98f, 0.90f} : Rgb{0.34f, 0.36f, 0.44f});
    }
    built_.assign(static_cast<size_t>(World * 128), 0);
    for (size_t i = 0; i < built_.size(); ++i) built_[i] = bg.px[i * 3] >= 0.0f || i >= static_cast<size_t>(World) * StandTop;

    // Grass: mown stripes, worn goalmouths, pools of light. Snow lies along
    // the sides and is trampled green where they play.
    const Rgb light = p.grass({0.24f, 0.60f, 0.22f}), dark = p.grass({0.15f, 0.47f, 0.19f});
    for (int y = Boards + 7; y < 128; ++y)
        for (int x = 0; x < World; ++x) {
            const float d = depth_of(static_cast<float>(y) + 0.5f), in = std::min(x - Left, Right - x);
            const bool field = d > -2 && d < Deep + 2 && in > -3;
            const int stripe = static_cast<int>(std::floor((x - Left) / 13.0f));
            Rgb c = stripe & 1 ? light : dark;
            if (!field)
                c = scale(dark, 0.72f);
            const float patch = soft_noise(x * 0.09f, d * 0.09f, 6), fine = grain(x, y, 7);
            float f = 0.86f + 0.24f * patch + 0.17f * (fine - 0.5f);
            if (grain(x, y, 8) > 0.93f)
                f *= 1.18f;  // blades that catch the light
            const float worn = std::clamp(1.0f - std::hypot((in - 5) / 14.0f, (d - Mid) / 21.0f), 0.0f, 1.0f) +
                               0.6f * std::clamp(1.0f - std::hypot((x - 128) / 12.0f, (d - Mid) / 15.0f), 0.0f, 1.0f);
            c = mix(c, {0.46f, 0.44f, 0.22f}, std::min(0.6f, worn * (0.35f + 0.8f * patch)));
            const float trodden = std::clamp(1.25f - std::hypot((x - 128) / 92.0f, (d - Mid) / 40.0f), 0.0f, 1.0f) + 0.5f * worn;
            const float snow = std::clamp(L.snow_cover * (1.10f - 0.62f * trodden * (0.30f + 0.9f * patch)), 0.0f, 0.95f);
            c = mix(c, scale({0.93f, 0.96f, 1.0f}, 1.02f + 0.08f * (stripe & 1)), snow);
            const float pool = 0.92f + 0.16f * std::sin((x - 40) * kTau / 88.0f + kPi * 0.5f) * (1.0f - y / 160.0f);
            f *= pool * (1.0f - 0.30f * std::pow((y - FarRow) / 69.0f, 3.0f));
            c = scale(c, f * (1.0f - 0.16f * L.wetness));
            const float line = lines_[static_cast<size_t>(y * World + x)];
            c = mix(c, mix({0.94f, 0.98f, 0.92f}, {0.90f, 0.22f, 0.14f}, L.snow_cover), line * (0.72f + 0.25f * fine));
            // The boards throw a thin shadow and some colour on the grass.
            if (y < Boards + 9)
                c = scale(c, 0.62f + 0.16f * (y - Boards - 7));
            if (L.wetness > 0.02f) {
                const float gleam =
                    std::pow(0.5f + 0.5f * std::sin((x - 40) * kTau / 88.0f + kPi * 0.5f), 6.0f) * soft_noise(x * 0.35f, y * 0.9f, 12);
                c = mix(c, {0.80f, 0.90f, 1.0f}, 0.55f * L.wetness * gleam * (1.0f - (y - 57) / 74.0f));
            }
            bg.set(x, y, c);
        }
    stadium_ = std::move(bg.px);
}

// ---------------------------------------------------------------- the match
void SoccerScene::kickoff(int team)
{
    static constexpr float homes[][2] = {{0.02f, 0.50f}, {0.20f, 0.24f}, {0.20f, 0.76f}, {0.40f, 0.50f}, {0.62f, 0.20f}, {0.62f, 0.80f}};
    for (size_t i = 0; i < players_.size(); ++i) {
        auto& p = players_[i];
        const auto& h = homes[i % 6];
        const float fx = p.team == 0 ? h[0] : 1.0f - h[0], fd = p.team == 0 ? h[1] : 1.0f - h[1];
        p.home = {Left + (Right - Left) * fx, Deep * fd};
        p.dive = p.kick = -1.0f;
        p.dazed = 0.0f;
    }
    phase_ = Phase::Play;
    phaseT_ = 0.0f;
    ball_ = {128, Mid};
    ballVel_ = {};
    ballZ_ = ballVz_ = 0.0f;
    shot_ = false;
    target_ = -1;
    owner_ = team * 6 + 3;
    lastTeam_ = team;
    heading_ = {team == 0 ? 1.0f : -1.0f, 0.0f};
    hold_ = 0.0f;
    holdMin_ = 0.7f;
}

void SoccerScene::initialize(int width, int height)
{
    AudioHobbyScene::initialize(width, height);
    use_art_canvas();
    paint_lines();
    key_ = {};
    stadium_.clear();
    flashes_.clear();
    cheer_ = net_ = wave_ = 0.0f;
    wantShot_ = false;
    for (size_t i = 0; i < players_.size(); ++i) {
        players_[i] = {};
        players_[i].team = i < 6 ? 0 : 1;
        players_[i].keeper = i % 6 == 0;
        players_[i].stride = rnd();
        players_[i].mood = rnd() * kTau;
        players_[i].face = i < 6 ? 1.0f : -1.0f;
    }
    kickoff(rnd() < 0.5f ? 0 : 1);
    for (auto& p : players_) p.pos = {p.home.x + (128 - p.home.x) * (p.keeper ? 0.0f : 0.25f), p.home.y};
    camera_ = 128;
    // Open in the middle of an attack.
    for (int i = 0; i < 900; ++i) {
        step(1.0f / 30.0f);
        const bool attack = phase_ == Phase::Play && owner_ >= 0 && !players_[static_cast<size_t>(owner_)].keeper &&
                            std::fabs(ball_.x - (players_[static_cast<size_t>(owner_)].team == 0 ? Right : Left)) < 95.0f;
        if (i > 60 && attack)
            break;
    }
    trail_.fill({-10, -10});
}

float SoccerScene::pressure(const Player& p) const
{
    float nearest = 1e9f;
    for (const auto& o : players_)
        if (o.team != p.team && !o.keeper)
            nearest = std::min(nearest, distance(o.pos, p.pos));
    return nearest;
}

void SoccerScene::take(int id)
{
    auto& p = players_[static_cast<size_t>(id)];
    if (p.team != lastTeam_ || p.keeper)
        shot_ = false;
    owner_ = id;
    lastTeam_ = p.team;
    target_ = -1;
    hold_ = 0.0f;
    holdMin_ = p.keeper ? 1.3f : 0.45f + 1.1f * rnd();
    ballZ_ = ballVz_ = 0.0f;
    const float speed = length(p.vel);
    heading_ = speed > 4 ? Point{p.vel.x / speed, p.vel.y / speed} : Point{p.team == 0 ? 1.0f : -1.0f, 0.0f};
}

void SoccerScene::kick_ball(Point to, float speed, float rise)
{
    auto& p = players_[static_cast<size_t>(owner_)];
    const Point d = toward(ball_, to);
    ballVel_ = {d.x * speed, d.y * speed};
    ballVz_ = rise;
    p.kick = 0.0f;
    p.dazed = 0.45f;
    owner_ = -1;
}

void SoccerScene::shoot()
{
    const auto& p = players_[static_cast<size_t>(owner_)];
    const float line = p.team == 0 ? Right : Left;
    const float corner = rnd() < 0.5f ? -1.0f : 1.0f;
    const Point aim{line, Mid + corner * Mouth * (0.45f + 0.62f * rnd())};
    const float span = distance(ball_, aim), speed = 125.0f + 25.0f * rnd(), time = span / speed;
    const float height = 2.0f + 11.0f * rnd();
    target_ = -1;
    shot_ = true;
    wantShot_ = false;
    kick_ball(aim, speed, height / time + 0.5f * 90.0f * time);
    // The keeper reads it, most of the time.
    auto& k = players_[p.team == 0 ? 6u : 0u];
    k.diveTo = std::clamp(aim.y + (rnd() - 0.5f) * 13.0f, Mid - Mouth - 1, Mid + Mouth + 1);
    k.dive = -0.18f - std::max(0.0f, time - 0.55f);  // reacts, then leaps
}

void SoccerScene::decide()
{
    const auto& p = players_[static_cast<size_t>(owner_)];
    const float dir = p.team == 0 ? 1.0f : -1.0f, line = p.team == 0 ? Right : Left;
    const float to_goal = distance(p.pos, {line, Mid});
    if (!p.keeper && (to_goal < 48 || (wantShot_ && to_goal < 105)) && (wantShot_ || rnd() < 0.75f)) {
        shoot();
        return;
    }
    // Look for the best team mate: free, further forward, with an open lane.
    int best = -1;
    float best_score = -1e9f;
    bool lofted = false;
    for (size_t i = 0; i < players_.size(); ++i) {
        const auto& m = players_[i];
        if (m.team != p.team || m.keeper || static_cast<int>(i) == owner_)
            continue;
        const float span = distance(m.pos, p.pos);
        if (span < 18 || span > 130)
            continue;
        const Point lane = toward(p.pos, m.pos);
        float blocked = 1e9f;
        for (const auto& o : players_) {
            if (o.team == p.team)
                continue;
            const float along = (o.pos.x - p.pos.x) * lane.x + (o.pos.y - p.pos.y) * lane.y;
            if (along > 4 && along < span)
                blocked = std::min(blocked, std::fabs((o.pos.x - p.pos.x) * lane.y - (o.pos.y - p.pos.y) * lane.x));
        }
        const float score = 0.55f * (m.pos.x - p.pos.x) * dir + 1.2f * std::min(22.0f, pressure(m)) + 1.6f * std::min(9.0f, blocked) -
                            0.18f * std::fabs(span - 55) + 26 * rnd();
        if (score > best_score) {
            best_score = score;
            best = static_cast<int>(i);
            lofted = blocked < 5 && span > 34;
        }
    }
    if (best < 0)
        return;
    const auto& m = players_[static_cast<size_t>(best)];
    const float span = distance(m.pos, ball_), speed = lofted ? 62.0f + 0.35f * span : std::sqrt(38.0f * 38.0f + 2 * 26.0f * span);
    const float time = span / speed;
    const Point lead{std::clamp(m.pos.x + m.vel.x * time * 0.9f, Left + 4, Right - 4),
                     std::clamp(m.pos.y + m.vel.y * time * 0.9f, 4.0f, Deep - 4)};
    target_ = best;
    shot_ = false;
    kick_ball(lead, speed, lofted ? 45.0f * time : 4.0f);
}

void SoccerScene::move_players(float dt)
{
    const int side = owner_ >= 0 ? players_[static_cast<size_t>(owner_)].team : lastTeam_;
    const float push = (ball_.x - 128.0f) * 0.55f;
    // Who goes for the ball in either team, and who backs them up.
    std::array<int, 2> first{-1, -1}, second{-1, -1};
    const Point ahead{ball_.x + ballVel_.x * 0.35f, ball_.y + ballVel_.y * 0.35f};
    for (size_t t = 0; t < 2; ++t) {
        float a = 1e9f, b = 1e9f;
        for (size_t i = t * 6 + 1; i < t * 6 + 6; ++i) {
            const float span = distance(players_[i].pos, ahead) + (players_[i].dazed > 0 ? 25.0f : 0.0f);
            if (span < a) {
                b = a;
                second[t] = first[t];
                a = span;
                first[t] = static_cast<int>(i);
            }
            else if (span < b) {
                b = span;
                second[t] = static_cast<int>(i);
            }
        }
    }
    for (size_t i = 0; i < players_.size(); ++i) {
        auto& p = players_[i];
        const int id = static_cast<int>(i);
        const auto t = static_cast<size_t>(p.team);
        const float dir = p.team == 0 ? 1.0f : -1.0f, own = p.team == 0 ? Left : Right, theirs = p.team == 0 ? Right : Left;
        p.dazed = std::max(0.0f, p.dazed - dt);
        if (p.kick >= 0 && (p.kick += dt) > 0.42f)
            p.kick = -1.0f;
        if (p.dive > -1.0f && (p.dive += dt) > 1.15f)
            p.dive = -1.0f;
        // A drifting home position keeps everybody on the move.
        Point goal{p.home.x + push + 9 * std::sin(t_ * 0.45f + p.mood),
                   p.home.y + (ball_.y - p.home.y) * 0.22f + 7 * std::sin(t_ * 0.37f + 2 * p.mood)};
        float pace = 24.0f;
        if (phase_ != Phase::Play) {
            const bool won = p.team == players_[static_cast<size_t>(scorer_)].team;
            const float corner_x = players_[static_cast<size_t>(scorer_)].team == 0 ? Right - 20 : Left + 20;
            if (phase_ == Phase::Goal && won && !p.keeper) {
                goal = id == scorer_ ? Point{corner_x, 80} : Point{corner_x - dir * (13 + 5.0f * (i % 3)), 66 + 9.0f * (i % 3)};
                pace = id == scorer_ ? 40.0f : 36.0f;
            }
            else {
                goal = p.keeper ? p.home : Point{p.home.x + (128 - p.home.x) * 0.25f, p.home.y};
                pace = phase_ == Phase::Goal ? 11.0f : 34.0f;
            }
        }
        else if (p.keeper) {
            const Point to = toward({own, Mid}, ball_);
            goal = {own + dir * 6 + to.x * 4, std::clamp(Mid + to.y * 15, Mid - Mouth, Mid + Mouth)};
            const bool loose =
                owner_ < 0 && !shot_ && std::fabs(ball_.x - own) < 26 && length(ballVel_) < 45 && std::fabs(ball_.y - Mid) < 40;
            if (loose)
                goal = ball_, pace = 40.0f;
            if (owner_ == id)
                goal = {own + dir * 15, Mid + 5 * std::sin(p.mood + t_)}, pace = 14.0f;
            if (p.dive > 0 && p.dive < 0.5f)
                goal = {p.pos.x, p.diveTo}, pace = 62.0f;
            else if (p.dive >= 0.5f)
                pace = 0.0f;
        }
        else if (id == owner_) {
            // Dribble at the goal, swerving round whoever stands in the way.
            Point want = toward(p.pos, {theirs, Mid + (p.home.y - Mid) * 0.35f});
            for (const auto& o : players_) {
                if (o.team == p.team)
                    continue;
                const float span = distance(o.pos, p.pos);
                if (span < 26 && (o.pos.x - p.pos.x) * dir > -4)
                    want.y += (p.pos.y >= o.pos.y ? 1.0f : -1.0f) * 1.3f * (1.0f - span / 26.0f);
            }
            if (p.pos.y < 9)
                want.y = std::max(want.y, 0.25f);
            if (p.pos.y > Deep - 9)
                want.y = std::min(want.y, -0.25f);
            const float l = std::max(0.01f, length(want)), turn = 1.0f - std::exp(-dt * 4.5f);
            heading_ = {heading_.x + (want.x / l - heading_.x) * turn, heading_.y + (want.y / l - heading_.y) * turn};
            goal = {p.pos.x + heading_.x * 30, p.pos.y + heading_.y * 30};
            pace = 31.0f;
        }
        else if (id == target_ && owner_ < 0) {
            goal = ahead;
            pace = 42.0f;
        }
        else if (owner_ < 0 && !shot_ && id == first[t] && (target_ < 0 || p.team != lastTeam_)) {
            goal = ahead;
            pace = 43.0f;
        }
        else if (p.team != side) {
            if (id == first[t]) {  // press from the goal side
                goal = {ball_.x - dir * 2.0f, ball_.y};
                pace = 37.0f;
            }
            else if (id == second[t]) {
                goal = {ball_.x - dir * 21.0f, ball_.y + (Mid - ball_.y) * 0.4f};
                pace = 32.0f;
            }
            else {
                // Mark the nearest opponent, a step nearer to the own goal.
                const Player* mark = nullptr;
                float closest = 48.0f;
                for (const auto& o : players_)
                    if (o.team != p.team && !o.keeper && distance(o.pos, goal) < closest) {
                        closest = distance(o.pos, goal);
                        mark = &o;
                    }
                if (mark)
                    goal = {0.45f * goal.x + 0.55f * (mark->pos.x - dir * 9), 0.45f * goal.y + 0.55f * mark->pos.y};
                pace = 30.0f;
            }
        }
        else {
            goal.x += dir * 22;  // the team in possession moves up
            pace = 31.0f;
        }
        if (phase_ == Phase::Play && !p.keeper) {
            goal.x = std::clamp(goal.x, Left + 3, Right - 3);
            goal.y = std::clamp(goal.y, 3.0f, Deep - 3);
        }
        // Steer: accelerate, slow down on arrival, keep apart.
        const Point to{goal.x - p.pos.x, goal.y - p.pos.y};
        const float span = length(to), speed = span < 1.2f ? 0.0f : std::min(pace, span * 2.6f);
        Point want = span > 0.01f ? Point{to.x / span * speed, to.y / span * speed} : Point{};
        for (size_t j = 0; j < players_.size(); ++j) {
            const Point away{p.pos.x - players_[j].pos.x, p.pos.y - players_[j].pos.y};
            const float gap = length(away), room = players_[j].team == p.team ? 14.0f : 6.5f;
            if (j != i && gap < room && gap > 0.01f) {
                want.x += away.x / gap * (room - gap) * 3.0f;
                want.y += away.y / gap * (room - gap) * 3.0f;
            }
        }
        const float grip = 1.0f - std::exp(-dt * (p.dive > 0 ? 14.0f : 4.8f));
        p.vel.x += (want.x - p.vel.x) * grip;
        p.vel.y += (want.y - p.vel.y) * grip;
        p.pos.x += p.vel.x * dt;
        p.pos.y = std::clamp(p.pos.y + p.vel.y * dt, 0.0f, Deep);
        const float going = length(p.vel);
        p.stride += going * dt / (13.0f + 0.32f * going);
        // Face where they run; standing players watch the ball.
        const float to_ball = std::clamp((ball_.x - p.pos.x) * 0.12f, -1.0f, 1.0f);
        const float face = going > 9 ? std::clamp(p.vel.x / going * 1.6f, -1.0f, 1.0f) : to_ball;
        p.face += (face - p.face) * (1.0f - std::exp(-dt * 8.0f));
    }
}

void SoccerScene::move_ball(float dt)
{
    if (owner_ >= 0) {
        const auto& p = players_[static_cast<size_t>(owner_)];
        // Small touches: the ball runs ahead and is caught up with again.
        touch_ = fract(touch_ + dt * 1.7f);
        const float lead = p.keeper ? 2.5f : 3.6f + 2.6f * std::sin(touch_ * kPi);
        const Point feet{p.pos.x + heading_.x * lead, p.pos.y + heading_.y * lead + 0.8f};
        const float pull = 1.0f - std::exp(-dt * 16.0f);
        const Point before = ball_;
        ball_ = {ball_.x + (feet.x - ball_.x) * pull, ball_.y + (feet.y - ball_.y) * pull};
        ballVel_ = p.vel;
        spin_ += (ball_.x - before.x) * 0.5f;
        ballZ_ = p.keeper && hold_ < holdMin_ - 0.25f ? 7.0f : 0.0f;  // in the keeper's hands
        return;
    }
    const float before = ball_.x;
    ball_.x += ballVel_.x * dt;
    ball_.y += ballVel_.y * dt;
    ballZ_ += ballVz_ * dt;
    ballVz_ -= 90.0f * dt;
    spin_ += ballVel_.x * dt * 0.4f;
    if (ballZ_ <= 0) {
        ballZ_ = 0;
        ballVz_ = ballVz_ < -14 ? -ballVz_ * 0.48f : 0.0f;
        const float speed = length(ballVel_),
                    slow = std::max(0.0f, speed - 26.0f * dt * (1.0f + 0.7f * env().snow_cover)) / std::max(0.01f, speed);
        ballVel_ = {ballVel_.x * slow, ballVel_.y * slow};
    }
    // Over the goal line: in, or against the boards behind it.
    for (int side = 0; side < 2 && phase_ == Phase::Play; ++side) {
        const float line = side ? Right : Left;
        const bool crossed = side ? before < line && ball_.x >= line : before > line && ball_.x <= line;
        if (crossed && std::fabs(ball_.y - Mid) < Mouth && ballZ_ < Bar) {
            phase_ = Phase::Goal;
            phaseT_ = 0.0f;
            cheer_ = 1.0f;
            net_ = 1.0f;
            netSide_ = side;
            shot_ = false;
            float closest = 1e9f;
            for (size_t i = 0; i < players_.size(); ++i)
                if (players_[i].team != side && !players_[i].keeper && distance(players_[i].pos, ball_) < closest) {
                    closest = distance(players_[i].pos, ball_);
                    scorer_ = static_cast<int>(i);
                }
        }
    }
    if (phase_ != Phase::Play) {
        const float line = netSide_ ? Right : Left, out = netSide_ ? 1.0f : -1.0f;
        if ((ball_.x - line) * out > NetDeep - 2) {
            ball_.x = line + out * (NetDeep - 2);
            ballVel_ = {-0.05f * ballVel_.x, 0.1f * ballVel_.y};
        }
        ball_.y = std::clamp(ball_.y, Mid - Mouth + 1, Mid + Mouth - 1);
        return;
    }
    if (ball_.x < Left - 14 || ball_.x > Right + 14) {
        ball_.x = std::clamp(ball_.x, Left - 14, Right + 14);
        ballVel_ = {-0.35f * ballVel_.x, 0.5f * ballVel_.y};
        shot_ = false;
    }
    if (ball_.y < -4 || ball_.y > Deep + 3) {
        ball_.y = std::clamp(ball_.y, -4.0f, Deep + 3);
        ballVel_ = {0.6f * ballVel_.x, -0.45f * ballVel_.y};
    }
    // Who gets it?
    const float speed = length(ballVel_);
    for (size_t i = 0; i < players_.size(); ++i) {
        auto& p = players_[i];
        if (p.dazed > 0)
            continue;
        if (p.keeper && shot_ && p.team != lastTeam_) {
            const float reach = p.dive > 0 ? 6.5f : 4.5f;
            if (std::fabs(ball_.x - p.pos.x) < 5.5f && std::fabs(ball_.y - p.pos.y) < reach && ballZ_ < 15) {
                cheer_ = std::max(cheer_, 0.45f);
                if (rnd() < 0.5f) {
                    take(static_cast<int>(i));
                }
                else {  // parried back into play
                    ballVel_ = {-0.32f * ballVel_.x, (rnd() < 0.5f ? -1.0f : 1.0f) * (28 + 25 * rnd())};
                    ballVz_ = 25;
                    p.dazed = 0.6f;
                    shot_ = false;
                    lastTeam_ = p.team;
                    target_ = -1;
                }
                return;
            }
            continue;
        }
        const bool expected = static_cast<int>(i) == target_ || p.keeper;
        const float reach = expected ? 5.5f : 4.0f;
        if (distance(p.pos, ball_) < reach && ballZ_ < (expected ? 12.0f : 7.0f) && (expected || speed < 72 || rnd() < 2.0f * dt)) {
            take(static_cast<int>(i));
            return;
        }
    }
}

void SoccerScene::step(float dt)
{
    const float am = std::min(1.0f, audio_.amount);
    phaseT_ += dt;
    if (phase_ == Phase::Goal && phaseT_ > 5.0f) {
        phase_ = Phase::Restart;
        phaseT_ = 0.0f;
    }
    if (phase_ == Phase::Restart && phaseT_ > 3.6f)
        kickoff(1 - players_[static_cast<size_t>(scorer_)].team);
    if (phase_ == Phase::Play && owner_ >= 0) {
        auto& p = players_[static_cast<size_t>(owner_)];
        hold_ += dt;
        const float marked = pressure(p);
        const bool beat = audio_.bpm > 0 && am > 0.3f;
        const bool goal_near = std::fabs(p.pos.x - (p.team == 0 ? Right : Left)) < 42;
        const bool ready = hold_ > (marked < 11 ? 0.35f : holdMin_) || (goal_near && hold_ > 0.4f);
        if (ready && (!beat || audio_.beatHit || hold_ > holdMin_ + 0.8f))
            decide();
        else if (!p.keeper && hold_ > 0.5f)
            for (size_t i = 0; i < players_.size(); ++i) {
                auto& o = players_[i];
                if (o.team == p.team || o.keeper || o.dazed > 0 || distance(o.pos, ball_) > 5.5f || rnd() > 1.5f * dt)
                    continue;
                // A tackle: cleanly won, or knocked loose.
                p.dazed = 0.9f;
                o.kick = 0.0f;
                if (rnd() < 0.6f) {
                    take(static_cast<int>(i));
                }
                else {
                    owner_ = target_ = -1;
                    ballVel_ = {(rnd() - 0.5f) * 70, (rnd() - 0.5f) * 70};
                }
                break;
            }
    }
    move_players(dt);
    move_ball(dt);
    // The camera glides after the ball, looking a little ahead.
    const float dir = lastTeam_ == 0 ? 1.0f : -1.0f;
    float look = ball_.x + ballVel_.x * 0.25f + dir * 10;
    if (phase_ == Phase::Goal)
        look = players_[static_cast<size_t>(scorer_)].pos.x;
    else if (phase_ == Phase::Restart)
        look = 128;
    camera_ += (std::clamp(look, 64.0f, World - 64.0f) - camera_) * (1.0f - std::exp(-dt * 2.0f));
}

// ---------------------------------------------------------------- drawing
void SoccerScene::draw_crowd()
{
    const auto& L = env();
    const float am = std::min(1.0f, audio_.amount);
    const int cam = static_cast<int>(std::lround(camera_)) - 64;
    const float wave = fract(wave_) * (World + 120.0f) - 60.0f;
    static constexpr std::array<Rgb, 6> coats{{{0.80f, 0.74f, 0.66f},
                                               {0.30f, 0.34f, 0.46f},
                                               {0.92f, 0.70f, 0.24f},
                                               {0.24f, 0.50f, 0.42f},
                                               {0.88f, 0.88f, 0.92f},
                                               {0.50f, 0.32f, 0.46f}}};
    static constexpr std::array<Rgb, 3> faces{{{0.90f, 0.66f, 0.50f}, {0.74f, 0.50f, 0.36f}, {0.48f, 0.31f, 0.23f}}};
    for (int tier = 0; tier < Tiers; ++tier)
        for (int seat = (cam - 4) / 4; seat <= (cam + 131) / 4; ++seat) {
            const auto id = static_cast<uint32_t>(seat * 131 + tier * 7919);
            const int wx = seat * 4 + static_cast<int>(hash01(id) * 1.6f), aisle = wx % 52;
            if (aisle < 5 || aisle > 49 || hash01(id + 1) < 0.10f || (aisle >= 22 && aisle < 33 && (tier == 2 || tier == 3)))
                continue;
            const float u = (wx - wave) / 13.0f;
            const float up = std::exp(-u * u) * (0.35f + 0.65f * std::max(am, cheer_));
            const float bounce = std::max({up, cheer_ * (0.5f + 0.5f * std::sin(t_ * (8.0f + 3 * hash01(id + 2)) + 9 * hash01(id + 3))),
                                           audio_.beat * am * (hash01(id + 4) > 0.5f ? 0.8f : 0.0f)});
            const int hop = bounce > 0.55f ? 1 : 0;
            const int x = wx - cam, y = StandTop + tier * TierRows + 1 - hop;
            const float fan = hash01(id + 5), half = wx < 128 ? 0.55f : 0.12f;
            Rgb coat = fan < half ? Shirts[0] : fan < 0.67f ? Shirts[1] : coats[static_cast<size_t>(hash01(id + 6) * 5.99f)];
            const float light = (0.42f + 0.055f * tier) * (1.0f + 0.55f * bounce) * (0.85f + 0.3f * hash01(id + 7));
            coat = scale(coat, light);
            const Rgb face = scale(faces[static_cast<size_t>(hash01(id + 8) * 2.99f)], light * 1.15f);
            const Rgb hair =
                L.winter > 0.5f || hash01(id + 9) < 0.2f ? scale(coat, 1.25f) : Rgb{0.10f * light, 0.07f * light, 0.06f * light};
            cv_.set(x, y, hair);
            cv_.set(x + 1, y, hair);
            cv_.set(x, y + 1, face);
            cv_.set(x + 1, y + 1, face);
            for (int j = 2; j < 4 + hop; ++j)
                for (int i = -1; i < 2 + (j > 2); ++i) cv_.set(x + i, y + j, scale(coat, i < 0 ? 0.72f : 1.0f));
            if (bounce > 0.55f) {  // arms up
                cv_.set(x - 1, y + 1, coat);
                cv_.set(x - 1, y, face);
                cv_.set(x + 2, y + 1, coat);
                cv_.set(x + 2, y, face);
            }
        }
    // A few flags sway over the heads.
    for (int f = 0; f < 6; ++f) {
        const int wx = 18 + f * 43, top = StandTop + 2 + (f * 7) % 11;
        const Rgb c = scale(Shirts[f < 3 ? 0u : 1u], 0.78f);
        const float sway = std::sin(t_ * 1.7f + f) * (1.0f + 1.5f * cheer_);
        cv_.capsule(wx - cam, top + 9.0f, 0.35f, wx - cam + sway, static_cast<float>(top), 0.35f, {0.62f, 0.60f, 0.58f});
        for (int i = 0; i < 9; ++i)
            for (int j = 0; j < 5; ++j) {
                const int lift = static_cast<int>(std::lround(0.9f * std::sin(t_ * 4.0f + f - i * 0.75f)));
                cv_.set(static_cast<int>(wx - cam + sway) + i, top + j + lift,
                        scale(j == 2 ? Rgb{0.80f, 0.80f, 0.82f} : c, 0.85f + 0.22f * lift));
            }
    }
}

void SoccerScene::draw_goal(int side, bool front)
{
    const float line = side ? Right : Left, out = side ? 1.0f : -1.0f;
    const Spot probe = project(camera_, line, Mid);
    if (probe.x < -30 || probe.x > 158)
        return;
    const float bulge = net_ > 0 && netSide_ == side ? net_ * (3.0f + 1.6f * std::sin(t_ * 17.0f)) : 0.0f;
    const Rgb post{0.98f, 0.98f, 1.0f}, cord{0.80f, 0.86f, 0.94f};
    const auto rope = [&](Spot a, Spot b, float alpha) { cv_.capsule(a.x, a.y, 0.22f, b.x, b.y, 0.22f, cord, alpha); };
    const auto at = [&](float back, float d, float h) {
        const float mid = 1.0f - std::pow((d - Mid) / Mouth, 2.0f);
        return project(camera_, line + out * (back * (1.0f - 0.45f * h / Bar) + (back > 5 ? bulge * mid : 0.0f)), d, h);
    };
    if (!front) {
        for (int i = 0; i <= 8; ++i) {  // back and roof of the net
            const float d = Mid - Mouth + i * Mouth / 4;
            rope(at(NetDeep, d, 0), at(NetDeep, d, Bar), 0.42f);
            rope(at(NetDeep, d, Bar), at(0, d, Bar), 0.36f);
        }
        for (int j = 0; j <= 4; ++j)
            for (int i = 0; i < 4; ++i)
                rope(at(NetDeep, Mid - Mouth + i * Mouth / 2, j * Bar / 4), at(NetDeep, Mid - Mouth + (i + 1) * Mouth / 2, j * Bar / 4),
                     0.40f);
        for (int i = 0; i <= 2; ++i) rope(at(i * 4.0f, Mid - Mouth, 0), at(i * 4.0f, Mid - Mouth, Bar), 0.36f);
        const Spot a = project(camera_, line, Mid - Mouth), b = project(camera_, line, Mid - Mouth, Bar);
        cv_.capsule(a.x, a.y, 0.85f, b.x, b.y, 0.85f, scale(post, 0.88f));
        return;
    }
    for (int i = 0; i <= 3; ++i) rope(at(i * 3.0f, Mid + Mouth, 0), at(i * 3.0f, Mid + Mouth, Bar), 0.34f);
    for (int j = 1; j <= 3; ++j) rope(at(0, Mid + Mouth, j * Bar / 4), at(NetDeep, Mid + Mouth, j * Bar / 4), 0.34f);
    const Spot back = project(camera_, line, Mid - Mouth, Bar), top = project(camera_, line, Mid + Mouth, Bar),
               foot = project(camera_, line, Mid + Mouth);
    cv_.capsule(back.x, back.y, 0.85f, top.x, top.y, 1.05f, post);
    cv_.capsule(foot.x, foot.y, 1.1f, top.x, top.y, 1.1f, post);
}

void SoccerScene::draw_player(const Player& p, int id)
{
    const auto& L = env();
    const Spot at = project(camera_, p.pos.x, p.pos.y);
    if (at.x < -14 || at.x > 142)
        return;
    const float s = 0.80f * at.s, going = length(p.vel), effort = std::clamp(going / 42.0f, 0.0f, 1.0f);
    Pose pose = run_pose(p.stride, effort);
    if (going < 5) {  // on their toes, breathing
        const float breathe = 0.05f * std::sin(t_ * 3.0f + p.mood);
        pose.thigh[0] = 0.24f + breathe;
        pose.shin[0] = -0.10f;
        pose.thigh[1] = -0.08f + breathe;
        pose.shin[1] = -0.30f;
        pose.lean = 0.12f + breathe;
        pose.upperArm[0] = 0.25f;
        pose.upperArm[1] = -0.20f;
        pose.foreArm[0] = 1.0f;
        pose.foreArm[1] = 0.7f;
    }
    float lift = 0.0f;
    const bool won = phase_ == Phase::Goal && p.team == players_[static_cast<size_t>(scorer_)].team;
    if (won) {
        const float wave = 0.25f * std::sin(t_ * 9.0f + p.mood);
        pose.upperArm[0] = 2.6f + wave;
        pose.upperArm[1] = 2.9f - wave;
        pose.foreArm[0] = 2.9f;
        pose.foreArm[1] = 3.2f;
        pose.lean = 0.0f;
        if (going < 12)
            lift = 2.6f * std::fabs(std::sin(t_ * 6.0f + p.mood));
    }
    else if (phase_ == Phase::Goal && !p.keeper) {
        pose.upperArm[0] = pose.upperArm[1] = -0.35f;  // hands on hips
        pose.foreArm[0] = pose.foreArm[1] = 1.0f;
        pose.lean = 0.16f;
    }
    if (p.kick >= 0) {
        const float u = p.kick / 0.42f, swing = u < 0.22f   ? -0.7f * u / 0.22f
                                                : u < 0.55f ? -0.7f + 2.0f * (u - 0.22f) / 0.33f
                                                            : 1.3f * (1.0f - (u - 0.55f) / 0.45f);
        pose.thigh[1] = swing;
        pose.shin[1] = swing - (u < 0.35f ? 1.1f : 0.1f);
        pose.thigh[0] = -0.05f;
        pose.shin[0] = -0.12f;
        pose.lean = 0.02f;
        pose.upperArm[0] = 1.2f;
        pose.upperArm[1] = -0.9f;
    }
    if (p.keeper && p.dive <= 0 && p.dive > -1.0f) {  // crouched, ready to leap
        pose.thigh[0] = pose.thigh[1] = 0.75f;
        pose.shin[0] = pose.shin[1] = -0.55f;
        pose.upperArm[0] = pose.upperArm[1] = 0.8f;
        pose.foreArm[0] = pose.foreArm[1] = 1.7f;
        pose.lean = 0.35f;
    }
    Outfit o;
    o.top = p.keeper ? Keepers[static_cast<size_t>(p.team)] : Shirts[static_cast<size_t>(p.team)];
    o.bottom = p.keeper ? scale(o.top, 0.35f) : p.team == 0 ? Rgb{0.96f, 0.96f, 0.96f} : Rgb{0.10f, 0.13f, 0.34f};
    o.socks = p.team == 0 ? o.top : Rgb{0.95f, 0.95f, 0.98f};
    o.shoes = id % 3 == 0 ? Rgb{0.98f, 0.62f, 0.12f} : Rgb{0.09f, 0.09f, 0.12f};
    static constexpr std::array<Rgb, 3> skins{{{0.96f, 0.72f, 0.56f}, {0.74f, 0.50f, 0.36f}, {0.50f, 0.33f, 0.24f}}};
    static constexpr std::array<Rgb, 4> hairs{{{0.14f, 0.09f, 0.07f}, {0.78f, 0.56f, 0.24f}, {0.36f, 0.20f, 0.11f}, {0.08f, 0.07f, 0.08f}}};
    o.skin = skins[static_cast<size_t>(id * 5 % 7 % 3)];
    o.hair = hairs[static_cast<size_t>(id * 3 % 4)];
    o.sleeves = p.keeper || L.winter > 0.5f;
    o.shorts = true;
    // Shadows away from the floodlights on either side.
    const Rgb shade{0.02f, 0.07f, 0.05f};
    for (float side : {-1.0f, 1.0f})
        cv_.capsule(at.x + side * 1.5f * s, at.y, 1.2f * s, at.x + side * 8.0f * s, at.y + 1.6f * s, 0.7f * s, shade, 0.24f);
    cv_.ellipse(at.x, at.y + 0.2f, 3.4f * s, 1.2f * s, 0, shade, 0.5f);
    if (p.keeper && p.dive > 0) {
        // Full stretch towards one post, then down on the grass.
        const float u = std::min(1.0f, p.dive / 0.5f), air = p.dive < 0.5f ? std::sin(u * kPi) : 0.0f;
        const float dir = p.diveTo >= Mid ? 1.0f : -1.0f;
        const Point mid{at.x, at.y - (3.0f + 7.0f * air) * s};
        const auto limb = [&](float a, float b, float r, Rgb c, float dx) {
            cv_.capsule(mid.x + dx * s, mid.y + dir * a * s * 0.62f, r * s, mid.x + dx * 0.4f * s, mid.y + dir * b * s * 0.62f,
                        r * 0.9f * s, c);
        };
        limb(-2, -9, 1.3f, o.bottom, -0.8f);
        limb(-5, -10, 1.0f, o.socks, 1.4f);
        limb(-2.5f, 4, 2.0f, o.top, 0);
        limb(4, 11, 0.95f, o.top, -1.5f);
        limb(4, 11, 0.95f, o.top, 1.7f);
        cv_.ellipse(mid.x, mid.y + dir * 5.2f * s * 0.62f, 1.7f * s, 1.7f * s, 0, o.skin);
        cv_.ellipse(mid.x, mid.y + dir * 5.0f * s * 0.62f - 0.8f * s, 1.7f * s, 1.1f * s, 0, o.hair);
        for (float dx : {-0.9f, 1.0f})
            cv_.ellipse(mid.x + dx * s, mid.y + dir * 11.5f * s * 0.62f, 1.0f * s, 1.0f * s, 0, {0.95f, 0.95f, 0.95f});
        return;
    }
    const float face = std::fabs(p.face) < 0.4f ? (p.face < 0 ? -0.4f : 0.4f) : p.face;
    person(cv_, at.x, at.y, s, face, pose, o, lift);
}

void SoccerScene::draw_ball()
{
    const Spot ground = project(camera_, ball_.x, ball_.y), at = project(camera_, ball_.x, ball_.y, ballZ_ + 1.4f);
    const float r = 1.65f * at.s;
    cv_.ellipse(ground.x, ground.y, r * 1.1f, r * 0.55f, 0, {0.02f, 0.07f, 0.05f}, 0.55f / (1.0f + 0.05f * ballZ_));
    const float speed = length(ballVel_);
    if (owner_ < 0 && speed > 55 && trail_[0].x > -5)
        for (size_t i = 0; i + 1 < trail_.size(); ++i)
            if (trail_[i + 1].x > -5)
                cv_.capsule(trail_[i].x, trail_[i].y, r * (0.8f - 0.12f * i), trail_[i + 1].x, trail_[i + 1].y, r * (0.68f - 0.12f * i),
                            {1, 1, 0.92f}, 0.30f - 0.05f * i);
    std::copy_backward(trail_.begin(), trail_.end() - 1, trail_.end());
    trail_[0] = {at.x, at.y};
    const Rgb leather = mix({1, 1, 1}, {1.0f, 0.55f, 0.10f}, env().snow_cover);
    cv_.ellipse(at.x, at.y, r + 0.7f, r + 0.7f, 0, {0.04f, 0.05f, 0.06f}, 0.75f);
    cv_.ellipse(at.x, at.y, r, r, 0, leather);
    cv_.blend(static_cast<int>(at.x + 0.8f * std::cos(spin_)), static_cast<int>(at.y + 0.8f * std::sin(spin_)), {0.12f, 0.12f, 0.16f},
              0.7f);
}

bool SoccerScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt, raw;
    begin_audio_frame(dt, raw);
    const auto& L = env();
    const float am = std::min(1.0f, audio_.amount);
    if (environment_changed(key_) || stadium_.empty())
        paint_stadium();
    if (audio_.dropHit)
        wantShot_ = true;
    for (float left = dt; left > 1e-5f; left -= 1.0f / 30.0f) step(std::min(left, 1.0f / 30.0f));
    cheer_ = std::max(0.0f, cheer_ - raw * (phase_ == Phase::Goal ? 0.12f : 0.4f));
    net_ = std::max(0.0f, net_ - raw * 0.7f);
    wave_ += dt * (0.07f + 0.15f * audio_.level * am);

    // Stadium and grass: rows nearer to the viewer are magnified, so the
    // pitch opens up and the lines run together in the distance.
    camera_ = std::clamp(camera_, 64.0f, World - 64.0f);
    const int cam = static_cast<int>(std::lround(camera_)) - 64;
    const int sky_shift = static_cast<int>(cam * 0.2f);
    for (int y = 0; y < 128; ++y) {
        const float scale_y = y < FarRow ? 1.0f : row_scale(y + 0.5f), step_x = 1.0f / scale_y;
        float wx = y < FarRow ? static_cast<float>(cam) : camera_ - 64.0f * step_x + 0.5f * step_x;
        for (int x = 0; x < 128; ++x, wx += step_x) {
            const size_t at = static_cast<size_t>(y * World + std::clamp(static_cast<int>(wx), 0, World - 1));
            const float* from = built_[at] ? &stadium_[at * 3] : &sky_[static_cast<size_t>((y * 128 + (x + sky_shift) % 128) * 3)];
            std::copy_n(from, 3, cv_.at(x, y));
        }
    }
    draw_crowd();

    // Cameras flash in the stand, most of all after a goal.
    if (rnd() < (0.7f + 5.0f * audio_.onset * am + 16.0f * cheer_) * raw)
        flashes_.push_back({static_cast<int>(rnd() * 128), StandTop + 2 + static_cast<int>(rnd() * 24), 1.0f});
    for (auto& f : flashes_) {
        f.life -= raw * 6.0f;
        cv_.glow(f.x + 0.5f, f.y + 0.5f, 4.0f, {0.9f, 0.95f, 1.0f}, std::max(0.0f, f.life));
    }
    std::erase_if(flashes_, [](const Flash& f) { return f.life <= 0; });
    // Floodlights: haze round the lamps, beams when the air is thick.
    const float power = 0.75f + 0.25f * audio_.bass * am + 0.3f * cheer_;
    const float air = std::max({0.7f * L.fog, 0.45f * L.rain, 0.35f * L.snow});
    for (int mx : {40, 128, 216}) {
        const float x = mx - cam + 0.5f;
        if (x < -40 || x > 168)
            continue;
        cv_.glow(x, 4, 22, {0.80f, 0.88f, 1.0f}, 0.42f * power);
        cv_.glow(x, 4, 9, {1.0f, 0.97f, 0.86f}, 0.45f * power);
        if (air > 0.05f)
            for (int y = 8; y < 100; ++y) {
                const float half = 7 + (y - 8) * 0.42f;
                for (int i = std::max(0, static_cast<int>(x - half)); i <= std::min(127, static_cast<int>(x + half)); ++i)
                    cv_.add(i, y, {0.70f, 0.80f, 0.95f}, 0.30f * air * (1 - std::fabs(i - x) / half) * (1 - y / 104.0f));
            }
    }
    if (L.fog > 0.02f)
        Environment::paint_fog(surface(), L, t_, 14, 118, -0.35f);

    // Players from far to near, the goals in between.
    std::array<int, 12> order{};
    for (size_t i = 0; i < order.size(); ++i) order[i] = static_cast<int>(i);
    std::sort(order.begin(), order.end(),
              [&](int a, int b) { return players_[static_cast<size_t>(a)].pos.y < players_[static_cast<size_t>(b)].pos.y; });
    draw_goal(0, false);
    draw_goal(1, false);
    bool ball = false, posts = false;
    const auto until = [&](float d) {
        if (!ball && ball_.y <= d) {
            draw_ball();
            ball = true;
        }
        if (!posts && Mid + Mouth <= d) {
            draw_goal(0, true);
            draw_goal(1, true);
            posts = true;
        }
    };
    for (int id : order) {
        until(players_[static_cast<size_t>(id)].pos.y);
        draw_player(players_[static_cast<size_t>(id)], id);
    }
    until(1e9f);

    // Heads of the people in front of us, dark against the bright grass.
    for (int i = -1; i < 24; ++i) {
        const int seat = i + static_cast<int>(camera_ * 1.7f) / 9;
        const auto id = static_cast<uint32_t>(seat * 7919 + 13);
        const float x = seat * 9.0f - camera_ * 1.7f + 4 * hash01(id) + 2;
        const float hop = 2.5f * cheer_ * std::fabs(std::sin(t_ * 7.0f + 9 * hash01(id + 1))) + audio_.beat * am * hash01(id + 2);
        const float y = 126.5f + 2.0f * hash01(id + 3) - hop;
        const Rgb dark{0.035f, 0.045f, 0.085f};
        cv_.ellipse(x, y, 3.0f, 3.4f, 0, dark);
        cv_.ellipse(x, y + 7, 5.0f, 5.0f, 0, dark);
        cv_.ellipse(x + 0.4f, y - 2.6f, 1.9f, 0.6f, 0, {0.34f, 0.42f, 0.56f}, 0.75f);
        if (cheer_ > 0.3f && hash01(id + 4) > 0.45f) {
            const float wave = std::sin(t_ * 6.0f + i);
            cv_.capsule(x - 4, y + 4, 1.4f, x - 5 + wave, y - 5, 1.2f, dark);
            cv_.capsule(x + 4, y + 4, 1.4f, x + 5 + wave, y - 5, 1.2f, dark);
        }
    }
    paint_weather(raw, 40, [](float x) { return 62.0f + 60.0f * hash01(static_cast<uint32_t>(x * 97.0f)); });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor SoccerScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.family = "sports";
    d.tags = {"sports", "soccer", "football", "stadium", "night", "audio-reactive"};
    d.intensity = 0.45f;
    d.motion = 0.55f;
    d.music_affinity = 0.5f;
    d.performance_cost = 0.35f;
    environment_->add_variants(d);
    return d;
}
