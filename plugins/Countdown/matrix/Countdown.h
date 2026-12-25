#pragma once

#include "shared/matrix/plugin/main.h"

using Plugins::SceneWrapper;
using Plugins::ImageProviderWrapper;
using Plugins::BasicPlugin;

class Countdown : public BasicPlugin {
public:
    Countdown();
    
    vector<std::unique_ptr<SceneWrapper>> create_scenes() override;
    vector<std::unique_ptr<ImageProviderWrapper>> create_image_providers() override;
    vector<std::unique_ptr<Previews::DataProvider>> create_preview_data_providers() override;
    std::string get_plugin_name() const override { return PLUGIN_NAME; }
    std::optional<std::string> before_server_init() override;
    std::optional<std::string> pre_exit() override;
};
