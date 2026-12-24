#pragma once

// What one shot works with: its time, the music, a world to fill, a camera and
// the picture. A shot is a plain function that builds everything from the song
// time, so any second of the film can be painted on its own.

#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "Actors.h"
#include "Engine.h"
#include "Music.h"

namespace SongScenes::Miab56 {

struct Stage {
    Frame& f;
    Music m;
    float t = 0.0f;      ///< song seconds
    float local = 0.0f;  ///< seconds into the shot
    float len = 1.0f;    ///< length of the shot
    float u = 0.0f;      ///< local / len
    World w;
    Camera cam;
    Look look;

    Stage(Frame& frame, float time, float start, float end)
        : f(frame), m(Music::at(time)), t(time), local(time - start), len(end - start), u(clamp01((time - start) / (end - start)))
    {
    }

    /// Put a solid on the stage; it lives as long as the stage.
    template <typename T, typename... Args>
    T& put(Args&&... args)
    {
        auto owned = std::make_unique<T>(std::forward<Args>(args)...);
        T& ref = *owned;
        w.solids.push_back(&ref);
        props_.push_back(std::move(owned));
        return ref;
    }
    /// A solid for another world (the island inside a bottle).
    template <typename T, typename... Args>
    T& put_in(World& other, Args&&... args)
    {
        auto owned = std::make_unique<T>(std::forward<Args>(args)...);
        T& ref = *owned;
        other.solids.push_back(&ref);
        props_.push_back(std::move(owned));
        return ref;
    }
    World& inner()
    {
        inner_.push_back(std::make_unique<World>());
        return *inner_.back();
    }
    void shoot() { render(w, cam, f); }

private:
    std::vector<std::unique_ptr<Solid>> props_;
    std::vector<std::unique_ptr<World>> inner_;
};

using ShotFn = void (*)(Stage&);

struct Shot {
    enum class In { Cut, Fade, Flash, Black };
    float start = 0.0f;
    ShotFn paint = nullptr;
    In in = In::Cut;
    float in_length = 0.0f;
};

// The edit, in three acts.
std::span<const Shot> act_one();    ///< intro, first verse, first chorus
std::span<const Shot> act_two();    ///< the year, second chorus
std::span<const Shot> act_three();  ///< the bottles, third chorus, voyage, outro

// ---- light and weather -------------------------------------------------------------

void noon(World& w, float t);
void sunset(World& w, float t, float down);  ///< down 0 golden hour .. 1 the disc on the horizon
void dusk(World& w, float t);
void night(World& w, float t, float moon_az, float moon_el, float moon_r = 0.07f);
void storm(World& w, float t, float flash);
void dawn(World& w, float t, float up);
void under(World& w, float t, float depth);  ///< depth 0 sunlit .. 1 abyss
/// Whole days: 0 sunrise, 0.25 noon, 0.5 sunset, 0.75 midnight.
void clock_weather(World& w, float t, float day);
/// Blend all colours, sun and sea of two weathers.
void blend_weather(World& out, const World& a, const World& b, float k);

/// The castaway's island at the origin, radius 6, with its palm.
Palm& home(Stage& s, World& w, float t, float wind = 0.0f, float palm_height = 5.0f);
V3 on_ground(const World& w, float x, float z);

/// S.O.S. as light: three letters, short long short, at the given times.
struct Letters {
    float s1 = 0, o = 0, s2 = 0;
};
/// 0..1 light of the call at t.
float call_light(const Letters& l, float t);
/// Rings running out over the water from (x, z), one per letter.
void call_rings(World& w, const Letters& l, float t, float x, float z, float speed, const V3& color, float width = 0.5f);

/// Message glow colour.
V3 ember(float power);

/// Drops thrown up from a point at `since` seconds after the splash.
void splash(Stage& s, const V3& at, float since, float size, const V3& c, std::uint32_t seed);

}  // namespace SongScenes::Miab56
