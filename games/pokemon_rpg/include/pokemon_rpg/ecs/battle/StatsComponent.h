#pragma once
#include <array>
#include "engine/assets/AssetHandle.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"

namespace pokemon_rpg
{
// A creature's battle stats, computed once at spawn from its species and level
// (CreatureStats::at). Max HP is in HealthComponent, not here. types[1] is
// invalid for a species with one type.
struct StatsComponent
{
    int attack = 0;
    int defense = 0;
    int spAttack = 0;
    int spDefense = 0;
    int speed = 0;
    std::array<engine::AssetHandle<TypeInfo>, 2> types{};
};

} // namespace pokemon_rpg
