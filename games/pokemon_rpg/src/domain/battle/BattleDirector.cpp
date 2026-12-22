#include "pokemon_rpg/domain/battle/BattleDirector.h"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/logging/Logger.h"
#include "engine/utility/Assert.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/AIMoves.h"
#include "pokemon_rpg/domain/battle/DamageCalc.h"
#include "pokemon_rpg/domain/battle/IBattleStage.h"
#include "pokemon_rpg/domain/battle/IPlayerTeam.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarSystem.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/capture/ThrownBallComponent.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/graphics/HeadHeight.h"
#include "pokemon_rpg/ecs/graphics/OneShotEffect.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmQuery.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/WorldEvents.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::CollisionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::Result;
using engine::SpriteAssetComponent;
using engine::Vec2f;
using engine::VelocityComponent;

namespace
{
    std::string_view outcomeName(BattleOutcome outcome)
    {
        switch (outcome)
        {
        case BattleOutcome::Won: return "won";
        case BattleOutcome::Lost: return "lost";
        case BattleOutcome::Fled: return "fled";
        case BattleOutcome::Caught: return "caught";
        case BattleOutcome::Aborted: return "aborted";
        }
        return "?";
    }

    std::string_view phaseName(BattlePhase phase)
    {
        switch (phase)
        {
        case BattlePhase::None: return "none";
        case BattlePhase::Intro: return "intro";
        case BattlePhase::Fighting: return "fighting";
        case BattlePhase::SendOut: return "send-out";
        case BattlePhase::Ending: return "ending";
        case BattlePhase::Outro: return "outro";
        }
        return "?";
    }

    // HP left; none without a HealthComponent.
    int hpOf(const Registry &registry, EntityID id)
    {
        const auto *health = registry.get<HealthComponent>(id);
        return health ? health->currentHP : 0;
    }

    // Where it is; {0, 0} without a PositionComponent.
    Vec2f placeOf(const Registry &registry, EntityID id)
    {
        const auto *pos = registry.get<PositionComponent>(id);
        return pos ? Vec2f{pos->x, pos->y} : Vec2f{0.f, 0.f};
    }

    // Whether an entity has any of these components.
    template <typename... Ts>
    bool hasAny(const Registry &registry)
    {
        return (... || !registry.collect<Ts>().empty());
    }

    void stop(Registry &registry, EntityID id)
    {
        if (auto *velocity = registry.get<VelocityComponent>(id))
            *velocity = VelocityComponent{};
        if (auto *state = registry.get<MovementStateComponent>(id))
            state->current = MovementState::Idle;
    }

    // What `id`'s AI knows about itself, without its place in the roster: its moves (D168), their odds (D175)
    // and whether it is of a level to aim ahead (D170).
    BattleAIComponent brainOf(const Registry &registry, const AssetDatabase &assets, const GameConfig &config, EntityID id)
    {
        BattleAIComponent ai;
        if (const auto *moveset = registry.get<MovesetComponent>(id))
        {
            ai.moves = AIMoves::of(*moveset, assets, config.tileSize);
            static_assert(std::tuple_size_v<decltype(config.battle.slotWeights)> == kMaxMoves);
            for (AIMove &move : ai.moves)
                move.weight = moveset->weights.value_or(config.battle.slotWeights)[move.slot];
        }
        const auto *creature = registry.get<CreatureComponent>(id);
        ai.aimsAhead = creature && creature->level >= config.battle.aimAheadLevel;
        return ai;
    }
}

std::string_view describe(BattleError error)
{
    switch (error)
    {
    case BattleError::AlreadyRunning: return "a battle runs already";
    case BattleError::NoOpponent: return "there is no opponent";
    case BattleError::SameEntity: return "one entity is named twice";
    case BattleError::Dead: return "a participant is dead or has no HP";
    case BattleError::NotACreature: return "a participant is not a creature";
    case BattleError::NoHealth: return "a participant has no health";
    case BattleError::NotInBattle: return "the user is not fighting in a running battle";
    case BattleError::CannotAct: return "the user has no action state";
    case BattleError::Busy: return "the user is still in a move";
    case BattleError::Hurt: return "the user is hurt";
    case BattleError::OnCooldown: return "the move is on cooldown";
    case BattleError::Airborne: return "the user is in the air";
    case BattleError::NoSuchMove: return "the slot holds no move";
    case BattleError::NoMotion: return "the move's motion can't start";
    }
    return "?";
}

BattleDirector::BattleDirector(Registry &registry, HealthService &health, const AssetDatabase &assets, EventBus &events,
                               Random &random, const GameConfig &config, IBattleStage &stage, IPlayerTeam *team,
                               MoveRunner runner)
    : registry_(registry), health_(health), assets_(assets), events_(events), random_(random), config_(config),
      stage_(stage), team_(team), runner_(std::move(runner))
{
    subs_.add(events.subscribe<MapLoaded>([this](const MapLoaded &) { abort(); }));
    // Nothing is done about it here: those who are to do something have been told.
    subs_.add(events.subscribe<OpponentDefeated>([this](const OpponentDefeated &)
                                                 { defeatsToDeliver_ = std::max(0, defeatsToDeliver_ - 1); }));
}

