#include "game/ecs/factories/PlayerFactory.h"

#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "game/ecs/movement/FreeMovementComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"
#include "game/ecs/player/PlayerControlComponent.h"

PlayerCarryOver takePlayerCarryOver(Registry &registry, EntityID player)
{
    PlayerCarryOver carry;
    if (const auto *inventory = registry.get<InventoryComponent>(player))
        carry.inventory = *inventory;
    if (const auto *health = registry.get<HealthComponent>(player))
        carry.health = *health;
    return carry;
}

void applyPlayerCarryOver(Registry &registry, EntityID player, const PlayerCarryOver &carried)
{
    registry.add<InventoryComponent>(player, carried.inventory);
    registry.add<HealthComponent>(player, carried.health);
}

EntityID makePlayer(
    Registry &registry,
    const EntityFactory &entities,
    float x, float y,
    float movement_speed,
    float sprintMultiplier,
    const PlayerCarryOver *carried,
    int maxHP)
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
        applyPlayerCarryOver(registry, id, *carried);
    else
    {
        registry.add<InventoryComponent>(id);
        registry.add<HealthComponent>(id, maxHP, maxHP);
    }

    return id;
}
