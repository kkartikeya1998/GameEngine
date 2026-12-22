#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"
#include "engine/events/SubscriptionSet.h"
#include "engine/math/Vec2.h"
#include "engine/utility/LifetimeToken.h"
#include "engine/utility/Result.h"
#include "pokemon_rpg/domain/battle/BattleArea.h"
#include "pokemon_rpg/domain/battle/BattleVenue.h"
#include "pokemon_rpg/domain/battle/MoveRunner.h"
#include "pokemon_rpg/events/BattleEvents.h"

namespace engine { class AssetDatabase; }
namespace engine { class Random; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class HealthService;
class IBattleStage;
class IPlayerTeam;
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
    NotInBattle,    // useMove: no battle is in its Fighting phase, or the user isn't fighting in it (a bystander, a reserve)
    CannotAct,      // useMove: the user has no ActionComponent (not a creature)
    Busy,           // useMove: the user is still using a move (ActionComponent: UsingMove)
    Hurt,           // useMove: the user is hurt (ActionComponent: Hurt, D105)
    OnCooldown,     // useMove: the move's cooldown hasn't run out (D174)
    Airborne,       // useMove: the user isn't on the ground (jumping or falling, D85)
    NoSuchMove,     // useMove: the slot holds no move
    NoMotion,       // useMove: the move's motion has no MoveRunner handler, or couldn't start
};

std::string_view describe(BattleError error);

// What the running battle is doing (trainer_battle T01, D146). Without a venue
// it is Fighting, then Ending, with a SendOut for each of the player's team that comes in.
enum class BattlePhase : std::uint8_t
{
    None,     // no battle
    Intro,    // the fade into the venue: out, IBattleStage::enter at black, in
    Fighting, // the only phase with attacks, hits and AI turns
    SendOut,  // somebody fainted: the next one is in the field in battle.sendOut s. The next opponent, with a
              // venue: the player may walk; or the player's next (isPlayerDown), with or without one
    Ending,   // won, lost or caught: nobody moves until what is in the air and the last faint or catch are over (D186)
    Outro,    // it is decided: the fade back, IBattleStage::leave at black
};

