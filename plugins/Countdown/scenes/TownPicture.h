#pragma once
// The countdown's stage: a snowy old town on New Year's Eve, seen from the
// square, with open sky above the roofs for the numbers and the fireworks.

#include <cstdint>
#include <vector>

#include "shared/matrix/environment/look.h"
#include "shared/matrix/painter/Draw.h"

namespace TownPicture {
inline constexpr int kSize = 128;
inline constexpr int kRoofs = 80;    // the sky is free above this row, except for the tower
inline constexpr int kSquare = 115;  // foot of the houses
inline constexpr Painting::Point kClock{114.0f, 77.0f};

[[nodiscard]] Environment::Look winter_night();
/// Paints the town; `sky` gets one byte per pixel, 1 where fireworks may show.
void paint(Painting::Canvas& cv, std::vector<uint8_t>& sky, const Environment::Look& look);
}  // namespace TownPicture
