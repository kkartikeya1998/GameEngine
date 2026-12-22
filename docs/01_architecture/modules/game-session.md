# game-session

Folders: `games/pokemon_rpg/include/pokemon_rpg/session`, `games/pokemon_rpg/src/session`. Layer `session`: may include every layer up to `domain`.

## 1. Overview

`GameSession` is one play session: it owns the world, the gameplay services and the system schedule, enters scenes and
spawns their entities, and runs one `tick` per frame. `GameplayState` owns it and drives it. The session also hosts
the code that joins layers that may not see each other: navigation for `MovementSystem` (`SessionNavigation`), the
spatial index refresh (`SessionSpatial`), and scenes ([FORMAT §6](../../04_assets/FORMAT.md#6-scenes)), which are tiles and
entities at once: `SceneParser`, `SceneLibrary`, `SceneSpawner` and, with the prefabs, `SessionContent`.

## 2. Important types

| Type | Role |
|---|---|
| `GameSession` | Owns `World`, `engine::SpatialIndex` ([engine-physics](engine-physics.md)), `SessionNavigation`, `InventoryService`, `InteractionFlags`, `BattleBounds`, `BattleStage` (the director's `IBattleStage`, trainer_battle T06a), `PartyService` (its `IPlayerTeam`, wild_pokemon WP12), `BattleDirector`, `InteractionDirector`, `AnimationSystem`, the scheduler and its `SessionContext`. `steer(ActorIntentComponent)` takes the frame's controls and `tick(frameTime)` runs the world by the last ones; `tick(frameTime, input)` is both (battle_state BS04, D180) (the input is kept in its `PlayerInput`, which `playerInput()` hands to a state that only steers, D197; a map change drops unused presses with `clearPresses`), `requestMapChange`, read access (`world() const`, `player`, `camera`, `cameraView` (the camera entity's view, for drawing and the aim; only a tick or entering a scene changes it), `sceneId`, `interactions`, `battles`). `popUp(owner, position, text, color, style = {}, height = nullopt)`: a popup with its top half a tile, or `height` px, above the owner, centred over it (`FeedbackPopups`' damage numbers, B08); `mark(owner, offset, text, color, seconds)`: a marker that follows the owner raised by its z (the alert's "!", H04); `showHit(move, at)`: the move's hit effect, once (move_effects); `tickUnderOverlay(frameTime)`: in a frame without a tick, the same schedule, but only its systems with `RunsIn::Overlay` (state_cleanup SC03, D198): the moves' effects left from a battle, the picture of one that fainted (D176) and the popups play on and end. Also owns `HealthService`, `EvolutionService`, `ProgressionService` (E04–E08), `PartyService` (wild_pokemon WP07; `changeLeader(index)` has another of the team lead, unless a battle or a script runs) and `DropService` (battle_state BS07), and binds the `FormApplyFn` of the evolution and the team to `SessionContent::forms` through `PrefabLibrary::apply`, then `FreeSpot::settle` within a tile (a larger or shifted collider that overlaps something moves out of it, E09) and re-indexes the entity. `enterScene` gives a carried creature whose species isn't the player prefab's (an evolved player, or another of the team) its own form (`EvolutionService::showForm(player, false)`), after the spatial rebuild. Only a script's `battle` step starts a battle ([game-battle](game-battle.md)); B07's Debug `startDebugBattle` was removed in B12. |
| `PlayerInput` | The player's controls until a fixed step has used them, the bridge from frames to fixed steps (D95; a class since state_cleanup SC02). `steer(ActorIntentComponent)`: held input is copied each frame; presses are kept until a fixed step, and an attack press keeps its own slot and aim, a throw press its aim (wild_pokemon WP08), a later one replacing it (B10). `pending()` is what the schedule reads and clears, as `SessionContext::intent`. |
| `SessionDeps` | What the session borrows: `const AssetDatabase&`, `EventBus&`, `const GameConfig&`, `Random&`, `IInteractionPresenter&`, `IEvolutionPresenter&` (E08), `const SessionContent&`. |
| `SessionContent` | What every session is built from: the `PrefabLibrary`, the `SceneLibrary`, the player's `ComponentDefs`, every species' form (`forms`, by species id) and the members of every placed team (`teams`, by the leader's target key, trainer_battle T05, D157: the template `creatures/trained_base` with their species, level and moves; spawn one, then apply its form). `load(assetRoot, manifest, source, components, assets)` throws one `AssetLoadException` per stage (`checkDrops`: everything that can be dropped has its prefab `items/<item>`, battle_state BS07); the last also checks what `game.json` names: the start scene, the player and the shadow's sheet and frame (`game.json: shadow.sheet: unknown sheet 'x'`, `shadow.frame: sheet 'x' has no frame 'y'`, H04). |
| `SessionContext` | The references every scheduled system gets: registry, map, navigation, spatial index, intent, player, camera, events, config, random, animation, grant function, map change function (`requestMapChange`, for warps), the hit buffer (`std::vector<MoveHit>&`, the session's `hits_`, D51), battles, interactions, progression (E08). |
| `SessionScheduler` | `SystemScheduler<SessionContext>`; `buildSessionSchedule` fills it and returns every system with its `RunsIn`, the set of modes it runs in (exploration, battle, overlay; battle_state BS02, state_cleanup SC03), `logSessionSchedule` logs the order and the modes at DEBUG. |
| `BattleAftermath` | `endMoves(registry, assets)`: ends the waves, projectiles, bursts, cones and cut-short cast effects a battle left (BS02). Called by the system of that name, outside a battle and under an overlay. |
| `SessionNavigation` | `INavigationQuery` over the map and the spatial index: bounds, terrain passability, `isBlocked(volume, self)` via `CollisionQuery::isAreaBlocked`. `floorUnder(volume, self)` makes a `Floor` of `CollisionQuery::supportUnder` (physics PH02): the support's top, and as depth its `spriteDepth` (its y without a sprite); without a support the ground (`{0, -inf}`). `isStepBlocked(from, to, self)` lets a mover out of one it overlaps. Both also ask the `BattleBounds`. |
| `BattleBounds` | The edge of a battle's field (trainer_battle T03, D142, D149): `area`, none without an edge, and the `fighters`. `blocks(box, self)`: a fighter's box must be wholly inside, any other wholly outside, at every height; touching is allowed. Only `BattleStage` writes it: from `enter` to `leave` or `forget`. |
| `BattleStage` | The world around a battle with a venue (trainer_battle T06a, D147): makes a led team, sends bystanders away, places both sides, sets the `BattleBounds`, and undoes all of it in `leave`. Holds references to the registry, the index, the navigation, the bounds, `HealthService` and `SessionContent`. What each call does: [game-battle](game-battle.md) §5.6. |
| `SessionSpatial` | `boxOf(registry, id)`, `rebuild(index, registry, map)`, `reindex(index, registry, id)`. |
| `Scene` | One scene file, checked and compiled: the `Map` with its layers, named spawns, named areas (`FloatRect`, trainer_battle T04, D150), and entities with their `ComponentDefs`. Positions in world pixels. No JSON. |
| `SceneParser` | `parse(json, id, prefabs, assets)` → `Scene`, or every problem as `<path>: <message>`. An area must lie in the scene and be at least 3x2 tiles. In a scene without other errors it checks the swarms (`checkSwarms`, swarm W01): their ids are wanderers of the scene (creatures too, if the swarm has a `battle`, group_battle G04), each in one swarm, and their territory lies in the scene; and the teams (`checkTeams`, trainer_battle T05): the field is an area of the scene, and the leader's box, from a spawn into a registry of its own, doesn't reach into it. |
| `SceneLibrary` | `load(folder, source, prefabs, assets)` compiles every `*.scene.json`, or returns every problem of every file. `find(id)`, `forEach(fn)`. Immutable. |
| `SceneSpawner` | `spawnEntities(scene, registry, prefabs)`, in file order. Gives an interactable the target key `<scene>/<entity id>`. Then ties each swarm to its creatures (`joinSwarm`, swarm W01): their ids, their `SwarmMemberComponent`, and its focus at the leader or at its own position; and gives each team's leader its field (`TeamComponent`, trainer_battle T05). |

## 3. Class relationships

```mermaid
classDiagram
    class GameSession {
        +steer(ActorIntentComponent)
        +tick(FrameTime)
        +tick(FrameTime, ActorIntentComponent)
        +cameraView() optional~CameraView~
        +requestMapChange(sceneId, spawn)
        +world() World
        +inventory() InventoryService
        +playerInput() PlayerInput
        -enterScene(sceneId, spawn, PlayerCarryOver_ptr)
        -applyMapChange(MapChange)
    }
    class PlayerInput {
        +steer(ActorIntentComponent)
        +pending() ActorIntentComponent
    }
    class SessionDeps
    class SessionContext
    class SessionContent {
        +prefabs PrefabLibrary
        +scenes SceneLibrary
        +player ComponentDefs
        +load(assetRoot, manifest, ...)$ SessionContent
    }
    class PrefabLibrary
    class SceneLibrary {
        +find(id) Scene_ptr
    }
    class Scene
    class World
    class SpatialIndex
    class SessionNavigation
    class BattleBounds
    class INavigationQuery {
        <<interface>>
    }
    class InventoryService
    class InteractionFlags
    class InteractionDirector
    class BattleDirector
    class BattleStage
    class AnimationSystem
    class SystemScheduler~SessionContext~
    class AssetDatabase
    class EventBus
    class IInteractionPresenter {
        <<interface>>
    }

    GameSession "1" *-- "1" World
    GameSession "1" *-- "1" SpatialIndex
    GameSession "1" *-- "1" SessionNavigation
    GameSession "1" *-- "1" BattleBounds
    GameSession "1" *-- "1" InventoryService
    GameSession "1" *-- "1" PlayerInput
    GameSession "1" *-- "1" InteractionFlags
    GameSession "1" *-- "1" BattleStage
    GameSession "1" *-- "1" BattleDirector
    BattleDirector --> BattleStage : reference, as IBattleStage
    BattleStage --> BattleBounds : reference, the only writer
    BattleStage --> SessionContent : const reference, teams and forms
    GameSession "1" *-- "1" InteractionDirector
    GameSession "1" *-- "1" AnimationSystem
    GameSession "1" *-- "1" SystemScheduler~SessionContext~
    GameSession "1" *-- "1" SessionContext : last member
    GameSession --> SessionContent : const reference
    SessionContent "1" *-- "1" PrefabLibrary
    SessionContent "1" *-- "1" SceneLibrary
    SceneLibrary "1" *-- "1..*" Scene
    InventoryService --> AssetDatabase : const reference
    GameSession --> EventBus : reference
    GameSession ..> SessionDeps : constructor argument
    INavigationQuery <|.. SessionNavigation
    SessionNavigation --> World : map and registry, const references
    SessionNavigation --> SpatialIndex : const reference
    SessionNavigation --> BattleBounds : const pointer, null in tests without an edge
    SessionContext --> SpatialIndex : reference
    SessionContext --> InteractionDirector : reference
    SessionContext --> BattleDirector : reference
    BattleDirector --> World : registry, reference
    InteractionDirector --> IInteractionPresenter : reference, from SessionDeps
```

## 4. Ownership and lifetime

- Members are declared in dependency order: `world_` and `spatial_` before `navigation_`; `world_` before
  `inventory_` and `battles_`; `world_`, `spatial_`, `battleBounds_`, `navigation_` and `health_` before `battleStage_`, and that before `battles_`; `inventory_` and `interactionFlags_` before `interactions_`; `ctx_` last, because it refers to all of
  them. Destruction runs the other way.
- Everything in `SessionDeps` must outlive the session: the database belongs to `Application`, the bus and the content to
  `PokemonGame`, the presenter to the `GameplayState` that owns the session (declared before it).
- `player_` and `camera_` are `EntityID`s, re-created on every scene change. `SessionContext` holds `const EntityID&` to
  the members, so systems always see the current ones.

## 5. Runtime flow

### 5.1 The schedule

| Stage | Systems, in order |
|---|---|
| Input | (none) |
| FixedUpdate (×`fixedSteps`, `fixedDt`) | `SpatialIndex` (rebuild) → `PlayerIntent` (actor_state M03a, M03b: the session's intent, held input and presses, copied whole into the player's `ActorIntentComponent`; an empty one in a battle's Intro, Ending and Outro, trainer_battle T01, battle_state BS02b) → `PlayerMovement` (+ re-index) → `Swarm` (swarm W02, W03, W05) → `CreatureAI` → `BattleAI` (B11; only while `battles.phase()` is `Fighting`, trainer_battle T01) → `KeepClear` (BS03: turns the wanderers' move intents out of the battle's circle; nothing in a field) → `AIMovement` (+ re-index each) → `BattleAftermath` (BS02: ends what a battle left in the air) → `BattleCommands` → `MoveMotion` → `Wave` (the area moves) → `Projectile` → `Burst` → `Cone` → `CastEffect` (the art of windups) → `BattleResolve` → `Direction` → `VelocityIntegration` → `ThrowBall` (wild_pokemon WP08: the player's throw press, by `CaptureService`) → `ThrownBall` (`ThrownBallSystem::update`: its flight and its fall; who it hits goes to `CaptureService::tryCatch` at once, WP09, so no later system of the step sees one that is caught) → `DropBounce` (a dropped item's jump, D195) → `ItemPickup` (in a battle only a `DroppedComponent`'s, BS03, D185; a drop only once it has landed, D195) → `Warp` → `InteractionDetect` → `TouchDetect` → `ProximityDetect` → `Lifetime` → `ConsumeInputPresses` |
| Update (frame `dt`) | `InteractionDirector` (timed steps) |
| PostUpdate (frame `dt`) | `EvolutionCheck` (E08: `progression.update(script running)`) → `MovementAnimation` (H05: with the session's `AnimationSystem` and the jump's arc) → `HealthBar` (B07: bars ease towards the HP) → `FloatingText` → `MoveEffect` (art for new waves, projectiles and bursts, for cones, and for ended ones) |
| Presentation | `Animation` → `OneShotAnimation` (only under an overlay: the one-shots' clips) → `Camera` (follows the player; while it uses a move, `ActorAction::homeOf`: the dash's origin, D60; in a battle's field that fits the view it rests on the field's middle, trainer_battle T06b, D152) |

**Modes** (battle_state BS02, D184; state_cleanup SC03, D198). Each system is added with the modes it runs in, a set `RunsIn`, and `buildSessionSchedule` returns them with it.
A frame is in one mode: Overlay in `GameSession::tickUnderOverlay`, else Battle while `BattleDirector::isRunning()`, else Exploration.

| Systems | `RunsIn` | Exploration | Battle | Overlay |
|---|---|---|---|---|
| `ThrownBall`, `DropBounce`, `Lifetime`, `FloatingText`, `MoveEffect` | `World \| Overlay` | ✔ | ✔ | ✔ |
| `BattleAI`, `KeepClear`, `BattleCommands`, `MoveMotion`, `Wave`, `Projectile`, `Burst`, `Cone`, `CastEffect`, `BattleResolve`, `HealthBar` | `Battle` | | ✔ | |
| `BattleAftermath` | `Exploration \| Overlay` | ✔ | | ✔ |
| `InteractionDetect`, `EvolutionCheck` | `Exploration` | ✔ | | |
| `OneShotAnimation` | `Overlay` | | | ✔ |
| All others | `World` | ✔ | ✔ | |

`tickUnderOverlay` runs the whole schedule of a frame, with its fixed steps, for a dialogue or the evolution; nothing while a battle runs. The player's presses and a pending map change wait for the next `tick`.

The session asks for the mode at each system, and the director, not the state stack, which may be a frame behind. So when a battle ends in the middle of a step, the rest of
that step is exploration's, and what was in the air ends in the next one, in `BattleAftermath`.

The chart shows a step of a battle and of exploration in one.

```mermaid
flowchart TD
    A["fixed step"] --> B["SpatialIndex: SessionSpatial::rebuild (every Position + Collision box, world items at one tile)"]
    B --> PI["PlayerIntent: ctx.intent (move, sprint, the jump, attack and interact presses) copied into the player's ActorIntentComponent (M03a, M03b)"]
    PI --> C["PlayerMovement: MovementSystem::update(player, the jump from config.jump at tileSize): by its intent: take-off, x, y, z; then reindex(player)"]
    C --> SW["Swarm: SwarmSystem::update: the next leader if one is gone, then each swarm's focus (its leader's place; leaderless: a new tile every 6–10 s) and whether it walks or flies"]
    SW --> D["CreatureAI: wander decisions into each wanderer's intent (move; a hop presses jump, H07, M03a), in place (combatants and reserves skipped)"]
    D --> BA["BattleAI: BattleAISystem::update: each opponent's state (D172); on its turn (D129) one draws a move (D168), walks into its reach and sets its attack intent; the others rest or circle"]
    BA --> KC["KeepClear (in a battle): KeepClearSystem::update: each wanderer outside the battle walks out of its circle, or along its edge"]
    KC --> E["AIMovement: each WanderAI entity, then each BattleAI entity that doesn't wander: MovementSystem::update by its intent, as the player's (a hop takes off here), then reindex(it)"]
    E -- "no battle" --> BAM["BattleAftermath: BattleAftermath::endMoves: what a battle fled from left in the air"]
    BAM --> F
    E -- "a battle runs" --> BC["BattleCommands: BattleDirector::update (cooldowns; Won, Lost, Fled; then each combatant's ActorIntentComponent::attack → useMove, once, M03b); a destroyed opponent leaves the index"]
    BC --> MM["MoveMotion: MoveMotionSystem::update: the windup, then dashes out (sweep, contact within the reach → MoveHit, wall or a body out of reach, range) and back; re-index (H08)"]
    MM --> BR["BattleResolve: BattleDirector::resolveHits(hits): damage, faint, Won/Lost; a destroyed opponent leaves the index"]
    BR --> F["Direction, VelocityIntegration (nothing to move today)"]
    F --> G["ItemPickup: query the player box, gather hits (in a battle only dropped items; none that hasn't landed yet), then pickup and drop picked items from the index"]
    G --> W["Warp: player entered a warp and no script runs? requestMapChange (applied after the tick)"]
    W --> H["InteractionDetect (not in a battle): the player's intent asks to interact? press options in reach, nearest first, publish InteractionRequested"]
    H --> T["TouchDetect: player entered a touch option's box? publish InteractionRequested"]
    T --> P["ProximityDetect: player entered a proximity option's zone (box + radius)? publish InteractionRequested"]
    P --> I["Lifetime: destroy expired entities"]
    I --> J["ConsumeInputPresses: clearPresses on ctx.intent (jump, attack, interact) and on every ActorIntentComponent"]
```

`isBlocked` (asked by `MovementSystem` through `SessionNavigation`) queries the index, so each mover must be
re-indexed right after it moves for the next mover to collide with its new box. Anything that moves an entity with a
box during the fixed step has to re-index it.

`Warp`, `TouchDetect` and `ProximityDetect` don't use the index: they visit every trigger, because a trigger is armed
in the step that sees the player outside it (`TriggerContact`). A trigger is created unarmed, so a player who enters a
scene on a warp, touch box or proximity zone has to step off it first.

### 5.2 Scene change

```mermaid
sequenceDiagram
    participant GS as "Warp system, or GameplayState (F5, Debug)"
    participant S as "GameSession"
    participant Lib as "SceneLibrary"
    participant W as "World"
    participant Sp as "SceneSpawner"
    participant P as "PrefabLibrary"
    participant Bus as "EventBus"

    GS->>S: requestMapChange(sceneId, spawn = "default")
    GS->>S: tick(...)
    S->>S: runFrame (systems see the old scene)
    S->>S: takePlayerCarryOver(registry, player)
    S->>Lib: find(sceneId) (unknown scene or spawn: throw EngineException, nothing changed)
    S->>W: replaceMap(copy of scene.map) (clears the registry)
    S->>S: battleStage_.forget(): no battle's edge in the new scene
    S->>Sp: spawnEntities(scene, registry, prefabs)
    S->>P: spawn(registry, player definitions, spawn position)
    S->>S: applyPlayerCarryOver, camera, rebuild the spatial index
    S->>S: clear pending presses
    S->>Bus: publish(MapLoaded{sceneId, player, camera})
```

Everything that can fail runs before `replaceMap`. `forget` can't wait for the director, which hears of the new map only through
`MapLoaded`: an evolved player's form looks for a free spot before that (trainer_battle T06a). The director aborts a running script when `MapLoaded` arrives.
The constructor enters the first scene the same way, without carry-over or `MapLoaded`. The carry-over replaces the
fresh inventory and full health that the player prefab gives, its creature, exp and stats (E05), and its moves, and
brings the team (wild_pokemon WP07); a species that isn't the prefab's then gets its form back after the spatial rebuild ([game-progression](game-progression.md) §5.3).

### 5.3 Loading the content

```mermaid
flowchart TD
    M["SessionContent::load(assetRoot, manifest, ...)"] --> P["PrefabLibrary::load(prefabs/)"]
    P -- "errors" --> X["AssetLoadException: Prefabs: every problem"]
    P --> S["SceneLibrary::load(scenes/): SceneParser::parse per file"]
    S --> C["SceneParser: PrefabLibrary::compile per entity (prefab + overrides), a Tileset per layer"]
    C --> V["every placed warp: its scene and spawn exist"]
    V --> T["every placed team: its members' forms exist, and they compile with creatures/trained_base"]
    T --> G["game.json: the start scene exists, the player prefab compiles"]
    G -- "errors" --> Y["AssetLoadException: Scenes: every problem"]
    G --> R["SessionContent"]
```

`PokemonGame::createInitialState` calls this once, with the finalized asset database. The stages are separate because a
scene can't be checked against a broken prefab. After it, entering a scene reads no file and can't find bad content. A
`Scene` holds definitions that only the `PrefabLibrary` it was parsed with can spawn, so `SessionContent` keeps both.
A warp's target is checked here, not by the `warp` component, because a component check doesn't see the scenes. Only
placed warps are checked. The same goes for a team's members: a component check doesn't see the forms.

## 6. Source references

| Topic | File |
|---|---|
| Members and their order | `games/pokemon_rpg/include/pokemon_rpg/session/GameSession.h` |
| Tick, scene change | `games/pokemon_rpg/src/session/GameSession.cpp` |
| The player's controls | `games/pokemon_rpg/src/session/PlayerInput.cpp` |
| The schedule table | `games/pokemon_rpg/src/session/SessionSchedule.cpp` |
| Index refresh | `games/pokemon_rpg/src/session/SessionSpatial.cpp` |
| The battle's stage and edge | `games/pokemon_rpg/src/session/BattleStage.cpp`, `games/pokemon_rpg/include/pokemon_rpg/session/BattleBounds.h` |
| Scenes | `games/pokemon_rpg/src/session/SessionContent.cpp`, `games/pokemon_rpg/src/session/SceneParser.cpp`, `games/pokemon_rpg/src/session/SceneLibrary.cpp`, `games/pokemon_rpg/src/session/SceneSpawner.cpp` |
