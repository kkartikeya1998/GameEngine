#pragma once

#include "pokemon_rpg/ecs/movement/VerticalMotion.h"

namespace engine { class AnimationSystem; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
/// @file
/// MovementAnimationSystem: the ONLY place where "movement state" maps to
/// "which clip plays" (an entity using a move plays its UsingMove::clip, a jump
/// drives "jump"). AnimationSystem stays generic; this is the thin policy layer
/// in front of it. Must run before AnimationSystem::update() each frame, so
/// that a state change this frame is shown in the same frame's advance.

/// Picks the clip of every entity with a movement state and an animation.
namespace MovementAnimationSystem {

/// The clip a jump drives (docs/10_height, D81).
inline constexpr const char *kJumpClip = "jump";
/// The clip a hurt actor plays (actor_state M05b, D108).
inline constexpr const char *kHurtClip = "hurt";

/// For every entity with a MovementStateComponent and an AnimationComponent:
/// - using a move (ActionComponent): plays its UsingMove::clip, which is not
///   restarted once it has finished (an attack clip doesn't loop);
/// - hurt (ActionComponent): plays "hurt" the same way, also in the air, or
///   "idle" if its set has none;
/// - airborne (ElevationComponent), if its set has "jump" (`clips`, the
///   session's AnimationSystem): drives it at VerticalMotion::progress with
///   the jump's `arc`, held before its last frame until touchdown (a fall
///   from a top starts at the apex's frame);
/// - grounded in its landing recovery and Idle, with "jump": its last frame
///   (the landing crouch);
/// - otherwise plays its locomotion profile's clip for the gait (on foot
///   "walk", "run" or "idle" for Walking, Sprinting, anything else, D109;
///   flying "hover" for all three, D115), or the on-foot clip if its set has
///   none.
///   A set without "jump" keeps them in the air too, and nothing is logged.
/// Reads and writes components only.
void update(engine::Registry &registry, const engine::AnimationSystem &clips, const VerticalMotion::Arc &arc);

}

} // namespace pokemon_rpg
