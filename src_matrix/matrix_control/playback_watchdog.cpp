#include "playback_watchdog.h"

#include <pthread.h>
#include <unistd.h>

#include <charconv>
#include <csignal>
#include <cstdlib>
#include <string_view>

#include "shared/matrix/playback_control.h"

namespace PlaybackWatchdog {

Limits limits_from_env(const int default_seconds)
{
    Limits limits;
    limits.stalled_polls = default_seconds;
    if (const char* value = std::getenv("LED_MATRIX_WATCHDOG_SECONDS")) {
        const std::string_view text(value);
        int seconds = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), seconds);
        if (error == std::errc{} && end == text.data() + text.size() && seconds >= 0)
            limits.stalled_polls = seconds;
    }
    return limits;
}

Guard::Guard(const Limits limits) : limits_(limits)
{
    if (limits_.stalled_polls > 0)
        thread_ = std::thread([this, watched = ::pthread_self()] { run(watched); });
}

Guard::~Guard()
{
    {
        std::lock_guard lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable())
        thread_.join();
}

bool Guard::wait(const std::chrono::milliseconds duration)
{
    std::unique_lock lock(mutex_);
    return !cv_.wait_for(lock, duration, [this] { return stop_; });
}

void Guard::run(const pthread_t watched)
{
    auto seen = PlaybackControl::progress_count();
    int stalled = 0;
    while (wait(limits_.poll)) {
        const auto now = PlaybackControl::progress_count();
        stalled = now == seen ? stalled + 1 : 0;
        seen = now;
        if (stalled < limits_.stalled_polls)
            continue;

        // No logger here: the stuck thread may hold its lock.
        constexpr std::string_view message = "Playback made no progress; aborting so the service restarts\n";
        [[maybe_unused]] const auto written = ::write(STDERR_FILENO, message.data(), message.size());
        ::pthread_kill(watched, SIGABRT);
        // Only reached further when the thread cannot take the signal or its report hangs too.
        if (wait(limits_.report))
            ::kill(::getpid(), SIGKILL);
        return;
    }
}

}  // namespace PlaybackWatchdog
