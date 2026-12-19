#include "pokemon_rpg/ecs/actor/ActorRules.h"

#include <variant>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

namespace ActorRules
{
    MotionLocks locksOf(const DashState &dash) { return MotionLocks{.motionDriven = dash.phase != DashPhase::Windup}; }

    MotionLocks locksOf(const WaveState &) { return MotionLocks{}; }
    MotionLocks locksOf(const ProjectileState &) { return MotionLocks{}; }
    MotionLocks locksOf(const BurstState &) { return MotionLocks{}; }
    MotionLocks locksOf(const ConeState &) { return MotionLocks{}; }

    ActorConstraints constraintsOf(const Registry &registry, EntityID id)
    {
        ActorConstraints constraints;
        constraints.jumpAllowed = LocomotionRules::profileOf(registry, id).jumpAllowed;
        if (const UsingMove *move = ActorAction::usingMove(registry.get<ActionComponent>(id)))
        {
            // A motion type without a locksOf overload doesn't compile.
            constraints.motionDriven =
                std::visit([](const auto &motion) { return locksOf(motion); }, move->motion).motionDriven;
            constraints.actionStart = ActionRefusal::Busy;
            constraints.jumpAllowed = false;
            return constraints;
        }
        if (ActorAction::isHurt(registry.get<ActionComponent>(id)))
        {
            constraints.moveLocked = true;
            constraints.actionStart = ActionRefusal::Hurt;
            constraints.jumpAllowed = false;
            return constraints;
        }
        // In an arc only: a hoverer may start a move (D114).
        if (const auto *elevation = registry.get<ElevationComponent>(id); elevation && elevation->airborne())
            constraints.actionStart = ActionRefusal::Airborne;
        return constraints;
    }
}

} // namespace pokemon_rpg
