#pragma once

#include "shared/matrix/plugin/main.h"

/// Scenes for showing the matrix off on camera: `launch_reel`, a short choreographed clip.
class Showcase : public Plugins::BasicPlugin {
public:
    vector<std::unique_ptr<Plugins::SceneWrapper>> create_scenes() override;
    vector<std::unique_ptr<Plugins::ImageProviderWrapper>> create_image_providers() override { return {}; }
    std::string get_plugin_name() const override { return PLUGIN_NAME; }
};
