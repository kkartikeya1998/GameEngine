#pragma once
#include <vector>

#include "pokemon_rpg/ecs/battle/CreatureRecord.h"

namespace pokemon_rpg
{
// Those of the player's team who wait (wild_pokemon WP07, D216), in their order.
// The one that leads is the player's entity itself, so it isn't in here. Changed
// only by PartyService, which adds the component with the first one;
// PlayerCarryOver takes it from map to map. A content file never names it.
struct PartyComponent
{
    std::vector<CreatureRecord> others;
};

} // namespace pokemon_rpg
