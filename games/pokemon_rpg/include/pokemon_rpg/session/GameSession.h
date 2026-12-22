#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/events/EventBus.h"
#include "engine/math/Vec2.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/render/CameraView.h"
#include "engine/render/Color.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/capture/CaptureService.h"
#include "pokemon_rpg/domain/interaction/InteractionDirector.h"
#include "pokemon_rpg/domain/interaction/InteractionFlags.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/inventory/InventoryService.h"
#include "pokemon_rpg/domain/items/DropService.h"
#include "pokemon_rpg/domain/party/PartyService.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/domain/progression/IEvolutionPresenter.h"
#include "pokemon_rpg/domain/progression/ProgressionService.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/inventory/ItemGrant.h"
#include "pokemon_rpg/session/BattleBounds.h"
#include "pokemon_rpg/session/BattleStage.h"
#include "pokemon_rpg/session/PlayerInput.h"
#include "pokemon_rpg/session/Scene.h"
#include "pokemon_rpg/session/SessionContext.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSchedule.h"
#include "pokemon_rpg/world/World.h"

namespace engine { class Random; }
namespace engine { struct FrameTime; }

namespace pokemon_rpg
{
struct GameConfig;
struct PlayerCarryOver;
struct SessionContent;

// What a session needs from outside. Everything referenced is owned by
// PokemonGame (events, config, random, content) or the engine (assets, immutable after
// finalize()), all of which outlive every state and so every session, except
// the presenters: GameplayState owns them and destroys the session first.
struct SessionDeps
{
    const engine::AssetDatabase &assets;
    engine::EventBus &events;
    const GameConfig &config;
    engine::Random &random;
    IInteractionPresenter &presenter; // for the session's InteractionDirector
    IEvolutionPresenter &evolutionPresenter; // for the session's ProgressionService
    const SessionContent &content; // the scenes it can enter, their prefabs and the player
};

// ---------------------------------------------------------------------------
// GameSession — one gameplay session: the world (registry + map), the player
// and camera entities, the health, inventory, evolution, progression, party, drop and capture services, the
// battle and interaction directors and the system schedule.
// Constructed ⇒ playable: the constructor enters a scene and spawns the player
// and camera. Owned by GameplayState (created in onEnter, reset in onExit).
// The interaction director shows dialogue through SessionDeps::presenter; both
// directors own their event subscriptions; the session itself subscribes to nothing.
//
// Map changes are requested and applied at the end of tick (requestMapChange),
// then published as MapLoaded. The player appears at one of the scene's named
// spawns.
// ---------------------------------------------------------------------------
class GameSession
{
public:
    // Throws EngineException if the scene or its spawn doesn't exist.
    GameSession(const SessionDeps &deps, const std::string &sceneId, const std::string &spawn = Scene::kDefaultSpawn);

    // itemGrant(), InventoryService and InteractionDirector capture `this` / members.
    GameSession(const GameSession &) = delete;
    GameSession &operator=(const GameSession &) = delete;
    GameSession(GameSession &&) = delete;
    GameSession &operator=(GameSession &&) = delete;

    // This frame's controls, for the next tick: PlayerInput::steer.
    void steer(const ActorIntentComponent &input) { input_.steer(input); }
    // For a state that steers but must not change the session otherwise (D197).
    PlayerInput &playerInput() { return input_; }
    // Runs the schedule (SessionSchedule.h) by the last steer: simulation
    // frameTime.fixedSteps times with fixedDt, presentation once. Then applies a
    // pending map change, if any. Without a new steer, what was held stays held.
    // Once a frame, from GameplayState only.
    void tick(const engine::FrameTime &frameTime);
    // Both: steer(input), then tick(frameTime).
    void tick(const engine::FrameTime &frameTime, const ActorIntentComponent &input);

    // In place of tick, for a frame in which an overlay (a dialogue, the evolution)
    // freezes the world: runs the same schedule, but only its systems with
    // RunsIn::Overlay (D198). The moves' effects left over from a battle play on and
    // end, and the popups rise and fade, so none stands still under it. A wave or a
    // projectile on its way ends there. Nothing else moves, and nothing at all while
    // a battle runs. The player's presses and a pending map change wait for the next tick.
    void tickUnderOverlay(const engine::FrameTime &frameTime);

    // Read access for rendering and overlays (Registry has a const API, D37).
    const World &world() const { return world_; }
    // Mutable access: tests use it to set up and inspect entities. Game code
    // outside the session only reads, through the const overload.
    World &world() { return world_; }
    const Map &activeMap() const { return world_.getActiveMap(); }
    const std::string &sceneId() const { return sceneId_; }
    engine::EntityID player() const { return player_; }
    engine::EntityID camera() const { return camera_; }
    // The view of the camera entity; nothing if it has no CameraComponent. Only a
    // tick or entering a scene changes it, so between two ticks it is the view the
    // last frame was drawn with: GameplayRenderer draws with it (moved a little while
    // the picture shakes, D191), and the aim of an attack press goes from the mouse
    // through it as it is.
    std::optional<engine::CameraView> cameraView() const;
    InventoryService &inventory() { return inventory_; }
    const InteractionDirector &interactions() const { return interactions_; }
    const BattleDirector &battles() const { return battles_; }
    ProgressionService &progression() { return progression_; }
    EvolutionService &evolution() { return evolution_; }
    // The player's team. Who leads is changed by changeLeader, which knows what else runs.
    PartyService &party() { return party_; }
    const PartyService &party() const { return party_; }
    // One-shot interactions completed (D6) and leaders beaten (D154) this session, kept across map changes.
    const InteractionFlags &interactionFlags() const { return interactionFlags_; }

