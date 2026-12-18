# Scenes, scene entry and warps

[← Asset docs](../README.md)

## 1. Overview

A **scene** is a map (tile layers), named spawn points, named areas (optional) and a list of prefab placements. All scenes are parsed and
compiled **at startup** into a `SceneLibrary` (A08a). Entering a scene then reads no JSON and cannot fail on content.
`GameSession` enters scenes by id and spawn name (A08b). **Warps** and **touch triggers** (A10) let the player move
between scenes, or start a script by walking into a box. Both use one enter rule, `TriggerContact`. The scene files
themselves are generated from **Tiled** maps (A12).

## 2. Build structure

- All C++ here is in the `pokemon_rpg` library: `games/pokemon_rpg/include/pokemon_rpg/session` (`Scene`, `SceneParser`, `SceneLibrary`,
  `SceneSpawner`, `SessionContent`, `GameSession`) and `games/pokemon_rpg/include/pokemon_rpg/ecs/interaction` (`WarpComponent`, `WarpSystem`,
  `TriggerContact`, `InteractableComponent`, `InteractionSystem`, `MapChange`).
- It depends on `engine` for `PrefabLibrary`, `ComponentDefs`, `Registry` and `AssetDatabase`. The tilesets are game
  kinds (`Tileset`, in `pokemon_rpg/content`).
- `games/pokemon_rpg/scripts/import_tiled.py` is a standalone Python tool, not built or run by CMake. `games/pokemon_rpg/maps/` is not copied into the build.

## 3. Important classes

| Class | Role |
|---|---|
| `Scene` | A compiled scene: `id`, `name`, `Map` (tile layers, each with a **copy** of its `Tileset`), `spawns` (world pixels, always has `default`), `areas` (named rectangles in world pixels, often none; D150), and `entities` (`id`, `ComponentDefs`, position) |
| `SceneParser` | A namespace. Strict JSON → `Scene`. Converts tile positions to world pixels, checks that each area lies in the scene and is at least 3x2 tiles, compiles each placement through `PrefabLibrary::compile`, and requires an `id` for interactable entities |
| `SceneLibrary` | Every `*.scene.json`, by id. Exists only if all of them parsed. Immutable |
| `SceneSpawner` | A namespace. Spawns a scene's entities in file order, and stamps `InteractableComponent::targetKey = "<scene>/<id>"` |
| `SessionContent` | Prefabs + scenes + player definitions, the species' forms and the members of the placed teams (D157). Also checks every placed warp's target scene and spawn, which needs all the scenes loaded |
| `GameSession` | One playthrough. `enterScene` swaps the map, spawns the scene, then the player and camera. `requestMapChange` defers a change to the end of the tick |
| `TriggerContact` | Runtime flag `armed`. Fires once when the player's box starts to overlap, and again only after the player has left |
| `WarpComponent` / `WarpSystem` | Target `sceneId` + `spawn`. The system asks `MapChangeFn` for the change, unless a script is running |
| `InteractableComponent` (`Trigger::Touch`) / `InteractionSystem::UpdateTouch` | Publishes `InteractionRequested` when the player walks in |

## 4. Class relationships