BattleSetup BattleDirector::setupAgainst(EntityID player, EntityID target)
{
    if (const auto *team = registry_.get<TeamComponent>(target))
    {
        const auto *leader = registry_.get<PositionComponent>(target);
        // Before makeParty, which adds components and so may move both.
        const BattleVenue venue =
            BattleVenue::inField(team->field, leader ? Vec2f{leader->x, leader->y} : Vec2f{});
        BattleSetup setup{player, stage_.makeParty(target)}; // one at a time (D158)
        setup.venue = venue;
        setup.canFlee = false;
        setup.team = true;
        return setup;
    }
    const auto *position = registry_.get<PositionComponent>(player);
    const Vec2f near = position ? Vec2f{position->x, position->y} : Vec2f{};
    if (std::optional<SwarmParty> party = SwarmQuery::partyOf(registry_, target, near))
        return {player, std::move(party->members), party->atOnce};
    return {player, {target}};
}

std::optional<BattleError> BattleDirector::refusalOf(const BattleSetup &setup) const
{
    if (isRunning())
        return BattleError::AlreadyRunning;
    if (setup.opponents.empty())
        return BattleError::NoOpponent;
    std::vector<EntityID> everyone{setup.player};
    for (EntityID id : setup.opponents)
    {
        if (std::ranges::find(everyone, id) != everyone.end())
            return BattleError::SameEntity;
        everyone.push_back(id);
    }
    for (EntityID id : everyone)
    {
        if (!registry_.alive(id))
            return BattleError::Dead;
        if (!registry_.has<CreatureComponent>(id))
            return BattleError::NotACreature;
        if (!registry_.has<HealthComponent>(id))
            return BattleError::NoHealth;
        if (hpOf(registry_, id) <= 0)
            return BattleError::Dead;
    }
    return std::nullopt;
}

Result<void, BattleError> BattleDirector::start(const BattleSetup &setup, DoneFn onDone)
{
    using R = Result<void, BattleError>;
    if (const std::optional<BattleError> refusal = refusalOf(setup))
    {
        // The party made for it goes again. Not while the stage holds a running
        // battle: leave would take that one's field away, and its own leave
        // clears up everything.
        if (setup.venue && staging_ == Staging::None)
            stage_.leave();
        return R::Err(*refusal);
    }

    setup_ = setup;
    setup_.atOnce = std::max<std::size_t>(setup.atOnce, 1);
    player_ = setup.player;
    for (EntityID id : setup.opponents)
        roster_.push_back(Opponent{id}); // empty until here: disband cleared the last battle's
    caught_ = {};
    lastCaught_ = false;
    ++serial_;
    onDone_ = token_.guard([this, serial = serial_, fn = std::move(onDone)](BattleOutcome outcome)
    {
        if (serial != serial_)
            return; // the battle was aborted
        if (fn)
            fn(outcome);
    });

    LOG_DEBUG(std::format("BattleDirector: battle started, player {} vs {} opponent(s), {} at a time", player_.index,
                          roster_.size(), setup_.atOnce));
    registry_.add<CombatantComponent>(player_).side = BattleSide::Player;
    registry_.add<HealthBarComponent>(player_);
    stop(registry_, player_);
    int order = 0;
    for (const Opponent &opponent : roster_)
    {
        BattleAIComponent ai = brainOf(registry_, assets_, config_, opponent.id); // a reserve's too: it circles (D137)
        ai.order = order++;
        registry_.add<BattleAIComponent>(opponent.id, std::move(ai));
    }
    fillUp();
    for (const Opponent &opponent : roster_)
        if (!opponent.fighting)
            registry_.add<ReserveComponent>(opponent.id);
    staging_ = setup_.venue ? Staging::Due : Staging::None;
    begin(setup_.venue ? BattlePhase::Intro : BattlePhase::Fighting);

    events_.publish(BattleStarted{setup.player, setup.opponents});
    return R::Ok();
}

void BattleDirector::begin(BattlePhase phase)
{
    phase_ = phase;
    phaseTime_ = 0.f;
    if (setup_.venue || phase != BattlePhase::Fighting)
        LOG_DEBUG(std::format("BattleDirector: phase {}", phaseName(phase)));
    if (phase == BattlePhase::Fighting)
        return;

    const auto dropKept = [this](EntityID id)
    {
        if (auto *action = registry_.get<ActionComponent>(id))
            ActorAction::dropKept(*action); // it would fire when the fighting goes on
    };
    dropKept(player_);
    for (const Opponent &opponent : roster_)
    {
        dropKept(opponent.id);
        // Its brain is silent from here on, and a move intent holds until it is written again.
        if (auto *intent = registry_.get<ActorIntentComponent>(opponent.id))
            *intent = ActorIntentComponent{};
    }
    if (!isDecided())
        return;
    interrupt(player_, InterruptReason::BattleEnded);
    for (const Opponent &opponent : roster_)
        interrupt(opponent.id, InterruptReason::BattleEnded);
}

