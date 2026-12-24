#pragma once

#include <pthread.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

/// Ends the process when the playback loop hangs, so systemd restarts it. The
/// loops show they are alive with PlaybackControl::report_progress().
///
/// The hang is reported from the stuck thread: it gets SIGABRT, so the crash
/// report and the core dump show where it was stuck. Living in the process, it
/// also protects panels whose installed systemd unit is older than the app
/// (updates never replace the unit).
namespace PlaybackWatchdog {

struct Limits {
    std::chrono::milliseconds poll{1000};
    /// Polls in a row without progress. Counting polls instead of comparing clocks
    /// means a process that was stopped as a whole (debugger, suspend) is not hung.
    int stalled_polls = 120;
    /// Time for the crash report before the process is killed outright.
    std::chrono::milliseconds report{15000};
};

/// LED_MATRIX_WATCHDOG_SECONDS overrides `default_seconds`; 0 switches it off.
Limits limits_from_env(int default_seconds);

/// Watches the thread that creates it, until destroyed. `stalled_polls` of 0 does nothing.
class Guard {
public:
    explicit Guard(Limits limits);
    ~Guard();
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;

private:
    void run(pthread_t watched);
    /// False once the guard is being destroyed.
    bool wait(std::chrono::milliseconds duration);

    Limits limits_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stop_ = false;
    std::thread thread_;
};

}  // namespace PlaybackWatchdog
