#include "pokemon_rpg/domain/progression/EvolutionService.h"

#include <algorithm>
#include <format>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureStats.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/events/ProgressionEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::EntityID;
using engine::EventBus;
using engine::Registry;

EvolutionService::EvolutionService(Registry &registry, HealthService &health, const AssetDatabase &assets,
                                   EventBus &events, FormApplyFn applyForm)
    : registry_(registry), health_(health), assets_(assets), events_(events), applyForm_(std::move(applyForm))
{
}

std::optional<EvolutionView> EvolutionService::prepare(EntityID entity) const
{
    if (!registry_.alive(entity))
        return std::nullopt;
    const auto *creature = registry_.get<CreatureComponent>(entity);
    if (!creature || !creature->species.valid())
        return std::nullopt;
    const Species &species = assets_.get(creature->species);
    if (!species.evolution || creature->level < species.evolution->level)
        return std::nullopt;
    // Species::validate checked that "into" names a species.
    const AssetHandle<Species> into = assets_.handle<Species>(species.evolution->into);
    if (!into.valid())
        return std::nullopt;
    return EvolutionView{entity, creature->species, into, species.name, assets_.get(into).name};
}

void EvolutionService::setWhite(EntityID entity, float white)
{
    if (!registry_.alive(entity))
        return;
    const float clamped = std::clamp(white, 0.f, 1.f);
    if (auto *flash = registry_.get<SpriteFlashComponent>(entity))
        flash->white = clamped;
    else
        registry_.add<SpriteFlashComponent>(entity, clamped);
}

void EvolutionService::showForm(EntityID entity, bool evolved)
{
    if (evolved)
    {
        if (const std::optional<EvolutionView> view = prepare(entity))
            applyForm_(entity, assets_.idOf(view->into));
        return;
    }
    if (!registry_.alive(entity))
        return;
    const auto *creature = registry_.get<CreatureComponent>(entity);
    if (creature && creature->species.valid())
    {
        const std::string id = assets_.idOf(creature->species); // copied: applyForm adds components
        applyForm_(entity, id);
    }
}

bool EvolutionService::commit(EntityID entity)
{
    const std::optional<EvolutionView> view = prepare(entity);
    if (!view)
        return false;

    const Species &into = assets_.get(view->into);
    auto *creature = registry_.get<CreatureComponent>(entity);
    creature->species = view->into;
    const int level = creature->level;

    const CreatureStatValues stats = CreatureStats::at(into.base, level);
    if (auto *battleStats = registry_.get<StatsComponent>(entity))
    {
        battleStats->attack = stats.attack;
        battleStats->defense = stats.defense;
        battleStats->spAttack = stats.spAttack;
        battleStats->spDefense = stats.spDefense;
        battleStats->speed = stats.speed;
        battleStats->types = {};
        for (std::size_t i = 0; i < into.types.size() && i < battleStats->types.size(); ++i)
            battleStats->types[i] = assets_.handle<TypeInfo>(into.types[i]);
    }
    health_.setMax(entity, stats.maxHP);

    // Last: the form adds components, which may move the ones read above.
    applyForm_(entity, assets_.idOf(view->into));
    registry_.remove<SpriteFlashComponent>(entity);

    events_.publish(Evolved{entity, view->from, view->into});
    LOG_INFO(std::format("EvolutionService: {} evolved into {} (entity {}, level {})", view->fromName,
                         view->intoName, entity.index, level));
    return true;
}

void EvolutionService::cancel(EntityID entity)
{
    if (!registry_.alive(entity))
        return;
    showForm(entity, false);
    registry_.remove<SpriteFlashComponent>(entity);
}

} // namespace pokemon_rpg
