#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"
#include "engine/events/SubscriptionSet.h"
#include "engine/math/Vec2.h"
#include "engine/utility/LifetimeToken.h"
#include "engine/utility/Result.h"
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
    SameEntity,     // player and opponent are one entity (an item's script targets its user)
    Dead,           // a side is not alive, or has no HP left
    NotACreature,   // a side has no CreatureComponent
    NoHealth,       // a side has no HealthComponent
    NotInBattle,    // useMove: no battle runs, or the user isn't in it
    CannotAct,      // useMove: the user has no ActionComponent (not a creature)
    Busy,           // useMove: the user is still using a move (ActionComponent: UsingMove)
    Hurt,           // useMove: the user is hurt (ActionComponent: Hurt, D105)
    OnCooldown,     // useMove: the user's cooldown hasn't run out
    Airborne,       // useMove: the user isn't on the ground (jumping or falling, D85)
    NoSuchMove,     // useMove: the slot holds no move
    NoMotion,       // useMove: the move's motion has no MoveRunner handler, or couldn't start
};

std::string_view describe(BattleError error);

// Who fights: 1 vs 1 (a list per side later, ARCHITECTURE §11).
struct BattleSetup
{
    engine::EntityID player;
    engine::EntityID opponent;
};

// ---------------------------------------------------------------------------
// BattleDirector — the only code that starts or ends a battle (domain, D50).
// A battle is a mode of the session, not a screen: while it runs, the player
// and the opponent carry a CombatantComponent and a HealthBarComponent (the
// opponent a BattleAIComponent too), and everything else plays on.
//
// start() checks both sides, adds those components, stops both and publishes
// BattleStarted. The opponent's BattleAIComponent gets the reach of its slot-0
// move (a dash's range, world px; 0 for none, D61); it walks at its own
// speed (FreeMovementComponent, D97). useMove() starts a combatant's move (its action,
// with the motion MoveRunner builds) and its cooldown; resolveHits(), right after the motion of each fixed step,
// is the only code that damages a combatant (D51): it applies each hit by the
// damage formula (DamageCalc), publishes CombatantDamaged, and when a side
// has no HP left CombatantFainted and the end. However an opponent lost its HP, its
// defeat is published as OpponentDefeated (D131). A target left with HP is hurt
// for GameConfig::battle.hurtTime s (ActorAction::hurt, D101, D106): the move
// it was using is interrupted (a dash put back at its origin) and gives its
// cooldown back (D107). update(), once per fixed step, counts the combatants'
// cooldowns and Hurt down, ends the battle (D54, D56 Q2) when
//   - the opponent has no HP left: Won (a wild opponent is destroyed);
//   - the player has none: Lost (the player's HP goes back to max);
//   - the player is farther than GameConfig::battle.fleeDistance tiles from
//     the opponent: Fled;
//   - a side stopped existing: Aborted;
// and, if it goes on, uses each side's ActorIntentComponent::attack (D59, D95:
// the player's copied from its press by PlayerIntent, the opponent's set by
// BattleAI). A press refused for a moment (busy, hurt, on cooldown, in the air) is
// kept in the side's ActionComponent and tried again each step for
// battle.attackBuffer s (D99); the end drops it.
// (HP is lowered by resolveHits, which ends the battle itself; update's HP
// checks catch HP changed by other code.)
// The end interrupts each side's move (ActorAction::interrupt, D104: a dash
// is put back at its origin and stopped in the step the battle ends), removes
// the combatant components (and stops the opponent), publishes BattleEnded and then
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

    // Starts a battle (a command, ARCHITECTURE §6). Fails without side effects.
    [[nodiscard]] engine::Result<void, BattleError> start(const BattleSetup &setup, DoneFn onDone);

    // `user` uses the move in `slot` (0–3, MovesetComponent) aimed at `aim`
    // (world px): checks, in order, that the user is a combatant of the
    // running battle, has an ActionComponent, isn't using a move, isn't hurt,
    // is off cooldown, is on the ground (its ElevationComponent, if it has one, is
    // grounded) and has a move in the slot (ActorRules gives busy, hurt and
    // the air), then builds the move's motion (MoveRunner::prepare), starts the
    // action with it (ActorAction::start) and sets the user's cooldown to the
    // move's. The motion system delivers any hit and finishes the action.
    // Fails without side effects.
    [[nodiscard]] engine::Result<void, BattleError> useMove(engine::EntityID user, std::size_t slot, engine::Vec2f aim);

    // One fixed step of the running battle: cooldowns and Hurt, then the end checks,
    // then each side's attack: a fresh press (its ActorIntentComponent's) or
    // the one kept from an earlier step, tried with useMove; a press refused
    // for a moment is kept for GameConfig::battle.attackBuffer s (D99, useIntent).
    void update(float dt);

    // Applies the step's hits in order, then empties `hits`. A hit is ignored
    // when no battle runs (or it ended with an earlier hit), when attacker or
    // target is dead, not a combatant or out of HP, when both are on the same
    // side, or when the move or a side's creature data is missing. Each applied
    // hit lowers the target's HP and publishes CombatantDamaged; a target left
    // with no HP publishes CombatantFainted and ends the battle (Won or Lost),
    // one left with HP is hurt. Every hit of the step is applied, also one by an
    // attacker an earlier hit hurt: they are simultaneous (D106).
    void resolveHits(std::vector<MoveHit> &hits);

    bool isRunning() const { return running_; }

private:
    // Applies one hit; false if it was ignored.
    bool apply(const MoveHit &hit);
    // Ends the running battle with `outcome`, then calls its onDone.
    void finish(BattleOutcome outcome);
    // `opponent` has no HP left and is released: publishes OpponentDefeated,
    // then destroys it if it is wild.
    void defeat(engine::EntityID player, engine::EntityID opponent);
    void abort(); // MapLoaded: ends the battle without onDone
    // Interrupts a side that is still alive, removes the battle's components
    // from it and drops its kept press.
    void release(engine::EntityID id);
    // Ends `id`'s move for `reason` (ActorAction::interrupt) and puts it where
    // the motion leaves it, stopped. Nothing if it uses no move. Moves only
    // the position: the session re-indexes the combatants after the step.
    void interrupt(engine::EntityID id, InterruptReason reason);
    // A hit that left `id` with HP: Hurt (interrupting its move, which gives
    // its cooldown back), put where the move leaves it and stopped.
    void hurt(engine::EntityID id);
    bool fled() const;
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
    BattleSetup setup_{};
    DoneFn onDone_;      // the running battle's, guarded (see the class comment)
    unsigned serial_ = 0; // incremented per start and per abort; stale callbacks compare it

    engine::LifetimeToken token_; // guards onDone_
    engine::SubscriptionSet subs_;
};

} // namespace pokemon_rpg
