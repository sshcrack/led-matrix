#include "GrowingTownScene.h"

#include <chrono>
#include <random>

#include "shared/matrix/config/MainConfig.h"
#include "shared/matrix/runtime_inputs.h"

namespace Hobbies {
namespace {
using namespace Town;

constexpr char kInput[] = "town";
constexpr char kConfigKey[] = "HobbyScenes.town";
constexpr double kDay = 86400;
/// The Pi has no clock of its own. A first start with a clock from before this scene
/// existed (2026-12-01) must not found a town that is already years old.
constexpr std::int64_t kEarliest = 1796083200;
/// Town of the previews.
constexpr std::uint32_t kPreviewSeed = 7;
constexpr float kShore = 104;
constexpr Rgb kAmber{1.0f, 0.66f, 0.28f};

double unix_now()
{
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
}
}  // namespace

void publish_town(Config::MainConfig* config)
{
    if (!config)
        return;
    const auto configs = config->get_plugin_configs();
    nlohmann::json town;
    if (const auto it = configs.find(kConfigKey); it != configs.end())
        town = nlohmann::json::parse(it->second, nullptr, false);
    const auto valid = [&](const char* key) { return town.is_object() && town.contains(key) && town[key].is_number_integer(); };
    if (!valid("seed") || !valid("founded")) {
        const auto now = static_cast<std::int64_t>(unix_now());
        if (now < kEarliest)
            return;  // the clock is not set yet; the scene shows the first day
        town = {{"seed", static_cast<std::int64_t>(std::random_device{}())}, {"founded", now}};
        config->set_plugin_config(kConfigKey, town.dump());
    }
    RuntimeInputs::publish(kInput, {{"seed", town["seed"].get<std::int64_t>()}, {"founded", town["founded"].get<std::int64_t>()}});
}

GrowingTownScene::GrowingTownScene()
{
    use_environment({Environment::TimeOfDay::Day, Environment::Weather::Clear, Environment::Season::Summer});
    use_music_layer();
}

void GrowingTownScene::register_properties()
{
    HobbySceneBase::register_properties();
    age_days_->label("Age in days").description("-1 follows the calendar: the town grows from the first day on this panel.").group("Town");
    add_property(age_days_);
}

void GrowingTownScene::initialize(int width, int height)
{
    HobbySceneBase::initialize(width, height);
    plan_.reset();
    drawn_age_ = -1;
}

void GrowingTownScene::update_age()
{
    std::uint32_t seed = kPreviewSeed;
    double founded = 0;
    if (!frame_context().deterministic) {
        const auto inputs = RuntimeInputs::snapshot();
        seed = static_cast<std::uint32_t>(inputs.number(kInput, "seed").value_or(kPreviewSeed));
        founded = inputs.number(kInput, "founded").value_or(0);
    }
    if (!plan_ || seed != seed_) {
        seed_ = seed;
        plan_.emplace(seed);
        drawn_age_ = -1;
    }
    if (age_days_->get() >= 0)
        age_ = static_cast<float>(age_days_->get());
    else
        age_ = founded > 0 ? static_cast<float>(std::clamp((unix_now() - founded) / kDay, 0.0, 36500.0)) : 0.0f;
}

void GrowingTownScene::draw_house(const Artwork& a, const House& house)
{
    if (age_ < house.day)
        return;
    const auto random = [&](std::uint32_t n) { return hash01(seed_ + house.id * 131u + n); };
    static constexpr Rgb kWalls[] = {{0.93f, 0.87f, 0.74f}, {0.90f, 0.62f, 0.42f}, {0.72f, 0.80f, 0.84f},
                                     {0.94f, 0.80f, 0.46f}, {0.82f, 0.46f, 0.38f}, {0.74f, 0.82f, 0.64f}};
    static constexpr Rgb kRoofs[] = {{0.66f, 0.25f, 0.15f}, {0.50f, 0.21f, 0.16f}, {0.30f, 0.32f, 0.38f}};
    const float s = house.scale, depth = (1 - s) * 1.1f;
    const float built = progress(age_, house.day, kBuildDays);
    const float raised = progress(age_, house.storey, kStoreyDays);
    const Rgb wall = lit(kWalls[static_cast<int>(random(1) * 5.99f)], depth);
    const Rgb roof = terrain(kRoofs[static_cast<int>(random(2) * 2.99f)], depth, 0.9f);
    const Rgb timber = lit({0.62f, 0.44f, 0.26f}, depth);
    const Rgb dark = lit({0.25f, 0.18f, 0.16f}, depth);
    const float w = std::round((9 + 3 * random(3)) * s), left = std::round(house.x - w / 2), base = house.base;
    const float storey = std::round(6 * s);

    if (built < 1) {
        // Foundation, then a timber frame that grows, with the material next to it.
        const float top = base - std::round(storey * std::clamp(built * 1.5f, 0.2f, 1.0f));
        a.rect(left, base - 1, w, 1, lit({0.6f, 0.58f, 0.55f}, depth));
        for (float x = left; x < left + w; x += std::max(2.0f, std::floor(w / 4))) a.rect(x, top, 1, base - top, timber);
        a.rect(left, top, w, 1, timber);
        if (built > 0.6f)
            for (int i = 0; i < static_cast<int>(w / 2); ++i) {
                a.rect(left + i, top - 1 - i * 0.8f, 1, 1, timber);
                a.rect(left + w - 1 - i, top - 1 - i * 0.8f, 1, 1, timber);
            }
        a.rect(left + w + 1, base - 2, 3, 2, timber);
        return;
    }
    const float height = storey + (raised >= 1 ? std::round(5 * s) : 0);
    const float top = base - height;
    a.rect(left, top, w, height, wall);
    a.rect(left + w - 1, top, 1, height, scale(wall, 0.72f));
    // Gable roof with a lit and a shaded side.
    const int rows = static_cast<int>(std::ceil(w / 2 * 0.8f));
    for (int i = 0; i < rows; ++i) {
        const float inset = static_cast<float>(i) * (w / 2 + 0.5f) / static_cast<float>(rows) - 1;
        const float y = top - 1 - static_cast<float>(i), span = w - 2 * inset;
        a.rect(left + inset, y, span / 2, 1, roof);
        a.rect(left + inset + span / 2, y, span / 2, 1, scale(roof, 0.78f));
    }
    if (random(4) < 0.75f) {
        const float cx = left + std::round(w * 0.7f), cy = top - std::round(static_cast<float>(rows) * 0.75f) - 1;
        a.rect(cx, cy, 1, 3, dark);
        chimneys_.push_back({cx + 0.5f, cy, random(5)});
    }
    if (raised > 0 && raised < 1) {
        // Scaffolding while the second storey is prepared.
        for (float x = left - 1; x <= left + w; x += std::max(2.0f, std::floor(w / 3))) a.rect(x, top - 4, 1, height + 4, timber);
        a.rect(left - 1, top - 3, w + 2, 1, timber);
        a.rect(left - 1, top + 2, w + 2, 1, timber);
    }
    const Rgb glass = lit({0.34f, 0.44f, 0.54f}, depth);
    const float door = left + (random(6) < 0.5f ? 1 : w - 3);
    a.rect(door, base - std::round(4 * s), 2, std::round(4 * s), dark);
    const auto window = [&](float x, float y, std::uint32_t n) {
        const int x0 = static_cast<int>(std::lround(x * a.sx)), y0 = static_cast<int>(std::lround(y * a.sy));
        const int x1 = static_cast<int>(std::lround((x + 2) * a.sx)), y1 = static_cast<int>(std::lround((y + 2) * a.sy));
        a.rect(x, y, 2, 2, glass);
        windows_.push_back({x0, y0, x1 - x0, y1 - y0, glass, random(20 + n)});
    };
    std::uint32_t n = 0;
    for (float x = left + 1; x + 2 < left + w; x += 3) {
        if (std::fabs(x - door) > 2)
            window(x, base - storey + 1, n++);
        if (raised >= 1)
            window(x, top + 1, 10 + n++);
    }
}

void GrowingTownScene::draw_church(const Artwork& a)
{
    const float built = progress(age_, plan_->church.day, kChurchDays);
    if (built <= 0)
        return;
    const float x = std::round(plan_->church.x), base = kRows[1].base;
    const Rgb stone = lit({0.88f, 0.85f, 0.78f}, 0.15f), slate = terrain({0.28f, 0.34f, 0.40f}, 0.15f, 0.8f);
    const Rgb timber = lit({0.62f, 0.44f, 0.26f}, 0.15f), glass = lit({0.34f, 0.44f, 0.54f}, 0.15f);
    const float nave = std::round(8 * std::min(1.0f, built * 2.5f)), tower = std::round(18 * built);
    a.rect(x - 1, base - nave, 10, nave, stone);
    if (built > 0.45f)
        for (int i = 0; i < 4; ++i)
            a.rect(x - 1 + static_cast<float>(i), base - nave - 1 - static_cast<float>(i), 11 - static_cast<float>(i), 1, slate);
    a.rect(x - 6, base - tower, 6, tower, stone);
    a.rect(x - 1, base - tower, 1, tower, scale(stone, 0.72f));
    if (built < 1) {
        for (float px : {x - 8, x + 1}) a.rect(px, base - tower - 3, 1, tower + 3, timber);
        for (float y = base - tower - 2; y < base; y += 5) a.rect(x - 8, y, 10, 1, timber);
        return;
    }
    for (int i = 0; i < 11; ++i) {
        const float half = 3.4f * (1 - static_cast<float>(i) / 11);
        a.rect(x - 3 - half, base - tower - 1 - static_cast<float>(i), half * 2, 1, slate);
    }
    a.rect(x - 3.5f, base - tower - 14, 1, 3, lit({0.95f, 0.78f, 0.3f}, 0.1f));
    const auto window = [&](float wx, float wy, float h, float offset) {
        a.rect(wx, wy, 1, h, glass);
        const int left = static_cast<int>(std::lround(wx * a.sx)), top = static_cast<int>(std::lround(wy * a.sy));
        windows_.push_back({left, top, static_cast<int>(std::lround((wx + 1) * a.sx)) - left,
                            static_cast<int>(std::lround((wy + h) * a.sy)) - top, glass, offset});
    };
    window(x - 4, base - 15, 3, 0.4f);
    window(x + 2, base - 6, 3, 0.45f);
    window(x + 5, base - 6, 3, 0.45f);
}

void GrowingTownScene::draw_mill(const Artwork& a)
{
    const float built = progress(age_, plan_->mill.day, kMillDays);
    if (built <= 0)
        return;
    const float x = plan_->mill.x, base = 66, height = 15 * built;
    const Rgb white = lit({0.92f, 0.88f, 0.80f}, 0.3f), cap = terrain({0.42f, 0.24f, 0.18f}, 0.3f, 0.7f);
    for (int i = 0; i < static_cast<int>(height); ++i) {
        const float half = 3.6f - 0.1f * static_cast<float>(i);
        a.rect(x - half, base - 1 - static_cast<float>(i), half, 1, white);
        a.rect(x, base - 1 - static_cast<float>(i), half, 1, scale(white, 0.76f));
    }
    if (built >= 1)
        a.oval(x, base - 15, 2.8f, 2.2f, cap);
}

void GrowingTownScene::build_backdrop()
{
    const auto& L = env();
    const Artwork a(cv_);
    const float k = std::min(a.sx, a.sy), W = static_cast<float>(cv_.w);
    windows_.clear();
    chimneys_.clear();
    lamps_.clear();

    Environment::paint_sky(surface(), L, 62 * a.sy);
    Environment::paint_stars(surface(), L, 54 * a.sy, 2.1f, 23, 70);
    Environment::paint_sun(surface(), L, Environment::sun_point(L, W, 62 * a.sy), 6 * k);
    Environment::paint_moon(surface(), L, Environment::moon_point(L, W, 62 * a.sy), 4.5f * k);
    const auto stage = cv_.px;

    // Far mountains and wooded hills, different for every town.
    const float shift = 9 * hash01(seed_ + 11);
    cv_.fill_below([&](float x) { return a.sy * (57 - 20 * hill(x / a.sx, 2.1f + shift)); }, terrain({0.40f, 0.46f, 0.56f}, 0.85f, 0.8f));
    cv_.fill_below([&](float x) { return a.sy * (62 - 10 * hill(x / a.sx, 5.3f + shift)); },
                   plant({0.24f, 0.40f, 0.26f}, 0.55f, 0.7f, 0.6f));
    // The slope the town stands on.
    for (int y = 62; y < static_cast<int>(kShore); ++y) {
        const float closeness = (static_cast<float>(y) - 62) / (kShore - 62);
        const Rgb grass = meadow(mix({0.38f, 0.54f, 0.26f}, {0.30f, 0.48f, 0.20f}, closeness), 0.35f * (1 - closeness));
        for (int x = 0; x < 128; ++x) {
            const float edge = 64 - 3 * hill(static_cast<float>(x), 1.7f + shift);
            if (static_cast<float>(y) >= edge)
                a.rect(static_cast<float>(x), static_cast<float>(y), 1, 1,
                       scale(grass, 0.94f + 0.12f * hash01(static_cast<std::uint32_t>(y * 131 + x))));
        }
    }
    draw_mill(a);

    // Lanes reach as far as the houses do and are paved with time.
    const Rgb lane = terrain(mix({0.56f, 0.46f, 0.32f}, {0.58f, 0.56f, 0.54f}, progress(age_, 150, 200)), 0.1f, 0.7f);
    for (const auto& row : kRows) {
        float left = 128, right = 0;
        for (const auto& house : plan_->houses)
            if (house.day <= age_ && std::fabs(house.base - row.base) < 2) {
                left = std::min(left, house.x - 7);
                right = std::max(right, house.x + 7);
            }
        if (left < right)
            a.rect(left, row.base + 1, right - left, row.scale > 0.8f ? 2 : 1, lane);
    }

    // Back to front, so that nearer things cover farther ones.
    struct Item {
        float base;
        const House* house;
        const Tree* tree;
    };
    std::vector<Item> items;
    for (const auto& house : plan_->houses) items.push_back({house.base, &house, nullptr});
    for (const auto& tree : plan_->trees) items.push_back({tree.base, nullptr, &tree});
    items.push_back({kRows[1].base - 0.5f, nullptr, nullptr});
    std::ranges::stable_sort(items, {}, &Item::base);
    for (const auto& item : items) {
        if (item.house) {
            draw_house(a, *item.house);
        }
        else if (item.tree) {
            if (const float height = Plan::height(*item.tree, age_); height > 0)
                Environment::paint_tree(surface(), L, item.tree->x * a.sx, item.tree->base * a.sy, height * a.sy, item.tree->id + 40, 0,
                                        0.3f * (kRows[2].base - item.tree->base) / 26);
        }
        else {
            draw_church(a);
        }
    }

    // The bank becomes a quay with lamps, one after the other.
    const float quay = progress(age_, 110, 60);
    a.rect(0, kShore - 1, 128, 1, terrain({0.46f, 0.42f, 0.30f}, 0, 0.6f));
    if (quay > 0)
        a.rect(64 - 64 * quay, kShore - 2, 128 * quay, 2, terrain({0.62f, 0.60f, 0.58f}, 0, 0.6f));
    for (int i = 0; i < 9; ++i) {
        const float x = 8 + 14 * static_cast<float>(i);
        if (age_ < 120 + 16 * std::fabs(static_cast<float>(i) - 4))
            continue;
        a.rect(x, kShore - 8, 1, 7, lit({0.20f, 0.20f, 0.22f}));
        a.rect(x - 1, kShore - 9, 3, 2, lit({0.55f, 0.52f, 0.45f}));
        lamps_.push_back({x + 0.5f, kShore - 8});
    }

    const auto pixels = static_cast<std::size_t>(cv_.w * cv_.h);
    sky_.assign(pixels, 0);
    for (std::size_t i = 0; i < pixels; ++i) sky_[i] = unchanged(cv_, stage, i);
    // Lights shine only through windows that nothing covers.
    std::erase_if(windows_, [&](const Window& window) {
        for (int y = window.y; y < window.y + window.h; ++y)
            for (int x = window.x; x < window.x + window.w; ++x) {
                if (x < 0 || y < 0 || x >= cv_.w || y >= cv_.h)
                    return true;
                const float* p = cv_.at(x, y);
                if (p[0] != window.glass.r || p[1] != window.glass.g || p[2] != window.glass.b)
                    return true;
            }
        return false;
    });
    backdrop_ = cv_.px;
    drawn_age_ = age_;
}

void GrowingTownScene::draw_lights()
{
    const float lamp = env().lamp();
    if (lamp < 0.03f)
        return;
    const float sx = static_cast<float>(cv_.w) / 128;
    for (const auto& window : windows_) {
        const float home = std::clamp(0.75f + 1.5f * std::sin(kTau * (t_ / 1500 + window.offset)), 0.0f, 1.0f);
        const float light = std::clamp(lamp * 1.6f - window.offset * 0.5f, 0.0f, 1.0f) * home;
        const Rgb color = mix(window.glass, kAmber, light);
        for (int y = window.y; y < window.y + window.h; ++y)
            for (int x = window.x; x < window.x + window.w; ++x) cv_.set(x, y, color);
        cv_.glow(static_cast<float>(window.x) + 1, static_cast<float>(window.y) + 1, 5 * sx, kAmber, 0.16f * light);
    }
    for (const auto& p : lamps_) {
        cv_.glow(p.x * sx, p.y * static_cast<float>(cv_.h) / 128, 7 * sx, kAmber, 0.5f * lamp);
    }
}

void GrowingTownScene::draw_smoke()
{
    const float cold = std::clamp(0.35f + env().winter + 0.5f * env().autumn - 0.3f * env().summer, 0.1f, 1.0f);
    const float sx = static_cast<float>(cv_.w) / 128, sy = static_cast<float>(cv_.h) / 128;
    const Rgb color = lit({0.86f, 0.86f, 0.88f}, 0.2f);
    for (const auto& chimney : chimneys_) {
        if (chimney.offset > cold)
            continue;
        for (int i = 0; i < 4; ++i) {
            const float life = fract(t_ * 0.11f + chimney.offset * 7 + static_cast<float>(i) * 0.25f);
            cv_.puff((chimney.x + (3 * env().wind + 1.2f) * life * 2) * sx, (chimney.y - 9 * life) * sy, (0.9f + 2 * life) * sx, color,
                     0.42f * (1 - life) * std::min(1.0f, life * 8));
        }
    }
}

void GrowingTownScene::draw_sails()
{
    if (progress(age_, plan_->mill.day, kMillDays) < 1)
        return;
    const float sx = static_cast<float>(cv_.w) / 128, sy = static_cast<float>(cv_.h) / 128;
    const float x = plan_->mill.x, y = 51, angle = t_ * (0.35f + 0.6f * std::fabs(env().wind));
    const Rgb sail = lit({0.86f, 0.80f, 0.68f}, 0.2f);
    for (int i = 0; i < 4; ++i) {
        const float a = angle + static_cast<float>(i) * kPi / 2;
        cv_.capsule(x * sx, y * sy, 0.4f * sx, (x + 9 * std::cos(a)) * sx, (y + 9 * std::sin(a)) * sy, 0.75f * sx, sail);
    }
}

void GrowingTownScene::draw_wheel()
{
    const float built = progress(age_, plan_->wheel.day, kWheelDays);
    if (built <= 0)
        return;
    const float sx = static_cast<float>(cv_.w) / 128, sy = static_cast<float>(cv_.h) / 128;
    const float x = plan_->wheel.x, y = 51, r = 11, lamp = env().lamp();
    const Rgb steel = lit({0.84f, 0.86f, 0.90f}, 0.25f);
    for (float side : {-5.0f, 5.0f}) cv_.capsule(x * sx, y * sy, 0.5f * sx, (x + side) * sx, 65 * sy, 0.5f * sx, scale(steel, 0.8f));
    const int points = static_cast<int>(48 * built);
    for (int i = 0; i < points; ++i) {
        const float a = kTau * static_cast<float>(i) / 48;
        cv_.blend(static_cast<int>((x + r * std::cos(a)) * sx), static_cast<int>((y + r * std::sin(a)) * sy), steel, 0.85f);
    }
    if (built < 1)
        return;
    static constexpr Rgb kCabins[] = {{0.95f, 0.30f, 0.25f}, {0.98f, 0.78f, 0.25f}, {0.30f, 0.65f, 0.95f}, {0.45f, 0.85f, 0.45f}};
    for (int i = 0; i < 8; ++i) {
        const float a = t_ * 0.09f + kTau * static_cast<float>(i) / 8;
        const float cx = (x + r * std::cos(a)) * sx, cy = (y + r * std::sin(a)) * sy;
        cv_.capsule(x * sx, y * sy, 0.2f, cx, cy, 0.2f, steel, 0.5f);
        cv_.ellipse(cx, cy + 0.6f * sy, 1.4f * sx, 1.3f * sy, 0, mix(subject(kCabins[i % 4]), kCabins[i % 4], lamp));
        cv_.glow(cx, cy, 4 * sx, kCabins[i % 4], 0.35f * lamp);
    }
}

void GrowingTownScene::draw_lake()
{
    const float sy = static_cast<float>(cv_.h) / 128;
    const int shore = static_cast<int>(std::lround(kShore * sy));
    const Rgb deep = mix(lit({0.08f, 0.24f, 0.34f}), from_env(env().sky(0.7f)), 0.35f);
    for (int y = shore; y < cv_.h; ++y) {
        const float v = static_cast<float>(y - shore) / static_cast<float>(cv_.h - shore);
        const int source = std::max(1, shore - 1 - 2 * (y - shore));
        const float wave = std::sin(static_cast<float>(y) * 0.8f + t_ * 1.1f) * (0.5f + 1.6f * v);
        const int offset = static_cast<int>(std::lround(wave));
        for (int x = 0; x < cv_.w; ++x) {
            // Averaged over 2x2 pixels, so small windows and roofs blur instead of flickering.
            const int col = std::clamp(x + offset, 0, cv_.w - 2);
            const float *p = cv_.at(col, source), *q = cv_.at(col, source - 1);
            const auto average = [&](int i) { return 0.25f * (p[i] + p[i + 3] + q[i] + q[i + 3]); };
            cv_.set(x, y, mix(deep, {average(0), average(1), average(2)}, 0.56f - 0.36f * v));
        }
    }
    // Slow glints, in the colour of the sky.
    const Rgb glint = from_env(env().sky(0.9f));
    for (std::uint32_t i = 0; i < 26; ++i) {
        const float shine = std::sin(t_ * (0.5f + 0.5f * hash01(i + 60)) + kTau * hash01(i + 90));
        if (shine <= 0)
            continue;
        const int x = static_cast<int>(hash01(i + 20) * static_cast<float>(cv_.w));
        const int y = shore + 1 + static_cast<int>(hash01(i + 40) * static_cast<float>(cv_.h - shore - 1));
        for (int j = 0; j < 3; ++j) cv_.add(x + j, y, glint, 0.30f * shine * shine);
    }
}

void GrowingTownScene::draw_boats()
{
    const Artwork a(cv_);
    const float pier = progress(age_, plan_->pier.day, 6);
    if (pier <= 0)
        return;
    const Rgb wood = subject({0.52f, 0.36f, 0.22f});
    const float x = std::round(plan_->pier.x), reach = std::round(13 * pier);
    a.rect(x, kShore, 3, reach, wood);
    for (float y = kShore + 2; y < kShore + reach; y += 3) a.rect(x, y, 3, 1, scale(wood, 0.7f));
    static constexpr Rgb kHulls[] = {{0.92f, 0.92f, 0.90f}, {0.80f, 0.26f, 0.20f}, {0.22f, 0.46f, 0.66f}};
    static constexpr float kSince[] = {28, 95, 240};
    const auto boat = [&](float bx, float by, Rgb hull, float sail, float phase) {
        const float bob = 0.5f * std::sin(t_ * 0.9f + phase);
        const float y = by + bob;
        cv_.capsule((bx - 3) * a.sx, y * a.sy, 1.1f * a.sy, (bx + 3) * a.sx, y * a.sy, 1.1f * a.sy, subject(hull));
        if (sail > 0) {
            const Rgb cloth = subject({0.96f, 0.93f, 0.86f});
            for (int i = 0; i < static_cast<int>(sail); ++i)
                a.rect(bx, y - 2 - static_cast<float>(i), 1 + (sail - static_cast<float>(i)) * 0.45f, 1, cloth);
            a.rect(bx - 1, y - 1 - sail, 1, sail + 1, wood);
        }
        cv_.glow(bx * a.sx, (y - 2) * a.sy, 5 * a.sx, kAmber, 0.45f * env().lamp());
    };
    for (int i = 0; i < 3; ++i)
        if (age_ >= kSince[i])
            boat(x + (i % 2 == 0 ? 9.0f : -6.0f), kShore + 4 + 4 * static_cast<float>(i), kHulls[i], 0, static_cast<float>(i) * 2);
    // One sailing boat tours the lake in front of them, already under way when the scene opens.
    if (age_ >= 130) {
        const float trip = fract(t_ / 150 + 0.3f);
        boat(-10 + 148 * trip, 119, {0.94f, 0.94f, 0.92f}, 10, 2);
    }
}

bool GrowingTownScene::render(rgb_matrix::FrameCanvas* canvas)
{
    float dt = 0;
    begin_frame(dt);
    update_age();
    const float raw = std::clamp(static_cast<float>(frame_context().delta_seconds), 0.0f, 0.1f);
    const float sy = static_cast<float>(cv_.h) / 128;
    // An hour of growth is invisible, so repaint no more often than that.
    const bool changed = environment_changed(key_);
    if (changed || backdrop_.empty() || drawn_age_ < 0 || std::fabs(age_ - drawn_age_) > 1.0f / 24)
        build_backdrop();
    else
        cv_.px = backdrop_;

    paint_music_layer(&sky_, music_bars(62 * sy, 46 * sy));
    paint_clouds_behind(cv_, backdrop_, sky_, env(), t_, 62 * sy, 4 * sy, 40 * sy, seed_ % 1000);
    draw_wheel();
    draw_sails();
    draw_smoke();
    draw_lights();
    draw_lake();
    draw_boats();
    Environment::paint_fog(surface(), env(), t_, 48 * sy, static_cast<float>(cv_.h));
    paint_weather(raw, 62 * sy, [&](float) { return static_cast<float>(cv_.h) + 6; });
    present(canvas);
    wait_until_next_frame();
    return true;
}

Scenes::SceneDescriptor GrowingTownScene::get_descriptor() const
{
    auto d = Scene::get_descriptor();
    d.automatic_eligible = true;
    d.family = "scenery";
    d.tags = {"scenery", "landscape", "calm", "cozy", "home", "fits:day", "fits:dusk", "fits:night", "fits:summer", "fits:autumn"};
    d.intensity = 0.15f;
    d.motion = 0.15f;
    d.music_affinity = 0.05f;
    d.performance_cost = 0.35f;
    std::vector<Scenes::SceneVariant> ages;
    const auto age = [&](const char* id, const char* label, int days) {
        Scenes::SceneVariant variant;
        variant.id = id;
        variant.label = label;
        variant.description = "The town as it looks at this age, whatever the calendar says.";
        variant.properties = {{"age_days", days}};
        variant.automatic_default = false;
        ages.push_back(std::move(variant));
    };
    age("day_1", "Day 1", 1);
    age("month_1", "1 month", 30);
    age("month_6", "6 months", 182);
    age("year_1", "1 year", 365);
    age("year_3", "3 years", 1095);
    environment_->add_variants(d, std::move(ages));
    music_layer_->describe(d);
    return d;
}

}  // namespace Hobbies
