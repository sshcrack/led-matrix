#pragma once

#include <atomic>
#include <optional>

#include "graphics.h"

// Indoor temperature set via HTTP from ESP32 (value in Celsius, -999 = no data)
inline std::atomic<float> indoor_temperature{-999.0f};

// Fonts
namespace WeatherFonts {
extern std::optional<rgb_matrix::Font> HEADER_FONT;
extern std::optional<rgb_matrix::Font> BODY_FONT;
extern std::optional<rgb_matrix::Font> SMALL_FONT;
}  // namespace WeatherFonts
