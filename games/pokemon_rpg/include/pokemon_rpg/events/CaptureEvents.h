#pragma once

#include <cstdint>

#include "engine/ecs/EntityID.h"

namespace pokemon_rpg
{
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

} // namespace pokemon_rpg
