#pragma once
// Painted parts of the reef aquarium (`tidal_aquarium`): the water and distant
// reef, the coral banks with their fluorescent polyps, and the fish. All of it
// is painted once per scene in the 128x128 design space; a frame only copies,
// blends and moves these pictures.
#include <shared/matrix/painter/Draw.h>

#include <cstdint>
#include <vector>

namespace AmbientScenes::Reef {

constexpr int Size = 128;

/// A picture with transparency, stored as the covered pixels only.
struct Layer {
    struct Pixel {
        int index;            // first float of the pixel in a Canvas
        float keep;           // how much of what is behind still shows
        Painting::Rgb color;  // premultiplied
    };
    std::vector<Pixel> pixels;
    void draw(Painting::Canvas& cv) const
    {
        for (const auto& p : pixels) {
            float* o = &cv.px[static_cast<size_t>(p.index)];
            o[0] = o[0] * p.keep + p.color.r;
            o[1] = o[1] * p.keep + p.color.g;
            o[2] = o[2] * p.keep + p.color.b;
        }
    }
};

/// A pixel that lights up: a coral polyp (band 0..1 of the spectrum) or a spot
/// the rippling surface focuses light on.
struct LightPixel {
    int index;
    int x, y;
    float band;
    Painting::Rgb color;
};

struct Picture {
    Painting::Canvas water;  // water, distant reef and sand
    Layer banks;             // the coral banks left and right
    Layer front;             // corals and sand right behind the glass
    std::vector<LightPixel> polyps;
    std::vector<LightPixel> caustics;
};
Picture paint_picture();

/// Height of the sand at x (the floor plants and bubbles start from).
float sand_line(float x);

enum class Species { Clown, BlueTang, YellowTang, Idol, Anthias, Count };

/// A fish painted at several times its size, seen from its left, head right.
struct Sprite {
    int w = 0, h = 0;
    float length = 1.0f;  // width of the picture in body lengths
    std::vector<float> rgba;
};
Sprite paint_fish(Species species);

struct Pose {
    float x, y;           // centre, pixels
    float length;         // body length, pixels
    float facing = 1.0f;  // -1 left .. 1 right, passes 0 in a turn
    float tilt = 0.0f;    // nose up
    float tail = 0.0f;    // -1..1 beat of the tail
    float haze = 0.0f;    // 0 at the glass .. 1 lost in the water
};
void draw_fish(Painting::Canvas& cv, const Sprite& sprite, const Pose& pose, Painting::Rgb water);

}  // namespace AmbientScenes::Reef
