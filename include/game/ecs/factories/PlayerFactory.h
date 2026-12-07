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

// The player state that survives a map change (D23): taken from the old
// player before the registry is cleared, given to the new one at creation.
struct PlayerCarryOver
{
    InventoryComponent inventory;
    HealthComponent health;
};

// Copies the carried state of `player`. Components it lacks stay default.
inline PlayerCarryOver takePlayerCarryOver(Registry &registry, EntityID player)
{
    PlayerCarryOver carry;
    if (const auto *inventory = registry.get<InventoryComponent>(player))
        carry.inventory = *inventory;
    if (const auto *health = registry.get<HealthComponent>(player))
        carry.health = *health;
    return carry;
}

// `carried`, when given, replaces the fresh inventory and health.
inline EntityID makePlayer(
    Registry &registry,
    const EntityFactory &entities,
    float x, float y,
    float movement_speed,   // px/s, GameConfig::playerSpeed
    float sprintMultiplier, // GameConfig::playerSprintMultiplier
    const PlayerCarryOver *carried = nullptr,
    int maxHP = 100)        // ignored when `carried` is given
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
    registry.add<PlayerControlComponent>(id);
    if (carried)
    {
        registry.add<InventoryComponent>(id, carried->inventory);
        registry.add<HealthComponent>(id, carried->health);
    }
    else
    {
        registry.add<InventoryComponent>(id);
        registry.add<HealthComponent>(id, maxHP, maxHP);
    }

    return id;
}