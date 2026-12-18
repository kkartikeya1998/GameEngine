#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"
#include "engine/events/SubscriptionSet.h"
#include "engine/math/Vec2.h"
#include "engine/utility/LifetimeToken.h"
#include "engine/utility/Result.h"
#include "pokemon_rpg/domain/battle/BattleArea.h"
#include "pokemon_rpg/domain/battle/MoveRunner.h"
#include "pokemon_rpg/events/BattleEvents.h"

namespace engine { class AssetDatabase; }
namespace engine { class Random; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class HealthService;
struct GameConfig;
struct MoveHit;

// Why BattleDirector::start or useMove refused.
enum class BattleError : std::uint8_t
{
    AlreadyRunning, // a battle runs already
    NoOpponent,     // the setup names no opponent
    SameEntity,     // one entity is named twice (an item's script targets its user)
    Dead,           // the player or an opponent is not alive, or has no HP left
    NotACreature,   // one of them has no CreatureComponent
    NoHealth,       // one of them has no HealthComponent
    NotInBattle,    // useMove: no battle runs, or the user isn't fighting in it (a bystander, a reserve)
    CannotAct,      // useMove: the user has no ActionComponent (not a creature)
    Busy,           // useMove: the user is still using a move (ActionComponent: UsingMove)
    Hurt,           // useMove: the user is hurt (ActionComponent: Hurt, D105)
    OnCooldown,     // useMove: the user's cooldown hasn't run out
    Airborne,       // useMove: the user isn't on the ground (jumping or falling, D85)
    NoSuchMove,     // useMove: the slot holds no move
    NoMotion,       // useMove: the move's motion has no MoveRunner handler, or couldn't start
};

std::string_view describe(BattleError error);

// Who fights: the player against one or more opponents (D136).
struct BattleSetup
{
    engine::EntityID player;
    std::vector<engine::EntityID> opponents; // in the order they join, the starter first
    std::size_t atOnce = 1;                  // how many of them fight at a time (0 counts as 1)
    // Where it takes place (D141): given, it stays there, a circle or a rectangle
    // (a trainer's field); without one it is the circle that goes with the player.
    std::optional<BattleArea> area = std::nullopt;
};

// An opponent of the running battle (BattleDirector::opponents).
struct Opponent
{
    engine::EntityID id;
    bool fighting = false; // false: in reserve, it joins when there is room
};

// ---------------------------------------------------------------------------
// BattleDirector — the only code that starts or ends a battle (domain, D50).
// A battle is a mode of the session, not a screen: while it runs, the player
// and each fighting opponent carry a CombatantComponent and a HealthBarComponent,
// every opponent a BattleAIComponent, and everything else plays on.
//
// The roster (opponents()) holds every opponent in the order they join (D136).
// The first BattleSetup::atOnce of them fight; the others are in reserve: they
// carry a ReserveComponent, can't be hit and can't use a move (D137); their AI
// circles the player. Who attacks next is BattleAISystem's (D129). When an
// opponent leaves, the next reserve joins in the same step, so nobody waits
// while there is room. The order never changes during a battle.
//
// start() checks everyone, adds those components, stops those who fight and publishes
// BattleStarted. An opponent's BattleAIComponent gets the reach of its slot-0
// move (a dash's range, world px; 0 for none, D61); it walks at its own
// speed (FreeMovementComponent, D97). useMove() starts a combatant's move (its action,
// with the motion MoveRunner builds) and its cooldown; resolveHits(), right after the motion of each fixed step,
// is the only code that damages a combatant (D51): it applies each hit by the
// damage formula (DamageCalc), publishes CombatantDamaged, and when a side
// has no HP left CombatantFainted. However an opponent lost its HP, it leaves
// the roster, its defeat is published as OpponentDefeated (D131) and a wild one
// is destroyed. A target left with HP is hurt
// for GameConfig::battle.hurtTime s (ActorAction::hurt, D101, D106): the move
// it was using is interrupted (a dash put back at its origin) and gives its
// cooldown back (D107). update(), once per fixed step, counts the combatants'
// cooldowns and Hurt down, ends the battle (D54, D56 Q2, D130) when
//   - no opponent is left, and the last one had no HP: Won;
//   - the player has none, and an opponent is left: Lost (the player's HP
//     goes back to max, the opponents keep their damage);
//   - the player is farther than GameConfig::battle.fleeDistance tiles from
//     every fighting opponent (reserves don't count): Fled;
//   - the player stopped existing, or the last opponent did: Aborted (another
//     opponent destroyed by other code just leaves the roster, undefeated);
// and, if it goes on, uses each combatant's ActorIntentComponent::attack, the
// player's first (D59, D95: the player's copied from its press by PlayerIntent,
// an opponent's set by BattleAI). A press refused for a moment (busy, hurt, on
// cooldown, in the air) is kept in the combatant's ActionComponent and tried
// again each step for battle.attackBuffer s (D99); leaving the battle drops it.
// (HP is lowered by resolveHits, which ends the battle itself; update's HP
// checks catch HP changed by other code.)
// Leaving the battle, beaten or at its end, interrupts a combatant's move
// (ActorAction::interrupt, D104: a dash is put back at its origin and stopped
// in that step), removes the battle's components and stops an opponent. The
// end releases everyone, the reserves too, publishes BattleEnded and then
// calls onDone(outcome), once and last, so the callback may start the next
// battle. MapLoaded ends a battle as Aborted without calling onDone (the
// script that started it is aborted too).
//
// onDone is guarded like InteractionDirector's callbacks: it holds a weak
// liveness token and the battle's serial, so a call after the director is
// gone, or for a battle that was aborted, does nothing.
//
// Owned by GameSession. Registry is the session's World's and HealthService
// (every HP change, D66) the session's, both declared before the director;
// the AssetDatabase (moves, species, types), EventBus, Random (the damage
// roll) and GameConfig are PokemonGame's and outlive every session.
// ---------------------------------------------------------------------------
class BattleDirector
{
public:
    using DoneFn = std::function<void(BattleOutcome outcome)>;

