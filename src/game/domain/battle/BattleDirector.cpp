#include "game/domain/battle/BattleDirector.h"

#include <algorithm>
#include <format>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/logging/Logger.h"
#include "game/content/metadata/MoveMetadata.h"
#include "game/content/metadata/Species.h"
#include "game/content/metadata/TypeInfo.h"
#include "game/core/GameConfig.h"
#include "game/domain/battle/DamageCalc.h"
#include "game/ecs/battle/BattleAIComponent.h"
#include "game/ecs/battle/CombatantComponent.h"
#include "game/ecs/battle/CreatureComponent.h"
#include "game/ecs/battle/HealthBarComponent.h"
#include "game/ecs/battle/MoveHit.h"
#include "game/ecs/battle/StatsComponent.h"
#include "game/ecs/battle/WildComponent.h"
#include "game/ecs/health/HealthComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"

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
    }
    return "?";
}

BattleDirector::BattleDirector(Registry &registry, const AssetDatabase &assets, EventBus &events, Random &random,
                               const GameConfig &config)
    : registry_(registry), assets_(assets), events_(events), random_(random), config_(config)
{
    subs_.push_back(events.subscribe<MapLoaded>([this](const MapLoaded &) { abort(); }));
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
    onDone_ = [alive = std::weak_ptr<int>(alive_), this, serial = serial_, fn = std::move(onDone)](BattleOutcome outcome)
    {
        if (alive.expired() || serial != serial_)
            return; // the director is gone, or the battle was aborted
        if (fn)
            fn(outcome);
    };

    registry_.add<CombatantComponent>(setup.player).side = BattleSide::Player;
    registry_.add<CombatantComponent>(setup.opponent).side = BattleSide::Opponent;
    registry_.add<HealthBarComponent>(setup.player);
    registry_.add<HealthBarComponent>(setup.opponent);
    registry_.add<BattleAIComponent>(setup.opponent);
    stop(registry_, setup.player);
    stop(registry_, setup.opponent);

    events_.publish(BattleStarted{setup.player, setup.opponent});
    LOG_DEBUG(std::format("BattleDirector: battle started, player {} vs {}", setup.player.index, setup.opponent.index));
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

    for (EntityID id : {setup_.player, setup_.opponent})
        if (auto *combatant = registry_.get<CombatantComponent>(id))
            combatant->cooldown = std::max(0.f, combatant->cooldown - dt);

    // The opponent first: of two sides out in one step, the player wins.
    if (hpOf(registry_, setup_.opponent) <= 0)
        finish(BattleOutcome::Won);
    else if (hpOf(registry_, setup_.player) <= 0)
        finish(BattleOutcome::Lost);
    else if (fled())
        finish(BattleOutcome::Fled);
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
    auto *health = registry_.get<HealthComponent>(hit.target);
    health->Damage(amount);
    const int hpLeft = health->currentHP;
    const BattleSide fallen = targetSide->side;
    events_.publish(
        CombatantDamaged{hit.attacker, hit.target, move.name, amount, hpLeft, input.effectiveness, where});
    LOG_DEBUG(std::format("BattleDirector: {} hit {} with {} for {} (x{}), {} HP left", hit.attacker.index,
                          hit.target.index, move.name, amount, input.effectiveness, hpLeft));

    if (hpLeft <= 0)
    {
        events_.publish(CombatantFainted{hit.target});
        finish(fallen == BattleSide::Opponent ? BattleOutcome::Won : BattleOutcome::Lost);
    }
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
    if (outcome == BattleOutcome::Won && registry_.alive(setup.opponent) && registry_.has<WildComponent>(setup.opponent))
        registry_.destroy(setup.opponent);
    if (outcome == BattleOutcome::Lost)
        if (auto *health = registry_.get<HealthComponent>(setup.player))
            health->currentHP = health->maxHP;

    events_.publish(BattleEnded{setup.player, setup.opponent, outcome});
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
    registry_.remove<CombatantComponent>(id);
    registry_.remove<HealthBarComponent>(id);
    registry_.remove<BattleAIComponent>(id);
}
