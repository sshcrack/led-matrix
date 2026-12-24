#pragma once

// The set and its cast: music helpers, the street, lights, the man with the
// red umbrella and his neighbours.

#include "Film.h"

namespace SongScenes::Suburb {

// ---- music (measured, see Track.h) ----------------------------------------
float snare(float t, float decay = 0.22f);  ///< 1 on a snare, decaying
float kick(float t, float decay = 0.25f);
float drum(float t, float decay = 0.22f);  ///< either
float voice(float t);                      ///< vocal level 0..1
float guitar(float t);
float bass(float t);
float quarters(float t);                   ///< running quarter-note count, fractional
float pulse(float t, float sharp = 5.0f);  ///< 1 on every quarter, decaying
int hits_before(float t);                  ///< number of snares played so far
/// Backing calls of the long refrain: brightness 0..1 of the call under way.
float call(float t);

// ---- looks ----------------------------------------------------------------
Look day(float sick);   ///< candy morning, 0 fresh .. 1 jaundiced
Look eclipse(float t);  ///< black sun over a violet sky, breathing with the band
Look damp();            ///< cold wet dusk

// ---- places ---------------------------------------------------------------
struct Town {
    int rows = 5;
    float z0 = 0.0f, step = 6.0f, side = 5.4f;
    float windows = 0.0f;
    bool props = true, trees = true;
    float tint = 0.0f;                    ///< 0 candy, 1 washed-out
    std::function<void(Obj&, int)> each;  ///< last word on every house
};
void town(Ctx& c, const Town& w);
/// Street along z with sidewalks and mown lawns; wet adds puddles.
Surface street(V3 p, float dist, float wet, float drab);
Surface lawn(V3 p, float drab);
V3 candy(int i, int part);
/// The hole as a place: a whirl of light round the origin in the plane y = 0.
void drain(Ctx& c, float hot);

// ---- cast -----------------------------------------------------------------
Pose stand(float t, float seed);
Pose walk(float phase, float stride = 0.55f);
Pose float_pose(float t, float seed);
Pose wave_pose(float t, float seed);
Obj& hero(Ctx& c, V3 pos, float yaw, const Pose& pose, Face face = FaceMask);
Obj& neighbor(Ctx& c, int who, V3 pos, float yaw, const Pose& pose, Face face = FaceMask);
/// Umbrella in a hand; dir is where the canopy points.
Obj& umbrella(Ctx& c, V3 hand, V3 dir, float open, float invert = 0.0f, float scale = 1.0f, float spin = 0.0f);
/// A snake along path(s), s in arc units, from head back over `length`.
void snake(Ctx& c, const std::function<V3(float)>& path, float head, float length, float radius, float mouth, bool bright);
M3 aim(V3 dir, float spin = 0.0f);      ///< rotation whose y axis is dir
M3 face_to(V3 dir, float roll = 0.0f);  ///< rotation whose z axis is dir

/// Things from the street that go up; item i left at `from` or a little later.
void rising(Ctx& c, float from, int count, float spread, float speed, float depth);

// ---- particles and picture work -------------------------------------------
/// Rain in a box around the camera. flow: signed fall distance so far (up when it shrinks).
void rain(Ctx& c, float flow, float amount, V3 color, float streak_len);
void bubbles(Ctx& c, V3 at, int count, float rise, float spread, V3 color, float size);
void dust(Ctx& c, V3 at, float age, int count, float speed, V3 color, float size);
void ripple(Image& img, float amount, float freq, float phase);  ///< horizontal shimmer
void shake(Ctx& c, float amount);
void zoom(Image& img, float scale, float cx = 0.5f, float cy = 0.5f, float turn = 0.0f);
void fade(Image& img, V3 color, float k);
/// Folds the picture into n mirrored wedges around the middle.
void kaleidoscope(Image& img, int n, float turn, float scale);
void blur(Image& img, float radius);
void ring2d(Image& img, float cx, float cy, float r, float w, V3 color);

void act1(std::vector<Shot>& out);
void act2(std::vector<Shot>& out);
void act3(std::vector<Shot>& out);

}  // namespace SongScenes::Suburb