    // `runner` starts the moves' motions (the built-in dash by default).
    BattleDirector(engine::Registry &registry, HealthService &health, const engine::AssetDatabase &assets, engine::EventBus &events, engine::Random &random,
                   const GameConfig &config, MoveRunner runner = MoveRunner::withBuiltinMotions());

    // The subscription and callbacks capture `this`.
    BattleDirector(const BattleDirector &) = delete;
    BattleDirector &operator=(const BattleDirector &) = delete;

    // The battle a script's `battle` step between `player` and `target` means: with
    // `target`'s swarm if that fights together (SwarmQuery::partyOf, D132), in
    // joining order by the distance to the player (D127), else with `target`
    // alone. Checks nothing: start does.
    BattleSetup setupAgainst(engine::EntityID player, engine::EntityID target) const;

    // Starts a battle (a command, ARCHITECTURE §6). Fails without side effects.
    [[nodiscard]] engine::Result<void, BattleError> start(const BattleSetup &setup, DoneFn onDone);

    // `user` uses the move in `slot` (0–3, MovesetComponent) aimed at `aim`
    // (world px): checks, in order, that the user is a combatant of the
    // running battle (not a reserve), has an ActionComponent, isn't using a move, isn't hurt,
    // is off cooldown, is on the ground (its ElevationComponent, if it has one, is
    // grounded) and has a move in the slot (ActorRules gives busy, hurt and
    // the air), then builds the move's motion (MoveRunner::prepare), starts the
    // action with it (ActorAction::start) and sets the user's cooldown to the
    // move's. The motion system delivers any hit and finishes the action.
    // Fails without side effects.
    [[nodiscard]] engine::Result<void, BattleError> useMove(engine::EntityID user, std::size_t slot, engine::Vec2f aim);

    // One fixed step of the running battle: cooldowns and Hurt, then the defeats and
    // the end checks, then each combatant's attack, the player first: a fresh
    // press (its ActorIntentComponent's) or the one kept from an earlier step, tried with useMove; a press refused
    // for a moment is kept for GameConfig::battle.attackBuffer s (D99, useIntent).
    void update(float dt);

