#pragma once

namespace engine { class Registry; }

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

void update(engine::Registry &registry);

}

} // namespace pokemon_rpg
