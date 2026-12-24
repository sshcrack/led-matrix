#pragma once

#include "shared/matrix/plugin/main.h"

using Plugins::BasicPlugin;
using Plugins::ImageProviderWrapper;
using Plugins::SceneWrapper;

namespace SongScenes {
class SongScenesPlugin final : public BasicPlugin {
public:
    vector<std::unique_ptr<SceneWrapper>> create_scenes() override;
    vector<std::unique_ptr<ImageProviderWrapper>> create_image_providers() override { return {}; }
    std::string get_plugin_name() const override { return PLUGIN_NAME; }
};
}  // namespace SongScenes
