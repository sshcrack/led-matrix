// The growing town: every panel's plan is stable, starts small and only ever grows.
#include <cstdio>

#include "../matrix/scenes/TownPlan.h"

using namespace Hobbies::Town;

namespace {
int failures = 0;
void check(bool ok, const char* what, unsigned seed)
{
    if (!ok) {
        ++failures;
        std::printf("FAIL (town %u): %s\n", seed, what);
    }
}
long houses(const Plan& plan, float age)
{
    return std::ranges::count_if(plan.houses, [&](const House& house) { return age >= house.day; });
}
}  // namespace

int main()
{
    for (unsigned seed : {0u, 1u, 7u, 4242u, 3000000000u, 4294967295u}) {
        const Plan plan(seed), again(seed);
        check(plan.houses.size() == again.houses.size() && plan.houses[5].x == again.houses[5].x, "the same seed gives the same town",
              seed);
        check(houses(plan, 0) >= 1 && houses(plan, 1) <= 4, "it starts as a hamlet", seed);
        check(progress(0, plan.houses[0].day, kBuildDays) == 1, "the first farmhouse stands from the start", seed);
        check(houses(plan, 30) >= 5 && houses(plan, 30) <= 9, "a few houses after a month", seed);
        check(houses(plan, 182) >= 13 && houses(plan, 182) <= 20, "a village after half a year", seed);
        check(houses(plan, 365) > houses(plan, 182) && houses(plan, 730) == static_cast<long>(plan.houses.size()), "full after two years",
              seed);
        check(progress(730, plan.church.day, kChurchDays) == 1 && progress(730, plan.wheel.day, kWheelDays) == 1, "the landmarks get built",
              seed);
        long before = 0;
        for (int day = 0; day < 1200; ++day) {
            const long now = houses(plan, static_cast<float>(day));
            check(now >= before, "houses never disappear", seed);
            before = now;
        }
        for (const auto& house : plan.houses) check(house.x > 2 && house.x < 126, "houses stand inside the picture", seed);
    }
    check(Plan(1).houses[0].x != Plan(2).houses[0].x, "towns differ", 0);
    return failures ? 1 : 0;
}
