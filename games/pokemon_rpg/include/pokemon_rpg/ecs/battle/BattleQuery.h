#pragma once
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"

namespace pokemon_rpg
{
// Questions about the running battle that any system may ask the registry. Pure.
namespace BattleQuery
{
    // Whether `id` is in the running battle: it fights, or waits in reserve. The
    // battle AI moves it then (or the player), not the wander AI.
    inline bool inBattle(const engine::Registry &registry, engine::EntityID id)
    {
        return registry.has<CombatantComponent>(id) || registry.has<ReserveComponent>(id);
    }
}

} // namespace pokemon_rpg
