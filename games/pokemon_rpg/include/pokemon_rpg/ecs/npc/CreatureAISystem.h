#pragma once

namespace engine { class Random; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
struct GameConfig;

/// @file
/// Wandering AI for creatures. A pure system: every random choice comes from
/// the injected Random, so the same seed gives the same wander path. A
/// combatant (CombatantComponent, in a battle) doesn't wander: its state is
/// kept as it was and resumes when the battle ends.

/// The wander state machine (WanderAIComponent): idle, then walk to a tile
/// near where it stands, or hop in place. It writes the creature's
/// ActorIntentComponent only (docs/11_actor_state, D95): MovementSystem
/// (AIMovement) moves it by that at its FreeMovementComponent's speed. The hop
/// is a real jump (a press of the intent, taken off with game.json's "jump"):
/// it stands still while MovementSystem carries it up and down, and ends when
/// it is grounded again.
namespace CreatureAISystem
{
    /// How far a new target may be from the creature's tile, in tiles on each axis.
    constexpr float WANDER_RADIUS_TILES = 2.f;
    /// A walk ends when the creature is closer than this to its target, in px.
    constexpr float ARRIVE_THRESHOLD = 2.f;
    /// A walk that hasn't arrived after this many seconds gives up (the target is unreachable).
    constexpr float MOVING_TIMEOUT = 2.f;
    /// The shortest idle time, in seconds.
    constexpr float IDLE_TIMER_MIN = 2.f;
    /// After a walk the idle time is IDLE_TIMER_MIN plus a random part below this.
    constexpr float IDLE_TIMER_MAX_ADD = 2.f;
    /// The idle time after a walk that gave up, in seconds.
    constexpr float IDLE_AFTER_TIMEOUT = 0.5f;
    /// When an idle time ends, the creature hops with a chance of 1 in this.
    /// It hops only when grounded and out of its landing recovery, with an
    /// ElevationComponent, and allowed to jump (ActorRules: not a flyer,
    /// D113); otherwise it idles again for IDLE_TIMER_MIN.
    constexpr int JUMP_CHANCE_DENOMINATOR = 5;
    /// When an idle time ends, a creature that may both walk and fly
    /// (LocomotionComponent::modes) asks for the other mode first, with a
    /// chance of 1 in this (D110): it lands or takes off, and idles again for
    /// IDLE_TIMER_MIN. Only such creatures roll it, so every other creature's
    /// random choices are unchanged.
    constexpr int MODE_CHANGE_CHANCE_DENOMINATOR = 4;

    /// Advances every creature with a WanderAIComponent by `dt` seconds: sets
    /// its intent's `move` (the unit direction to its target while it walks,
    /// else zero), for a hop its `jump` press and, to land or take off, its
    /// `locomotion` press. A target is a random tile
    /// within WANDER_RADIUS_TILES that its TileRestrictionComponent allows,
    /// if it has one (after 8 failed tries it stays put). A hop presses only
    /// when the take-off can happen at once, and keeps `move` at zero, so it
    /// lands where it took off and never crosses a low top. Entities that lack
    /// a Position or an ActorIntentComponent, and combatants, are left as they
    /// are. Reads and writes components only.
    void update(engine::Registry &registry, const GameConfig &config, engine::Random &random, float dt);

} // namespace CreatureAISystem

} // namespace pokemon_rpg
