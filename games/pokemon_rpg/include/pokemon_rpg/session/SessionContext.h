#pragma once

#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "pokemon_rpg/ecs/interaction/MapChange.h"
#include "pokemon_rpg/ecs/inventory/ItemGrant.h"

namespace engine { class AssetDatabase; }
namespace engine { class AnimationSystem; }
namespace engine { class Random; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class BattleDirector;
class CaptureService;
class INavigationQuery;
class InteractionDirector;
class ProgressionService;
struct GameConfig;
class Map;
struct ActorIntentComponent;
struct MoveHit;

// ---------------------------------------------------------------------------
// SessionContext — what the session's scheduled systems receive each frame.
// GameSession builds one from its own members and its SessionDeps and keeps
// it as a member, so every reference here points at something that outlives
// the context: the session's members (registry, map, navigation, spatial index, intent, ids, animation,
// grant, map change, hits, battles, interactions, progression, capture) or PokemonGame's (events, config, random, see SessionDeps).
// ---------------------------------------------------------------------------
struct SessionContext
{
    engine::Registry &registry;
    // World's active map. World::replaceMap assigns it in place, so the
    // reference stays valid across map changes.
    const Map &map;
    // The session's SessionNavigation (a GameSession member over the same map
    // and registry), so it outlives the context and survives map changes too.
    const INavigationQuery &navigation;
    // The session's spatial index (a GameSession member, read by navigation):
    // rebuilt first in each fixed step, and an entity is re-indexed right
    // after it moves (S29, D39).
    engine::SpatialIndex &spatial;
    // PlayerInput::pending(), the bridge from frames to fixed steps (D95):
    // the PlayerIntent stage copies it to the player's intent. Held state
    // (move, sprint) is overwritten each frame; presses (jump, attack,
    // interact) are kept until a fixed step has run, then cleared by
    // ConsumeInputPresses.
    ActorIntentComponent &intent;
    // The session's ids: reassigned when a map load respawns the player and
    // camera, so systems always read the current ones.
    const engine::EntityID &player;
    const engine::EntityID &camera;
    engine::EventBus &events;
    const GameConfig &config;
    engine::Random &random;
    engine::AnimationSystem &animation;
    const ItemGrantFn &grantItem;
    // GameSession::requestMapChange, for warps.
    const MapChangeFn &changeMap;
    // The step's move hits (D51): appended by motion systems (B09), drained by
    // BattleResolve (BattleDirector::resolveHits) in the same fixed step.
    std::vector<MoveHit> &hits;
    BattleDirector &battles;
    InteractionDirector &interactions;
    ProgressionService &progression;
    CaptureService &capture;
    // PokemonGame's (SessionDeps), immutable: what systems look up by id or handle.
    const engine::AssetDatabase &assets;
    // Set by GameSession::tickUnderOverlay for the frame it runs: only the systems
    // with RunsIn::Overlay do anything then (D198).
    bool underOverlay = false;
};

} // namespace pokemon_rpg
