#pragma once
#include <cstdint>
#include <optional>

#include "engine/math/Vec2.h"
#include "engine/physics/Volume.h"

namespace pokemon_rpg
{
// Which leg of a dash an entity is on.
enum class DashPhase : std::uint8_t
{
    Windup, // the tell, for `windup` s: plays its clip, may walk, faces the aim
    Out,  // rushing along `dir`, until it touches an opponent, a wall or the range
    Back, // returning to `origin`
};

// A dash under way (Tackle, D52): one motion of a UsingMove action
// (ActionComponent, D91). Runtime only: built by MoveRunner's dash handler
// (in Windup if the move has a windup, else Out), advanced by
// MoveMotionSystem, which ends the action when the entity is back at `origin`
// (or snapped there when the battle ends). After the windup the actor
// is motion-driven (ActorRules), and the camera stays on `origin` (ActorAction::homeOf).
struct DashState
{
    engine::Vec2f origin{0.f, 0.f}; // the position the rush starts from; follows the user in the windup
    engine::Vec2f dir{0.f, 1.f};    // unit vector towards the aim
    std::optional<engine::Vec2f> aim; // world px: `dir` turns to it in the windup; none keeps `dir`
    float maxDistance = 0.f; // world px
    float speed = 0.f;       // world px/s, both legs
    float reach = engine::kUnbounded; // world px above the dasher's feet it hits up to (D85)
    float windup = 0.f;       // s left before the rush
    DashPhase phase = DashPhase::Out;
    float travelled = 0.f; // world px along dir on the out leg
    bool hit = false;      // one hit per dash
};

} // namespace pokemon_rpg
