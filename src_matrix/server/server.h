#pragma once
#include <memory>
#include <restinio/core.hpp>
#include <restinio/websocket/websocket.hpp>

class PostProcessor;
class TransitionManager;
namespace Server {
class DesktopHub;
}

namespace Presence {
class Service;
}

namespace Config {
class MainConfig;
}

namespace Update {
class UpdateManager;
}

namespace Server
{
    namespace rws = restinio::websocket::basic;

    using router_t = restinio::router::express_router_t<>;
    using ws_registry_t = std::map<std::uint64_t, rws::ws_handle_t>;

    /// Objects the routes use. Owned by the Daemon, which stops the HTTP server
    /// before destroying them, so routes may hold these pointers.
    struct Dependencies {
        PostProcessor* post_processor = nullptr;
        TransitionManager* transition_manager = nullptr;
        Config::MainConfig* config = nullptr;
        std::shared_ptr<Update::UpdateManager> update_manager;
        DesktopHub* desktop_hub = nullptr;
        Presence::Service* presence = nullptr;
        int matrix_width = 0;
        int matrix_height = 0;
    };

    std::unique_ptr<router_t> server_handler(const Dependencies& deps);
}