#pragma once
#include <optional>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// CreatureRecord — a Pokemon without an entity (wild_pokemon WP07, D216): what
// it is, not how it looks (its species' form) or where it stands. Those who wait
// in the player's team are records (PartyComponent), and the "creature"
// component makes its entity's components from one.
// ---------------------------------------------------------------------------
struct CreatureRecord
{
    CreatureComponent creature;
    ExperienceComponent experience;
    StatsComponent stats;
    HealthComponent health;
    MovesetComponent moves;

    // One of `species` (valid) at `level`: at the start of the level, with its
    // stats and types, full health and the species' moves.
    static CreatureRecord make(const engine::AssetDatabase &assets, engine::AssetHandle<Species> species, int level);

    // A copy of what `entity` is; nothing if it lacks one of the five or has no species.
    static std::optional<CreatureRecord> of(const engine::Registry &registry, engine::EntityID entity);

    // Makes `entity` this Pokemon: replaces the five components, or adds them. Its
    // look stays as it is; that is the caller's to change (FormApplyFn).
    void putOn(engine::Registry &registry, engine::EntityID entity) const;
};

} // namespace pokemon_rpg
