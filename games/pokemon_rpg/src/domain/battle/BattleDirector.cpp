#include "pokemon_rpg/domain/battle/BattleDirector.h"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/DamageCalc.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/WorldEvents.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::AssetDatabase;
using engine::AssetHandle;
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
        case BattleOutcome::Aborted: return "aborted";
        }
        return "?";
    }

    // HP left; none without a HealthComponent.
    int hpOf(const Registry &registry, EntityID id)
    {
        const auto *health = registry.get<HealthComponent>(id);
        return health ? health->currentHP : 0;
    }

    void stop(Registry &registry, EntityID id)
    {
        if (auto *velocity = registry.get<VelocityComponent>(id))
            *velocity = VelocityComponent{};
        if (auto *state = registry.get<MovementStateComponent>(id))
            state->current = MovementState::Idle;
    }

    // How far the move in `id`'s slot 0 reaches (world px): a dash's range.
    // 0 without a move there, or for a motion that isn't a dash (D61).
    float reachOf(const Registry &registry, const AssetDatabase &assets, EntityID id, float tileSize)
    {
        const auto *moveset = registry.get<MovesetComponent>(id);
        if (!moveset || moveset->count == 0 || !moveset->slots[0].valid())
            return 0.f;
        const MoveMetadata &move = assets.get(moveset->slots[0]);
        if (const auto *dash = dynamic_cast<const DashMotion *>(move.motion.get()))
            return dash->range * tileSize;
        return 0.f;
    }
}

std::string_view describe(BattleError error)
{
    switch (error)
    {
    case BattleError::AlreadyRunning: return "a battle runs already";
    case BattleError::SameEntity: return "player and opponent are the same entity";
    case BattleError::Dead: return "a side is dead or has no HP";
    case BattleError::NotACreature: return "a side is not a creature";
    case BattleError::NoHealth: return "a side has no health";
    case BattleError::NotInBattle: return "the user is not in a running battle";
    case BattleError::CannotAct: return "the user has no action state";
    case BattleError::Busy: return "the user is still in a move";
    case BattleError::Hurt: return "the user is hurt";
    case BattleError::OnCooldown: return "the user's move is on cooldown";
    case BattleError::Airborne: return "the user is in the air";
    case BattleError::NoSuchMove: return "the slot holds no move";
    case BattleError::NoMotion: return "the move's motion can't start";
    }
    return "?";
}

BattleDirector::BattleDirector(Registry &registry, HealthService &health, const AssetDatabase &assets, EventBus &events,
                               Random &random, const GameConfig &config, MoveRunner runner)
    : registry_(registry), health_(health), assets_(assets), events_(events), random_(random), config_(config),
      runner_(std::move(runner))
{
    subs_.add(events.subscribe<MapLoaded>([this](const MapLoaded &) { abort(); }));
}

Result<void, BattleError> BattleDirector::start(const BattleSetup &setup, DoneFn onDone)
{
    using R = Result<void, BattleError>;
    if (running_)
        return R::Err(BattleError::AlreadyRunning);
    if (setup.player == setup.opponent)
        return R::Err(BattleError::SameEntity);
    for (EntityID id : {setup.player, setup.opponent})
    {
        if (!registry_.alive(id))
            return R::Err(BattleError::Dead);
        if (!registry_.has<CreatureComponent>(id))
            return R::Err(BattleError::NotACreature);
        if (!registry_.has<HealthComponent>(id))
            return R::Err(BattleError::NoHealth);
        if (hpOf(registry_, id) <= 0)
            return R::Err(BattleError::Dead);
    }

    running_ = true;
    setup_ = setup;
    ++serial_;
    onDone_ = token_.guard([this, serial = serial_, fn = std::move(onDone)](BattleOutcome outcome)
    {
        if (serial != serial_)
            return; // the battle was aborted
        if (fn)
            fn(outcome);
    });

    registry_.add<CombatantComponent>(setup.player).side = BattleSide::Player;
    registry_.add<CombatantComponent>(setup.opponent).side = BattleSide::Opponent;
    registry_.add<HealthBarComponent>(setup.player);
    registry_.add<HealthBarComponent>(setup.opponent);
    BattleAIComponent ai;
    ai.preferredRange = reachOf(registry_, assets_, setup.opponent, config_.tileSize);
    if (ai.preferredRange <= 0.f)
        LOG_DEBUG(std::format("BattleDirector: opponent {} has no dash in slot 0: it won't fight back",
                              setup.opponent.index));
    registry_.add<BattleAIComponent>(setup.opponent, ai);
    stop(registry_, setup.player);
    stop(registry_, setup.opponent);

    events_.publish(BattleStarted{setup.player, setup.opponent});
    LOG_DEBUG(std::format("BattleDirector: battle started, player {} vs {}", setup.player.index, setup.opponent.index));
    return R::Ok();
}

