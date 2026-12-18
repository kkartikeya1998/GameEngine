#pragma once

namespace engine { class Random; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
struct GameConfig;

/// @file
/// Wandering AI for creatures. A pure system: every random choice comes from
/// the injected Random, so the same seed gives the same wander path. A
/// creature in a battle (CombatantComponent or ReserveComponent) doesn't wander: its state is
/// kept as it was and resumes when the battle ends.

/// The wander state machine (WanderAIComponent): idle, then walk to a tile
/// near where it stands, or hop in place. It writes the creature's
/// ActorIntentComponent only (docs/11_actor_state, D95): MovementSystem
/// (AIMovement) moves it by that at its FreeMovementComponent's speed. The hop
/// is a real jump (a press of the intent, taken off with game.json's "jump"):
/// it stands still while MovementSystem carries it up and down, and ends when
/// it is grounded again.
///
/// A creature of a swarm (SwarmMemberComponent, docs/12_swarm) does the same,
/// but walks to places of its swarm: a member to a point around the swarm's
/// focus (SwarmSystem), the leader to a tile of the territory. One that is too
/// far from there is called: it sets off without finishing its idle time. A
/// swarm walks or flies together (D124): only the leader rolls to land or take
/// off, and the members that can follow it.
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
    /// random choices are unchanged. Of a swarm only the leader does.
    constexpr int MODE_CHANGE_CHANCE_DENOMINATOR = 4;
    /// How often a target is drawn again when the one drawn doesn't do.
    constexpr int TARGET_TRIES = 8;
    /// How far beyond the swarm's `spread` a member's place may be before it is
    /// called, and beyond the territory a leader's, in tiles (D122).
    constexpr float SWARM_SLACK_TILES = 0.25f;
    /// A called creature sets off within this many seconds, at a random time,
    /// so a swarm doesn't start in one step. One that is to land or take off
    /// with its swarm does so within it too.
    constexpr float SWARM_CALL_DELAY = 0.4f;
    /// A swarm walk gives up after this many times the time it needs, plus
    /// SWARM_WALK_EXTRA seconds (D123): it may take longer than MOVING_TIMEOUT.
    constexpr float SWARM_WALK_FACTOR = 1.5f;
    constexpr float SWARM_WALK_EXTRA = 0.5f;

    /// Advances every creature with a WanderAIComponent by `dt` seconds: sets
    /// its intent's `move` (the unit direction to its target while it walks,
    /// else zero), for a hop its `jump` press and, to land or take off, its
    /// `locomotion` press. A target is a random tile
    /// within WANDER_RADIUS_TILES that its TileRestrictionComponent allows,
    /// if it has one (after 8 failed tries it stays put). A hop presses only
    /// when the take-off can happen at once, and keeps `move` at zero, so it
    /// lands where it took off and never crosses a low top.
    ///
    /// In a swarm a member's target is a random point within `spread` of the
    /// focus and in the territory, at least `spacing` from the places of the
    /// others if one of TARGET_TRIES is, else the one with the most room. The
    /// leader's is a random tile as above, but in the territory, or the
    /// territory's nearest point when none near it is. A called creature rolls
    /// for no hop and no landing; one called while it walks turns at once.
    ///
    /// A member that may travel by its swarm's `mode` and doesn't asks for it
    /// instead of rolling. It takes off from where it is, also as it sets off
    /// or walks. It lands only once it is near the focus and stands still, then
    /// idles for IDLE_TIMER_MIN; refused (over water), it asks again. A
    /// creature without a swarm draws nothing for any of this.
    ///
    /// Entities that lack
    /// a Position or an ActorIntentComponent, and combatants, are left as they
    /// are. Reads and writes components only.
    void update(engine::Registry &registry, const GameConfig &config, engine::Random &random, float dt);

} // namespace CreatureAISystem

} // namespace pokemon_rpg
