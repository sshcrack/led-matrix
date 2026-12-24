#include "shared/matrix/playback_control.h"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>

namespace PlaybackControl {
namespace {
// Lock-free so interrupt() and skip() stay signal- and allocation-safe.
std::atomic<bool> restart_requested{false};
std::atomic<bool> skip_pending{false};
std::atomic<std::uint64_t> progress_rounds{0};
std::mutex reason_mutex;
std::string last_reason;
std::int64_t last_unix_ms = 0;
std::atomic<std::uint64_t> restart_count{0};
}  // namespace

void restart(std::string_view reason)
{
    {
        std::lock_guard lock(reason_mutex);
        last_reason.assign(reason);
        last_unix_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    }
    restart_count.fetch_add(1, std::memory_order_relaxed);
    restart_requested.store(true);
}

void reload_preset(std::string_view preset_id)
{
    std::string reason = "reload_preset:";
    reason += preset_id;
    restart(reason);
}

void interrupt() noexcept
{
    restart_requested.store(true);
}

const std::atomic<bool>& restart_flag() noexcept
{
    return restart_requested;
}

bool restart_pending() noexcept
{
    return restart_requested.load(std::memory_order_relaxed);
}

void skip() noexcept
{
    skip_pending.store(true);
}

bool skip_requested() noexcept
{
    return skip_pending.load(std::memory_order_relaxed);
}

bool consume_skip() noexcept
{
    return skip_pending.exchange(false);
}

void acknowledge() noexcept
{
    restart_requested.store(false);
}

nlohmann::json diagnostics_json()
{
    nlohmann::json last = nullptr;
    {
        std::lock_guard lock(reason_mutex);
        if (!last_reason.empty())
            last = {{"reason", last_reason}, {"unix_ms", last_unix_ms}};
    }
    return {{"pending", restart_pending()}, {"restarts", restart_count.load(std::memory_order_relaxed)}, {"last_restart", last}};
}

void reset_for_tests()
{
    {
        std::lock_guard lock(reason_mutex);
        last_reason.clear();
        last_unix_ms = 0;
    }
    restart_count.store(0);
    acknowledge();
}

void report_progress() noexcept
{
    progress_rounds.fetch_add(1, std::memory_order_relaxed);
}

std::uint64_t progress_count() noexcept
{
    return progress_rounds.load(std::memory_order_relaxed);
}

}  // namespace PlaybackControl
