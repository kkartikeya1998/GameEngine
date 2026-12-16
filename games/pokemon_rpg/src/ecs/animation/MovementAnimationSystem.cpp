#include "pokemon_rpg/ecs/animation/MovementAnimationSystem.h"

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/battle/DashComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/logging/Logger.h"

namespace pokemon_rpg
{
namespace MovementAnimationSystem
{
namespace
{
std::string clipNameFor(MovementState state)
{
    switch (state)
    {
        case MovementState::Walking:   return "walk";
        case MovementState::Sprinting: return "run";
        case MovementState::Idle:
        default:                       return "idle";
    }
}
} // namespace

void update(engine::Registry &registry)
{
    registry.each<MovementStateComponent, engine::AnimationComponent>(
        [&registry](engine::EntityID id, const MovementStateComponent &movement, engine::AnimationComponent &animation)
    {
        // A dash plays its clip once (an attack clip doesn't loop): don't restart it when it has finished.
        if (const auto *dash = registry.get<DashComponent>(id))
        {
            if (animation.currentAnimation != dash->clip)
                animation.play(dash->clip);
            return;
        }
        animation.play(clipNameFor(movement.current));
    });
}
} // namespace MovementAnimationSystem

} // namespace pokemon_rpg
