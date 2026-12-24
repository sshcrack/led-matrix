// The watchdog must abort a hung playback thread with a report that points at
// it, and leave a slow, paused or finished playback loop alone.
#include <shared/common/crash_reporter.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <thread>

#include "matrix_control/playback_watchdog.h"
#include "shared/matrix/playback_control.h"

using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

const PlaybackWatchdog::Limits kFast{.poll = 50ms, .stalled_polls = 6, .report = 3000ms};
int failures = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FAILED: %s\n", what);
    }
}

/// Runs `body` in a child process and returns its wait status.
int in_child(const std::function<void()>& body)
{
    const pid_t pid = fork();
    if (pid == 0) {
        const rlimit no_core{0, 0};
        setrlimit(RLIMIT_CORE, &no_core);
        body();
        _exit(0);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    return status;
}

bool clean_exit(int status)
{
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
bool killed_by(int status, int signal)
{
    return WIFSIGNALED(status) && WTERMSIG(status) == signal;
}

}  // namespace

// Exported (-rdynamic) and not inlined, so the report can name it.
extern "C" [[gnu::noinline]] void stuck_playback_loop()
{
    for (;;) {
        std::this_thread::sleep_for(10ms);
        asm volatile("");
    }
}

int main()
{
    const fs::path reports = fs::temp_directory_path() / ("playback-watchdog-" + std::to_string(getpid()));

    const int hung = in_child([&] {
        CrashReporter::install({"watchdog-smoke", reports});
        const PlaybackWatchdog::Guard guard(kFast);
        stuck_playback_loop();
    });
    check(killed_by(hung, SIGABRT), "a hung loop ends with SIGABRT");
    std::stringstream report;
    if (fs::exists(reports))
        for (const auto& entry : fs::directory_iterator(reports)) report << std::ifstream(entry.path()).rdbuf();
    check(report.str().find("stuck_playback_loop") != std::string::npos, "the crash report names the stuck function");
    fs::remove_all(reports);

    check(killed_by(in_child([] {
                        sigset_t blocked;
                        sigemptyset(&blocked);
                        sigaddset(&blocked, SIGABRT);
                        const PlaybackWatchdog::Guard guard({.poll = 50ms, .stalled_polls = 2, .report = 200ms});
                        pthread_sigmask(SIG_BLOCK, &blocked, nullptr);
                        stuck_playback_loop();
                    }),
                    SIGKILL),
          "a thread that cannot take the signal is killed");

    check(clean_exit(in_child([] {
              const PlaybackWatchdog::Guard guard(kFast);
              for (int i = 0; i < 10; ++i) {
                  PlaybackControl::report_progress();
                  std::this_thread::sleep_for(120ms);
              }
          })),
          "a slow loop keeps running");

    check(clean_exit(in_child([] {
              {
                  const PlaybackWatchdog::Guard guard(kFast);
              }
              std::this_thread::sleep_for(600ms);
          })),
          "nothing happens after playback ended");

    check(clean_exit(in_child([] {
              const PlaybackWatchdog::Guard guard({.poll = 10ms, .stalled_polls = 0});
              std::this_thread::sleep_for(300ms);
          })),
          "0 switches it off");

    unsetenv("LED_MATRIX_WATCHDOG_SECONDS");
    check(PlaybackWatchdog::limits_from_env(120).stalled_polls == 120, "default limit");
    setenv("LED_MATRIX_WATCHDOG_SECONDS", "0", 1);
    check(PlaybackWatchdog::limits_from_env(120).stalled_polls == 0, "override");
    for (const char* bad : {"", "-5", "10s", "abc"}) {
        setenv("LED_MATRIX_WATCHDOG_SECONDS", bad, 1);
        check(PlaybackWatchdog::limits_from_env(120).stalled_polls == 120, "invalid override keeps the default");
    }

    if (failures == 0)
        std::puts("playback watchdog smoke passed");
    return failures == 0 ? 0 : 1;
}
