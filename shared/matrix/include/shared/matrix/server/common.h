#pragma once
#ifdef _WIN32
#include "shared/common/win_compat.h"
#endif
#include <cstdint>
#include <map>
#include <restinio/core.hpp>
#include <restinio/websocket/websocket.hpp>

#include "shared/matrix/Scene.h"
#include "shared/matrix/export.h"

namespace Server {
    namespace rws = restinio::websocket::basic;
    using router_t = restinio::router::express_router_t<>;
    using traits_t =
        restinio::traits_t<
            restinio::asio_timer_manager_t,
            restinio::null_logger_t,
            restinio::default_request_handler_t>;

    // Alias for container with stored websocket handles.
    using ws_registry_t = std::map<std::uint64_t, rws::ws_handle_t>;

    // The desktop sockets, producer election and active scene name live in
    // Server::DesktopHub (desktop_hub.h), owned by the Daemon.
    class DesktopHub;
}
