#include "pokemon_rpg/ecs/battle/CreatureRecord.h"

#include <cstddef>
#include <string>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/ecs/battle/CreatureStats.h"
#include "pokemon_rpg/ecs/battle/Experience.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::EntityID;
using engine::Registry;

CreatureRecord CreatureRecord::make(const AssetDatabase &assets, AssetHandle<Species> species, int level)
{
    const Species &data = assets.get(species);
    const CreatureStatValues values = CreatureStats::at(data.base, level);

    CreatureRecord record;
    record.creature = CreatureComponent{species, level};
    record.experience = ExperienceComponent{Experience::at(data.growth, level)};
    record.stats = StatsComponent{values.attack, values.defense, values.spAttack, values.spDefense, values.speed, {}};
    // Species::validate checked that the types and moves exist.
    for (std::size_t i = 0; i < data.types.size() && i < record.stats.types.size(); ++i)
        record.stats.types[i] = assets.handle<TypeInfo>(data.types[i]);
    record.health = HealthComponent{values.maxHP, values.maxHP};
    for (const std::string &move : data.moves)
        if (record.moves.count < record.moves.slots.size())
            record.moves.slots[record.moves.count++] = assets.handle<MoveMetadata>(move);
    return record;
}

std::optional<CreatureRecord> CreatureRecord::of(const Registry &registry, EntityID entity)
{
    const auto *creature = registry.get<CreatureComponent>(entity);
    const auto *experience = registry.get<ExperienceComponent>(entity);
    const auto *stats = registry.get<StatsComponent>(entity);
    const auto *health = registry.get<HealthComponent>(entity);
    const auto *moves = registry.get<MovesetComponent>(entity);
    if (!creature || !creature->species.valid() || !experience || !stats || !health || !moves)
        return std::nullopt;
    return CreatureRecord{*creature, *experience, *stats, *health, *moves};
}

void CreatureRecord::putOn(Registry &registry, EntityID entity) const
{
    registry.add<CreatureComponent>(entity, creature);
    registry.add<ExperienceComponent>(entity, experience);
    registry.add<StatsComponent>(entity, stats);
    registry.add<HealthComponent>(entity, health);
    registry.add<MovesetComponent>(entity, moves);
}

} // namespace pokemon_rpg
