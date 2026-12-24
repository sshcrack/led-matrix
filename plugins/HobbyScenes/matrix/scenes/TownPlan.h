#pragma once
// The plan of the growing town: which house, tree and landmark appears on which day.
// A pure function of the seed, so the daemon, the desktop worker and the preview
// generator agree on every age without storing anything but the seed and the first day.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Draw.h"

namespace Hobbies::Town {

/// 0 before `day`, 1 once `days` have passed since then.
inline float progress(float age, float day, float days)
{
    return std::clamp((age - day) / days, 0.0f, 1.0f);
}

struct House {
    float x = 0, base = 0;  ///< Middle of the front, ground line (128x128 design space)
    float scale = 1;
    float day = 0;     ///< Building starts
    float storey = 0;  ///< Day the second storey is started
    std::uint32_t id = 0;
};
struct Tree {
    float x = 0, base = 0, height = 0;
    float day = 0;     ///< Planted; negative for the woods that were there before
    float felled = 0;  ///< Makes room for a house
    std::uint32_t id = 0;
};
struct Landmark {
    float x = 0, day = 0;
};

inline constexpr float kBuildDays = 4.0f;  ///< One house
inline constexpr float kStoreyDays = 6.0f;
inline constexpr float kChurchDays = 21.0f;
inline constexpr float kMillDays = 12.0f;
inline constexpr float kWheelDays = 20.0f;

struct Row {
    float base, scale, pitch;
    int slots;
};
inline constexpr Row kRows[] = {{75, 0.72f, 10.6f, 11}, {87, 0.86f, 13.0f, 9}, {101, 1.0f, 16.6f, 7}};

struct Plan {
    std::vector<House> houses;  ///< Oldest first
    std::vector<Tree> trees;
    Landmark church, mill, pier, wheel;
    bool mill_left = false;

    explicit Plan(std::uint32_t seed)
    {
        const auto random = [seed](std::uint32_t n) { return hash01(seed * 2654435761u + n * 7919u); };
        const float centre = 44 + 40 * random(1);
        mill_left = random(2) < 0.5f;
        const int church_slot = std::clamp(static_cast<int>(centre / kRows[1].pitch), 2, 6);

        struct Slot {
            House house;
            float order;
        };
        std::vector<Slot> slots;
        std::uint32_t id = 0;
        for (int row = 0; row < 3; ++row) {
            const auto& r = kRows[row];
            const float left = (128 - r.pitch * static_cast<float>(r.slots - 1)) / 2;
            for (int i = 0; i < r.slots; ++i) {
                ++id;
                const float x = left + r.pitch * static_cast<float>(i) + (random(id + 100) - 0.5f) * 2.4f;
                if (row == 1 && i == church_slot) {
                    church.x = x;
                    continue;
                }
                House house{x, r.base + std::round((random(id + 200) - 0.5f) * 2), r.scale, 0, 0, id};
                // The town starts at the water and spreads from there.
                slots.push_back({house, std::fabs(x - centre) / 45 + 0.55f * static_cast<float>(2 - row) + 0.6f * random(id + 300)});
            }
        }
        std::ranges::sort(slots, {}, &Slot::order);
        for (std::size_t n = 0; n < slots.size(); ++n) {
            auto house = slots[n].house;
            // The first farmhouse stands already; the second is being built on day 1.
            house.day = n == 0 ? -30.0f : 1.7f * std::pow(static_cast<float>(n), 1.68f) - 1.7f + 3 * random(house.id + 400);
            house.storey = house.day + 150 + 420 * random(house.id + 500);
            houses.push_back(house);
        }

        church.day = 48 + 14 * random(3);
        mill = {mill_left ? 15 + 8 * random(4) : 106 + 8 * random(4), 78 + 20 * random(5)};
        pier = {centre < 64 ? 84 + 14 * random(6) : 26 + 14 * random(6), 20 + 6 * random(7)};
        wheel = {mill_left ? 104 + 6 * random(8) : 18 + 6 * random(8), 270 + 40 * random(9)};

        // Woods between the building plots; most make way, and gardens between the houses get new trees.
        for (std::uint32_t i = 0; i < 54; ++i) {
            const auto& r = kRows[i % 3];
            Tree tree;
            tree.id = i;
            tree.x = 2 + 124 * random(i + 600);
            tree.base = r.base - 3 + 6 * random(i + 700);
            tree.height = (11 + 9 * random(i + 800)) * r.scale;
            const bool planted = i >= 30;
            if (planted) {
                // In a gap between two plots, small enough to leave the windows free.
                const float left = (128 - r.pitch * static_cast<float>(r.slots - 1)) / 2;
                const int gap = static_cast<int>(random(i + 1000) * static_cast<float>(r.slots)) - (random(i + 1100) < 0.5f ? 1 : 0);
                tree.x = left + r.pitch * (static_cast<float>(gap) + 0.5f);
                tree.base = r.base + 0.6f;
                tree.height = (8 + 5 * random(i + 800)) * r.scale;
            }
            tree.day = planted ? 40 + 700 * random(i + 900) : -200 - 500 * random(i + 900);
            tree.felled = 1e9f;
            for (const auto& house : houses)
                if (!planted && std::fabs(house.base - r.base) < 2 && std::fabs(house.x - tree.x) < 8 * house.scale)
                    tree.felled = std::min(tree.felled, house.day - 1);
            if (std::fabs(church.x - tree.x) < 11 && std::fabs(tree.base - kRows[1].base) < 5)
                tree.felled = std::min(tree.felled, church.day - 1);
            if (tree.felled > tree.day)
                trees.push_back(tree);
        }
    }

    /// Height of a tree now; 0 when it does not stand.
    [[nodiscard]] static float height(const Tree& tree, float age)
    {
        if (age < tree.day || age >= tree.felled)
            return 0;
        return tree.height * (0.3f + 0.7f * smoothstep(0, 600, age - tree.day));
    }
};

}  // namespace Hobbies::Town
