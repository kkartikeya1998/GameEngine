#pragma once

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "game/ecs/movement/FreeMovementComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"


#include "game/ecs/player/PlayerControlComponent.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/ecs/tbd/HealthComponent.h"
#include "engine/ecs/EntityFactory.h"

inline EntityID makePlayer(
    Registry &registry,
    const EntityFactory &entities,
    float x, float y,
    float movement_speed,   // px/s, GameConfig::playerSpeed
    float sprintMultiplier, // GameConfig::playerSprintMultiplier
    int maxHP = 100)
{
    EntityID id = registry.create();

    Result<void, AssetError> result =
        entities.populate(registry, id, "player", x, y, RenderLayer::Characters);
    if (!result)
    {
        // populate() already logged the failure at ERROR. Same policy as
        // makeWildPokemon: keep the entity usable with at least a position,
        // and continue.
        registry.add<PositionComponent>(id, x, y);
    }

    registry.add<VelocityComponent>(id);
    registry.add<DirectionComponent>(id, Direction::DOWN);
    registry.add<FreeMovementComponent>(id, movement_speed, sprintMultiplier);
    registry.add<MovementStateComponent>(id);
    registry.add<InventoryComponent>(id);
    registry.add<PlayerControlComponent>(id);
    registry.add<HealthComponent>(id, maxHP, maxHP);

    return id;
}