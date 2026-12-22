#include "pokemon_rpg/ecs/animation/MovementAnimationSystem.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <variant>

#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/movement/VerticalMotion.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::EntityID;
using engine::Registry;
namespace Ballistics = engine::Ballistics;

namespace MovementAnimationSystem
{
namespace
{
// The clip of the gait, as the locomotion mode names it (D109).
const char *clipNameFor(MovementState state, const LocomotionClips &clips)
{
    switch (state)
    {
        case MovementState::Walking:   return clips.walk;
        case MovementState::Sprinting: return clips.run;
        case MovementState::Idle:
        default:                       return clips.idle;
    }
}

// The jump clip's progress in the air: the arc's, but never the last frame
// (the landing), which waits for touchdown. Driving at a frame's start shows
// that frame (AnimationSet::Clip::frameAt).
float airborneProgress(const AnimationSet::Clip &jump, const Airborne &airborne, const Ballistics::Arc &arc)
{
    const float progress = VerticalMotion::progress(airborne, arc);
    const int lastInTheAir = std::max(0, jump.frameCount() - 2);
    return jump.frameAt(progress) > lastInTheAir ? jump.startOf(lastInTheAir) : progress;
}

// Drives the jump clip if the entity is airborne, or Idle in its landing
// recovery, and its set has one. True if it did.
bool driveJump(Registry &registry, EntityID id, const MovementStateComponent &movement,
               AnimationComponent &animation, const engine::AnimationSystem &clips, const Ballistics::Arc &arc)
{
    const auto *elevation = registry.get<ElevationComponent>(id);
    if (!elevation)
        return false;
    const auto *airborne = std::get_if<Airborne>(&elevation->mode);
    const bool landing = elevation->grounded() && elevation->recovery > 0.f && movement.current == MovementState::Idle;
    if (!airborne && !landing)
        return false;
    const AnimationSet::Clip *jump = clips.clipOf(registry, id, kJumpClip);
    if (!jump)
        return false;
    animation.drive(kJumpClip, airborne ? airborneProgress(*jump, *airborne, arc) : 1.f);
    return true;
}
} // namespace

void update(Registry &registry, const engine::AnimationSystem &clips, const Ballistics::Arc &arc)
{
    registry.each<MovementStateComponent, AnimationComponent>(
        [&](EntityID id, const MovementStateComponent &movement, AnimationComponent &animation)
    {
        // A move plays its clip once (an attack clip doesn't loop): don't restart it when it has finished.
        const ActionComponent *action = registry.get<ActionComponent>(id);
        if (const UsingMove *move = ActorAction::usingMove(action))
        {
            if (animation.currentAnimation != move->clip)
                animation.play(move->clip);
            return;
        }
        // Hurt plays its clip once too, or stands if the set has none (D108).
        if (ActorAction::isHurt(action))
        {
            const char *clip = clips.clipOf(registry, id, kHurtClip) ? kHurtClip : "idle";
            if (animation.currentAnimation != clip)
                animation.play(clip);
            return;
        }
        if (driveJump(registry, id, movement, animation, clips, arc))
            return;
        // The mode's clip, or the on-foot one if the set has none (a flyer without "hover", D115).
        const LocomotionClips onFoot;
        const char *clip = clipNameFor(movement.current, LocomotionRules::profileOf(registry, id).clips);
        if (const char *fallback = clipNameFor(movement.current, onFoot);
            std::string_view(clip) != fallback && !clips.clipOf(registry, id, clip))
            clip = fallback;
        animation.play(clip);
    });
}
} // namespace MovementAnimationSystem

} // namespace pokemon_rpg
