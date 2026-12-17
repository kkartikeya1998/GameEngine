#pragma once

#include <cstdint>

#include "engine/ecs/EntityID.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
// Why an actor may not start an action (a move) now.
enum class ActionRefusal : std::uint8_t
{
    None,
    Busy,     // already doing one (mid-dash)
    Airborne, // not on its floor: no move starts in the air (D85)
};

// What an actor may try this step, from its state (docs/actor_state, D93).
// Permissions only: whether physics can do it now stays with the state's
// owner (VerticalMotion checks grounded and recovery for a take-off).
struct ActorConstraints
{
    // Its action moves it (a dash): MovementSystem leaves it alone, its jump
    // press is dropped and its z waits, and its brain doesn't steer it.
    bool motionDriven = false;
    ActionRefusal actionStart = ActionRefusal::None;

    bool canStartAction() const { return actionStart == ActionRefusal::None; }
};

// ---------------------------------------------------------------------------
// ActorRules — the one place that says what an actor's state forbids. Pure:
// computed where it is used, never cached, as an action can start and a
// landing happen in the middle of a step (D93). The sources today are the
// running dash and the elevation; a new source (locomotion, a stun, a script
// lock) is added here and its consumers don't change.
// ---------------------------------------------------------------------------
namespace ActorRules
{
    // An entity without the components a source needs gets nothing from that
    // source: no dash is not busy, no elevation is on the ground. Busy wins
    // over Airborne.
    ActorConstraints constraintsOf(const engine::Registry &registry, engine::EntityID id);
}

} // namespace pokemon_rpg
