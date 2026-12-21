#include "pokemon_rpg/domain/progression/ProgressionService.h"

#include <algorithm>
#include <cmath>
#include <format>
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/domain/progression/IEvolutionPresenter.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureStats.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

ProgressionService::ProgressionService(Registry &registry, HealthService &health, EvolutionService &evolution,
                                       IEvolutionPresenter &presenter, const AssetDatabase &assets, EventBus &events,
                                       const GameConfig &config)
    : registry_(registry), health_(health), evolution_(evolution), presenter_(presenter), assets_(assets),
      events_(events), config_(config)
{
    subs_.add(events.subscribe<OpponentDefeated>([this](const OpponentDefeated &defeated)
    {
        if (!(defeated.wild || defeated.team) || !defeated.species.valid())
            return;
        const Species &opponent = assets_.get(defeated.species);
        const float scaled = static_cast<float>(Experience::yield(opponent.baseExp, defeated.level)) *
                             config_.experience.scale;
        (void)grant(defeated.player, std::max(1, static_cast<int>(std::floor(scaled)))); // 0 without exp to gain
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
    {
        markIfReady(entity);
        return added;
    }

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
    markIfReady(entity);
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

void ProgressionService::markIfReady(EntityID entity)
{
    if (evolution_.prepare(entity) && !isPending(entity))
        pending_.push_back(entity);
}

void ProgressionService::checkAgain(EntityID entity)
{
    std::erase(pending_, entity);
    markIfReady(entity);
}

bool ProgressionService::isPending(EntityID entity) const
{
    return std::ranges::find(pending_, entity) != pending_.end();
}

void ProgressionService::update(bool busy)
{
    if (busy || evolving_)
        return;
    while (!pending_.empty())
    {
        const EntityID entity = pending_.front();
        pending_.erase(pending_.begin());
        const std::optional<EvolutionView> view = evolution_.prepare(entity);
        if (!view)
            continue; // gone, or no longer able to evolve
        evolving_ = true;
        // The session (and this service) may be gone by then: the guard does nothing.
        presenter_.showEvolution(evolution_, *view, token_.guard([this](bool) { evolving_ = false; }));
        return; // one at a time
    }
}

} // namespace pokemon_rpg
