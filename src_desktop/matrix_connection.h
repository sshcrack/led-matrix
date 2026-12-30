#pragma once

#include <cstdint>
#include <string>

namespace desktop_app::detail {
void start_power_control(bool turnOnAtStart);
void stop_power_control();
bool change_matrix_status(const std::string& hostname, uint16_t port, bool turnOn);

/// Creates the WebsocketClient and registers it as the global instance.
void init_websocket();
}
