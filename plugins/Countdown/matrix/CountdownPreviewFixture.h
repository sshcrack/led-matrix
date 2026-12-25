#pragma once

#include <memory>
#include <optional>
#include <string_view>

#include "shared/matrix/preview.h"

/// Fixed clock for the countdown's previews: the scene looks different days,
/// minutes and seconds before midnight. Pick a moment with
///   --preview-option countdown.clock:remaining=93784
/// (seconds until the new year, negative after midnight).
namespace CountdownPreviewFixture {
inline constexpr std::string_view InputId = "countdown.clock";

/// Seconds left while a preview runs, nothing otherwise.
[[nodiscard]] std::optional<double> remaining();

[[nodiscard]] std::unique_ptr<Previews::DataProvider> make_provider();
}  // namespace CountdownPreviewFixture
