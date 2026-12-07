#pragma once

#include <filesystem>

#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/events/EventQueue.h"
#include "game/domain/inventory/InventoryService.h"
#include "game/ecs/inventory/ItemGrant.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "game/events/GameEvents.h"
#include "game/session/SessionContext.h"
#include "game/session/SessionSchedule.h"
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
    EventQueue<GameEvent> &events;
    const GameConfig &config;
    Random &random;
    // Folder scanned for map JSON. Empty means the game's maps folder;
    // tests pass a fixture folder.
    std::filesystem::path mapsDir{};
};

// Where the player appears on a map, in world pixels.
struct SpawnPoint
{
    float x = 0.f;
    float y = 0.f;
};

// ---------------------------------------------------------------------------
// GameSession — one gameplay session: the world (registry + map), the player
// and camera entities, the inventory service and the system schedule.
// Constructed ⇒ playable: the constructor loads the map and spawns the player
// and camera. Owned by GameplayState (created in OnEnter, reset in OnExit).
//
// Not yet here: InteractionManager and GameplayEventHandler stay in
// GameplayState until S14/S12, because InteractionManager pushes states
// (it needs the state machine and includes state/ headers).
// ---------------------------------------------------------------------------
class GameSession
{
public:
    GameSession(const SessionDeps &deps, int mapId, SpawnPoint spawn);

    // itemGrant() and InventoryService capture `this` / the registry.
    GameSession(const GameSession &) = delete;
    GameSession &operator=(const GameSession &) = delete;
    GameSession(GameSession &&) = delete;
    GameSession &operator=(GameSession &&) = delete;

    // Stores the frame's input as the player intent (presses are kept until a
    // fixed step consumes them), then runs the schedule (SessionSchedule.h):
    // simulation frameTime.fixedSteps times with fixedDt, presentation once.
    void tick(const FrameTime &frameTime, const PlayerControlComponent &input);

    // Read access for rendering and overlays. Registry has no const view/get
    // yet (S27), so world() is non-const; callers outside the session only read.
    World &world() { return world_; }
    const Map &activeMap() const { return world_.getActiveMap(); }
    EntityID player() const { return player_; }
    EntityID camera() const { return camera_; }
    InventoryService &inventory() { return inventory_; }

    // InventoryService::grant as an ItemGrantFn for ecs code (D14). Bound to
    // this session: don't call it after the session is destroyed.
    ItemGrantFn itemGrant();

    // Reloads the world with mapId (registry.clear() invalidates every
    // EntityID), then respawns the player and camera. No caller yet; S13
    // replaces it with a deferred requestMapChange + MapLoaded.
    void changeMap(int mapId, SpawnPoint spawn);

    // The registered systems, for inspection (tests, logging).
    const SessionScheduler &schedule() const { return scheduler_; }

private:
    void spawnPlayerAndCamera(SpawnPoint spawn);

    // Outlive the session (see SessionDeps).
    const GameConfig &config_;
    Random &random_;

    // Declaration order is construction order:
    EntityFactory entityFactory_; // before world_: World/MapLoader hold a reference to it
    World world_;
    InventoryService inventory_;  // after world_: holds a reference to world_'s Registry
    AnimationSystem animation_;
    EntityID player_{};
    EntityID camera_{};
    PlayerControlComponent intent_;
    ItemGrantFn grantItem_;       // itemGrant(), bound once for the schedule
    SessionScheduler scheduler_;
    SessionContext ctx_;          // last: refers to the members above
};
