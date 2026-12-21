#pragma once

#include <cstdint>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"

namespace pokemon_rpg
{
struct Species; // content/metadata/Species.h; a handle only needs the name

/// @file
/// Events of the player's team (PartyService). Facts, delivered as those of
/// ProgressionEvents.h are.

enum class PartyChange : std::uint8_t
{
    Joined,   // one more waits in the team
    Leads,    // one that waited is the player's Pokemon now, and the one before waits
    Released, // one that waited is gone
    Moved,    // one that waits has another place among them
};

/// PartyService: the team of `player` changed. `species` is who joined, leads
/// now, was released or moved.
struct PartyChanged
{
    engine::EntityID player;
    PartyChange change = PartyChange::Joined;
    engine::AssetHandle<Species> species;
};

} // namespace pokemon_rpg