float BattleDirector::phaseProgress() const
{
    float length = 0.f;
    if (phase_ == BattlePhase::Intro || phase_ == BattlePhase::Outro)
        length = 2.f * config_.battle.fade;
    else if (phase_ == BattlePhase::SendOut)
        length = config_.battle.sendOut;
    else if (phase_ == BattlePhase::Ending)
        length = config_.battle.ending;
    return length > 0.f ? std::clamp(phaseTime_ / length, 0.f, 1.f) : 0.f;
}

bool BattleDirector::canFillUp() const
{
    const auto fighting = static_cast<std::size_t>(std::ranges::count_if(roster_, &Opponent::fighting));
    return fighting < setup_.atOnce && fighting < roster_.size();
}

void BattleDirector::fillUp()
{
    auto fighting = static_cast<std::size_t>(std::ranges::count_if(roster_, &Opponent::fighting));
    for (Opponent &opponent : roster_) // join changes components, never the roster
    {
        if (fighting >= setup_.atOnce)
            return;
        if (opponent.fighting)
            continue;
        // In the open world a reserve joins from where it is; at the start enter places them.
        const bool sentOut = setup_.venue && phase_ == BattlePhase::SendOut;
        if (sentOut)
            stage_.bringIn(opponent.id, setup_.venue->opponentPlace);
        opponent.fighting = true;
        join(opponent.id);
        if (sentOut)
        {
            const auto *creature = registry_.get<CreatureComponent>(opponent.id);
            events_.publish(OpponentSentOut{player_, opponent.id, creature ? creature->species : AssetHandle<Species>{}});
        }
        ++fighting;
    }
}

void BattleDirector::join(EntityID id)
{
    registry_.remove<ReserveComponent>(id); // it has none at the battle's start
    registry_.add<CombatantComponent>(id).side = BattleSide::Opponent;
    registry_.add<HealthBarComponent>(id);
    stop(registry_, id);
    bool fightsBack = false;
    if (auto *ai = registry_.get<BattleAIComponent>(id))
    {
        BattleAIComponent fresh; // it only circled so far: it starts to wait for its turn now (D129)
        fresh.order = ai->order;
        fresh.moves = std::move(ai->moves);
        fresh.aimsAhead = ai->aimsAhead;
        fightsBack = !fresh.moves.empty();
        *ai = std::move(fresh);
    }
    LOG_DEBUG(std::format("BattleDirector: opponent {} joins{}", id.index,
                          fightsBack ? "" : ", with no move: it won't fight back"));
}

bool BattleDirector::isFighting(EntityID id) const
{
    if (phase_ != BattlePhase::Fighting)
        return false;
    return id == player_ || std::ranges::any_of(roster_, [id](const Opponent &opponent)
                                                { return opponent.fighting && opponent.id == id; });
}

Result<void, BattleError> BattleDirector::useMove(EntityID user, std::size_t slot, Vec2f aim)
{
    using R = Result<void, BattleError>;
    if (!isFighting(user) || !registry_.alive(user))
        return R::Err(BattleError::NotInBattle);
    auto *combatant = registry_.get<CombatantComponent>(user);
    if (!combatant)
        return R::Err(BattleError::NotInBattle);
    auto *action = registry_.get<ActionComponent>(user);
    if (!action)
        return R::Err(BattleError::CannotAct); // refused, never given one (D92)
    // The action (busy, hurt), then this move's cooldown, then the air: no move starts
    // in a jump's or a fall's arc (D85), as a dash keeps z as it is and the aim
    // is taken from the ground position. A hoverer may start one (D114): its
    // z holds while it dashes.
    const ActionRefusal refusal = ActorRules::constraintsOf(registry_, user).actionStart;
    if (refusal == ActionRefusal::Busy)
        return R::Err(BattleError::Busy);
    if (refusal == ActionRefusal::Hurt)
        return R::Err(BattleError::Hurt);
    if (slot < combatant->cooldowns.size() && combatant->cooldowns[slot] > 0.f)
        return R::Err(BattleError::OnCooldown);
    if (refusal == ActionRefusal::Airborne)
        return R::Err(BattleError::Airborne);
    auto *moveset = registry_.get<MovesetComponent>(user);
    if (!moveset || slot >= moveset->count || !moveset->slots[slot].valid())
        return R::Err(BattleError::NoSuchMove);

    const AssetHandle<MoveMetadata> handle = moveset->slots[slot];
    const MoveMetadata &move = assets_.get(handle);
    const float cooldown = move.cooldown;
    // The user's clip meanwhile: "attack" if its animation set has one.
    std::string clip = "walk";
    if (const auto *animation = registry_.get<AnimationComponent>(user))
    {
        std::string set = animation->clipSet;
        if (set.empty())
            if (const auto *sprite = registry_.get<SpriteAssetComponent>(user))
                set = sprite->assetId;
        if (const AnimationSet *clips = assets_.find<AnimationSet>(set); clips && clips->clips.contains("attack"))
            clip = "attack";
    }

    // The runner adds nothing, so `action` and `combatant` stay valid.
    std::optional<MotionState> motion = runner_.prepare(move, MoveStart{user, handle, aim, config_.tileSize}, registry_);
    if (!motion)
        return R::Err(BattleError::NoMotion);
    if (!ActorAction::start(*action, UsingMove{handle, std::move(clip), std::move(*motion)}))
        return R::Err(BattleError::Busy); // not Ready: the checks above make this unreachable today
    combatant->cooldowns[slot] = cooldown;
    moveset->lastUsed = slot;
    LOG_DEBUG(std::format("BattleDirector: {} uses {}", user.index, move.name));
    return R::Ok();
}

