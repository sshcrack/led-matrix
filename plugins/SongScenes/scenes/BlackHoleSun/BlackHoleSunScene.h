#pragma once

#include <cstdint>
#include <vector>

#include "../kit/SongScene.h"

namespace SongScenes {

class BlackHoleSunScene final : public SongScene {
public:
    BlackHoleSunScene();
    void initialize(int width, int height) override;
    [[nodiscard]] int remote_contract_version() const override { return 2; }

protected:
    void describe(Scenes::SceneDescriptor& descriptor) const override;
    void paint_shot(const SongFrame& frame, std::string_view shot, float local, float length, AudioKit::Buffer& target) override;
    void paint_transition(const SongFrame& frame, const ShotList::State& state, const AudioKit::Buffer& from, const AudioKit::Buffer& to,
                          AudioKit::Buffer& out) override;

private:
    enum class Material : uint8_t {
        Sky,
        Ridge,
        Hill,
        Grass,
        Road,
        Gutter,
        Roof,
        Siding,
        Trim,
        Tree,
        Glass,
        WindowLeft,
        WindowRight,
        WindowFar,
    };

    struct StreetPixel {
        float mist;
        uint8_t sky;
        uint8_t tone;
        Material material;
    };

    void build_street();
    void paint_street(AudioKit::Buffer& target, float t, float push, float pan, float warmth, float lights, float neighbor);

    std::vector<StreetPixel> street_;
    AudioKit::Buffer stage_;
};

}  // namespace SongScenes
