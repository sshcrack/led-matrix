#pragma once

#include <cstdint>

// The port of the web UI, REST API and UDP pixel receiver, and the right to
// open it. Ports below 1024 need CAP_NET_BIND_SERVICE, which the panel
// library's root -> pi drop would take away together with everything else.
namespace ServerPort {

inline constexpr std::uint16_t kDefault = 80;

/// PORT from the environment, or the default (8080 in the emulator, which does not run as root).
std::uint16_t from_env();

/// Call as root right before CreateMatrix(), from the thread that calls it.
void before_privilege_drop(std::uint16_t port);
/// Call right after CreateMatrix(), before starting threads: gives up every
/// right of root except opening low ports.
void after_privilege_drop();

}  // namespace ServerPort