void BattleDirector::updateIntro(float dt)
{
    phaseTime_ += dt;
    if (staging_ == Staging::Due && phaseTime_ >= config_.battle.fade)
    {
        staging_ = Staging::Entered;
        stage_.enter(setup_);
    }
    if (phaseTime_ >= 2.f * config_.battle.fade)
        begin(BattlePhase::Fighting);
}

void BattleDirector::updateEnding(float dt)
{
    phaseTime_ += dt;
    if (phaseTime_ >= config_.battle.ending && !effectsLeft() && !expToCome())
        close();
}

bool BattleDirector::effectsLeft() const
{
    // The moves on their way, their ends until MoveEffectSystem has made art of them, and that art
    // (the picture of a faint too). Each of them ends by itself.
    if (hasAny<WaveComponent, ProjectileComponent, BurstComponent, ConeComponent, WaveEndComponent,
               ProjectileEndComponent, ConeEndComponent, OneShotComponent>(registry_))
        return true;
    // A ball with somebody in it, until it lies still. One that missed is nothing of the battle's.
    const auto balls = registry_.collect<ThrownBallComponent>();
    return std::ranges::any_of(balls, [this](EntityID id) { return registry_.get<ThrownBallComponent>(id)->caught; });
}

void BattleDirector::updateOutro(float dt)
{
    phaseTime_ += dt;
    if (staging_ != Staging::None && phaseTime_ >= config_.battle.fade)
    {
        disband(); // first: what leave restores, nothing of the battle touches again
        staging_ = Staging::None;
        stage_.leave();
    }
    if (phaseTime_ >= 2.f * config_.battle.fade)
        finish();
}

void BattleDirector::update(float dt)
{
    switch (phase_)
    {
    case BattlePhase::None: return;
    case BattlePhase::Intro: updateIntro(dt); return;
    case BattlePhase::Ending: updateEnding(dt); return;
    case BattlePhase::Outro: updateOutro(dt); return;
    case BattlePhase::Fighting:
    case BattlePhase::SendOut: break;
    }
    // Hurt too: a press kept for it fires in the step it ends (D105).
    const auto recover = [this, dt](EntityID id)
    {
        if (auto *combatant = registry_.get<CombatantComponent>(id))
            for (float &cooldown : combatant->cooldowns)
                cooldown = std::max(0.f, cooldown - dt);
        if (auto *action = registry_.get<ActionComponent>(id))
            ActorAction::recover(*action, dt);
    };
    recover(player_);
    for (const Opponent &opponent : roster_)
        if (opponent.fighting)
            recover(opponent.id);

    const bool sendingOut = phase_ == BattlePhase::SendOut; // before settle: one that begins now counts from the next step
    if (!settle())
        return;
    if (phase_ == BattlePhase::SendOut)
    {
        if (sendingOut)
            phaseTime_ += dt;
        if (phaseTime_ >= config_.battle.sendOut && !expToCome())
        {
            if (playerDown_ && !playerComesIn())
            {
                conclude(BattleOutcome::Lost); // nobody of the team is left after all
                return;
            }
            fillUp();
            begin(BattlePhase::Fighting); // from the next step, as the AI comes before this one
        }
        return;
    }
    if (setup_.canFlee && !expToCome() && fled()) // after the reserves joined: one that is near keeps the battle going
    {
        conclude(BattleOutcome::Fled);
        return;
    }

    // Last: after the end checks, so no move starts in the step a battle
    // ends, and after the cooldowns, so a move is ready in the step its
    // cooldown reaches 0. Starting a move doesn't change the roster.
    useSwitch(); // first, so an attack of the same step is the new one's
    useIntent(player_, dt);
    for (const Opponent &opponent : roster_)
        if (opponent.fighting)
            useIntent(opponent.id, dt);
}

