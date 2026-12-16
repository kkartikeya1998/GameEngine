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
/// near where it stands, or jump in place.
namespace CreatureAISystem
{
    /// How far a new target may be from the creature's tile, in tiles on each axis.
    constexpr float WANDER_RADIUS_TILES = 2.f;
    /// A walk ends when the creature is closer than this to its target, in px.
    constexpr float ARRIVE_THRESHOLD = 2.f;
    /// A walk that hasn't arrived after this many seconds gives up (the target is unreachable).
    constexpr float MOVING_TIMEOUT = 2.f;
    /// How long a jump lasts, in seconds.
    constexpr float JUMP_DURATION = 0.6f;
    /// The shortest idle time, in seconds.
    constexpr float IDLE_TIMER_MIN = 2.f;
    /// After a walk the idle time is IDLE_TIMER_MIN plus a random part below this.
    constexpr float IDLE_TIMER_MAX_ADD = 2.f;
    /// The idle time after a walk that gave up, in seconds.
    constexpr float IDLE_AFTER_TIMEOUT = 0.5f;
    /// When an idle time ends, the creature jumps with a chance of 1 in this.
    constexpr int JUMP_CHANCE_DENOMINATOR = 5;

    /// Advances every creature with a WanderAIComponent by `dt` seconds: sets
    /// its velocity and MovementStateComponent (DirectionSystem turns the
    /// velocity into facing later in the step). A target is a random tile
    /// within WANDER_RADIUS_TILES that its TileRestrictionComponent allows,
    /// if it has one (after 8 failed tries it stays put). Entities that lack
    /// Position, Velocity, Direction or MovementState, and combatants, are
    /// left as they are. Reads and writes components only.
    void update(engine::Registry &registry, const GameConfig &config, engine::Random &random, float dt);

} // namespace CreatureAISystem

} // namespace pokemon_rpg