    // InventoryService::grant as an ItemGrantFn for ecs code (D14). Bound to
    // this session: don't call it after the session is destroyed.
    ItemGrantFn itemGrant();

    // Asks for a scene to replace the current one at the end of the next tick,
    // after its systems ran, so nothing that holds the session's services or
    // ids mid-frame sees them change (ARCHITECTURE 7.3). Then the registry is
    // cleared (every EntityID dies), the scene is spawned, a new player
    // (keeping the old one's inventory, team, health, creature, exp, stats and moves, D23)
    // and camera are spawned, unheld input presses are dropped, and MapLoaded{sceneId, player(), camera()} is
    // published. A later request in the same frame replaces an earlier one.
    // An unknown scene or spawn throws EngineException from that tick.
    void requestMapChange(std::string sceneId, std::string spawn = Scene::kDefaultSpawn);
    bool mapChangePending() const { return pendingMapChange_.has_value(); }

    // Shows `text` in `color` as a popup above `owner`, which is at
    // `ownerPosition` (given, because the owner may be gone by the time a
    // presenter reacts to its event): its top `height` px up, or half a tile, centred,
    // rising and fading, as the heal effect's "+N HP" (FloatingTextSystem::spawn).
    // For presentation (FeedbackPopups); it adds a popup entity, nothing else.
    void popUp(engine::EntityID owner, engine::Vec2f ownerPosition, std::string text, engine::Color color,
               FloatingTextSystem::Style style = {}, std::optional<float> height = std::nullopt);

    // Shows `text` in `color` `offset` from where `owner` is now (raised by
    // its elevation, as its sprite is), following it, without rising or
    // fading, for `seconds` (FloatingTextSystem::spawnMarker):
    // the "!" of an alert. Nothing if `owner` has no position. For
    // presentation; it adds a marker entity, nothing else.
    void mark(engine::EntityID owner, engine::Vec2f offset, std::string text, engine::Color color, float seconds);

    // Plays `move`'s hit effect once with its middle at `at` (world px), if the
    // move has one (MoveEffectSystem::hit). For presentation; nothing else changes.
    void showHit(engine::AssetHandle<MoveMetadata> move, engine::Vec2f at);

    // The Pokemon at `index` of those who wait leads (PartyService::lead). Not
    // while a battle or a script runs (in a battle the next comes in by itself, D231), or if the service
    // refuses: then nothing changes, and the error says why.
    engine::Result<void, LeadError> changeLeader(std::size_t index);

    // The player's Pokemon knows these moves (ids) instead of its own, in slot order:
    // the first four that exist, or no change if none does. For Debug F8.
    void teachPlayer(std::span<const std::string_view> moves);

    // The registered systems, for inspection (tests, logging).
    const SessionScheduler &schedule() const { return scheduler_; }

private:
    struct MapChange
    {
        std::string sceneId;
        std::string spawn;
    };

    // Makes the scene current (clearing the registry) and spawns its entities,
    // then the player and camera. Throws EngineException, with nothing changed
    // yet, if the scene or the spawn doesn't exist. A carried creature whose
    // species isn't the prefab's (evolved, or another of the team) gets its own form. A battle's
    // field is forgotten here, before its director hears of the new map.
    void enterScene(const std::string &sceneId, const std::string &spawn, const PlayerCarryOver *carried);
    void applyMapChange(const MapChange &change);
    // FormApplyFn: SessionContent::forms[speciesId] onto `entity`, then the
    // entity moved to the nearest free spot (FreeSpot::settle) if its new box
    // overlaps something.
    void applyForm(engine::EntityID entity, const std::string &speciesId);

    // Outlive the session (see SessionDeps).
    const SessionContent &content_;
    const GameConfig &config_;
    engine::EventBus &events_;

    // Declaration order is construction order:
    World world_;
    engine::SpatialIndex spatial_;         // entity boxes for collision and detection queries (S29)
    BattleBounds battleBounds_;    // the edge of a battle's field; only battleStage_ writes it
    SessionNavigation navigation_; // after world_, spatial_ and battleBounds_: holds references to them
    HealthService health_;        // after world_: holds a reference to world_'s Registry
    InventoryService inventory_;  // after world_ and health_: holds references to them
    InteractionFlags interactionFlags_; // the session's completed one-shots and beaten leaders; not cleared by map changes
    BattleStage battleStage_;          // after world_, spatial_, battleBounds_, navigation_ and health_: holds references to them
    EvolutionService evolution_;       // after world_ and health_: holds references to them
    ProgressionService progression_;   // after world_, health_ and evolution_: holds references to them
    PartyService party_;               // after world_, health_ and progression_: holds references to them
    BattleDirector battles_;           // after world_, health_, battleStage_ and party_: holds references to them
    DropService drops_;                // after world_, spatial_ and navigation_: holds references to them
    CaptureService capture_;           // after world_, inventory_, battles_ and party_: holds references to them
    InteractionDirector interactions_; // after inventory_, battles_ and interactionFlags_: holds references to them and the Registry
    engine::AnimationSystem animation_;
    std::string sceneId_;
    engine::EntityID player_{};
    engine::EntityID camera_{};
    PlayerInput input_; // survives a map change's registry.clear()
    std::optional<MapChange> pendingMapChange_;
    ItemGrantFn grantItem_;       // itemGrant(), bound once for the schedule
    MapChangeFn changeMap_;       // requestMapChange, bound once for the schedule
    std::vector<MoveHit> hits_;   // the fixed step's move hits, empty between steps (D51)
    SessionScheduler scheduler_;
    SessionContext ctx_;          // last: refers to the members above
};

} // namespace pokemon_rpg
