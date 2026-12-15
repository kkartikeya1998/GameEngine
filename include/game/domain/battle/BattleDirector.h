#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"
#include "engine/utility/Result.h"
#include "game/events/GameEvents.h"

class AssetDatabase;
class Random;
class Registry;
struct GameConfig;
struct MoveHit;

// Why BattleDirector::start refused.
enum class BattleError : std::uint8_t
{
    AlreadyRunning, // a battle runs already
    SameEntity,     // player and opponent are one entity (an item's script targets its user)
    Dead,           // a side is not alive, or has no HP left
    NotACreature,   // a side has no CreatureComponent
    NoHealth,       // a side has no HealthComponent
};

std::string_view describe(BattleError error);

// Who fights: 1 vs 1 (a list per side later, ARCHITECTURE §11).
struct BattleSetup
{
    EntityID player;
    EntityID opponent;
};

// ---------------------------------------------------------------------------
// BattleDirector — the only code that starts or ends a battle (domain, D50).
// A battle is a mode of the session, not a screen: while it runs, the player
// and the opponent carry a CombatantComponent and a HealthBarComponent (the
// opponent a BattleAIComponent too), and everything else plays on.
//
// start() checks both sides, adds those components, stops both and publishes
// BattleStarted. resolveHits(), right after the motion of each fixed step,
// is the only code that damages a combatant (D51): it applies each hit by the
// damage formula (DamageCalc), publishes CombatantDamaged, and when a side
// has no HP left CombatantFainted and the end. update(), once per fixed step,
// counts the combatants' cooldowns down and ends the battle (D54, D56 Q2) when
//   - the opponent has no HP left: Won (a wild opponent is destroyed);
//   - the player has none: Lost (the player's HP goes back to max);
//   - the player is farther than GameConfig::battle.fleeDistance tiles from
//     the opponent: Fled;
//   - a side stopped existing: Aborted.
// (HP is lowered by resolveHits, which ends the battle itself; update's HP
// checks catch HP changed by other code.)
// The end removes the combatant components, publishes BattleEnded and then
// calls onDone(outcome), once and last, so the callback may start the next
// battle. MapLoaded ends a battle as Aborted without calling onDone (the
// script that started it is aborted too).
//
// onDone is guarded like InteractionDirector's callbacks: it holds a weak
// liveness token and the battle's serial, so a call after the director is
// gone, or for a battle that was aborted, does nothing.
//
// Owned by GameSession. Registry is the session's World's (declared before
// the director); the AssetDatabase (moves, species, types), EventBus, Random
// (the damage roll) and GameConfig are PokemonGame's and outlive every
// session.
// ---------------------------------------------------------------------------
class BattleDirector
{
public:
    using DoneFn = std::function<void(BattleOutcome outcome)>;

    BattleDirector(Registry &registry, const AssetDatabase &assets, EventBus &events, Random &random,
                   const GameConfig &config);

    // The subscription and callbacks capture `this`.
    BattleDirector(const BattleDirector &) = delete;
    BattleDirector &operator=(const BattleDirector &) = delete;

    // Starts a battle (a command, ARCHITECTURE §6). Fails without side effects.
    [[nodiscard]] Result<void, BattleError> start(const BattleSetup &setup, DoneFn onDone);

    // One fixed step of the running battle: cooldowns, then the end checks.
    void update(float dt);

    // Applies the step's hits in order, then empties `hits`. A hit is ignored
    // when no battle runs (or it ended with an earlier hit), when attacker or
    // target is dead, not a combatant or out of HP, when both are on the same
    // side, or when the move or a side's creature data is missing. Each applied
    // hit lowers the target's HP and publishes CombatantDamaged; a target left
    // with no HP publishes CombatantFainted and ends the battle (Won or Lost).
    void resolveHits(std::vector<MoveHit> &hits);

    bool isRunning() const { return running_; }

private:
    // Applies one hit; false if it was ignored.
    bool apply(const MoveHit &hit);
    // Ends the running battle with `outcome`, then calls its onDone.
    void finish(BattleOutcome outcome);
    void abort(); // MapLoaded: ends the battle without onDone
    // Removes the battle's components from a side that is still alive.
    void release(EntityID id);
    bool fled() const;

    Registry &registry_;
    const AssetDatabase &assets_;
    EventBus &events_;
    Random &random_;
    const GameConfig &config_;

    bool running_ = false;
    BattleSetup setup_{};
    DoneFn onDone_;      // the running battle's, guarded (see the class comment)
    unsigned serial_ = 0; // incremented per start and per abort; stale callbacks compare it

    std::shared_ptr<int> alive_ = std::make_shared<int>(0); // callbacks hold a weak_ptr to it
    std::vector<Subscription> subs_; // last: released first, before the members they reach
};
