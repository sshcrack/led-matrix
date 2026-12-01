#pragma once
#include "restinio/all.hpp"

namespace Config {
class MainConfig;
}

namespace Server {
class DesktopHub;
using router_t = restinio::router::express_router_t<>;

std::unique_ptr<router_t> add_canvas_status_routes(std::unique_ptr<router_t> router, Config::MainConfig* cfg, DesktopHub* hub);
}