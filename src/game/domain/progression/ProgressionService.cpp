#include "game/domain/progression/ProgressionService.h"

#include <algorithm>
#include <cmath>
#include <format>
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/logging/Logger.h"
#include "game/content/metadata/Species.h"
#include "game/core/GameConfig.h"
#include "game/domain/health/HealthService.h"
#include "game/ecs/battle/CreatureComponent.h"
#include "game/ecs/battle/CreatureStats.h"
#include "game/ecs/battle/Experience.h"
#include "game/ecs/battle/ExperienceComponent.h"
#include "game/ecs/battle/StatsComponent.h"
#include "game/events/GameEvents.h"

ProgressionService::ProgressionService(Registry &registry, HealthService &health, const AssetDatabase &assets,
                                       EventBus &events, const GameConfig &config)
    : registry_(registry), health_(health), assets_(assets), events_(events), config_(config)
{
    subs_.push_back(events.subscribe<BattleEnded>([this](const BattleEnded &ended)
    {
        if (ended.outcome != BattleOutcome::Won || !ended.opponentWild || !ended.opponentSpecies.valid())
            return;
        const Species &opponent = assets_.get(ended.opponentSpecies);
        const float scaled = static_cast<float>(Experience::yield(opponent.baseExp, ended.opponentLevel)) *
                             config_.experience.scale;
        (void)grant(ended.player, std::max(1, static_cast<int>(std::floor(scaled)))); // 0 without exp to gain
    }));
}

int ProgressionService::grant(EntityID entity, int amount)
{
    if (amount < 1 || !registry_.alive(entity))
        return 0;
    auto *creature = registry_.get<CreatureComponent>(entity);
    auto *experience = registry_.get<ExperienceComponent>(entity);
    if (!creature || !experience || !creature->species.valid())
        return 0;

    const Species &species = assets_.get(creature->species);
    const int cap = Experience::at(species.growth, Experience::kMaxLevel);
    const int before = experience->exp;
    experience->exp = before + std::min(amount, std::max(cap - before, 0)); // no int overflow past the cap
    const int added = experience->exp - before;
    if (added == 0)
        return 0;

    Vec2f where{0.f, 0.f};
    if (const auto *pos = registry_.get<PositionComponent>(entity))
        where = {pos->x, pos->y};
    events_.publish(ExperienceGained{entity, added, where});

    const int oldLevel = creature->level;
    while (creature->level < Experience::kMaxLevel &&
           experience->exp >= Experience::at(species.growth, creature->level + 1))
    {
        ++creature->level;
        events_.publish(LeveledUp{entity, creature->level, where});
    }
    if (creature->level == oldLevel)
        return added;

    const int level = creature->level;
    const CreatureStatValues stats = CreatureStats::at(species.base, level);
    if (auto *battleStats = registry_.get<StatsComponent>(entity))
    {
        battleStats->attack = stats.attack;
        battleStats->defense = stats.defense;
        battleStats->spAttack = stats.spAttack;
        battleStats->spDefense = stats.spDefense;
        battleStats->speed = stats.speed;
    }
    health_.setMax(entity, stats.maxHP);
    LOG_DEBUG(std::format("ProgressionService: entity {} reached level {} ({} exp)", entity.index, level,
                          experience->exp));
    return added;
}

int ProgressionService::toNextLevel(EntityID entity) const
{
    const auto *creature = registry_.get<CreatureComponent>(entity);
    const auto *experience = registry_.get<ExperienceComponent>(entity);
    if (!creature || !experience || !creature->species.valid() || creature->level >= Experience::kMaxLevel)
        return 0;
    const Species &species = assets_.get(creature->species);
    return std::max(0, Experience::at(species.growth, creature->level + 1) - experience->exp);
}
