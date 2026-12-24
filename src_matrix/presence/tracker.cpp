#include "tracker.h"

#include <algorithm>

namespace Presence {
namespace {
/// Longest time one round vouches for. Rounds are about a minute apart; after a longer
/// pause (suspend, stopped clock) nobody looked, so the rest is not absence.
constexpr auto kMaxStep = std::chrono::minutes(3);
}  // namespace

void Tracker::restart()
{
    away_ = false;
    absent_ = {};
    last_round_.reset();
}

void Tracker::feed(const Round& round, const Settings& settings, Clock::time_point now, std::int64_t wall)
{
    record(round, settings, wall);

    const bool somebody = std::ranges::any_of(settings.phones, [&](const Phone& phone) { return round.visible.contains(phone.mac); });
    if (somebody || settings.phones.empty()) {
        restart();
        last_round_ = now;
        return;
    }
    if (!round.network_ok) {
        // Not evidence either way: keep the state and do not count this time.
        last_round_.reset();
        return;
    }
    if (last_round_)
        absent_ += std::min<Clock::duration>(now - *last_round_, kMaxStep);
    last_round_ = now;
    if (absent_ >= std::chrono::minutes(settings.away_minutes))
        away_ = true;
}

void Tracker::record(const Round& round, const Settings& settings, std::int64_t wall)
{
    history_changed_ |= std::erase_if(history_, [&](const auto& entry) {
                            return std::ranges::none_of(settings.phones, [&](const Phone& phone) { return phone.mac == entry.first; });
                        }) > 0;
    for (const auto& phone : settings.phones) {
        const bool seen = round.visible.contains(phone.mac);
        auto& entry = history_[phone.mac];
        if (entry.since == 0) {
            entry.since = wall;
            history_changed_ = true;
        }
        if (seen) {
            // Only a gap that was watched from start to end counts.
            if (entry.gap_from && wall - *entry.gap_from >= kShortestGap) {
                entry.gaps.push_back({*entry.gap_from, wall});
                history_changed_ = true;
            }
            entry.last_seen = entry.gap_from = wall;
        }
        else if (!round.network_ok) {
            entry.gap_from.reset();
        }
        entry.visible = seen;
        while (!entry.gaps.empty() && (entry.gaps.front().to < wall - kKeep || entry.gaps.size() > kMaxGaps))
            entry.gaps.pop_front();
        entry.since = std::max(entry.since, wall - kKeep);
    }
}

nlohmann::json Tracker::save_history() const
{
    auto out = nlohmann::json::object();
    for (const auto& [mac, entry] : history_) {
        auto gaps = nlohmann::json::array();
        for (const auto& gap : entry.gaps)
            gaps.push_back({gap.from, gap.to});
        out[mac] = {{"since", entry.since}, {"gaps", std::move(gaps)}};
    }
    return out;
}

void Tracker::load_history(const nlohmann::json& saved)
{
    if (!saved.is_object())
        return;
    for (const auto& [mac, value] : saved.items()) {
        if (normalize_mac(mac) != mac || !value.is_object())
            continue;
        History entry;
        if (value.contains("since") && value["since"].is_number_integer())
            entry.since = value["since"];
        if (value.contains("gaps") && value["gaps"].is_array())
            for (const auto& gap : value["gaps"])
                if (gap.is_array() && gap.size() == 2 && gap[0].is_number_integer() && gap[1].is_number_integer())
                    entry.gaps.push_back({gap[0], gap[1]});
        history_[mac] = std::move(entry);
    }
}

}  // namespace Presence
