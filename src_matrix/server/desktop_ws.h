#pragma once
#include "shared/matrix/server/common.h"
#include "shared/matrix/server/desktop_hub.h"

namespace Config {
class MainConfig;
}

namespace Server
{
std::unique_ptr<router_t> add_desktop_routes(std::unique_ptr<router_t> router, DesktopHub& hub, Config::MainConfig* cfg);
void broadcast_matrix_enabled(const DesktopHub& hub, bool enabled);
}  // namespace Server
