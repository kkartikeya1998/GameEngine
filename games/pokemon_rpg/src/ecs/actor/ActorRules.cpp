#include "pokemon_rpg/ecs/actor/ActorRules.h"

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/battle/DashComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

namespace ActorRules
{
    ActorConstraints constraintsOf(const Registry &registry, EntityID id)
    {
        ActorConstraints constraints;
        if (registry.has<DashComponent>(id))
        {
            constraints.motionDriven = true;
            constraints.actionStart = ActionRefusal::Busy;
            return constraints;
        }
        if (const auto *elevation = registry.get<ElevationComponent>(id); elevation && !elevation->grounded())
            constraints.actionStart = ActionRefusal::Airborne;
        return constraints;
    }
}

} // namespace pokemon_rpg
