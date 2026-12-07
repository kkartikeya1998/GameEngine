#include "game/session/GameSession.h"

#include <SFML/Graphics/Rect.hpp>

#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/systems/CameraSystem.h"
#include "engine/ecs/systems/DirectionSystem.h"
#include "engine/ecs/systems/VelocityIntegrationSystem.h"
#include "engine/logging/Logger.h"
#include "engine/math/AABB.h"
#include "engine/time/FrameTime.h"
#include "game/assets/AssetPaths.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "game/ecs/animation/FloatingTextSystem.h"
#include "game/ecs/animation/MovementAnimationSystem.h"
#include "game/ecs/animation/PmdClipResolver.h"
#include "game/ecs/collision/CollisionSystem.h"
#include "game/ecs/factories/GameEntityFactory.h"
#include "game/ecs/factories/PlayerFactory.h"
#include "game/ecs/interaction/InteractionSystem.h"
#include "game/ecs/interaction/ItemPickupSystem.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"
#include "game/ecs/movement/MovementSystem.h"
#include "game/ecs/npc/CreatureAISystem.h"
#include "game/ecs/npc/WanderAIComponent.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "game/ecs/tbd/LifetimeSystem.h"

namespace
{
    // World bounds (pixels) the gameplay camera is clamped to.
    sf::FloatRect mapWorldBounds(const Map &map)
    {
        return sf::FloatRect{{0.f, 0.f},
                             {static_cast<float>(map.getWidth()) * map.getTileSize(),
                              static_cast<float>(map.getHeight()) * map.getTileSize()}};
    }

    std::filesystem::path mapsDirOrDefault(const std::filesystem::path &mapsDir)
    {
        return mapsDir.empty() ? Assets::MAPS : mapsDir;
    }
}

GameSession::GameSession(const SessionDeps &deps, int mapId, SpawnPoint spawn)
    : events_(deps.events), config_(deps.config), random_(deps.random),
      entityFactory_(makeGameEntityFactory(deps.assets)),
      world_(deps.assets, entityFactory_, deps.config, mapsDirOrDefault(deps.mapsDir)),
      inventory_(world_.registry(), deps.assets, deps.events, deps.config.tileSize),
      animation_(deps.assets, PmdClipResolver::make(deps.assets))
{
    world_.loadMap(mapId, random_);
    spawnPlayerAndCamera(spawn);
}

void GameSession::spawnPlayerAndCamera(SpawnPoint spawn)
{
    Registry &registry = world_.registry();
    player_ = makePlayer(registry, entityFactory_, spawn.x, spawn.y, config_.playerSpeed,
                         config_.playerSprintMultiplier);

    camera_ = registry.create();
    auto &cam = registry.add<CameraComponent>(camera_);
    // D2: 8 x 4.5 tiles at 1024x576, so the camera has the window's 16:9 aspect.
    cam.viewWidth = config_.cameraViewWidth();
    cam.viewHeight = config_.cameraViewHeight();
    cam.followTarget = player_;

    // Center on the player now, so the first rendered frame isn't a flash at
    // the world origin before the first tick.
    if (auto *pos = registry.get<PositionComponent>(player_))
        CameraSystem::update(*pos, mapWorldBounds(world_.getActiveMap()), cam);
}

void GameSession::tick(const FrameTime &frameTime, const PlayerControlComponent &input)
{
    // Variable dt for now; S11 moves simulation to fixed steps on the scheduler.
    const float dt = static_cast<float>(frameTime.dt);
    Registry &registry = world_.registry();
    const Map &map = world_.getActiveMap();

    MovementSystem::update(registry, player_, map, dt,
                           [this, &registry](const AABB &box)
                           { return CollisionSystem::isAreaBlocked(registry, box, player_); },
                           &input);

    checkItemPickups();
    InteractionSystem::Update(registry, player_, events_, input);

    CreatureAISystem::update(registry, config_, random_, dt);

    // Runs once, after both player and AI velocities are finalized for
    // this frame, so it resolves full 8-way facing for everyone —
    // including diagonal wander movement — instead of running too early
    // and being overwritten (or missing AI velocity entirely).
    DirectionSystem::update(registry);

    for (EntityID id : registry.view<WanderAIComponent>())
    {
        MovementSystem::update(registry, id, map, dt,
                               [&registry, id](const AABB &box)
                               { return CollisionSystem::isAreaBlocked(registry, box, id); });
    }

    MovementAnimationSystem::update(registry);
    FloatingTextSystem::update(registry);
    LifetimeSystem::update(registry, dt);

    VelocityIntegrationSystem::update<MovementStateComponent>(registry, dt);
    // Clip selection (MovementAnimationSystem) ran above; this plays it.
    animation_.update(registry, dt);

    if (auto *pos = registry.get<PositionComponent>(player_))
    {
        if (auto *cam = registry.get<CameraComponent>(camera_))
            CameraSystem::update(*pos, mapWorldBounds(map), *cam);
    }
}

ItemGrantFn GameSession::itemGrant()
{
    return [this](EntityID owner, const std::string &itemId, int quantity)
    {
        Result<int, InventoryError> granted = inventory_.grant(owner, itemId, quantity);
        if (!granted)
            LOG_DEBUG("GameSession: grant refused — " + granted.error().toString());
        return granted.ok();
    };
}

void GameSession::changeMap(int mapId, SpawnPoint spawn)
{
    world_.loadMap(mapId, random_);
    spawnPlayerAndCamera(spawn);
}

void GameSession::checkItemPickups()
{
    Registry &registry = world_.registry();
    auto *playerPos = registry.get<PositionComponent>(player_);
    if (!playerPos)
        return;
    auto *playerCol = registry.get<CollisionComponent>(player_);
    AABB playerBox = playerCol ? playerCol->resolve(playerPos->x, playerPos->y)
                               : AABB{playerPos->x, playerPos->y, 0.f, 0.f};

    const ItemGrantFn grant = itemGrant();
    for (EntityID id : registry.view<WorldItemComponent, PositionComponent>())
    {
        auto *itemPos = registry.get<PositionComponent>(id);
        auto *itemCol = registry.get<CollisionComponent>(id);
        AABB itemBox = itemCol ? itemCol->resolve(itemPos->x, itemPos->y)
                               : AABB{itemPos->x, itemPos->y, config_.tileSize, config_.tileSize};

        if (playerBox.intersects(itemBox))
            ItemPickupSystem::pickup(registry, grant, player_, id);
    }
}