Result<void, BattleError> BattleDirector::useMove(EntityID user, std::size_t slot, Vec2f aim)
{
    using R = Result<void, BattleError>;
    if (!running_ || (user != setup_.player && user != setup_.opponent) || !registry_.alive(user))
        return R::Err(BattleError::NotInBattle);
    auto *combatant = registry_.get<CombatantComponent>(user);
    if (!combatant)
        return R::Err(BattleError::NotInBattle);
    auto *action = registry_.get<ActionComponent>(user);
    if (!action)
        return R::Err(BattleError::CannotAct); // refused, never given one (D92)
    // The action (busy, hurt), then the cooldown, then the air: no move starts
    // in a jump's or a fall's arc (D85), as a dash keeps z as it is and the aim
    // is taken from the ground position. A hoverer may start one (D114): its
    // z holds while it dashes.
    const ActionRefusal refusal = ActorRules::constraintsOf(registry_, user).actionStart;
    if (refusal == ActionRefusal::Busy)
        return R::Err(BattleError::Busy);
    if (refusal == ActionRefusal::Hurt)
        return R::Err(BattleError::Hurt);
    if (combatant->cooldown > 0.f)
        return R::Err(BattleError::OnCooldown);
    if (refusal == ActionRefusal::Airborne)
        return R::Err(BattleError::Airborne);
    const auto *moveset = registry_.get<MovesetComponent>(user);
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
    combatant->cooldown = cooldown;
    LOG_DEBUG(std::format("BattleDirector: {} uses {}", user.index, move.name));
    return R::Ok();
}

