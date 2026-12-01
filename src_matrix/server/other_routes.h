#pragma once
#include "restinio/all.hpp"

namespace Config {
class MainConfig;
}

namespace Server {
struct Dependencies;
using router_t = restinio::router::express_router_t<>;

std::unique_ptr<router_t> add_other_routes(std::unique_ptr<router_t> router, const Dependencies& deps);
restinio::request_handling_status_t handle_web_request(const restinio::request_handle_t& req, const restinio::string_view_t requested_path);
}