#pragma once
#include <cstdint>
#include <string>

#include "engine/assets/AssetHandle.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"

namespace pokemon_rpg
{
// Which leg of a dash an entity is on.
enum class DashPhase : std::uint8_t
{
    Out,  // rushing along `dir`, until it touches an opponent, a wall or the range
    Back, // returning to `origin`
};

// An entity mid-dash (Tackle, D52). Runtime only: added by MoveRunner's dash
// handler, advanced by MoveMotionSystem, removed when the entity is back at
// `origin` (or snapped there when the battle ends). While it is there,
// MovementSystem leaves the entity alone.
struct DashComponent
{
    engine::Vec2f origin{0.f, 0.f}; // the position the dash started from
    engine::Vec2f dir{0.f, 1.f};    // unit vector towards the aim
    float maxDistance = 0.f; // world px
    float speed = 0.f;       // world px/s, both legs
    DashPhase phase = DashPhase::Out;
    float travelled = 0.f; // world px along dir on the out leg
    engine::AssetHandle<MoveMetadata> move;
    bool hit = false;          // one hit per dash
    std::string clip = "walk"; // the clip played meanwhile ("attack" if the set has one)
};

} // namespace pokemon_rpg
