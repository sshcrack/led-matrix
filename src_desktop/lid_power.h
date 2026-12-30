#pragma once

#include <optional>
#include <string_view>

namespace desktop_app::detail {
enum class Lid { Unknown, Open, Closed };

constexpr Lid parse_lid(std::string_view value)
{
    if (value == "open")
        return Lid::Open;
    if (value == "closed")
        return Lid::Closed;
    return Lid::Unknown;
}

// An initial open reading is a baseline. Only startup policy may turn
// the panel on then. A closed lid takes precedence over startup.
class LidPower {
    Lid previous = Lid::Unknown;

public:
    std::optional<bool> observe(Lid lid, bool enabled)
    {
        if (!enabled) {
            previous = Lid::Unknown;
            return {};
        }
        if (lid == Lid::Unknown || lid == previous)
            return {};
        const bool initial = previous == Lid::Unknown;
        previous = lid;
        if (initial && lid == Lid::Open)
            return {};
        return lid == Lid::Open;
    }
};
}  // namespace desktop_app::detail