```mermaid
classDiagram
    namespace engine {
        class PrefabLibrary
        class ComponentDefs
        class Registry
    }
    namespace pokemon_rpg {
        class SessionContent {
            +PrefabLibrary prefabs
            +SceneLibrary scenes
            +ComponentDefs player
        }
        class SceneLibrary {
            -map~string, Scene~ scenes_
            +load(folder, source, prefabs, assets)$
            +find(id) const Scene*
            +forEach(fn)
        }
        class Scene {
            +string id
            +string name
            +Map map
            +map~string, SpawnPoint~ spawns
            +map~string, FloatRect~ areas
            +vector~Entity~ entities
        }
        class SceneEntity {
            +string id
            +ComponentDefs components
            +Vec2f position
        }
        class Map
        class TileLayer {
            +Tileset tileset
            +vector~int~ cells
        }
        class SceneParser {
            <<namespace>>
            +parse(json, id, prefabs, assets)$
        }
        class SceneSpawner {
            <<namespace>>
            +spawnEntities(scene, registry, prefabs)$
        }
        class GameSession {
            -World world_
            -InteractionDirector interactions_
            -optional~MapChange~ pendingMapChange_
            +requestMapChange(sceneId, spawn)
            -enterScene(sceneId, spawn, carried)
        }
        class World {
            -Registry registry_
            -Map active_map_
            +replaceMap(Map)
        }
        class WarpComponent {
            +string sceneId
            +string spawn
            +TriggerContact contact
        }
        class InteractableComponent {
            +string interactionId
            +string targetKey
            +Trigger trigger
            +TriggerContact contact
        }
        class TriggerContact {
            +bool armed
        }
    }

    SessionContent "1" *-- "1" SceneLibrary
    SessionContent "1" *-- "1" PrefabLibrary
    SceneLibrary "1" *-- "1..*" Scene : by id
    Scene "1" *-- "1" Map
    Scene "1" *-- "0..*" SceneEntity
    SceneEntity "1" *-- "1" ComponentDefs
    Map "1" *-- "1..*" TileLayer
    SceneParser ..> PrefabLibrary : compile()
    SceneParser ..> Scene : creates
    SceneSpawner ..> PrefabLibrary : spawn()
    SceneSpawner ..> Registry : creates entities
    GameSession --> SessionContent : const reference
    GameSession "1" *-- "1" World
    World "1" *-- "1" Registry
    World "1" *-- "1" Map : copy of Scene::map
    WarpComponent *-- TriggerContact
    InteractableComponent *-- TriggerContact
```

