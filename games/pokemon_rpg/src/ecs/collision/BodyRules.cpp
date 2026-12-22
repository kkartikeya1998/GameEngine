#include "pokemon_rpg/ecs/collision/BodyRules.h"

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "pokemon_rpg/ecs/battle/BattleQuery.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::Registry;

bool BodyRules::isMover(const Registry &registry, EntityID id)
{
    return registry.has<ElevationComponent>(id);
}

bool BodyRules::passEachOther(const Registry &registry, EntityID a, EntityID b)
{
    const bool aFights = BattleQuery::inBattle(registry, a);
    if (aFights == BattleQuery::inBattle(registry, b))
        return false;
    return isMover(registry, aFights ? b : a);
}

bool BodyRules::canStandOn(const Registry &registry, EntityID id)
{
    const auto *collision = registry.get<CollisionComponent>(id);
    return collision && collision->solid && !isMover(registry, id);
}

} // namespace pokemon_rpg