// Who fights: the player against one or more opponents (D136).
struct BattleSetup
{
    engine::EntityID player;
    std::vector<engine::EntityID> opponents; // in the order they join, the starter first
    std::size_t atOnce = 1;                  // how many of them fight at a time (0 counts as 1)
    // Where it takes place (D141, D147): given, it stays there, with an Intro, a
    // SendOut and an Outro around the fighting; without one it is where the
    // player is, and has none of them.
    std::optional<BattleVenue> venue = std::nullopt;
    bool canFlee = true; // false: the flee distance doesn't count (D143)
    bool team = false;   // the opponents are a leader and its team (D156): OpponentDefeated says so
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
// BattleStarted. An opponent's BattleAIComponent gets what it needs to know
// about its moves (AIMoves, D168) and whether it aims ahead (by its level, D170); it walks at its own
// speed (FreeMovementComponent, D97). useMove() starts a combatant's move (its action,
// with the motion MoveRunner builds) and its cooldown; resolveHits(), right after the motion of each fixed step,
// is the only code that damages a combatant (D51): it applies each hit by the
// damage formula (DamageCalc), publishes CombatantDamaged, and when a side
// has no HP left CombatantFainted. However an opponent lost its HP, it leaves
// the roster, its defeat is published as OpponentDefeated (D131) and a wild one
// is destroyed. One that so leaves the world is still seen for a moment, as a picture
// that no rule but the Ending's length knows of (FaintEffect, D176). A target left with HP is hurt
// for GameConfig::battle.hurtTime s (ActorAction::hurt, D101, D106): the move
// it was using is interrupted (a dash put back at its origin) and gives its
// cooldown back (D107). Meanwhile it is pushed away from its attacker by the move's
// knockback, if it has one (D240). update(), once per fixed step, counts the combatants'
// cooldowns and Hurt down, ends the battle (D54, D56 Q2, D130) when
//   - no opponent is left, and the last one had no HP: Won;
//   - the player has none, nobody of its team has any, and an opponent is left: Lost
//     (the player's HP, and its team's, goes back to max, the opponents keep their damage);
//   - the player is farther than GameConfig::battle.fleeDistance tiles from
//     every fighting opponent (reserves don't count): Fled;
//   - no opponent is left, and the last one was caught (withdraw): Caught;
//   - the player stopped existing, or the last opponent did: Aborted (another
//     opponent destroyed by other code just leaves the roster, undefeated);
// and, if it goes on, uses each combatant's ActorIntentComponent::attack, the
// player's first (D59, D95: the player's copied from its press by PlayerIntent,
// an opponent's set by BattleAI). A press refused for a moment (busy, hurt, on
// cooldown, in the air) is kept in the combatant's ActionComponent and tried
// again each step for battle.attackBuffer s (D99); leaving the battle drops it.
// (HP is lowered by resolveHits, which ends the battle itself; update's HP
// checks catch HP changed by other code.)
// When the player has no HP and another of its team has (IPlayerTeam, D231), the battle goes on: a
// SendOut, in the open world too. The one that fainted is seen as a picture and isn't drawn itself
// (DownComponent), asks for nothing and can't be hit; the opponents wait. After battle.sendOut s the
// same entity is the next Pokemon, in the same place, with no cooldowns, and PlayerSentOut is
// published. As the battle is decided, those who fainted stand up with 1 HP (D218), and as everyone
// is released who led before leads again. Exp goes to who fights as an opponent faints (D217), and it is
// given when OpponentDefeated is delivered: until then nobody changes places.
// The player may also switch (ActorIntentComponent::switchTo, D233), in Fighting: that one of its team
// is there at once, in the same place, unless the one that is out uses a move, is hurt or in the air. The
// cooldowns stay as they are, slot by slot, so a switch makes no move ready. A press refused is gone.
// A battle won, lost or ended by a catch has an Ending (D186), of battle.ending s or until nothing of its
// moves, faints and catches is seen any more, whichever is longer: it is decided, so every move is
// interrupted, nobody walks, attacks or is hit, and a Lost player's HP is back, but everyone
// is in the battle still. What is on its way flies on, and hits nobody. Fled and Aborted have none: they
// end in that step.
// Leaving the battle, beaten or at its end, interrupts a combatant's move
// (ActorAction::interrupt, D104: a dash is put back at its origin and stopped
// in that step), removes the battle's components and stops an opponent. The
// end releases everyone, the reserves too, publishes BattleEnded and then
// calls onDone(outcome), once and last, so the callback may start the next
// battle. MapLoaded ends a battle as Aborted without calling onDone (the
// script that started it is aborted too).
//
// A battle with a venue (D146, D147) has phases around the fighting, and calls
// the stage (IBattleStage), which makes room in the world and restores it:
//   - Intro, two fades (battle.fade s each): everyone in it is a combatant or a
//     reserve already, but stands still; enter between the fades;
//   - SendOut, battle.sendOut s, in place of the next reserve joining at once:
//     bringIn, then it joins and OpponentSentOut is published. Who still fights stands still; moves under way
//     go on, but their hits do nothing;
//   - takeOut for every opponent that is defeated, in that step;
//   - Outro, two fades, however the battle ended (but for a map change), after the Ending if it has
//     one. It is decided here too. Between the
//     fades everyone is released, then leave; at its end come BattleEnded and onDone.
// Defeats and the end checks go on in SendOut, not in Intro, Ending and Outro. Without a
// venue there are no such phases but Ending and the player's own SendOut (not phases of 0 s) and the stage is never
// called. leave is called exactly once per battle with a venue, or forget if
// MapLoaded came first.
//
// onDone is guarded like InteractionDirector's callbacks: it holds a weak
// liveness token and the battle's serial, so a call after the director is
// gone, or for a battle that was aborted, does nothing.
//
// Owned by GameSession. Registry is the session's World's and HealthService
// (every HP change, D66) the session's, and so are the IBattleStage and the IPlayerTeam, all declared
// before the director;
// the AssetDatabase (moves, species, types), EventBus, Random (the damage
// roll) and GameConfig are PokemonGame's and outlive every session.
// ---------------------------------------------------------------------------
class BattleDirector
{
public:
    using DoneFn = std::function<void(BattleOutcome outcome)>;