A scene has at least one layer, which the parser enforces
([SceneParser.cpp:296-305](../../../games/pokemon_rpg/src/session/SceneParser.cpp#L296-L305)). At least one scene must exist,
because `game.json`'s `startScene` has to name one.

## 5. Ownership model

```mermaid
flowchart TD
    PG["PokemonGame"] -->|"std::optional"| SC["SessionContent"]
    SC -->|"value"| SL["SceneLibrary"]
    SL -->|"std::map by value"| S["Scene"]
    S -->|"value"| SM["Map (authored)"]
    SM -->|"value: copy of the Tileset"| TL["TileLayer"]
    S -->|"value"| SE["Scene::Entity → ComponentDefs"]

    GPS["GameplayState"] -->|"unique_ptr session_"| GS["GameSession"]
    GPS -->|"value member, declared before session_"| Pres["StateStackPresenter"]
    GS -.->|"const reference content_"| SC
    GS -->|"value member"| W["World"]
    W -->|"value"| R["Registry"]
    W -->|"value: assigned a copy on each scene entry"| AM["Map (active)"]
    R -->|"pools own"| C["WarpComponent, InteractableComponent, ..."]
    GS -->|"value: std::function capturing this"| MC["changeMap_ (MapChangeFn)"]
    Ctx["SessionContext (GameSession member)"] -.->|"const reference"| MC
    Ctx -.->|"const reference: survives replaceMap"| AM
```

- **The session plays on a copy of the map.** `World::replaceMap(scene->map)` copies the authored map into the
  `World`'s map, which is assigned in place. So `SessionContext::map` stays valid across scene changes
  ([World.h:21-28](../../../games/pokemon_rpg/include/pokemon_rpg/world/World.h#L21-L28), [Scene.h:31](../../../games/pokemon_rpg/include/pokemon_rpg/session/Scene.h#L31)).
- **A tile layer carries its own copy of its `Tileset`.** The map doesn't depend on the asset database after it is built.
- **Every entity dies on a scene change**: `replaceMap` calls `registry_.clear()`. Only `PlayerCarryOver` (inventory,
  health) survives, and it is taken from the old player before the clear and applied to the new one
  ([GameSession.cpp:121-133](../../../games/pokemon_rpg/src/session/GameSession.cpp#L121-L133)). `InteractionFlags` is a session
  member and isn't cleared, so completed one-shots stay completed.
- **Warps can't include session code.** The ECS layer calls `MapChangeFn` (a `std::function` from
  [MapChange.h](../../../games/pokemon_rpg/include/pokemon_rpg/ecs/interaction/MapChange.h)), which `GameSession` binds to its own
  `requestMapChange`.

## 6. Lifecycle

### 6.1 A scene change through a warp

```mermaid
flowchart TD
    A["FixedUpdate 'Warp': TriggerContacts::update over WarpComponent"]
    B{"player box entered<br/>an armed warp?"}
    C{"InteractionDirector<br/>isRunning?"}
    D["ignored: warp disarmed,<br/>the player must leave and re-enter"]
    E["changeMap(scene, spawn) → requestMapChange:<br/>pendingMapChange_ set (a later request replaces it)"]
    F["rest of the schedule runs on the old scene"]
    G["end of GameSession::tick: pending reset,<br/>applyMapChange"]
    H["takePlayerCarryOver"]
    I["enterScene: find scene + spawn (EngineException if missing),<br/>replaceMap → registry.clear, copy map"]
    J["SceneSpawner::spawnEntities: new triggers start unarmed"]
    K["spawn player from content.player, apply carry-over,<br/>camera, SessionSpatial::rebuild"]
    L["drop unconsumed presses, publish MapLoaded"]
    M["OnFrameEnd dispatch: InteractionDirector aborts any script"]

    A --> B
    B -->|"no"| A
    B -->|"yes"| C
    C -->|"yes"| D
    C -->|"no"| E --> F --> G --> H --> I --> J --> K --> L --> M
```

- **Deferred on purpose**: a change requested mid-step doesn't invalidate the ids and services that the systems still
  running in that tick hold ([GameSession.h:90-98](../../../games/pokemon_rpg/include/pokemon_rpg/session/GameSession.h#L90-L98)).
- **Arriving on a trigger doesn't fire it.** Every trigger component is new after a scene entry, and `TriggerContact`
  starts unarmed. It only arms on a step where the player is outside it
  ([TriggerContact.h:8-38](../../../games/pokemon_rpg/include/pokemon_rpg/ecs/interaction/TriggerContact.h#L8-L38)).
- **One warp per step**: of several entered warps, the lowest entity id wins
  ([TriggerContact.h:55-76](../../../games/pokemon_rpg/include/pokemon_rpg/ecs/interaction/TriggerContact.h#L55-L76)).
- The constructor also enters a scene (`GameSession(deps, startScene)`). It goes through the same `enterScene`, without
  carry-over and without `MapLoaded` ([GameSession.cpp:32-47](../../../games/pokemon_rpg/src/session/GameSession.cpp#L32-L47)).

### 6.2 Fixed-step order

The order in which the schedule runs these systems is part of the behaviour
([SessionSchedule.cpp:122-132](../../../games/pokemon_rpg/src/session/SessionSchedule.cpp#L122-L132)):

```mermaid
flowchart LR
    Mv["movement systems"] --> IP["ItemPickup"] --> Wp["Warp"] --> ID["InteractionDetect (press)"] --> TD["TouchDetect"] --> LT["Lifetime"] --> CP["ConsumeInputPresses"]
```

- Warp runs after every move, so the player's box is where the step leaves it.
- If a press and a touch happen in the same step, the press is published first, so its script starts and the touch
  request is dropped by the busy director.
- *Inferred from the code*: when an entity is both a warp and a touch interactable, the warp's map change is applied
  at the end of the tick. The touch's `InteractionRequested` is dispatched later, in `OnFrameEnd`. By then its actor
  (the old player) is dead, and `InteractionDirector::handleRequested` ignores requests from dead actors
  ([InteractionDirector.cpp:24-33](../../../games/pokemon_rpg/src/domain/interaction/InteractionDirector.cpp#L24-L33)). This
  matches FORMAT §8.2: "An entity that is also a warp takes the player away instead".

### 6.3 Authoring: Tiled → scene file

```mermaid
flowchart LR
    T["games/pokemon_rpg/maps/&lt;id&gt;.tmj<br/>+ games/pokemon_rpg/maps/tilesets/*.tsj"] -->|"python games/pokemon_rpg/scripts/import_tiled.py"| P{"every map valid?"}
    P -->|"no: list every problem, write nothing, exit 1"| X["fix the map"]
    P -->|"yes"| S["games/pokemon_rpg/assets/scenes/&lt;id&gt;.scene.json"]
    S -->|"--check: fails if a file differs"| CI["consistency check"]
    S -->|"at game start"| L["SceneLibrary::load (prefab ids, keys)"]
    S -->|"ctest"| ST["ShippedContentTests"]
```

The importer reads points as spawns and entities, and the rectangles of the layer `areas` as areas. It knows the Tiled
format but **not** prefabs or components, nor what an area is for or how large it must be. A wrong prefab id or component key in a map is
only reported by the game's loader or by `ShippedContentTests`
([FORMAT.md §6.1](../FORMAT.md#61-painting-a-scene-in-tiled)).

## 7. Other architectural considerations

- **Stable target keys** (D44): `SceneSpawner` writes `"<scene id>/<entity id>"` into every interactable. Because of
  this, a one-shot interaction stays done after the player leaves the scene and comes back. `SceneParser` requires
  the `id` whenever the merged entity has an `interactable`
  ([SceneParser.cpp:206-207](../../../games/pokemon_rpg/src/session/SceneParser.cpp#L206-L207)).
- **Warp targets are a cross-file rule**. The `warp` component check can't see other scenes, so `SessionContent`
  checks every placed warp after all scenes are loaded. A warp prefab that is never placed isn't checked
  ([SessionContent.cpp:36-58](../../../games/pokemon_rpg/src/session/SessionContent.cpp#L36-L58)).
- **Fail-fast at runtime too**: an unknown scene or spawn in `enterScene` throws `EngineException`. Content can't cause
  it after the load checks. Only code passing a bad id can. `pendingMapChange_` is reset before applying, so a
  throwing change isn't retried every frame.
- **Potential risk (from PROGRESS, A10)**: nothing stops the player from walking while a script runs, unless an
  overlay freezes the session. Warps and touch triggers ignore entries during a script, but the player can still
  wander off mid-script.

## 8. Source references

| What | Where |
|---|---|
| `Scene` | [Scene.h](../../../games/pokemon_rpg/include/pokemon_rpg/session/Scene.h) |
| Parser | [SceneParser.cpp:282-322](../../../games/pokemon_rpg/src/session/SceneParser.cpp#L282-L322) |
| Library | [SceneLibrary.h](../../../games/pokemon_rpg/include/pokemon_rpg/session/SceneLibrary.h), [SceneLibrary.cpp](../../../games/pokemon_rpg/src/session/SceneLibrary.cpp) |
| Spawner, target keys | [SceneSpawner.cpp:7-15](../../../games/pokemon_rpg/src/session/SceneSpawner.cpp#L7-L15) |
| Scene entry, map change | [GameSession.cpp:49-133](../../../games/pokemon_rpg/src/session/GameSession.cpp#L49-L133) |
| Session members, deps | [GameSession.h:27-139](../../../games/pokemon_rpg/include/pokemon_rpg/session/GameSession.h#L27-L139) |
| Enter rule | [TriggerContact.h](../../../games/pokemon_rpg/include/pokemon_rpg/ecs/interaction/TriggerContact.h) |
| Warps | [WarpComponent.h](../../../games/pokemon_rpg/include/pokemon_rpg/ecs/interaction/WarpComponent.h), [WarpSystem.cpp](../../../games/pokemon_rpg/src/ecs/interaction/WarpSystem.cpp) |
| Touch triggers | [InteractionSystem.h:93-103](../../../games/pokemon_rpg/include/pokemon_rpg/ecs/interaction/InteractionSystem.h#L93-L103) |
| Tiled importer | [games/pokemon_rpg/scripts/import_tiled.py](../../../games/pokemon_rpg/scripts/import_tiled.py) |

## 9. Unknowns and limitations

- The rest of `GameSession` (navigation, spatial index, rendering) is described in
  [game-session](../../01_architecture/modules/game-session.md) and isn't repeated here.
- The importer was read only at the level of its functions (`convert`, `object_layer`, `add_area`, `tile_layer`, `overrides`).
  Its mapping rules are taken from FORMAT §6.1, which the A12 commit wrote alongside it.
- PROGRESS records that nobody has yet opened the two maps in Tiled to compare them with the game.
