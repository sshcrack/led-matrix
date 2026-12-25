#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "shared/matrix/preview.h"

/// Offline fixture for the weather scene's previews. preview_gen (and so CI's
/// sanitizer sweep) must not depend on Open-Meteo being reachable: a slow or
/// blocked network made the scene stop early, which `--strict` counts as a
/// skipped scene.
///
/// Any weather can be looked at with provider options, for example
///   --preview-option weather.forecast:code=75 --preview-option 'weather.forecast:time="2026-01-10T20:00"'
/// Options: code, temperature, humidity, wind, clouds, time (local, Berlin),
/// is_day, forecast (three WMO codes).
namespace WeatherPreviewFixture {
inline constexpr std::string_view InputId = "weather.forecast";

/// True when `LED_MATRIX_PREVIEW_OFFLINE` is set (CI's sanitizer sweep). Normal
/// preview generation (published scene_previews) keeps the live forecast unless
/// a provider option is given.
[[nodiscard]] bool enabled();

/// Open-Meteo response served instead of the live API while the fixture is
/// active (it still goes through the real parser).
[[nodiscard]] std::optional<std::string> api_response();

[[nodiscard]] std::unique_ptr<Previews::DataProvider> make_provider();
}  // namespace WeatherPreviewFixture