    // `team`: nullptr if the player fights alone (a test's). `runner` starts the moves' motions
    // (the built-in ones by default).
    BattleDirector(engine::Registry &registry, HealthService &health, const engine::AssetDatabase &assets, engine::EventBus &events, engine::Random &random,
                   const GameConfig &config, IBattleStage &stage, IPlayerTeam *team = nullptr,
                   MoveRunner runner = MoveRunner::withBuiltinMotions());

    // The subscription and callbacks capture `this`.
    BattleDirector(const BattleDirector &) = delete;
    BattleDirector &operator=(const BattleDirector &) = delete;

    // The battle a script's `battle` step between `player` and `target` means: with
    // `target`'s swarm if that fights together (SwarmQuery::partyOf, D132), in
    // joining order by the distance to the player (D127), else with `target`
    // alone. If `target` leads a team (TeamComponent, D157): with the team, which
    // the stage makes here (IBattleStage::makeParty), one at a time, in the team's
    // field (BattleVenue::inField) and with no fleeing (D143). Pass that one to
    // start: only a start, refused or not, takes the made ones away again.
    // Checks nothing: start does.
    BattleSetup setupAgainst(engine::EntityID player, engine::EntityID target);

    // Starts a battle (a command, ARCHITECTURE §6). Fails without side effects,
    // but that the stage takes back what it made for a refused setup with a venue
    // (IBattleStage::leave; not while it holds a running battle: that one's leave does it).
    [[nodiscard]] engine::Result<void, BattleError> start(const BattleSetup &setup, DoneFn onDone);

    // `user` uses the move in `slot` (0–3, MovesetComponent) aimed at `aim`
    // (world px): checks, in order, that the user is a combatant of the
    // running battle (not a reserve), has an ActionComponent, isn't using a move, isn't hurt,
    // is off cooldown, is on the ground (its ElevationComponent, if it has one, is
    // grounded) and has a move in the slot (ActorRules gives busy, hurt and
    // the air), then builds the move's motion (MoveRunner::prepare), starts the
    // action with it (ActorAction::start) and sets its slot's cooldown to the
    // move's. The motion system delivers any hit and finishes the action.
    // Fails without side effects.
    [[nodiscard]] engine::Result<void, BattleError> useMove(engine::EntityID user, std::size_t slot, engine::Vec2f aim);

    // One fixed step of the running battle. Intro, Ending and Outro only run their time
    // down. Fighting: cooldowns and Hurt, then the defeats and
    // the end checks, then the player's switch and each combatant's attack, the player first: a fresh
    // press (its ActorIntentComponent's) or the one kept from an earlier step, tried with useMove; a press refused
    // for a moment is kept for GameConfig::battle.attackBuffer s (D99, useIntent).
    // SendOut: the same without the flee check and the attacks; at its end the next ones come in.
    void update(float dt);

