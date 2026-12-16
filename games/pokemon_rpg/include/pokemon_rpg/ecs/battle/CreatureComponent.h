#pragma once
#include "engine/assets/AssetHandle.h"
#include "pokemon_rpg/content/metadata/Species.h"

namespace pokemon_rpg
{
// A creature of a species at a level: the player's and every wild one. Added
// by the "creature" component, with the level rolled in its range at spawn.
// What a battle needs beyond this is in StatsComponent.
struct CreatureComponent
{
    engine::AssetHandle<Species> species;
    int level = 1;
};

} // namespace pokemon_rpg
