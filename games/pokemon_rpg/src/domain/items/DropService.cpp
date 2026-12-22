#include "pokemon_rpg/domain/items/DropService.h"

#include <format>
#include <optional>
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/logging/Logger.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/interaction/DropBounce.h"
#include "pokemon_rpg/ecs/interaction/DroppedComponent.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/ecs/movement/FreeSpot.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/world/INavigationQuery.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::CollisionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::PrefabLibrary;
using engine::Random;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;

DropService::DropService(Registry &registry, SpatialIndex &spatial, const INavigationQuery &navigation,
                         const PrefabLibrary &prefabs, const AssetDatabase &assets, EventBus &events, Random &random,
                         const GameConfig &config)
    : registry_(registry), spatial_(spatial), navigation_(navigation), prefabs_(prefabs), assets_(assets),
      random_(random), config_(config)
{
    subs_.add(events.subscribe<OpponentDefeated>([this](const OpponentDefeated &defeated) { onDefeated(defeated); }));
}

void DropService::onDefeated(const OpponentDefeated &defeated)
{
    // A map change clears the registry: the player it names is gone with the old map.
    if (!registry_.alive(defeated.player) || !defeated.position)
        return;
    if (defeated.wild || defeated.leader)
    {
        if (!defeated.species.valid())
            return;
        for (const ItemDrop &entry : assets_.get(defeated.species).drops)
            if (rolls(entry.chance))
                drop(entry.item, entry.quantity, *defeated.position, defeated.player);
    }
    else if (defeated.team && config_.teamDrops.enabled() && rolls(config_.teamDrops.chance))
        drop(config_.teamDrops.item, config_.teamDrops.perLevel * defeated.level, *defeated.position, defeated.player);
}

bool DropService::rolls(float chance)
{
    return chance >= 1.f || random_.uniform(0.f, 1.f) < chance;
}

void DropService::drop(const std::string &item, int quantity, Vec2f at, EntityID player)
{
    const auto spawned = prefabs_.spawn(registry_, prefabOf(item), at);
    if (!spawned.ok())
    {
        LOG_WARNING("DropService: " + spawned.error().toString()); // checkDrops lets none through
        return;
    }
    const EntityID id = spawned.value();
    auto *worldItem = registry_.get<WorldItemComponent>(id);
    const auto *collider = registry_.get<CollisionComponent>(id);
    if (!worldItem || !collider)
    {
        LOG_WARNING(std::format("DropService: prefabs/{} can't be picked up", prefabOf(item)));
        registry_.destroy(id);
        return;
    }
    worldItem->quantity = quantity;

    // Asked as the player, who is to fetch it: it isn't in its own way, and in a
    // battle's field the edge keeps a fighter in, but anyone else out.
    const std::optional<Vec2f> spot = FreeSpot::nearest(navigation_, *collider, at, player, Traversal::Walking,
                                                        kReachTiles * config_.tileSize);
    if (!spot)
    {
        LOG_DEBUG(std::format("DropService: no free spot near ({}, {}) for '{}': nothing is dropped", at.x, at.y, item));
        registry_.destroy(id);
        return;
    }
    auto *position = registry_.get<PositionComponent>(id);
    position->x = spot->x;
    position->y = spot->y;
    spatial_.insert(id, collider->resolve(spot->x, spot->y));
    registry_.add<DroppedComponent>(id);
    registry_.add<DropBounceComponent>(id);
    LOG_DEBUG(std::format("DropService: {} x{} at ({}, {})", item, quantity, spot->x, spot->y));
}

} // namespace pokemon_rpg
