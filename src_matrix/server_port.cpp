#include "server_port.h"

#include <linux/capability.h>
#include <spdlog/spdlog.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string_view>

namespace ServerPort {
namespace {
#ifdef ENABLE_EMULATOR
constexpr std::uint16_t kFallback = 8080;
#else
constexpr std::uint16_t kFallback = kDefault;
#endif
}  // namespace

std::uint16_t from_env()
{
    const char* value = std::getenv("PORT");
    if (!value)
        return kFallback;
    const std::string_view text = value;
    std::uint16_t port = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), port);
    if (error != std::errc{} || end != text.data() + text.size() || port == 0) {
        spdlog::warn("Invalid PORT '{}'. Using {}.", text, kFallback);
        return kFallback;
    }
    return port;
}

void before_privilege_drop(std::uint16_t port)
{
    if (port < 1024 && geteuid() == 0 && prctl(PR_SET_KEEPCAPS, 1, 0, 0, 0) != 0)
        spdlog::error("Could not keep the right to open port {}: {}", port, std::strerror(errno));
}

void after_privilege_drop()
{
    if (prctl(PR_GET_KEEPCAPS, 0, 0, 0, 0) != 1)
        return;
    prctl(PR_SET_KEEPCAPS, 0, 0, 0, 0);
    if (geteuid() == 0)
        return;  // configured to stay root
    __user_cap_header_struct header{_LINUX_CAPABILITY_VERSION_3, 0};
    __user_cap_data_struct data[_LINUX_CAPABILITY_U32S_3]{};
    data[CAP_TO_INDEX(CAP_NET_BIND_SERVICE)].permitted = CAP_TO_MASK(CAP_NET_BIND_SERVICE);
    data[CAP_TO_INDEX(CAP_NET_BIND_SERVICE)].effective = CAP_TO_MASK(CAP_NET_BIND_SERVICE);
    // Never keep running with the rest of root's rights.
    if (syscall(SYS_capset, &header, data) != 0)
        throw std::runtime_error(std::string("Could not give up root's rights: ") + std::strerror(errno));
}

}  // namespace ServerPort