bool BattleDirector::settle()
{
    // Destroyed by something other than a map load: the player, or an opponent,
    // which leaves without a defeat (D130).
    std::erase_if(roster_, [this](const Opponent &opponent) { return !registry_.alive(opponent.id); });
    if (!registry_.alive(player_) || roster_.empty())
    {
        conclude(lastCaught_ && registry_.alive(player_) ? BattleOutcome::Caught : BattleOutcome::Aborted);
        return false;
    }

    // Gathered first: a defeat takes the opponent off the roster.
    std::vector<EntityID> beaten;
    for (const Opponent &opponent : roster_)
        if (hpOf(registry_, opponent.id) <= 0)
            beaten.push_back(opponent.id);
    for (EntityID id : beaten)
        defeat(id);

    // Won first: of the player and the last opponent out in one step, the player wins.
    if (roster_.empty())
    {
        conclude(BattleOutcome::Won);
        return false;
    }
    if (!playerDown_ && hpOf(registry_, player_) <= 0)
    {
        if (!team_ || !team_->canSendOut(player_))
        {
            conclude(BattleOutcome::Lost);
            return false;
        }
        playerFaints();
    }
    if (!setup_.venue)
        fillUp();
    else if (phase_ == BattlePhase::Fighting && canFillUp())
        begin(BattlePhase::SendOut);
    return true;
}

void BattleDirector::playerFaints()
{
    playerDown_ = true;
    begin(BattlePhase::SendOut); // from the start, if an opponent's was running
    interrupt(player_, InterruptReason::Hit);
    if (auto *intent = registry_.get<ActorIntentComponent>(player_))
        *intent = ActorIntentComponent{};
    stop(registry_, player_);
    FaintEffect::spawn(registry_, assets_, player_, config_.battle); // before it is hidden
    registry_.add<DownComponent>(player_);
    registry_.remove<HealthBarComponent>(player_);
    LOG_DEBUG("BattleDirector: the player's Pokemon fainted, another can fight");
}

bool BattleDirector::playerComesIn()
{
    const std::optional<AssetHandle<Species>> species = team_->sendOut(player_);
    if (!species)
        return false;
    standUp();
    // Nothing of the one before is the new one's.
    registry_.add<CombatantComponent>(player_, CombatantComponent{});
    if (auto *action = registry_.get<ActionComponent>(player_))
        ActorAction::finish(*action);
    announcePlayer(*species);
    return true;
}

void BattleDirector::useSwitch()
{
    auto *intent = registry_.get<ActorIntentComponent>(player_);
    if (!intent || !intent->switchTo)
        return;
    const std::size_t place = *intent->switchTo;
    intent->switchTo.reset();
    // The exp of a defeat goes to who fights as it is delivered (D217): until then nobody changes places.
    if (!team_ || defeatsToDeliver_ > 0 ||
        ActorRules::constraintsOf(registry_, player_).actionStart != ActionRefusal::None)
        return;
    const std::optional<AssetHandle<Species>> species = team_->switchTo(player_, place);
    if (!species)
        return;
    if (auto *action = registry_.get<ActionComponent>(player_))
        ActorAction::dropKept(*action); // it was meant for a move of the one before
    announcePlayer(*species);
    LOG_DEBUG(std::format("BattleDirector: the player switched to place {} of its team", place));
}

void BattleDirector::announcePlayer(AssetHandle<Species> species)
{
    const auto *health = registry_.get<HealthComponent>(player_);
    registry_.add<HealthBarComponent>(player_).shown = health ? HealthBarSystem::targetOf(*health) : 1.f;
    events_.publish(PlayerSentOut{player_, species});
}

void BattleDirector::standUp()
{
    playerDown_ = false;
    if (registry_.alive(player_))
        registry_.remove<DownComponent>(player_);
}

bool BattleDirector::expToCome() const
{
    return defeatsToDeliver_ > 0 && team_ && (playerDown_ || team_->isAnotherOut());
}

namespace
{
    // A refusal that passes (D99): the press is kept and tried again.
    bool isMomentary(BattleError error)
    {
        return error == BattleError::Busy || error == BattleError::Hurt || error == BattleError::OnCooldown ||
               error == BattleError::Airborne;
    }
}

