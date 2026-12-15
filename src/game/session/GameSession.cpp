#include "game/session/GameSession.h"

#include <format>
#include <utility>

#include "engine/math/Rect.h"

#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/systems/CameraSystem.h"
#include "engine/logging/Logger.h"
#include "engine/time/FrameTime.h"
#include "game/core/GameConfig.h"
#include "game/ecs/animation/FloatingTextSystem.h"
#include "game/ecs/battle/CreatureComponent.h"
#include "game/ecs/health/HealthComponent.h"
#include "game/ecs/player/PlayerCarryOver.h"
#include "game/events/GameEvents.h"
#include "game/session/SceneSpawner.h"
#include "game/session/SessionContent.h"
#include "game/session/SessionSpatial.h"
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

GameSession::GameSession(const SessionDeps &deps, const std::string &sceneId, const std::string &spawn)
    : content_(deps.content), config_(deps.config), events_(deps.events),
      world_(deps.config.tileSize),
      navigation_(world_.getActiveMap(), world_.registry(), spatial_),
      inventory_(world_.registry(), deps.assets, deps.events, deps.config.tileSize),
      battles_(world_.registry(), deps.assets, deps.events, deps.random, deps.config),
      interactions_(world_.registry(), deps.assets, deps.events, inventory_, battles_, deps.presenter,
                    interactionFlags_),
      animation_(deps.assets),
      grantItem_(itemGrant()),
      changeMap_([this](const std::string &sceneId, const std::string &spawn) { requestMapChange(sceneId, spawn); }),
      ctx_{world_.registry(), world_.getActiveMap(), navigation_, spatial_, intent_, player_, camera_, deps.events, deps.config,
           deps.random, animation_, grantItem_, changeMap_, hits_, battles_, interactions_}
{
    buildSessionSchedule(scheduler_);
    logSessionSchedule(scheduler_);
    enterScene(sceneId, spawn, nullptr);
}

void GameSession::enterScene(const std::string &sceneId, const std::string &spawn, const PlayerCarryOver *carried)
{
    // Ids come from code and checked content, not player input: an unknown one
    // is a broken game state, fatal rather than a guessed fallback.
    const Scene *scene = content_.scenes.find(sceneId);
    if (!scene)
        throw EngineException(std::format("GameSession: unknown scene '{}'", sceneId));
    const auto at = scene->spawns.find(spawn);
    if (at == scene->spawns.end())
        throw EngineException(std::format("GameSession: scene '{}' has no spawn '{}'", sceneId, spawn));

    Registry &registry = world_.registry();
    world_.replaceMap(scene->map);
    SceneSpawner::spawnEntities(*scene, registry, content_.prefabs);
    sceneId_ = scene->id;
    LOG_INFO(std::format("Scene loaded: {} ({}x{}, {} entities)", scene->id, scene->map.getWidth(),
                         scene->map.getHeight(), scene->entities.size()));

    player_ = content_.prefabs.spawn(registry, content_.player, Vec2f{at->second.x, at->second.y});
    if (carried)
        applyPlayerCarryOver(registry, player_, *carried);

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
    // An attack takes the slot and aim of its press; a later press before the
    // next fixed step replaces them (B10).
    if (input.attackRequested)
    {
        intent_.attackRequested = true;
        intent_.attackSlot = input.attackSlot;
        intent_.aim = input.aim;
    }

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

void GameSession::requestMapChange(std::string sceneId, std::string spawn)
{
    pendingMapChange_ = MapChange{std::move(sceneId), std::move(spawn)};
}

void GameSession::popUp(EntityID owner, Vec2f ownerPosition, std::string text, Color color)
{
    FloatingTextSystem::spawn(world_.registry(), owner, ownerPosition, {0.f, -config_.tileSize * 0.5f},
                              std::move(text), color);
}

#ifdef ENGINE_DEBUG
bool GameSession::startDebugBattle()
{
    const Registry &registry = world_.registry();
    const auto *playerPos = registry.get<PositionComponent>(player_);
    if (!playerPos)
        return false;
    const float px = playerPos->x;
    const float py = playerPos->y;

    EntityID nearest{};
    bool found = false;
    float nearestDistSq = 0.f;
    registry.each<CreatureComponent, HealthComponent, PositionComponent>(
        [&](EntityID id, const CreatureComponent &, const HealthComponent &health, const PositionComponent &pos)
    {
        if (id == player_ || health.currentHP <= 0)
            return;
        const float dx = pos.x - px;
        const float dy = pos.y - py;
        const float distSq = dx * dx + dy * dy;
        if (!found || distSq < nearestDistSq)
        {
            nearest = id;
            nearestDistSq = distSq;
            found = true;
        }
    });
    if (!found)
    {
        LOG_DEBUG("GameSession: debug battle — no creature to fight");
        return false;
    }

    Result<void, BattleError> started = battles_.start({player_, nearest}, {});
    if (!started)
    {
        LOG_DEBUG(std::format("GameSession: debug battle refused — {}", describe(started.error())));
        return false;
    }
    return true;
}
#endif

void GameSession::applyMapChange(const MapChange &change)
{
    const PlayerCarryOver carried = takePlayerCarryOver(world_.registry(), player_);
    enterScene(change.sceneId, change.spawn, &carried);

    // A press that wasn't consumed yet belonged to the old map.
    intent_.interactRequested = false;
    intent_.jumpRequested = false;
    intent_.attackRequested = false;

    events_.publish(MapLoaded{change.sceneId, player_, camera_});
    LOG_DEBUG(std::format("GameSession: scene {} loaded, player {} camera {}", change.sceneId, player_.index,
                          camera_.index));
}
