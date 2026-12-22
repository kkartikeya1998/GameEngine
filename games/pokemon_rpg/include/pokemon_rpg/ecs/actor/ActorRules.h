#pragma once

#include <cstdint>

#include "engine/ecs/EntityID.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
struct BurstState;
struct ConeState;
struct DashState;
struct ProjectileState;
struct WaveState;

// Why an actor may not start an action (a move) now.
enum class ActionRefusal : std::uint8_t
{
    None,
    Busy,     // already using one (its ActionComponent is UsingMove)
    Hurt,     // stopped by a hit (ActionComponent: Hurt, D105)
    Airborne, // in a jump's or a fall's arc: no move starts there (D85); a hoverer may (D114)
};

// What an actor may try this step, from its state (docs/11_actor_state, D93).
// Permissions only: whether physics can do it now stays with the state's
// owner (VerticalMotion checks grounded and recovery for a take-off).
struct ActorConstraints
{
    // Its action moves it (a dash): MovementSystem leaves it alone, its jump
    // press is dropped and its z waits, and its brain doesn't steer it.
    bool motionDriven = false;
    // Its move and jump requests are ignored (it stands, or goes where a hit pushes
    // it, D240), but its z still falls and lands: a hurt actor (D105). Its brain doesn't steer it.
    bool moveLocked = false;
    ActionRefusal actionStart = ActionRefusal::None;
    // A jump press may take off (whether it can now is VerticalMotion's):
    // not while motion-driven or move-locked, nor in a mode whose profile
    // forbids it (flying, D113).
    bool jumpAllowed = true;

    bool canStartAction() const { return actionStart == ActionRefusal::None; }
};

// What a running motion takes from its actor. Each motion type says its own
// (locksOf), so a later motion doesn't inherit the dash's (D91).
struct MotionLocks
{
    bool motionDriven = false; // the motion moves it: see ActorConstraints::motionDriven
};

// ---------------------------------------------------------------------------
// ActorRules — the one place that says what an actor's state forbids. Pure:
// computed where it is used, never cached, as an action can start and a
// landing happen in the middle of a step (D93). The sources today are the
// action (ActionComponent), the elevation and the locomotion profile
// (jumpAllowed, D113); a new source (a stun, a script lock) is added here and
// its consumers don't change.
// ---------------------------------------------------------------------------
namespace ActorRules
{
    // An entity without the components a source needs gets nothing from that
    // source: no action is not busy, no elevation is on the ground. Using a
    // move is Busy, and motion-driven as its motion's locks say. Hurt is
    // move-locked and refused as Hurt. The action wins over Airborne. No
    // jump while motion-driven, move-locked or in a mode without one.
    ActorConstraints constraintsOf(const engine::Registry &registry, engine::EntityID id);

    // The dash moves its user on both legs: motion-driven. Not in the windup, when it walks.
    MotionLocks locksOf(const DashState &dash);
    // Casting a wave locks nothing: its user walks.
    MotionLocks locksOf(const WaveState &wave);
    // Nor does casting a projectile.
    MotionLocks locksOf(const ProjectileState &projectile);
    // Nor a burst.
    MotionLocks locksOf(const BurstState &burst);
    // Nor a cone: its user walks while it blows too.
    MotionLocks locksOf(const ConeState &cone);
}

} // namespace pokemon_rpg