    // Applies the step's hits in order, then empties `hits`. A hit is ignored
    // when no battle runs (or it ended with an earlier hit, even if onDone
    // started the next one), when attacker or target is dead, not a combatant (a
    // reserve, an opponent beaten by an earlier hit) or out of HP, when both are
    // on the same side, or when the move or a side's creature data is missing. Each applied
    // hit lowers the target's HP and publishes CombatantDamaged; a target left
    // with no HP publishes CombatantFainted: the player ends the battle (Lost), an
    // opponent is defeated, the last one ends it (Won). One left with HP is hurt.
    // Every hit of the step is applied, also one by an attacker an earlier hit
    // hurt: they are simultaneous (D106).
    void resolveHits(std::vector<MoveHit> &hits);

    bool isRunning() const { return running_; }

    // The running battle's opponents in the order they join, without those that
    // left; empty without a battle. Valid until the next start, update,
    // resolveHits or MapLoaded.
    std::span<const Opponent> opponents() const { return roster_; }

    // Where the running battle takes place: BattleSetup::area if it was given,
    // which never moves (D141), else (D139) the circle around the player
    // that reaches GameConfig::battle.areaMargin beyond the reserves' circle, so
    // everyone who is at the player's side is in it. It goes with the player,
    // but not with its dash (as the camera, D60). The same size against one
    // opponent. None without a battle. Nothing in the battle's rules uses it:
    // who leaves it hasn't fled (fleeDistance says that).
    std::optional<BattleArea> area() const;

private:
    // Applies one hit; false if it was ignored.
    bool apply(const MoveHit &hit);
    // Brings the roster up to date: drops the opponents that stopped existing,
    // defeats those without HP (reserves too), ends the battle if it is Aborted,
    // Won or Lost, else lets reserves join. False if the battle ended (onDone may
    // have started the next one by then).
    bool settle();
    // Lets the next reserves join while fewer than atOnce_ fight.
    void fillUp();
    // `id` fights from now on: it leaves the reserve, gets the combatant
    // components, is stopped, and its AI starts afresh.
    void join(engine::EntityID id);
    // Ends the running battle with `outcome`, then calls its onDone.
    void finish(BattleOutcome outcome);
    // Forgets the running battle, then releases the player and the whole
    // roster. Returns the player.
    engine::EntityID disband();
    // `opponent` has no HP left: takes it off the roster, releases it, publishes
    // OpponentDefeated, then destroys it if it is wild.
    void defeat(engine::EntityID opponent);
    void abort(); // MapLoaded: ends the battle without onDone
    // Interrupts `id`, removes the battle's components from it and drops its
    // kept press. Nothing if it is dead.
    void release(engine::EntityID id);
    // Ends `id`'s move for `reason` (ActorAction::interrupt) and puts it where
    // the motion leaves it, stopped. Nothing if it uses no move. Moves only
    // the position: the session re-indexes the combatants after the step.
    void interrupt(engine::EntityID id, InterruptReason reason);
    // A hit that left `id` with HP: Hurt (interrupting its move, which gives
    // its cooldown back), put where the move leaves it and stopped.
    void hurt(engine::EntityID id);
    // Whether every fighting opponent is beyond the flee distance.
    bool fled() const;
    bool isFighting(engine::EntityID id) const; // the player, or an opponent not in reserve
    // `id`'s attack this step (D99): a fresh press (its ActorIntentComponent's,
    // cleared) replaces the kept one, then the kept one is tried with useMove.
    // It fires: dropped. Busy, Hurt, OnCooldown or Airborne: kept, `dt` less left,
    // dropped when none is. Any other refusal: dropped.
    void useIntent(engine::EntityID id, float dt);

    engine::Registry &registry_;
    HealthService &health_;
    const engine::AssetDatabase &assets_;
    engine::EventBus &events_;
    engine::Random &random_;
    const GameConfig &config_;
    MoveRunner runner_;

    bool running_ = false;
    engine::EntityID player_{};
    std::vector<Opponent> roster_; // the running battle's, in joining order
    std::size_t atOnce_ = 1;
    std::optional<BattleArea> fixedArea_; // the running battle's BattleSetup::area
    DoneFn onDone_;      // the running battle's, guarded (see the class comment)
    unsigned serial_ = 0; // incremented per start and per abort; stale callbacks compare it

    engine::LifetimeToken token_; // guards onDone_
    engine::SubscriptionSet subs_;
};

} // namespace pokemon_rpg
