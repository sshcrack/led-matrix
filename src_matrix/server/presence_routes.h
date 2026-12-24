#pragma once
#include "server.h"

namespace Server {
/// GET/POST /presence: home detection (docs/HOME_DETECTION.md).
std::unique_ptr<router_t> add_presence_routes(std::unique_ptr<router_t> router, Config::MainConfig* cfg, Presence::Service* presence);
}  // namespace Server
