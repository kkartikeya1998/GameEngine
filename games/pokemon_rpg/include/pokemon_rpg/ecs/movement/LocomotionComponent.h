#pragma once

#include <variant>

namespace pokemon_rpg
{
// On its feet: it walks on what a walker may cross, and jumps (VerticalMotion's arc).
struct OnFoot
{
};

using LocomotionMode = std::variant<OnFoot>;

// ---------------------------------------------------------------------------
// LocomotionComponent — how an actor traverses the world (docs/actor_state,
// D90, D109): a behavioural mode, not physics. Its profile
// (LocomotionRules::profileOf) says what it may cross, whether it may jump,
// how its z moves and which clips its gait plays. Runtime only: every mover
// gets one from "movement" or "wander" (addMotion, D94), on foot.
// ---------------------------------------------------------------------------
struct LocomotionComponent
{
    LocomotionMode mode; // OnFoot
};

} // namespace pokemon_rpg
