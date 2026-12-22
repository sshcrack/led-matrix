// Feed a sequence of 128x128 RGB888 frames. Per frame, writes the 16 strip colours
// without the panel's brightness curve (raw display values) and then with it, as the
// daemon sends them. Both use the actual daemon sampler on exactly the same pixels.
#include <iostream>

#include "shared/matrix/halo/sampler.h"

int main()
{
    using namespace Halo;
    ZoneSmoother filter(0.24f, 0.9f);
    std::array<Rgb, 128 * 128> frame{};
    static_assert(sizeof(Rgb) == 3);
    while (std::cin.read(reinterpret_cast<char*>(frame.data()), sizeof(frame))) {
        const auto& zones = filter.step(sample_zones(128, 128, [&](int x, int y) { return frame[y * 128 + x]; }));
        std::array<Light, kEdgeZones> raw, light;
        for (int i = 0; i < kEdgeZones; ++i) {
            raw[i] = {zones[i].r / 255.f, zones[i].g / 255.f, zones[i].b / 255.f};
            light[i] = to_light(zones[i], 50);
        }
        for (const auto& colours : {raw, light}) {
            const auto strip = resample_loop(colours, {});
            std::cout.write(reinterpret_cast<const char*>(strip.data()), sizeof(strip));
        }
    }
}