void BattleDirector::useIntent(EntityID id, float dt)
{
    // A fresh press replaces the kept one (D99), so at most one is tried and
    // a press never fires twice.
    if (auto *intent = registry_.get<ActorIntentComponent>(id); intent && intent->attack)
    {
        const AttackRequest press = *intent->attack;
        intent->attack.reset(); // used once: from here on it is the kept press
        // "The last one" is settled now, so a kept press doesn't change its move.
        const auto *moveset = registry_.get<MovesetComponent>(id);
        const std::size_t slot = press.slot.value_or(moveset ? moveset->lastUsed : 0);
        if (auto *action = registry_.get<ActionComponent>(id))
            ActorAction::keep(*action, KeptAttack{slot, press.aim, config_.battle.attackBuffer});
        else if (const Result<void, BattleError> used = useMove(id, slot, press.aim); !used)
            LOG_TRACE(std::format("BattleDirector: {} can't use slot {}: {}", id.index, slot,
                                  describe(used.error()))); // CannotAct: nowhere to keep it
    }

    const auto *action = registry_.get<ActionComponent>(id);
    if (!action || !action->kept)
        return;
    const KeptAttack attack = *action->kept;
    const Result<void, BattleError> used = useMove(id, attack.slot, attack.aim);
    auto *after = registry_.get<ActionComponent>(id); // looked up again after useMove
    if (!after)
        return;
    if (used)
    {
        ActorAction::dropKept(*after);
        return;
    }
    // A refusal can happen every step, so it is traced, not logged.
    LOG_TRACE(std::format("BattleDirector: {} can't use slot {}: {}", id.index, attack.slot, describe(used.error())));
    if (isMomentary(used.error()))
        ActorAction::runDownKept(*after, dt);
    else
        ActorAction::dropKept(*after);
}

void BattleDirector::resolveHits(std::vector<MoveHit> &hits)
{
    const unsigned battle = serial_;
    const bool fighting = phase_ == BattlePhase::Fighting;
    // All of them before the first hit, which may put a dasher back at its origin:
    // the order of a step's hits changes no direction (D106, D240).
    std::vector<Vec2f> pushes;
    pushes.reserve(hits.size());
    for (const MoveHit &hit : hits)
        pushes.push_back(pushOf(hit));
    for (std::size_t i = 0; i < hits.size(); ++i)
    {
        const MoveHit &hit = hits[i];
        // No fighting, or an earlier hit ended it (and onDone may have started the
        // next battle). One that began a SendOut doesn't stop the rest: the hits
        // of one step are simultaneous (D106).
        if (!fighting || serial_ != battle || phase_ == BattlePhase::None || isDecided())
            break;
        if (!apply(hit, pushes[i]))
            LOG_TRACE(std::format("BattleDirector: hit by {} on {} ignored", hit.attacker.index, hit.target.index));
    }
    hits.clear();
}

Vec2f BattleDirector::pushOf(const MoveHit &hit) const
{
    if (!hit.move.valid())
        return {};
    const float knockback = assets_.get(hit.move).knockback;
    const auto *from = registry_.get<PositionComponent>(hit.attacker);
    const auto *to = registry_.get<PositionComponent>(hit.target);
    if (knockback <= 0.f || !from || !to)
        return {};
    const Vec2f away = MoveMotionSystem::directionTo(
        MoveMotionSystem::centreOf(registry_.get<CollisionComponent>(hit.attacker), *from),
        MoveMotionSystem::centreOf(registry_.get<CollisionComponent>(hit.target), *to), Vec2f{});
    return away * (knockback * config_.tileSize / config_.battle.hurtTime);
}

bool BattleDirector::apply(const MoveHit &hit, Vec2f push)
{
    if (!registry_.alive(hit.attacker) || !registry_.alive(hit.target) || !hit.move.valid())
        return false;
    const auto *attackerSide = registry_.get<CombatantComponent>(hit.attacker);
    const auto *targetSide = registry_.get<CombatantComponent>(hit.target);
    if (!attackerSide || !targetSide || attackerSide->side == targetSide->side)
        return false;
    if (hpOf(registry_, hit.attacker) <= 0 || hpOf(registry_, hit.target) <= 0)
        return false;
    if (hit.noEffect)
    {
        reportNoEffect(hit, *hit.noEffect);
        return true;
    }

    const auto *attacker = registry_.get<CreatureComponent>(hit.attacker);
    const auto *target = registry_.get<CreatureComponent>(hit.target);
    const auto *attackerStats = registry_.get<StatsComponent>(hit.attacker);
    const auto *targetStats = registry_.get<StatsComponent>(hit.target);
    if (!attacker || !target || !attackerStats || !targetStats || !attacker->species.valid() ||
        !target->species.valid())
        return false; // a combatant made by hand, without creature data
    const MoveMetadata &move = assets_.get(hit.move);
    const TypeInfo *moveType = assets_.find<TypeInfo>(move.type);
    if (!moveType)
        return false; // validated at load; only a test's database could lack it
    const Species &attackerSpecies = assets_.get(attacker->species);
    const Species &targetSpecies = assets_.get(target->species);
    const float effectiveness = DamageCalc::effectiveness(*moveType, targetSpecies.types);
    if (effectiveness <= 0.f)
    {
        reportNoEffect(hit, NoEffectReason::Type);
        return true;
    }

    const bool physical = move.category == MoveCategory::Physical;
    DamageInput input;
    input.level = attacker->level;
    input.power = move.power;
    input.attack = physical ? attackerStats->attack : attackerStats->spAttack;
    input.defense = physical ? targetStats->defense : targetStats->spDefense;
    input.stab = DamageCalc::stabFor(move.type, attackerSpecies.types);
    input.effectiveness = effectiveness;
    input.roll = DamageCalc::roll(random_);
    const int amount = DamageCalc::damage(input);

    const Vec2f where = placeOf(registry_, hit.target);
    const int hpLost = health_.damage(hit.target, amount); // the event reports the move's damage too, even past 0 HP
    const int hpMax = registry_.get<HealthComponent>(hit.target)->maxHP; // it has HP, checked above
    const int hpLeft = hpOf(registry_, hit.target);
    events_.publish(
        CombatantDamaged{hit.attacker, hit.target, move.name, amount, hpLeft, hpLost, hpMax, input.effectiveness, where,
                         hit.move, bodyMiddle(registry_, hit.target).value_or(where),
                         drawnHeadHeight(registry_, hit.target)});
    LOG_DEBUG(std::format("BattleDirector: {} hit {} with {} for {} (x{}), {} HP left", hit.attacker.index,
                          hit.target.index, move.name, amount, input.effectiveness, hpLeft));

    if (hpLeft <= 0)
    {
        // Not hurt: leaving the battle interrupts it (D104, D106).
        events_.publish(CombatantFainted{hit.target});
        (void)settle(); // resolveHits checks itself whether the battle goes on
    }
    else
        hurt(hit.target, push);
    return true;
}

