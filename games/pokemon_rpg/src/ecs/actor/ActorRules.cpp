#include "pokemon_rpg/ecs/actor/ActorRules.h"

#include <variant>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

namespace ActorRules
{
    MotionLocks locksOf(const DashState &) { return MotionLocks{.motionDriven = true}; }

    ActorConstraints constraintsOf(const Registry &registry, EntityID id)
    {
        ActorConstraints constraints;
        if (const UsingMove *move = ActorAction::usingMove(registry.get<ActionComponent>(id)))
        {
            // A motion type without a locksOf overload doesn't compile.
            constraints.motionDriven =
                std::visit([](const auto &motion) { return locksOf(motion); }, move->motion).motionDriven;
            constraints.actionStart = ActionRefusal::Busy;
            return constraints;
        }
        if (ActorAction::isHurt(registry.get<ActionComponent>(id)))
        {
            constraints.moveLocked = true;
            constraints.actionStart = ActionRefusal::Hurt;
            return constraints;
        }
        if (const auto *elevation = registry.get<ElevationComponent>(id); elevation && !elevation->grounded())
            constraints.actionStart = ActionRefusal::Airborne;
        return constraints;
    }
}

} // namespace pokemon_rpg
