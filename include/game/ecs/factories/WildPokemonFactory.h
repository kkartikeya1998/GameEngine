#pragma once

#include <unordered_set>
#include "engine/ecs/Registry.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"
#include "game/ecs/npc/WanderAIComponent.h"
#include "game/ecs/npc/WildSpawnComponent.h"
#include "game/ecs/npc/TileRestrictionComponent.h"
#include "engine/ecs/components/AnimationComponent.h"

inline EntityID makeWildPokemon(
    Registry &registry, int speciesId, int level, float x, float y,
    const EntityFactory &entities,
    float wanderSpeed, // GameConfig::wildPokemonSpeed
    std::unordered_set<TileCoord, TileCoordHash> allowedTiles = {})
{
    EntityID id = registry.create();
    std::string archetypeId = "species" + std::to_string(speciesId);

    Result<void, AssetError> result =
        entities.populate(registry, id, archetypeId, x, y, RenderLayer::Characters);

    if (!result)
    {
        // populate() already logged the specific failure (unknown
        // archetype). We still add PositionComponent so this entity
        // isn't left in the broken half-state the old catch() block
        // silently produced — MovementSystem, VelocityIntegrationSystem,
        // etc. all early-out on missing PositionComponent otherwise.
        registry.add<PositionComponent>(id, x, y);
    }

    registry.add<VelocityComponent>(id);
    registry.add<DirectionComponent>(id, Direction::DOWN);
    registry.add<MovementStateComponent>(id);
    registry.add<WanderAIComponent>(id).wanderSpeed = wanderSpeed;
    registry.add<WildSpawnComponent>(id, speciesId, level);
    // AnimationComponent added by populate() when the archetype
    // declares animation, or pmdAnimation via the game's field builder. species4 has
    // neither in species_metadatav2.json, so it gets no animation
    // player and AnimationSystem's view<> simply skips it — same as
    // any entity lacking the component today.

    if (!allowedTiles.empty())
        registry.add<TileRestrictionComponent>(id, std::move(allowedTiles));

    return id;
}