    // Applies the step's hits in order, then empties `hits`. A hit is ignored
    // when the battle wasn't Fighting as the step's hits came in (or it was
    // decided by an earlier hit, even if onDone started the next one), when attacker or target is dead, not a combatant (a
    // reserve, an opponent beaten by an earlier hit) or out of HP, when both are
    // on the same side, or when the move or a side's creature data is missing. One without effect
    // (MoveHit::noEffect, or a type that does ×0) publishes MoveHadNoEffect and changes nothing. Each other
    // hit lowers the target's HP and publishes CombatantDamaged; a target left
    // with no HP publishes CombatantFainted: the player ends the battle (Lost), an
    // opponent is defeated, the last one ends it (Won). One left with HP is hurt.
    // Every hit of the step is applied, also one by an attacker an earlier hit
    // hurt: they are simultaneous (D106). So every push goes by where the two
    // stood before the first hit, which may put a dasher back (D240). Two hits on one
    // target in a step: the later one's push stays.
    void resolveHits(std::vector<MoveHit> &hits);

    // Whether `opponent` can leave the running battle by being caught (D229): it fights
    // or waits in reserve, has HP left, and the battle is Fighting and not against a team.
    bool canWithdraw(engine::EntityID opponent) const;

    // `opponent`, for which canWithdraw holds, leaves the battle undefeated: off the roster
    // and released, which puts a dash back at its origin, but not destroyed. No
    // OpponentDefeated, so no exp and no drops. What follows from it, the next reserve
    // joining or the end (Caught), comes with the next update: nothing here calls onDone,
    // so the caller can finish with `opponent` first.
    void withdraw(engine::EntityID opponent);

    // The name of the Pokemon that was withdrawn last, in this battle or, once it is
    // over, in the last one; empty if none was. onDone may ask for it.
    std::string caughtName() const;

    // From start to BattleEnded, so in every phase but None.
    bool isRunning() const { return phase_ != BattlePhase::None; }

    BattlePhase phase() const { return phase_; }
    // How much of the phase is over, 0..1; 0 in None and Fighting, which have no
    // length; an Ending that waits for an effect stays at 1. In Intro and Outro the screen is black at 0.5.
    float phaseProgress() const;

    // Whether the player's Pokemon has fainted and the next of its team is about to come in
    // (SendOut): the player can do nothing until then.
    bool isPlayerDown() const { return playerDown_; }

    // Whether the running battle has its outcome already (Ending, Outro): nobody walks,
    // attacks or is hit any more.
    bool isDecided() const { return phase_ == BattlePhase::Ending || phase_ == BattlePhase::Outro; }

    // The running battle's opponents in the order they join, without those that
    // left; empty without a battle. Valid until the next start, update,
    // resolveHits or MapLoaded.
    std::span<const Opponent> opponents() const { return roster_; }

    // Where the running battle takes place: its venue's area, which never moves
    // (D141), from IBattleStage::enter to leave (none before and after); without a
    // venue (D139) the circle around the player
    // that reaches GameConfig::battle.areaMargin beyond the reserves' circle, so
    // everyone who is at the player's side is in it. It goes with the player,
    // but not with its dash (as the camera, D60). The same size against one
    // opponent. None without a battle. Nothing in the battle's rules uses it:
    // who leaves it hasn't fled (fleeDistance says that).
    std::optional<BattleArea> area() const;

