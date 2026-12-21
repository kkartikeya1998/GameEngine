#pragma once
#include <cstdint>

#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
enum class BallPhase : std::uint8_t
{
    Flying,  // in the arc towards the aim
    Falling, // down to the ground, whatever ended the flight, and bouncing there
};

// On a world item (WorldItemComponent) that was thrown (CaptureService), until it
// lies still: from then on it is an item like any other, or, with somebody in it,
// soon gone. Runtime only: no file names it. Its PositionComponent is the point on the ground under it; only its
// picture is raised, by z, and turned (GameplayRenderer, ShadowRenderer).
// Changed only by ThrownBallSystem, but for `hold` and `caught`: CaptureService sets them
// at a catch.
struct ThrownBallComponent
{
    engine::EntityID thrower; // it doesn't hit them
    BallPhase phase = BallPhase::Flying;
    engine::Vec2f start; // where it was thrown from, on the ground (world px)
    // The way of the phase, on the ground, and how high it is at the ends of it.
    engine::Vec2f from;
    engine::Vec2f to;
    float fromZ = 0.f;
    float toZ = 0.f;
    float rise = 0.f;         // Flying: the arc's top above the straight line (world px)
    float drop = 0.f;         // Falling: s until it touches the ground
    float seconds = 0.f;      // how long the phase lasts
    float age = 0.f;          // s into the phase
    float hold = 0.f;         // Falling: s it still hangs in the air before it falls
    bool caught = false;      // somebody is in it: it is no item any more
    float z = 0.f;            // its lowest point, world px above the map's ground
    float spin = 0.f;         // Flying: degrees/s, clockwise on the screen
    float fromRotation = 0.f; // Falling: it rolls on from here to upright
    float rotation = 0.f;     // degrees, around the picture's middle
};

} // namespace pokemon_rpg
