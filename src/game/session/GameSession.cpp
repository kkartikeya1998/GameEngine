#include "game/session/GameSession.h"

#include <format>

#include "engine/math/Rect.h"

#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/systems/CameraSystem.h"
#include "engine/logging/Logger.h"
#include "engine/time/FrameTime.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "game/ecs/animation/PmdClipResolver.h"
#include "game/ecs/factories/GameEntityFactory.h"
#include "game/ecs/factories/PlayerFactory.h"
#include "game/events/GameEvents.h"
#include "game/session/MapSpawner.h"
#include "game/session/SessionSpatial.h"
#include "game/world/MapParser.h"
#include "engine/utility/EngineExceptions.h"

namespace
{
    // World bounds (pixels) the gameplay camera is clamped to.
    FloatRect mapWorldBounds(const Map &map)
    {
        return FloatRect{{0.f, 0.f},
                             {static_cast<float>(map.getWidth()) * map.getTileSize(),
                              static_cast<float>(map.getHeight()) * map.getTileSize()}};
    }
}

GameSession::GameSession(const SessionDeps &deps, int mapId, std::optional<SpawnPoint> spawn)
    : assets_(deps.assets), config_(deps.config), random_(deps.random), events_(deps.events),
      entityFactory_(makeGameEntityFactory(deps.assets)),
      catalog_(deps.maps),
      world_(deps.config.tileSize),
      navigation_(world_.getActiveMap(), world_.registry(), spatial_),
      inventory_(world_.registry(), deps.assets, deps.events, deps.config.tileSize),
      interactions_(world_.registry(), deps.assets, deps.events, inventory_, deps.presenter, interactionFlags_),
      animation_(deps.assets, PmdClipResolver::make(deps.assets)),
      grantItem_(itemGrant()),
      ctx_{world_.registry(), world_.getActiveMap(), navigation_, spatial_, intent_, player_, camera_, deps.events, deps.config,
           deps.random, animation_, grantItem_, interactions_}
{
    buildSessionSchedule(scheduler_);
    logSessionSchedule(scheduler_);
    loadMapAndSpawn(mapId, spawn, nullptr);
}

MapDescription GameSession::describeMap(int mapId) const
{
    LOG_INFO(std::format("Loading map ID: {}", mapId));
    const std::filesystem::path *path = catalog_.find(mapId);
    if (!path)
    {
        // Map ids come from code and content, not player input: an unknown one is a
        // broken game state, fatal rather than a guessed fallback map.
        LOG_ERROR(std::format("Map ID {} not found in the map catalog", mapId));
        throw EngineException(std::format("GameSession: map id {} not found", mapId));
    }

    Result<MapDescription, AssetError> parsed = MapParser::parseFile(*path);
    if (!parsed)
        throw EngineException(std::format("GameSession: cannot load map {} — {}", mapId, parsed.error().toString()));
    return std::move(parsed).value();
}

void GameSession::loadMapAndSpawn(int mapId, std::optional<SpawnPoint> requested, const PlayerCarryOver *carried)
{
    // Parse first: a bad map throws before the registry or map change.
    const MapDescription map = describeMap(mapId);
    world_.replaceMap(MapSpawner::buildMap(map, assets_, config_.tileSize));
    MapSpawner::spawnEntities(map, world_.registry(), assets_, entityFactory_, config_.wildPokemonSpeed, random_);
    LOG_INFO(std::format("Map loaded: {} ({}x{})", map.source, map.width, map.height));

    mapId_ = mapId;
    const SpawnPoint spawn = requested.value_or(map.spawn.value_or(kFallbackSpawn));

    Registry &registry = world_.registry();
    player_ = makePlayer(registry, entityFactory_, spawn.x, spawn.y, config_.playerSpeed,
                         config_.playerSprintMultiplier, carried);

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

    // The next fixed step rebuilds it anyway; done here too so the index never
    // describes the previous map's entities.
    SessionSpatial::rebuild(spatial_, registry, world_.getActiveMap());
}

void GameSession::tick(const FrameTime &frameTime, const PlayerControlComponent &input)
{
    intent_.move = input.move;
    intent_.sprinting = input.sprinting;
    intent_.interactRequested = intent_.interactRequested || input.interactRequested;
    intent_.jumpRequested = intent_.jumpRequested || input.jumpRequested;

    scheduler_.runFrame(ctx_, frameTime);

    if (pendingMapChange_)
    {
        const MapChange change = *pendingMapChange_;
        pendingMapChange_.reset(); // before loading: a throwing load must not retry every frame
        applyMapChange(change);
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

void GameSession::requestMapChange(int mapId, std::optional<SpawnPoint> spawn)
{
    pendingMapChange_ = MapChange{mapId, spawn};
}

void GameSession::applyMapChange(const MapChange &change)
{
    const PlayerCarryOver carried = takePlayerCarryOver(world_.registry(), player_);
    loadMapAndSpawn(change.mapId, change.spawn, &carried);

    // A press that wasn't consumed yet belonged to the old map.
    intent_.interactRequested = false;
    intent_.jumpRequested = false;

    events_.publish(MapLoaded{change.mapId, player_, camera_});
    LOG_DEBUG(std::format("GameSession: map {} loaded, player {} camera {}", change.mapId, player_.index,
                          camera_.index));
}
