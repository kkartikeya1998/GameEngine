#pragma once

namespace engine { class Registry; }

namespace pokemon_rpg
{
/// @file
/// MovementAnimationSystem: the ONLY place where "movement state" maps to
/// "which clip plays" (a dashing entity plays its DashComponent::clip).
/// AnimationPlayerSystem/AnimationSystem stays generic; this is the thin
/// policy layer in front of it. Must run before AnimationSystem::update()
/// each frame, so that a state change this frame is shown in the same frame's advance.

/// Picks the clip of every entity with a movement state and an animation.
namespace MovementAnimationSystem {

/// Plays "walk", "run" or "idle" (Walking, Sprinting, anything else) on
/// every entity with a MovementStateComponent and an AnimationComponent; an
/// entity with a DashComponent plays its clip instead, which is not
/// restarted once it has finished (an attack clip doesn't loop). Reads and
/// writes components only.
void update(engine::Registry &registry);

}

} // namespace pokemon_rpg
