# game-session

Folders: `include/game/session`, `src/game/session`. Layer `session`: may include every layer up to `domain`.

## 1. Overview

`GameSession` is one play session: it owns the world, the gameplay services and the system schedule, loads maps and
spawns their entities, and runs one `tick` per frame. `GameplayState` owns it and drives it. The session also hosts
the code that joins layers that may not see each other: navigation for `MovementSystem` (`SessionNavigation`), the
spatial index refresh (`SessionSpatial`), map spawning (`MapSpawner`) and the startup map check (`MapLinks`).

The loader of the new scene format ([FORMAT §6](../../assets/FORMAT.md#6-scenes)) is here too: `SceneLibrary`,
`SceneParser` and `SceneSpawner`. `GameSession` doesn't use it yet.

## 2. Important types

| Type | Role |
|---|---|
| `GameSession` | Owns `EntityFactory`, `MapCatalog`, `World`, `SpatialIndex`, `SessionNavigation`, `InventoryService`, `InteractionFlags`, `InteractionDirector`, `AnimationSystem`, the scheduler and its `SessionContext`. `tick`, `requestMapChange`, read access (`world() const`, `player`, `camera`, `mapId`). |
| `SessionDeps` | What the session borrows: `const AssetDatabase&`, `EventBus&`, `const GameConfig&`, `Random&`, `IInteractionPresenter&`, plus the map list (copied). |
| `SessionContext` | The references every scheduled system gets: registry, map, navigation, spatial index, intent, player, camera, events, config, random, animation, grant function, interactions. |
| `SessionScheduler` | `SystemScheduler<SessionContext>`; `buildSessionSchedule` fills it, `logSessionSchedule` logs the order at DEBUG. |
| `SessionNavigation` | `INavigationQuery` over the map and the spatial index: bounds, terrain passability, `isBlocked` via `CollisionSystem::isAreaBlocked`. |
| `SessionSpatial` | `boxOf(registry, id)`, `rebuild(index, registry, map)`, `reindex(index, registry, id)`. |
| `MapSpawner` | `buildMap(desc, assets, tileSize)` → `Map` with one layer, whose tileset is made of the `Render` entries the map file names (a tile with another image or scale than the first stays blank, with an ERROR); `spawnEntities(desc, registry, ...)`. Unknown ids are logged (ERROR) and skipped. |
| `MapLinks` | `check(desc, assets)` → messages; `checkAll(maps, assets)` parses every listed map and throws one `AssetLoadException`. |
| `Scene` | One scene file, checked and compiled: the `Map` with its layers, named spawns, and entities with their `ComponentDefs`. Positions in world pixels. No JSON. |
| `SceneParser` | `parse(json, id, prefabs, assets)` → `Scene`, or every problem as `<path>: <message>`. |
| `SceneLibrary` | `load(folder, source, prefabs, assets)` compiles every `*.scene.json`, or returns every problem of every file. `find(id)`. Immutable. |
| `SceneSpawner` | `spawnEntities(scene, registry, prefabs)`, in file order. Gives an interactable the target key `<scene>/<entity id>`. |

## 3. Class relationships

```mermaid
classDiagram
    class GameSession {
        +tick(FrameTime, PlayerControlComponent)
        +requestMapChange(int, optional~SpawnPoint~)
        +world() World
        +inventory() InventoryService
        -loadMapAndSpawn(int, optional~SpawnPoint~, PlayerCarryOver_ptr)
        -applyMapChange(MapChange)
    }
    class SessionDeps
    class SessionContext
    class EntityFactory
    class MapCatalog
    class World
    class SpatialIndex
    class SessionNavigation
    class INavigationQuery {
        <<interface>>
    }
    class InventoryService
    class InteractionFlags
    class InteractionDirector
    class AnimationSystem
    class SystemScheduler~SessionContext~
    class AssetDatabase
    class EventBus
    class IInteractionPresenter {
        <<interface>>
    }

    GameSession "1" *-- "1" EntityFactory
    GameSession "1" *-- "1" MapCatalog
    GameSession "1" *-- "1" World
    GameSession "1" *-- "1" SpatialIndex
    GameSession "1" *-- "1" SessionNavigation
    GameSession "1" *-- "1" InventoryService
    GameSession "1" *-- "1" InteractionFlags
    GameSession "1" *-- "1" InteractionDirector
    GameSession "1" *-- "1" AnimationSystem
    GameSession "1" *-- "1" SystemScheduler~SessionContext~
    GameSession "1" *-- "1" SessionContext : last member
    GameSession --> AssetDatabase : const reference
    GameSession --> EventBus : reference
    GameSession ..> SessionDeps : constructor argument
    INavigationQuery <|.. SessionNavigation
    SessionNavigation --> World : map and registry, const references
    SessionNavigation --> SpatialIndex : const reference
    SessionContext --> SpatialIndex : reference
    SessionContext --> InteractionDirector : reference
    InteractionDirector --> IInteractionPresenter : reference, from SessionDeps
```

## 4. Ownership and lifetime

- Members are declared in dependency order: `world_` and `spatial_` before `navigation_`; `world_` before
  `inventory_`; `inventory_` and `interactionFlags_` before `interactions_`; `ctx_` last, because it refers to all of
  them. Destruction runs the other way.
- Everything in `SessionDeps` must outlive the session: the database and the bus belong to `Application` and
  `PokemonGame`, the presenter to the `GameplayState` that owns the session (declared before it).
- `player_` and `camera_` are `EntityID`s, re-created on every map load. `SessionContext` holds `const EntityID&` to
  the members, so systems always see the current ones.

## 5. Runtime flow

### 5.1 The schedule

| Stage | Systems, in order |
|---|---|
| Input | (none) |
| FixedUpdate (×`fixedSteps`, `fixedDt`) | `SpatialIndex` (rebuild) → `PlayerMovement` (+ re-index) → `CreatureAI` → `AIMovement` (+ re-index each) → `Direction` → `VelocityIntegration` → `ItemPickup` → `InteractionDetect` → `Lifetime` → `ConsumeInputPresses` |
| Update (frame `dt`) | `InteractionDirector` (timed steps) |
| PostUpdate | `MovementAnimation` → `FloatingText` |
| Presentation | `Animation` → `Camera` |

```mermaid
flowchart TD
    A["fixed step"] --> B["SpatialIndex: SessionSpatial::rebuild (every Position + Collision box, world items at one tile)"]
    B --> C["PlayerMovement: MovementSystem::update(player), then reindex(player)"]
    C --> D["CreatureAI: wander decisions"]
    D --> E["AIMovement: each WanderAI entity: MovementSystem::update, then reindex(it)"]
    E --> F["Direction, VelocityIntegration (popups)"]
    F --> G["ItemPickup: query the player box, gather hits, then pickup and drop picked items from the index"]
    G --> H["InteractionDetect: nearest interactable in reach, publish InteractionRequested"]
    H --> I["Lifetime: destroy expired entities"]
    I --> J["ConsumeInputPresses: clear interact and jump presses"]
```

`isBlocked` (asked by `MovementSystem` through `SessionNavigation`) queries the index, so each mover must be
re-indexed right after it moves for the next mover to collide with its new box. Anything that moves an entity with a
box during the fixed step has to re-index it.

### 5.2 Map change

```mermaid
sequenceDiagram
    participant GS as "GameplayState (F5, Debug)"
    participant S as "GameSession"
    participant Cat as "MapCatalog"
    participant MP as "MapParser"
    participant W as "World"
    participant Sp as "MapSpawner"
    participant Bus as "EventBus"

    GS->>S: requestMapChange(id)
    GS->>S: tick(...)
    S->>S: runFrame (systems see the old map)
    S->>S: takePlayerCarryOver(registry, player)
    S->>Cat: find(id) (unknown: throw EngineException, nothing changed)
    S->>MP: parseFile(path) (bad file: throw, nothing changed)
    S->>W: replaceMap(MapSpawner::buildMap(desc)) (clears the registry)
    S->>Sp: spawnEntities(desc, registry, ...)
    S->>S: makePlayer(carried), camera, rebuild the spatial index
    S->>S: clear pending presses
    S->>Bus: publish(MapLoaded{id, player, camera})
```

Everything that can fail runs before `replaceMap`. The director aborts a running script when `MapLoaded` arrives.
The first map is loaded the same way from the constructor, without carry-over or `MapLoaded`.

### 5.3 Startup map check

`PokemonGame::CreateInitialState` calls `MapLinks::checkAll(manifest.maps, assets)` once. For each listed map it
parses the file, compares the file's `id` with the listed id, and reports every tile render id, archetype,
`species<id>` archetype, item id and `interaction` override that `MapSpawner` would otherwise log and skip.

### 5.4 Scenes

```mermaid
flowchart LR
    A["*.scene.json"] --> B["SceneParser::parse"]
    P["PrefabLibrary::compile (prefab + overrides)"] --> B
    T["Tileset per layer"] --> B
    B --> C["Scene in SceneLibrary"]
    C --> D["SceneSpawner::spawnEntities"]
```

Everything that can be wrong is found while parsing, so entering a scene can't fail. A `Scene` holds definitions that
only the `PrefabLibrary` it was parsed with can spawn.

## 6. Source references

| Topic | File |
|---|---|
| Members and their order | `include/game/session/GameSession.h` |
| Tick, map load and change | `src/game/session/GameSession.cpp` |
| The schedule table | `src/game/session/SessionSchedule.cpp` |
| Index refresh | `src/game/session/SessionSpatial.cpp` |
| Spawning, map check | `src/game/session/MapSpawner.cpp`, `src/game/session/MapLinks.cpp` |
| Scenes | `src/game/session/SceneParser.cpp`, `src/game/session/SceneLibrary.cpp`, `src/game/session/SceneSpawner.cpp` |
