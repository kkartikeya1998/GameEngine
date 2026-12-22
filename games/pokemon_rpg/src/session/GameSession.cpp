#include "pokemon_rpg/session/GameSession.h"

#include <format>
#include <utility>

#include "engine/math/Rect.h"

#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/systems/CameraSystem.h"
#include "engine/logging/Logger.h"
#include "engine/time/FrameTime.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/graphics/MoveEffectSystem.h"
#include "pokemon_rpg/ecs/movement/FreeSpot.h"
#include "pokemon_rpg/ecs/player/PlayerCarryOver.h"
#include "pokemon_rpg/events/WorldEvents.h"
#include "pokemon_rpg/session/SceneSpawner.h"
#include "pokemon_rpg/session/SessionContent.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "engine/utility/EngineExceptions.h"

namespace pokemon_rpg
{
using engine::AssetHandle;
using engine::CameraComponent;
using engine::CameraView;
using engine::Color;
using engine::EngineException;
using engine::EntityID;
using engine::FloatRect;
using engine::FrameTime;
using engine::PositionComponent;
using engine::Registry;
using engine::Result;
using engine::Vec2f;
namespace CameraSystem = engine::CameraSystem;

namespace
{
    // World bounds (pixels) the gameplay camera is clamped to.
    FloatRect mapWorldBounds(const Map &map)
    {
        return FloatRect{{0.f, 0.f},
                             {static_cast<float>(map.getWidth()) * map.getTileSize(),
                              static_cast<float>(map.getHeight()) * map.getTileSize()}};
    }