void BattleDirector::reportNoEffect(const MoveHit &hit, NoEffectReason reason)
{
    events_.publish(MoveHadNoEffect{hit.attacker, hit.target, hit.move, reason, placeOf(registry_, hit.target),
                                    drawnHeadHeight(registry_, hit.target)});
    LOG_DEBUG(std::format("BattleDirector: {} had no effect on {} with {} ({})", hit.attacker.index, hit.target.index,
                          assets_.get(hit.move).name, reason == NoEffectReason::Flying ? "it flies" : "its type"));
}

bool BattleDirector::fled() const
{
    const auto *player = registry_.get<PositionComponent>(player_);
    if (!player)
        return false;
    const float limit = config_.battle.fleeDistance * config_.tileSize;
    for (const Opponent &opponent : roster_)
    {
        if (!opponent.fighting)
            continue; // reserves don't count (D130)
        const auto *pos = registry_.get<PositionComponent>(opponent.id);
        if (!pos)
            return false;
        const float dx = player->x - pos->x;
        const float dy = player->y - pos->y;
        if (dx * dx + dy * dy <= limit * limit)
            return false;
    }
    return true;
}

std::optional<BattleArea> BattleDirector::area() const
{
    if (!isRunning())
        return std::nullopt;
    if (setup_.venue)
        return staging_ == Staging::Entered ? std::optional(setup_.venue->area) : std::nullopt;
    const auto *player = registry_.get<PositionComponent>(player_);
    if (!player)
        return std::nullopt;
    const Vec2f home =
        ActorAction::homeOf(registry_.get<ActionComponent>(player_)).value_or(Vec2f{player->x, player->y});
    return BattleArea::circle(home, (config_.battle.reserveCircle + config_.battle.areaMargin) * config_.tileSize);
}

void BattleDirector::conclude(BattleOutcome outcome)
{
    outcome_ = outcome;
    standUp();
    // At once, so no map change can carry 0 HP over.
    if (team_)
        team_->recover(player_, outcome == BattleOutcome::Lost);
    else if (outcome == BattleOutcome::Lost)
        health_.restore(player_);
    // Who flees runs on, and one that is gone leaves nothing to see.
    const bool seen =
        outcome == BattleOutcome::Won || outcome == BattleOutcome::Lost || outcome == BattleOutcome::Caught;
    if (seen && (config_.battle.ending > 0.f || effectsLeft() || expToCome()))
        begin(BattlePhase::Ending);
    else
        close();
}

void BattleDirector::close()
{
    if (setup_.venue)
    {
        begin(BattlePhase::Outro);
        return;
    }
    disband();
    finish();
}

void BattleDirector::finish()
{
    const DoneFn done = std::move(onDone_);
    const EntityID player = player_;
    const BattleOutcome outcome = outcome_;
    reset();

    events_.publish(BattleEnded{player, outcome});
    LOG_DEBUG(std::format("BattleDirector: battle {}", outcomeName(outcome)));
    if (done)
        done(outcome); // last: it may start the next battle
}

void BattleDirector::disband()
{
    release(player_);
    for (const Opponent &opponent : roster_)
        release(opponent.id);
    roster_.clear();
    if (team_)
        team_->backInOrder(player_); // after the release, so nothing of the battle is on it
}

void BattleDirector::reset()
{
    phase_ = BattlePhase::None;
    phaseTime_ = 0.f;
    staging_ = Staging::None;
    setup_ = BattleSetup{};
    player_ = EntityID{};
    roster_.clear();
    playerDown_ = false;
    onDone_ = nullptr;
}

