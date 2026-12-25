#pragma once
// The room around the nixie clock: a curtained window over the rooftops, in the
// current time of day, weather and season.
#include <shared/matrix/environment/look.h>
#include <shared/matrix/painter/Draw.h>

#include <cstdint>
#include <vector>

namespace AmbientScenes::ClockRoom {

constexpr int Size = 128;
constexpr int GlassX0 = 11, GlassX1 = 117, GlassY1 = 88;  // the window opening, from the top edge

/// Paints the room; glass is 1 where the outside shows (rain and snow fall there).
void paint(Painting::Canvas& cv, std::vector<uint8_t>& glass, const Environment::Look& look);

}  // namespace AmbientScenes::ClockRoom
