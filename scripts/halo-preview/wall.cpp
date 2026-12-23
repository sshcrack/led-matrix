// Draws a scene with its rear halo on the wall. stdin: per frame 128x128 RGB888, then the
// 40 LED colours preview_gen --halo-out wrote twice (edge colours, with scene layer).
// stdout: per frame a 720x360 RGB888 image, edge colours left, with the scene's light right.
// The wall model is the one of index.html (cosine emitter, inverse square, v0.8 geometry),
// an estimate and not calibrated light output.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

int main()
{
    constexpr int Size = 360, Leds = 40, Panel = 192;              // px; the panel is 384 mm wide
    constexpr float Mm = 384.f / Panel, Edge = 200, Radius = 193;  // half frame width, strip distance (mm)
    constexpr float Gap = 24, Pitch = 1000.f / 30, Tilt = 30 * 3.14159265f / 180;
    constexpr float Level = 0.5f, Exposure = 1250 * 220;
    std::vector<std::array<float, Leds>> weights(Size * Size);
    for (int y = 0; y < Size; ++y)
        for (int x = 0; x < Size; ++x)
            for (int i = 0; i < Leds; ++i) {
                constexpr int Nx[4] = {0, 1, 0, -1}, Ny[4] = {-1, 0, 1, 0};
                const int nx = Nx[i / 10], ny = Ny[i / 10];
                const float along = (static_cast<float>(i % 10) - 4.5f) * Pitch;
                const float dx = (x + 0.5f - Size / 2) * Mm - (nx * Radius - ny * along),
                            dy = (y + 0.5f - Size / 2) * Mm - (ny * Radius + nx * along);
                const float d2 = dx * dx + dy * dy + Gap * Gap;
                weights[y * Size + x][i] =
                    std::max(0.f, Gap * std::cos(Tilt) + (dx * nx + dy * ny) * std::sin(Tilt)) * Gap / (d2 * d2) * Exposure;
            }
    std::vector<std::uint8_t> picture(128 * 128 * 3), out(2 * Size * Size * 3);
    std::array<std::uint8_t, 2 * Leds * 3> led{};
    while (std::cin.read(reinterpret_cast<char*>(picture.data()), static_cast<std::streamsize>(picture.size())) &&
           std::cin.read(reinterpret_cast<char*>(led.data()), led.size())) {
        for (int side = 0; side < 2; ++side)
            for (int y = 0; y < Size; ++y)
                for (int x = 0; x < Size; ++x) {
                    auto* p = &out[(y * 2 * Size + side * Size + x) * 3];
                    const float mx = std::abs(x + 0.5f - Size / 2) * Mm, my = std::abs(y + 0.5f - Size / 2) * Mm;
                    const int px = (x - (Size - Panel) / 2) * 128 / Panel, py = (y - (Size - Panel) / 2) * 128 / Panel;
                    if (std::max(mx, my) < Panel * Mm / 2)
                        std::copy_n(&picture[(py * 128 + px) * 3], 3, p);
                    else if (std::max(mx, my) < Edge)
                        p[0] = 8, p[1] = 9, p[2] = 10;
                    else
                        for (int c = 0; c < 3; ++c) {
                            float sum = 0;
                            for (int i = 0; i < Leds; ++i) {
                                const float v = led[(side * Leds + i) * 3 + c] / 255.f;
                                sum += v * v * weights[y * Size + x][i];
                            }
                            p[c] = static_cast<std::uint8_t>(std::min(255.f, std::sqrt(600.f + sum * Level * 255)));
                        }
                }
        std::cout.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    }
}
