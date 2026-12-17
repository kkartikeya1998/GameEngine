#pragma once

#include <variant>

#include "pokemon_rpg/world/Floor.h"

namespace pokemon_rpg
{
// On its floor.
struct Grounded
{
};

// In a ballistic arc since its take-off or the start of a fall, in closed
// form (VerticalMotion): z = z0 + v0·t − g·t²/2, t seconds since then.
struct Airborne
{
    float z0 = 0.f; // world px above the map's ground
    float v0 = 0.f; // world px/s, up; 0 for a fall
    float t = 0.f;
};

// Held up by its wings (docs/11_actor_state, D111): `base` eases to its hover
// height above the floor, and z bobs around it, `t` s into the bob's period.
// Entered and left only by VerticalMotion, by the locomotion profile's model.
struct Hovering
{
    float base = 0.f; // world px above the map's ground
    float t = 0.f;
};

using ElevationMode = std::variant<Grounded, Airborne, Hovering>;

// ---------------------------------------------------------------------------
// ElevationComponent — where a creature is vertically (docs/10_height, D79, D83).
// Runtime only: the creature component's spawn adds it, so every creature has
// one, and a content file never names it. z is absolute, world px above the
// map's ground; the collider's span starts there (CollisionQuery::volumeOf).
// Only VerticalMotion changes mode; MovementSystem calls it once per step
// (step for a ballistic locomotion model, hover for a flyer's).
// ---------------------------------------------------------------------------
struct ElevationComponent
{
    float z = 0.f;
    Floor floor;       // what it stood or flew over at its last step
    ElevationMode mode; // Grounded
    // A press that couldn't take off is kept while this is > 0: it runs down
    // in the air only, so on the ground the press waits out the recovery.
    float jumpBuffer = 0.f;
    // Seconds after a landing before the next take-off (D84).
    float recovery = 0.f;

    bool grounded() const { return std::holds_alternative<Grounded>(mode); }
    bool airborne() const { return std::holds_alternative<Airborne>(mode); }
    bool hovering() const { return std::holds_alternative<Hovering>(mode); }
};

} // namespace pokemon_rpg
