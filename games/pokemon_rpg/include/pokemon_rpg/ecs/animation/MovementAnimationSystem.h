#pragma once
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/battle/DashComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/logging/Logger.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// MovementAnimationSystem — the ONLY place "movement state" maps to
// "which clip plays" (a dashing entity plays its DashComponent::clip). AnimationPlayerSystem/AnimationSystem stays
// generic; this is the thin policy layer in front of it.
// Must run before AnimationSystem::update() each frame so a state
// change this frame is reflected in the same frame's advance.
// ---------------------------------------------------------------------------
namespace MovementAnimationSystem {

inline std::string clipNameFor(MovementState state)
{
    switch (state)
    {
        case MovementState::Walking:   return "walk";
        case MovementState::Sprinting: return "run";
        case MovementState::Idle:
        default:                       return "idle";
    }
}

inline void update(engine::Registry &registry)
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

}

} // namespace pokemon_rpg