    // Whether the battle is in its venue's field now, from IBattleStage::enter
    // to leave: area() is the venue's then. Always false without a venue.
    bool atVenue() const { return staging_ == Staging::Entered; }

private:
    // What `hit` pushes its target by while that is hurt (world px/s, D240): from
    // the attacker's middle to the target's, its move's knockback in battle.hurtTime.
    // 0 without a knockback, or if one of them has no place or both the same.
    engine::Vec2f pushOf(const MoveHit &hit) const;
    // Applies one hit, whose target is pushed by `push` if it is hurt; false if it was ignored.
    bool apply(const MoveHit &hit, engine::Vec2f push);
    // Publishes that `hit` did nothing to its target (D193).
    void reportNoEffect(const MoveHit &hit, NoEffectReason reason);
    // Brings the roster up to date: drops the opponents that stopped existing,
    // defeats those without HP (reserves too), concludes the battle if it is
    // Aborted, Caught, Won or Lost, else lets reserves join (with a venue: SendOut).
    // False if it was concluded (onDone may have started the next one by then).
    bool settle();
    // The player has no HP left, but its team has somebody: stops it, leaves a picture of
    // it, hides it and begins the SendOut.
    void playerFaints();
    // The next of the player's team fights from now on, in its place. False if there is none any more.
    bool playerComesIn();
    // The player's switch press, if it has one (D233).
    void useSwitch();
    // `species` is what the player is from now on: its bar shows that one's HP, and PlayerSentOut is published.
    void announcePlayer(engine::AssetHandle<Species> species);
    // The player is drawn again, if it was down.
    void standUp();
    // Whether the exp of an opponent beaten by one that was sent out hasn't been given yet.
    bool expToCome() const;
    // Whether a reserve waits and fewer than BattleSetup::atOnce fight.
    bool canFillUp() const;
    // Lets the next reserves join while fewer than BattleSetup::atOnce fight, in
    // SendOut after the stage brought them in, each published as OpponentSentOut.
    void fillUp();
    // `id` fights from now on: it leaves the reserve, gets the combatant
    // components, is stopped, and its AI starts afresh.
    void join(engine::EntityID id);
    // Why `setup` can't start now, if it can't.
    std::optional<BattleError> refusalOf(const BattleSetup &setup) const;
    // Enters `phase`. All but Fighting: the opponents stop walking and every kept
    // press is dropped; Ending and Outro: moves are interrupted too.
    void begin(BattlePhase phase);
    void updateIntro(float dt);
    void updateEnding(float dt);
    void updateOutro(float dt);
    // Whether something of the battle's moves, faints and catches is still under way or seen.
    bool effectsLeft() const;
    // The running battle is decided: a Lost player's HP is back. Won, Lost and Caught: the
    // Ending begins, if it has a length or something to wait for, else it closes at once.
    void conclude(BattleOutcome outcome);
    // After the Ending: with a venue the Outro begins, without one everyone is released and it finishes.
    void close();
    // Publishes the concluded battle's BattleEnded, then calls its onDone.
    void finish();
    // Releases the player and the whole roster, and empties the roster.
    void disband();
    // No battle runs any more.
    void reset();
    // `opponent` has no HP left: takes it off the roster, releases it, leaves a picture of it
    // if it is going, has the stage take it out (with a venue), publishes OpponentDefeated, then destroys
    // it if it is wild.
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
    // its cooldown back), put where the move leaves it, stopped, and pushed by `push` from there.
    void hurt(engine::EntityID id, engine::Vec2f push);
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
    IBattleStage &stage_;
    IPlayerTeam *team_; // nullptr: none. GameSession's PartyService, declared before the director
    MoveRunner runner_;

    // What the stage still owes the running battle: None without a venue and
    // after leave or forget, Due until enter, Entered until leave.
    enum class Staging : std::uint8_t { None, Due, Entered };

    BattlePhase phase_ = BattlePhase::None;
    float phaseTime_ = 0.f; // since the phase began, s; not counted in Fighting
    Staging staging_ = Staging::None;
    BattleSetup setup_; // the running battle's, its atOnce at least 1
    BattleOutcome outcome_ = BattleOutcome::Aborted; // once concluded
    engine::EntityID player_{};
    std::vector<Opponent> roster_; // the running battle's, in joining order
    engine::AssetHandle<Species> caught_; // who was withdrawn last (caughtName); kept until the next start
    bool lastCaught_ = false;             // withdraw emptied the roster: the next settle ends it as Caught
    bool playerDown_ = false;             // see isPlayerDown
    int defeatsToDeliver_ = 0;            // OpponentDefeated published and not delivered yet (expToCome)
    DoneFn onDone_;      // the running battle's, guarded (see the class comment)
    unsigned serial_ = 0; // incremented per start and per abort; stale callbacks compare it

    engine::LifetimeToken token_; // guards onDone_
    engine::SubscriptionSet subs_;
};

} // namespace pokemon_rpg
