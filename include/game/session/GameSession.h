#pragma once

#include <filesystem>
#include <optional>

#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/events/EventBus.h"
#include "game/domain/inventory/InventoryService.h"
#include "game/ecs/factories/PlayerFactory.h"
#include "game/ecs/inventory/ItemGrant.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "game/session/SessionContext.h"
#include "game/session/SessionSchedule.h"
#include "game/world/SpawnPoint.h"
#include "game/world/World.h"

struct FrameTime;
struct GameConfig;
class Random;

// What a session needs from outside. Everything referenced is owned by
// PokemonGame (events, config, random) or the engine (assets, immutable after
// finalize()), all of which outlive every state and so every session.
struct SessionDeps
{
    const AssetDatabase &assets;
    EventBus &events;
    const GameConfig &config;
    Random &random;
    // Folder scanned for map JSON. Empty means the game's maps folder;
    // tests pass a fixture folder.
    std::filesystem::path mapsDir{};
};

// ---------------------------------------------------------------------------
// GameSession — one gameplay session: the world (registry + map), the player
// and camera entities, the inventory service and the system schedule.
// Constructed ⇒ playable: the constructor loads the map and spawns the player
// and camera. Owned by GameplayState (created in OnEnter, reset in OnExit).
//
// Not yet here: InteractionManager stays in GameplayState until S14, because
// it pushes states (it needs the state machine and includes state/ headers).
// The session has no event subscriptions yet; InteractionManager owns its own.
//
// Map changes are requested and applied at the end of tick (requestMapChange),
// then published as MapLoaded. A spawn is the requested one, else the map
// JSON's "spawn", else kFallbackSpawn (D23).
// ---------------------------------------------------------------------------
class GameSession
{
public:
    // spawn: see the class comment (nullopt = the map's spawn or the fallback).
    GameSession(const SessionDeps &deps, int mapId, std::optional<SpawnPoint> spawn = std::nullopt);

    // itemGrant() and InventoryService capture `this` / the registry.
    GameSession(const GameSession &) = delete;
    GameSession &operator=(const GameSession &) = delete;
    GameSession(GameSession &&) = delete;
    GameSession &operator=(GameSession &&) = delete;

    // Stores the frame's input as the player intent (presses are kept until a
    // fixed step consumes them), then runs the schedule (SessionSchedule.h):
    // simulation frameTime.fixedSteps times with fixedDt, presentation once.
    // Then applies a pending map change, if any.
    void tick(const FrameTime &frameTime, const PlayerControlComponent &input);

    // Read access for rendering and overlays. Registry has no const view/get
    // yet (S27), so world() is non-const; callers outside the session only read.
    World &world() { return world_; }
    const Map &activeMap() const { return world_.getActiveMap(); }
    int mapId() const { return mapId_; }
    EntityID player() const { return player_; }
    EntityID camera() const { return camera_; }
    InventoryService &inventory() { return inventory_; }

    // InventoryService::grant as an ItemGrantFn for ecs code (D14). Bound to
    // this session: don't call it after the session is destroyed.
    ItemGrantFn itemGrant();

    // Asks for mapId to replace the current map at the end of the next tick,
    // after its systems ran, so nothing that holds the session's services or
    // ids mid-frame sees them change (ARCHITECTURE 7.3). Then the registry is
    // cleared (every EntityID dies), mapId is loaded, a new player (keeping
    // the old one's inventory and health, D23) and camera are spawned, unheld
    // input presses are dropped, and MapLoaded{mapId, player(), camera()} is
    // published. A later request in the same frame replaces an earlier one.
    // An unknown mapId throws EngineException from that tick.
    void requestMapChange(int mapId, std::optional<SpawnPoint> spawn = std::nullopt);
    bool mapChangePending() const { return pendingMapChange_.has_value(); }

    // The registered systems, for inspection (tests, logging).
    const SessionScheduler &schedule() const { return scheduler_; }

private:
    struct MapChange
    {
        int mapId;
        std::optional<SpawnPoint> spawn;
    };

    // Loads mapId (clearing the registry) and spawns the player and camera.
    void loadMapAndSpawn(int mapId, std::optional<SpawnPoint> spawn, const PlayerCarryOver *carried);
    void applyMapChange(const MapChange &change);

    // Outlive the session (see SessionDeps).
    const GameConfig &config_;
    Random &random_;
    EventBus &events_;

    // Declaration order is construction order:
    EntityFactory entityFactory_; // before world_: World/MapLoader hold a reference to it
    World world_;
    InventoryService inventory_;  // after world_: holds a reference to world_'s Registry
    AnimationSystem animation_;
    int mapId_ = 0;
    EntityID player_{};
    EntityID camera_{};
    PlayerControlComponent intent_;
    std::optional<MapChange> pendingMapChange_;
    ItemGrantFn grantItem_;       // itemGrant(), bound once for the schedule
    SessionScheduler scheduler_;
    SessionContext ctx_;          // last: refers to the members above
};
