// Feed a sequence of 128x128 RGB888 frames. Compare the original arithmetic
// mean and fixed EMA with the actual daemon sampler on exactly the same pixels.
#include <iostream>

#include "shared/matrix/halo/sampler.h"

int main()
{
    using namespace Halo;
    ZoneSmoother old_filter, new_filter(0.24f, 0.55f);
    std::array<Rgb, 128 * 128> frame{};
    static_assert(sizeof(Rgb) == 3);
    while (std::cin.read(reinterpret_cast<char*>(frame.data()), sizeof(frame))) {
        int totals[kEdgeZones][3]{};
        int reads = 0;
        constexpr int per_zone = 2 * kDefaultSampleColumns;
        auto sampled = sample_zones(128, 128, [&](int x, int y) {
            auto& sum = totals[reads++ / per_zone];
            const auto c = frame[y * 128 + x];
            sum[0] += c.r;
            sum[1] += c.g;
            sum[2] += c.b;
            return c;
        });
        Zones old{};
        for (int i = 0; i < kEdgeZones; ++i) {
            auto& t = totals[i];
            old[i] = {uint8_t(t[0] / per_zone), uint8_t(t[1] / per_zone), uint8_t(t[2] / per_zone)};
        }
        for (const auto& zones : {old_filter.step(old), new_filter.step(sampled)}) {
            auto anchors = align_to_led(zones, 0, 40, false);
            std::cout.write(reinterpret_cast<const char*>(anchors.data()), sizeof(anchors));
        }
    }
}