void BattleDirector::defeat(EntityID opponent)
{
    std::erase_if(roster_, [opponent](const Opponent &entry) { return entry.id == opponent; });
    release(opponent);
    const bool wild = registry_.has<WildComponent>(opponent);
    OpponentDefeated defeated{player_, opponent};
    // After release, which puts a dash back at its origin, and before it is gone.
    if (const auto *position = registry_.get<PositionComponent>(opponent))
        defeated.position = Vec2f{position->x, position->y};
    // The picture too. One that stays in the world needs none.
    if (setup_.venue || wild)
        FaintEffect::spawn(registry_, assets_, opponent, config_.battle);
    if (setup_.venue)
        stage_.takeOut(opponent);
    if (const auto *creature = registry_.get<CreatureComponent>(opponent))
    {
        defeated.species = creature->species;
        defeated.level = creature->level;
    }
    defeated.wild = wild;
    defeated.team = setup_.team;
    defeated.leader = setup_.team && registry_.has<TeamComponent>(opponent);
    events_.publish(defeated);
    ++defeatsToDeliver_;
    LOG_DEBUG(std::format("BattleDirector: opponent {} defeated, {} left", opponent.index, roster_.size()));
    if (defeated.wild)
        registry_.destroy(opponent);
}

bool BattleDirector::canWithdraw(EntityID opponent) const
{
    return phase_ == BattlePhase::Fighting && !setup_.team && !setup_.venue && hpOf(registry_, opponent) > 0 &&
           std::ranges::find(roster_, opponent, &Opponent::id) != roster_.end();
}

void BattleDirector::withdraw(EntityID opponent)
{
    ENGINE_ASSERT_MSG(canWithdraw(opponent), "BattleDirector::withdraw: not an opponent that can leave");
    std::erase_if(roster_, [opponent](const Opponent &entry) { return entry.id == opponent; });
    release(opponent);
    if (const auto *creature = registry_.get<CreatureComponent>(opponent))
        caught_ = creature->species;
    lastCaught_ = roster_.empty();
    LOG_DEBUG(std::format("BattleDirector: opponent {} caught, {} left", opponent.index, roster_.size()));
}

std::string BattleDirector::caughtName() const
{
    return caught_.valid() ? assets_.get(caught_).name : std::string();
}

void BattleDirector::abort()
{
    if (!isRunning())
        return;
    ++serial_;
    // Nothing to restore: the world the stage changed is gone.
    if (staging_ != Staging::None)
        stage_.forget();
    // The map load cleared the registry; anyone still alive (a test's) is released all the same.
    disband();
    const EntityID player = player_;
    reset();
    events_.publish(BattleEnded{player, BattleOutcome::Aborted});
    LOG_DEBUG("BattleDirector: map changed, battle aborted");
}

void BattleDirector::release(EntityID id)
{
    if (!registry_.alive(id))
        return;
    interrupt(id, InterruptReason::BattleEnded); // D104: in the step it leaves the battle
    registry_.remove<DownComponent>(id);
    registry_.remove<ReserveComponent>(id);
    registry_.remove<CombatantComponent>(id);
    registry_.remove<HealthBarComponent>(id);
    if (auto *action = registry_.get<ActionComponent>(id))
        ActorAction::dropKept(*action); // a press kept in this battle dies with it
    if (registry_.has<BattleAIComponent>(id))
        stop(registry_, id); // the AI's last velocity; its wander AI, if any, takes over
    registry_.remove<BattleAIComponent>(id);
}

void BattleDirector::hurt(EntityID id, Vec2f push)
{
    auto *action = registry_.get<ActionComponent>(id);
    if (!action)
        return; // a combatant made by hand: nothing to hurt
    const bool usingMove = ActorAction::usingMove(action) != nullptr;
    const std::optional<Vec2f> at = ActorAction::hurt(*action, config_.battle.hurtTime, push);
    if (usingMove)
    {
        auto *combatant = registry_.get<CombatantComponent>(id);
        const auto *moveset = registry_.get<MovesetComponent>(id);
        if (combatant && moveset)
            combatant->cooldowns[moveset->lastUsed] = 0.f; // its move was cut short: that cooldown is given back (D107)
    }
    if (at)
        if (auto *pos = registry_.get<PositionComponent>(id))
        {
            pos->x = at->x;
            pos->y = at->y;
        }
    stop(registry_, id);
}

void BattleDirector::interrupt(EntityID id, InterruptReason reason)
{
    auto *action = registry_.get<ActionComponent>(id);
    if (!action)
        return;
    const std::optional<Vec2f> at = ActorAction::interrupt(*action, reason);
    if (!at)
        return;
    if (auto *pos = registry_.get<PositionComponent>(id))
    {
        pos->x = at->x;
        pos->y = at->y;
    }
    stop(registry_, id);
}

} // namespace pokemon_rpg