void BattleDirector::update(float dt)
{
    if (!running_)
        return;
    if (!registry_.alive(setup_.player) || !registry_.alive(setup_.opponent))
    {
        finish(BattleOutcome::Aborted); // destroyed by something other than a map load
        return;
    }

    // Hurt too: a press kept for it fires in the step it ends (D105).
    for (EntityID id : {setup_.player, setup_.opponent})
    {
        if (auto *combatant = registry_.get<CombatantComponent>(id))
            combatant->cooldown = std::max(0.f, combatant->cooldown - dt);
        if (auto *action = registry_.get<ActionComponent>(id))
            ActorAction::recover(*action, dt);
    }

    // The opponent first: of two sides out in one step, the player wins.
    if (hpOf(registry_, setup_.opponent) <= 0)
        finish(BattleOutcome::Won);
    else if (hpOf(registry_, setup_.player) <= 0)
        finish(BattleOutcome::Lost);
    else if (fled())
        finish(BattleOutcome::Fled);
    if (!running_)
        return;

    // Last: after the end checks, so no move starts in the step a battle
    // ends, and after the cooldowns, so a move is ready in the step its
    // cooldown reaches 0.
    for (EntityID id : {setup_.player, setup_.opponent})
        useIntent(id, dt);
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
        if (auto *action = registry_.get<ActionComponent>(id))
            ActorAction::keep(*action, KeptAttack{press.slot, press.aim, config_.battle.attackBuffer});
        else if (const Result<void, BattleError> used = useMove(id, press.slot, press.aim); !used)
            LOG_TRACE(std::format("BattleDirector: {} can't use slot {}: {}", id.index, press.slot,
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
    for (const MoveHit &hit : hits)
    {
        if (!running_)
            break; // no battle, or an earlier hit ended it
        if (!apply(hit))
            LOG_TRACE(std::format("BattleDirector: hit by {} on {} ignored", hit.attacker.index, hit.target.index));
    }
    hits.clear();
}

bool BattleDirector::apply(const MoveHit &hit)
{
    if (!registry_.alive(hit.attacker) || !registry_.alive(hit.target) || !hit.move.valid())
        return false;
    const auto *attackerSide = registry_.get<CombatantComponent>(hit.attacker);
    const auto *targetSide = registry_.get<CombatantComponent>(hit.target);
    if (!attackerSide || !targetSide || attackerSide->side == targetSide->side)
        return false;
    if (hpOf(registry_, hit.attacker) <= 0 || hpOf(registry_, hit.target) <= 0)
        return false;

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

    const bool physical = move.category == MoveCategory::Physical;
    DamageInput input;
    input.level = attacker->level;
    input.power = move.power;
    input.attack = physical ? attackerStats->attack : attackerStats->spAttack;
    input.defense = physical ? targetStats->defense : targetStats->spDefense;
    input.stab = DamageCalc::stabFor(move.type, attackerSpecies.types);
    input.effectiveness = DamageCalc::effectiveness(*moveType, targetSpecies.types);
    input.roll = DamageCalc::roll(random_);
    const int amount = DamageCalc::damage(input);

    Vec2f where{0.f, 0.f};
    if (const auto *pos = registry_.get<PositionComponent>(hit.target))
        where = {pos->x, pos->y};
    (void)health_.damage(hit.target, amount); // the event reports the move's damage, even past 0 HP
    const int hpLeft = hpOf(registry_, hit.target);
    const BattleSide fallen = targetSide->side;
    events_.publish(
        CombatantDamaged{hit.attacker, hit.target, move.name, amount, hpLeft, input.effectiveness, where});
    LOG_DEBUG(std::format("BattleDirector: {} hit {} with {} for {} (x{}), {} HP left", hit.attacker.index,
                          hit.target.index, move.name, amount, input.effectiveness, hpLeft));

    if (hpLeft <= 0)
    {
        // Not hurt: the end interrupts it (D104, D106).
        events_.publish(CombatantFainted{hit.target});
        finish(fallen == BattleSide::Opponent ? BattleOutcome::Won : BattleOutcome::Lost);
    }
    else
        hurt(hit.target);
    return true;
}

bool BattleDirector::fled() const
{
    const auto *player = registry_.get<PositionComponent>(setup_.player);
    const auto *opponent = registry_.get<PositionComponent>(setup_.opponent);
    if (!player || !opponent)
        return false;
    const float dx = player->x - opponent->x;
    const float dy = player->y - opponent->y;
    const float limit = config_.battle.fleeDistance * config_.tileSize;
    return dx * dx + dy * dy > limit * limit;
}

void BattleDirector::finish(BattleOutcome outcome)
{
    const BattleSetup setup = setup_;
    DoneFn done = std::move(onDone_);
    onDone_ = nullptr;
    running_ = false;
    setup_ = BattleSetup{};

    release(setup.player);
    release(setup.opponent);
    BattleEnded ended{setup.player, setup.opponent, outcome};
    if (registry_.alive(setup.opponent)) // read before a defeated wild opponent is destroyed
    {
        if (const auto *creature = registry_.get<CreatureComponent>(setup.opponent))
        {
            ended.opponentSpecies = creature->species;
            ended.opponentLevel = creature->level;
        }
        ended.opponentWild = registry_.has<WildComponent>(setup.opponent);
    }
    if (outcome == BattleOutcome::Won && ended.opponentWild)
        registry_.destroy(setup.opponent);
    if (outcome == BattleOutcome::Lost)
        health_.restore(setup.player);

    events_.publish(ended);
    LOG_DEBUG(std::format("BattleDirector: battle {}", outcomeName(outcome)));
    if (done)
        done(outcome); // last: it may start the next battle
}

void BattleDirector::abort()
{
    if (!running_)
        return;
    const BattleSetup setup = setup_;
    running_ = false;
    setup_ = BattleSetup{};
    onDone_ = nullptr;
    ++serial_;
    // The map load cleared the registry; a side still alive (a test's) is released all the same.
    release(setup.player);
    release(setup.opponent);
    events_.publish(BattleEnded{setup.player, setup.opponent, BattleOutcome::Aborted});
    LOG_DEBUG("BattleDirector: map changed, battle aborted");
}

void BattleDirector::release(EntityID id)
{
    if (!registry_.alive(id))
        return;
    interrupt(id, InterruptReason::BattleEnded); // D104: in the step the battle ends
    registry_.remove<CombatantComponent>(id);
    registry_.remove<HealthBarComponent>(id);
    if (auto *action = registry_.get<ActionComponent>(id))
        ActorAction::dropKept(*action); // a press kept in this battle dies with it
    if (registry_.has<BattleAIComponent>(id))
        stop(registry_, id); // the AI's last velocity; its wander AI, if any, takes over
    registry_.remove<BattleAIComponent>(id);
}

void BattleDirector::hurt(EntityID id)
{
    auto *action = registry_.get<ActionComponent>(id);
    if (!action)
        return; // a combatant made by hand: nothing to hurt
    const bool usingMove = ActorAction::usingMove(action) != nullptr;
    const std::optional<Vec2f> at = ActorAction::hurt(*action, config_.battle.hurtTime);
    if (usingMove)
        if (auto *combatant = registry_.get<CombatantComponent>(id))
            combatant->cooldown = 0.f; // its move was cut short: the cooldown is given back (D107)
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
