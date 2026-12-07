#include "game/session/GameSession.h"

#include <SFML/Graphics/Rect.hpp>

#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/systems/CameraSystem.h"
#include "engine/logging/Logger.h"
#include "engine/time/FrameTime.h"
#include "game/assets/AssetPaths.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "game/ecs/animation/PmdClipResolver.h"
#include "game/ecs/factories/GameEntityFactory.h"
#include "game/ecs/factories/PlayerFactory.h"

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
    : config_(deps.config), random_(deps.random),
      entityFactory_(makeGameEntityFactory(deps.assets)),
      world_(deps.assets, entityFactory_, deps.config, mapsDirOrDefault(deps.mapsDir)),
      inventory_(world_.registry(), deps.assets, deps.events, deps.config.tileSize),
      animation_(deps.assets, PmdClipResolver::make(deps.assets)),
      grantItem_(itemGrant()),
      ctx_{world_.registry(), world_.getActiveMap(), intent_, player_, camera_, deps.events, deps.config,
           deps.random, animation_, grantItem_}
{
    buildSessionSchedule(scheduler_);
    logSessionSchedule(scheduler_);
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
    intent_.move = input.move;
    intent_.sprinting = input.sprinting;
    intent_.interactRequested = intent_.interactRequested || input.interactRequested;
    intent_.jumpRequested = intent_.jumpRequested || input.jumpRequested;

    scheduler_.runFrame(ctx_, frameTime);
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
