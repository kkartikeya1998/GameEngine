#pragma once

#include <cstdint>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
struct Species;

/// @file
/// Events of throwing balls (CaptureService). Facts, delivered as those of
/// InventoryEvents.h are.

enum class ThrowRefusal : std::uint8_t
{
    NoBall,   // the inventory has none
    TeamFull, // nobody could join (D215)
};

/// CaptureService::throwBall: `thrower` asked for a throw, and there was none, for a
/// reason the player should be told.
struct ThrowRefused
{
    engine::EntityID thrower;
    ThrowRefusal reason = ThrowRefusal::NoBall;
};

/// CaptureService::tryCatch: `caught`, a wild Pokemon, is in the team of `catcher` now and
/// out of the world, so its entity is gone when this is delivered. After the PartyChanged.
/// One caught in a battle is no OpponentDefeated: no exp and no drops.
struct PokemonCaught
{
    engine::EntityID catcher;
    engine::EntityID caught;
    engine::AssetHandle<Species> species;
    engine::Vec2f position; ///< where it stood
    float head = 0.f;       ///< how far above `position` its head was drawn
};

} // namespace pokemon_rpg
