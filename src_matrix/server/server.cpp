#include "server.h"

#include <spdlog/spdlog.h>

#include <nlohmann/json.hpp>
#include <restinio/all.hpp>

#include "canvas_status.h"
#include "custom_assets_management.h"
#include "desktop_ws.h"
#include "environment_routes.h"
#include "halo_routes.h"
#include "hardware_routes.h"
#include "live_frame_ws.h"
#include "other_routes.h"
#include "post_processing_routes.h"
#include "presence_routes.h"
#include "preset_management.h"
#include "scene_lab.h"
#include "scene_management.h"
#include "schedule_management.h"
#include "shared/matrix/plugin_loader/loader.h"
#include "shared/matrix/server/server_utils.h"
#include "shared/matrix/utils/shared.h"
#include "update_routes.h"

using namespace std;
using namespace restinio;

using json = nlohmann::json;

#include "shared/matrix/utils/consts.h"


// Create request handler.
std::unique_ptr<router_t> Server::server_handler(const Dependencies& deps)
{
    auto router = std::make_unique<router_t>();

    router = add_preset_routes(std::move(router), deps.config);
    router = add_canvas_status_routes(std::move(router), deps.config, deps.desktop_hub);
    router = add_scene_routes(std::move(router), deps.transition_manager, deps.config);
    router = add_scene_lab_routes(std::move(router), deps.config);
    router = add_custom_assets_routes(std::move(router));
    router = add_schedule_routes(std::move(router), deps.config);
    router = add_environment_routes(std::move(router), deps.config);
    router = add_halo_routes(std::move(router), deps.config);
    router = add_presence_routes(std::move(router), deps.config, deps.presence);
    router = add_hardware_routes(std::move(router));
    router = add_post_processing_routes(std::move(router), deps.post_processor);
    router = add_update_routes(std::move(router), deps.update_manager);
    router = add_other_routes(std::move(router), deps);
    router = add_live_frame_routes(std::move(router));
    router = add_desktop_routes(std::move(router), *deps.desktop_hub, deps.config);

    const auto pl = Plugins::PluginManager::instance();
    for (const auto &item: pl->get_plugins()) {
        router = item->register_routes(std::move(router));
    }

    return router;
}
