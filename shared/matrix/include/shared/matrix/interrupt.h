#pragma once
#include <atomic>

#include "shared/matrix/export.h"

/// Process shutdown requests: SIGINT/SIGTERM, the update installer and the
/// debug `/exit_debug` route. Signal handlers cannot take arguments, so the
/// state is process-wide, but it is only reachable through these functions.
///
/// Signal safety: request_from_signal() runs inside the handler and only does
/// lock-free atomic stores (no logging, no allocation, no locks).
namespace Shutdown {

/// Ask the process to stop and wake the running scene. Not for signal context
/// (use install_signal_handlers()).
SHARED_MATRIX_API void request() noexcept;

[[nodiscard]] SHARED_MATRIX_API bool requested() noexcept;

/// The flag render loops poll (CanvasCoordinator, SceneRenderer).
[[nodiscard]] SHARED_MATRIX_API const std::atomic<bool>& flag() noexcept;

/// Last signal number that requested shutdown (0 if none); log it outside
/// signal context.
[[nodiscard]] SHARED_MATRIX_API int last_signal() noexcept;

/// Routes SIGINT and SIGTERM to a shutdown request. `restart_syscalls` sets
/// SA_RESTART so interrupted reads/writes resume instead of failing.
SHARED_MATRIX_API void install_signal_handlers(bool restart_syscalls);

}  // namespace Shutdown