    // Sets the flag for as long as it lives, so also if a system throws: left on,
    // the world would stand still.
    struct OverlayGuard
    {
        explicit OverlayGuard(bool &flag) : flag_(flag) { flag_ = true; }
        ~OverlayGuard() { flag_ = false; }
        OverlayGuard(const OverlayGuard &) = delete;
        OverlayGuard &operator=(const OverlayGuard &) = delete;
        bool &flag_; // the session's SessionContext; the guard lives inside tickUnderOverlay
    };
}

GameSession::GameSession(const SessionDeps &deps, const std::string &sceneId, const std::string &spawn)
    : content_(deps.content), config_(deps.config), events_(deps.events),
      world_(deps.config.tileSize),
      navigation_(world_.getActiveMap(), world_.registry(), spatial_, &battleBounds_),
      health_(world_.registry()),
      inventory_(world_.registry(), health_, deps.assets, deps.events, deps.config.tileSize),
      battleStage_(world_.registry(), spatial_, navigation_, battleBounds_, health_, deps.content, deps.config.tileSize),
      evolution_(world_.registry(), health_, deps.assets, deps.events,
                 [this](EntityID entity, const std::string &speciesId) { applyForm(entity, speciesId); }),
      progression_(world_.registry(), health_, evolution_, deps.evolutionPresenter, deps.assets, deps.events,
                   deps.config),
      party_(world_.registry(), health_, progression_, deps.assets, deps.events,
             [this](EntityID entity, const std::string &speciesId) { applyForm(entity, speciesId); }),
      battles_(world_.registry(), health_, deps.assets, deps.events, deps.random, deps.config, battleStage_, &party_),
      drops_(world_.registry(), spatial_, navigation_, deps.content.prefabs, deps.assets, deps.events, deps.random,
             deps.config),
      capture_(world_.registry(), inventory_, party_, battles_, deps.content.prefabs, deps.events, deps.config),
      interactions_(world_.registry(), deps.assets, deps.events, inventory_, battles_, deps.presenter,
                    interactionFlags_),
      animation_(deps.assets),
      grantItem_(itemGrant()),
      changeMap_([this](const std::string &sceneId, const std::string &spawn) { requestMapChange(sceneId, spawn); }),
      ctx_{world_.registry(), world_.getActiveMap(), navigation_, spatial_, input_.pending(), player_, camera_, deps.events, deps.config,
           deps.random, animation_, grantItem_, changeMap_, hits_, battles_, interactions_, progression_, capture_, deps.assets}
{
    logSessionSchedule(scheduler_, buildSessionSchedule(scheduler_));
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
    battleStage_.forget(); // now, not at MapLoaded: the old field's edge would count for applyForm below
    SceneSpawner::spawnEntities(*scene, registry, content_.prefabs);
    sceneId_ = scene->id;
    LOG_INFO(std::format("Scene loaded: {} ({}x{}, {} entities)", scene->id, scene->map.getWidth(),
                         scene->map.getHeight(), scene->entities.size()));

    player_ = content_.prefabs.spawn(registry, content_.player, Vec2f{at->second.x, at->second.y});
    bool otherForm = false; // than the prefab's
    if (carried)
    {
        const auto *spawned = registry.get<CreatureComponent>(player_);
        const AssetHandle<Species> prefabSpecies = spawned ? spawned->species : AssetHandle<Species>{};
        applyPlayerCarryOver(registry, player_, *carried);
        otherForm =
            carried->creature && carried->creature->species.valid() && carried->creature->species != prefabSpecies;
    }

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

    // An evolved player respawns as its evolved self (docs/06_exp_evo §4), and another
    // of the team as itself. After the rebuild: applyForm checks the new box against this scene.
    if (otherForm)
        evolution_.showForm(player_, false);
}

void GameSession::tick(const FrameTime &frameTime)
{
    scheduler_.runFrame(ctx_, frameTime);

    if (pendingMapChange_)
    {
        const MapChange change = *pendingMapChange_;
        pendingMapChange_.reset(); // before loading: a throwing load must not retry every frame
        applyMapChange(change);
    }
}

void GameSession::tick(const FrameTime &frameTime, const ActorIntentComponent &input)
{
    steer(input);
    tick(frameTime);
}

std::optional<CameraView> GameSession::cameraView() const
{
    const auto *cam = world_.registry().get<CameraComponent>(camera_);
    if (!cam)
        return std::nullopt;
    return CameraView{cam->centerX, cam->centerY, cam->viewWidth, cam->viewHeight};
}

void GameSession::tickUnderOverlay(const FrameTime &frameTime)
{
    if (battles_.isRunning())
        return;
    const OverlayGuard guard(ctx_.underOverlay);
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

void GameSession::requestMapChange(std::string sceneId, std::string spawn)
{
    pendingMapChange_ = MapChange{std::move(sceneId), std::move(spawn)};
}

void GameSession::popUp(EntityID owner, Vec2f ownerPosition, std::string text, Color color,
                        FloatingTextSystem::Style style, std::optional<float> height)
{
    FloatingTextSystem::spawn(world_.registry(), owner, ownerPosition,
                              {0.f, -height.value_or(config_.tileSize * 0.5f)},
                              std::move(text), color, style);
}

void GameSession::mark(EntityID owner, Vec2f offset, std::string text, Color color, float seconds)
{
    Registry &registry = world_.registry();
    const auto *pos = registry.get<PositionComponent>(owner);
    if (!pos)
        return;
    const Vec2f at{pos->x, pos->y}; // copied: spawning may move the Position pool
    FloatingTextSystem::spawnMarker(registry, owner, at, offset, std::move(text), color, seconds);
}

void GameSession::showHit(AssetHandle<MoveMetadata> move, Vec2f at)
{
    MoveEffectSystem::hit(world_.registry(), ctx_.assets, move, at);
}

Result<void, LeadError> GameSession::changeLeader(std::size_t index)
{
    if (battles_.isRunning())
        return Result<void, LeadError>::Err(LeadError::InBattle);
    if (interactions_.isRunning())
        return Result<void, LeadError>::Err(LeadError::InScript);
    return party_.lead(player_, index);
}

void GameSession::teachPlayer(std::span<const std::string_view> moves)
{
    MovesetComponent known;
    for (const std::string_view id : moves)
        if (const std::string name{id}; known.count < known.slots.size() && ctx_.assets.find<MoveMetadata>(name))
            known.slots[known.count++] = ctx_.assets.handle<MoveMetadata>(name);
    if (auto *moveset = world_.registry().get<MovesetComponent>(player_); moveset && known.count > 0)
        *moveset = known;
}

void GameSession::applyForm(EntityID entity, const std::string &speciesId)
{
    const auto form = content_.forms.find(speciesId);
    if (form == content_.forms.end())
    {
        // SessionContent::checkEvolutions requires a form for every species in a chain.
        LOG_WARNING(std::format("GameSession: species '{}' has no form; the look stays", speciesId));
        return;
    }
    Registry &registry = world_.registry();
    content_.prefabs.apply(registry, entity, form->second);
    // A larger or shifted collider may overlap something where the entity
    // stands, and MovementSystem refuses every step that keeps an overlap: move
    // it to the nearest free spot within a tile (E09).
    if (FreeSpot::settle(registry, entity, navigation_, config_.tileSize))
        LOG_DEBUG(std::format("GameSession: entity {} moved out of an overlap after its form changed", entity.index));
    SessionSpatial::reindex(spatial_, registry, entity, config_.tileSize);
}

void GameSession::applyMapChange(const MapChange &change)
{
    // The running battle, if any, is aborted with the old map and can't do it: nobody
    // arrives with 0 HP, or with the team in another order (D218).
    if (battles_.isRunning())
    {
        party_.recover(player_, false);
        party_.backInOrder(player_);
    }
    const PlayerCarryOver carried = takePlayerCarryOver(world_.registry(), player_);
    enterScene(change.sceneId, change.spawn, &carried);

    // A press that wasn't consumed yet belonged to the old map.
    input_.pending().clearPresses();

    events_.publish(MapLoaded{change.sceneId, player_, camera_});
    LOG_DEBUG(std::format("GameSession: scene {} loaded, player {} camera {}", change.sceneId, player_.index,
                          camera_.index));
}

} // namespace pokemon_rpg
