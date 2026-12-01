#include "shared/matrix/interrupt.h"

#include <csignal>

#include "shared/matrix/playback_control.h"

namespace Shutdown {
namespace {
std::atomic<bool> stop_requested{false};
std::atomic<int> stop_signal{0};

static_assert(std::atomic<bool>::is_always_lock_free && std::atomic<int>::is_always_lock_free,
              "the signal handler needs lock-free atomics");

// Runs in signal context: only lock-free atomic stores are allowed here.
void request_from_signal(int signo)
{
    stop_signal.store(signo);
    stop_requested.store(true);
    PlaybackControl::interrupt();
}
}  // namespace

void request() noexcept
{
    stop_requested.store(true);
    PlaybackControl::interrupt();
}

bool requested() noexcept
{
    return stop_requested.load();
}

const std::atomic<bool>& flag() noexcept
{
    return stop_requested;
}

int last_signal() noexcept
{
    return stop_signal.load();
}

void install_signal_handlers(bool restart_syscalls)
{
#ifdef _WIN32
    std::signal(SIGINT, request_from_signal);
    std::signal(SIGTERM, request_from_signal);
    (void)restart_syscalls;
#else
    struct sigaction action{};
    action.sa_handler = request_from_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = restart_syscalls ? SA_RESTART : 0;
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);
#endif
}

}  // namespace Shutdown
