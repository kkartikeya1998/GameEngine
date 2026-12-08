# Game World

> *Changed in S20:* `MapCatalog` takes the manifest's `{id, path}` list (`SessionDeps::maps`); the folder scan and its
> SAX id reader are gone, and map paths no longer come from `AssetPaths.h` (deleted).

> *Changed in S16:* `MapLoader` is deleted. Loading is now `MapCatalog` (id → file; a SAX scan for the top-level
> `"id"`, once per session) → `MapParser::parseFile` (`Result<MapDescription, AssetError>`, no registry) →
> `World::replaceMap(MapSpawner::buildMap(...))` → `MapSpawner::spawnEntities` (`session/`). `GameSession` runs that
> order, so a bad map fails before anything is cleared. `World` holds only `Registry` + `Map`. The map's spawn lives in
> `MapDescription::spawn` (`Map::spawn()` is gone). Sections below that name `MapLoader` describe the code before S16.

## 1. Overview

`game/world` holds the level a gameplay session plays in: the tile grid, the entity `Registry`, and the code that fills both from a map JSON file.

| Class | Role |
|---|---|
| `World` | Owns the `MapLoader`, the session's `Registry` and the active `Map`. `loadMap(id)` clears the registry and repopulates it. |
| `Map` | Fixed-size `vector<Tile>` grid. Answers "can a box in this mode stand here?" (`isPassable`). |
| `Tile` | Value type: the sprite to draw (`SpriteAssetComponent` + `SpriteFrameComponent`), a `TerrainType`, and allowed `MovementMode`s. *Changed in S15:* `MovementMode` is `Traversal` (`world/Traversal.h`), so `Tile.h` no longer includes `game/ecs`. |
| `MapLoader` | Discovers map files by scanning `assets/maps/`, then for one id builds the `Map` and spawns map objects, wild creatures and item pickups through the game's `EntityFactory`. |

Tiles are **not** entities. They live in `Map` as plain values and are drawn directly by `GameplayState::Render`. Everything that moves, collides as an object, or can be interacted with is an entity in `World::registry_`.

## 2. Build Structure

- **CMake project:** `PokemonProject` (root), part of the `PokemonProject` executable. *Changed in S02:* `src/game/**` is now the `game` static library; the `PokemonProject` exe is only `src/main.cpp`.
- **Translation units:**
  - `src/game/world/World.cpp`
  - `src/game/world/Map.cpp`
  - `src/game/world/MapLoader.cpp`

  `Tile` is header-only.
- **Depends on (engine):**
  - [engine-ecs](engine-ecs.md): `Registry`, `EntityFactory`, `SpriteAssetComponent`, `SpriteFrameComponent`, `AABB`
  - [engine-assets](engine-assets.md): `AssetDatabase::findRender` / `findCollision`
  - [engine-support](engine-support.md): `EngineException`, `ENGINE_ASSERT`, `Logger`
  - vendored `nlohmann::json`
- **Depends on (game):**
  - [game-ecs](game-ecs.md):
    - `MovementMode` (`include/game/world/Tile.h:5`)
    - `makeWildPokemon`, `TileCoord`, `InteractableComponent`, `WorldItemComponent` (`src/game/world/MapLoader.cpp:4-5`, `12-13`)
  - [game-assets](game-assets.md): `Assets::MAPS` (`MapLoader.cpp:8`, `39`)
  - [game-core](game-core.md): `GameConstants::TILE_SIZE` (`Map.cpp:2`) (*Changed in S05:* `Map(width, height, tileSize)` stores its tile size; `MapLoader`/`World` take `const GameConfig&`, and `loadInto`/`loadMap` take `Random&` for wild levels)
- **Used by:**
  - `GameController`, which owns the `World` ([game-core](game-core.md)). *Changed in S10:* `GameSession` owns it; `World` also takes an optional maps folder
  - `MovementSystem`, which takes a `const Map&` (`include/game/ecs/movement/MovementSystem.h:6`, `20`)
  - `GameplayState`, which draws tiles and computes camera bounds ([game-states-ui](game-states-ui.md))
- **Include cycle:** `game-world ⇄ game-ecs`. See [project-overview §4](../project-overview.md#4-module-dependencies).

## 3. Important Classes

| Class | Kind | Role |
|---|---|---|
| `World` | concrete class | Members in declaration order: `MapLoader loader_`, `Registry registry_`, `Map active_map_{1, 1}` (a placeholder until the first load). `loadMap` = `registry_.clear()` + `loader_.loadInto(registry_, active_map_, id)`. `include/game/world/World.h:9-24`, `src/game/world/World.cpp:3-12` |
| `MapLoader` | concrete class | Holds `const AssetDatabase&` and `const EntityFactory&`. On construction, scans `assets/maps/*.json` for `{id, path}` pairs. `loadInto` is `const`. `include/game/world/MapLoader.h:16-33`, `src/game/world/MapLoader.cpp:27-246` |
| `MapMetadata` | struct | `{int id; string path;}`, one per scanned file. `MapLoader.h:11-14` |
| `Map` | concrete class | Row-major `vector<Tile>`, `width × height`. The default constructor is deleted, and the constructor throws on non-positive size. `tile_at` asserts in-bounds, and the assert is active in Release (`engine/include/engine/utility/Assert.h:12-16`). `include/game/world/Map.h:8-31`, `src/game/world/Map.cpp:8-63` |
| `Tile` | value class | `SpriteAssetComponent`, `SpriteFrameComponent`, `TerrainType` (Ground/Wall/Water, default Ground), `MovementMode` (default Walking). `include/game/world/Tile.h:9-45` |

## 4. Class Relationships

```mermaid
classDiagram
    namespace Engine {
        class Registry {
            +clear()
            +create() EntityID
            +destroy(EntityID)
        }
        class EntityFactory {
            +populate(Registry&, EntityID, archetypeId, x, y, layer) Result
        }
        class AssetDatabase {
            +findRender(id) RenderAssetMetadata_ptr
            +findCollision(id) CollisionAssetMetadata_ptr
        }
        class SpriteAssetComponent {
            <<struct>>
        }
        class SpriteFrameComponent {
            <<struct>>
        }
        class AABB {
            <<struct>>
        }
    }
    namespace Game {
        class GameController
        class World {
            -MapLoader loader_
            -Registry registry_
            -Map active_map_
            +World(AssetDatabase, EntityFactory)
            +loadMap(int)
            +registry() Registry&
            +getActiveMap() Map
        }
        class MapLoader {
            -const AssetDatabase& assets_
            -const EntityFactory& entities_
            -string maps_folder_
            -vector~MapMetadata~ maps_metadata_
            +loadInto(Registry&, Map&, int)
            -loadMetadata()
        }
        class MapMetadata {
            <<struct>>
            +int id
            +string path
        }
        class Map {
            -vector~Tile~ tiles
            -int width
            -int height
            +tile_at(x, y) Tile&
            +set_tile(x, y, Tile)
            +isPassable(AABB, MovementMode) bool
            +isWalkable(AABB) bool
        }
        class Tile {
            -SpriteAssetComponent spriteAsset_
            -SpriteFrameComponent spriteFrame_
            -TerrainType terrain_
            -MovementMode movementFlags_
        }
        class TerrainType {
            <<enumeration>>
            Ground
            Wall
            Water
        }
        class MovementMode {
            <<enumeration>>
            None
            Walking
            Surfing
            Flying
        }
        class WildPokemonFactory {
            <<function>>
            +makeWildPokemon(...) EntityID
        }
        class MovementSystem {
            <<namespace>>
        }
        class GameplayState
    }

    GameController "1" *-- "1" World : world_
    GameController "1" *-- "1" EntityFactory : entityFactory_
    World "1" *-- "1" MapLoader : loader_
    World "1" *-- "1" Registry : registry_
    World "1" *-- "1" Map : active_map_
    MapLoader "1" *-- "0..*" MapMetadata : maps_metadata_
    MapLoader --> AssetDatabase : assets_
    MapLoader --> EntityFactory : entities_
    MapLoader ..> Registry : loadInto fills
    MapLoader ..> Map : loadInto replaces
    MapLoader ..> WildPokemonFactory : wild_pokemon
    Map "1" *-- "1..*" Tile : tiles
    Tile "1" *-- "1" SpriteAssetComponent
    Tile "1" *-- "1" SpriteFrameComponent
    Tile ..> TerrainType
    Tile ..> MovementMode
    Map ..> AABB : isPassable
    MovementSystem ..> Map : bounds + isPassable
    GameplayState ..> Map : draws tiles, camera bounds
```

Notes:
- **`World` stores no reference to the factory.** It receives `const EntityFactory&` only to pass it to `MapLoader` (`World.cpp:3-6`). The reference held for the session is `MapLoader::entities_` (`MapLoader.h:28`). That is why `GameController` declares `entityFactory_` before `world_` (`include/game/gameplay/GameController.h:33-34`).
- **`Map` has `1..*` tiles.** The constructor rejects zero or negative dimensions (`Map.cpp:12-14`). The placeholder `Map{1, 1}` holds one default tile.
- **`Tile` reuses engine ECS component structs as plain data.** They are not registered in any `Registry`. `GameplayState::Render` reads `getSpriteFrame().name`, `renderScale`, `layer` and `z` from each tile (`src/game/state/GameplayState.cpp:158-167`).

## 5. Ownership Model

```mermaid
flowchart TD
    GPS[GameplayState]
    CTRL[GameController]
    EF[EntityFactory]
    WORLD[World]
    LOADER[MapLoader]
    MMETA["vector#lt;MapMetadata#gt;<br/>(id, path) per scanned file"]
    REG[Registry]
    ENT["map objects, wild creatures,<br/>item pickups, player, camera, popups"]
    MAP[Map]
    TILES["vector#lt;Tile#gt;"]
    ADB[AssetDatabase]
    JSON["map JSON (nlohmann::json)<br/>stack local in loadInto"]

    GPS -->|"unique_ptr: owns"| CTRL
    CTRL -->|"value: owns (declared 1st)"| EF
    CTRL -->|"value: owns (declared 2nd)"| WORLD
    WORLD -->|value: owns| LOADER
    WORLD -->|value: owns| REG
    WORLD -->|value: owns| MAP
    LOADER -->|value: owns| MMETA
    REG -->|"pools: own all components"| ENT
    MAP -->|value: owns| TILES
    LOADER -.->|"const ref: non-owning"| ADB
    LOADER -.->|"const ref: non-owning"| EF
    LOADER -->|"value: owns, destroyed on return"| JSON
```

### Ownership decisions

- **One `Registry` per session, and it outlives individual maps.** `loadMap` clears it instead of replacing it (`World.cpp:10`), so every reference to it stays valid across map loads. That includes `GameplayEventHandler::registry_`, `InventoryState::registry_` and the `Registry&` captured by closures. Entity *ids* don't survive, because `clear()` bumps every generation (see [game-core §5](game-core.md#ownership-decisions)).
- **The `Map` is replaced by assignment, not reallocated in place.** `loadInto` does `map = Map(width, height)` (`MapLoader.cpp:113`). `World::getActiveMap()` returns a reference to the same `active_map_` object, so references to the `Map` stay valid. References to individual `Tile`s don't. Nothing holds one across frames.
- **`MapLoader` holds two const references** (`MapLoader.h:27-28`). Both point to longer-lived objects: the database is owned by `Application`, and the factory is a sibling member of `GameController` declared before `World`.
- **Tile sprite data is copied.** Each `Tile` copies `RenderData` fields out of `RenderAssetMetadata` (`MapLoader.cpp:154-166`). Tiles don't point into the asset database.

## 6. Lifecycle

### 6.1 Map JSON loading path

```mermaid
flowchart TD
    A["GameplayState::OnEnter → make_unique#lt;GameController#gt;(1, 200, 800, ...)"]
    B["GameController: entityFactory_ = makeGameEntityFactory(assets)"]
    C["World(assets, factory) → MapLoader(assets, factory)"]
    D["MapLoader::loadMetadata: for every *.json in assets/maps<br/>parse whole file, record (j.value('id', -1), path)<br/>malformed → LOG_ERROR, skip"]
    E["World::loadMap(1): registry_.clear()"]
    F["loadInto: find first metadata with id == 1<br/>none → EngineException"]
    G["open + parse map file<br/>fail → EngineException"]
    H["map = Map(width, height)"]
    I{"tiles.size() == width × height?"}
    J["per tile (row-major): findRender(id)<br/>missing → LOG_ERROR, tile left default<br/>findCollision(id) solid → TerrainType::Wall<br/>set sprite asset + frame → set_tile"]
    K["map_objects: create + populate(type)<br/>Result error → LOG_ERROR, destroy entity"]
    L["wild_pokemon: level = rand in [min, max]<br/>allowedTiles → makeWildPokemon<br/>giftInteraction → add InteractableComponent"]
    M["item_pickups: create + populate(archetype)<br/>error → destroy; else add WorldItemComponent"]
    N["back in GameController: makePlayer(200, 800)"]
    X["EngineException / json exception → propagates out of<br/>StateMachine::Update → Application::Run → main (fatal)"]

    A --> B --> C --> D --> E --> F --> G --> H --> I
    I -->|yes| J --> K --> L --> M --> N
    I -->|no| X
    F -.-> X
    G -.-> X
```

Evidence by step:
- Scan: `src/game/world/MapLoader.cpp:33-67`.
- Lookup and open: `69-108`.
- Size and tiles: `110-169`.
- Objects: `171-188`.
- Wild creatures: `190-222`.
- Items: `224-245`.
- Player: `src/game/gameplay/GameController.cpp:24-25`.

What the loading code establishes:

- **The map is chosen by an `"id"` field, not by file name.** Every `.json` file in `assets/maps/` is opened and fully parsed at `MapLoader` construction, including the non-map metadata files that live in the same folder: `object_metadatav2.json`, `object_metadatav3.json` (182 KB), `tileset_metadatav2.json` and `tileset_metadatav21.json`. They have no `"id"`, so each gets `id = -1`. The only filename exclusion is `"object_metadata.json"` (`MapLoader.cpp:44`), which no longer exists. The current files are `…v2`/`…v3`. If two maps share an id, the first in `directory_iterator` order wins, and that order is unspecified.
- **Discovery is repeated per session.** It runs in `MapLoader`'s constructor, so every `GameController` construction (every `OnEnter`) rescans and reparses the folder. Discovery isn't redone per `loadMap`.
- **Error handling depends on where the problem is:**

  | Problem | Result |
  |---|---|
  | Unknown map id, unreadable file, malformed JSON, tile-count mismatch | Fatal `EngineException` (`MapLoader.cpp:92`, `98`, `107`, `119`) |
  | Unknown tile id | Logged, tile left blank (`129-141`) |
  | Unknown object or item archetype | Logged, entity destroyed (`182-186`, `237-242`) |
  | Unknown species | Kept as a `Position`-only entity ([game-ecs §6.1](game-ecs.md#61-entity-kinds)) |
  | Missing required keys (`width`, `height`, `tiles`, `type`, `origin`, `speciesId`, `itemId`) | Not checked at all (see Risks) |
  | *Changed in S03:* missing or mistyped keys, non-positive size | Fatal `EngineException` naming the map file (keys read with `at()`, `json::exception` wrapped in `loadInto`) |
- **A failed load leaves partial state.** The registry is cleared and the `Map` replaced before the tile-count check (`MapLoader.cpp:113-120`). That doesn't matter today, because every such failure is fatal. *Changed in S16:* fixed; parsing finishes before `replaceMap`, and spawning only logs and skips.
- **The map is loaded before the player is spawned.** `loadMap` clears the registry. The player is created afterwards in `GameController`'s constructor body (`GameController.cpp:24-25`). Its spawn point (200, 800) is hard-coded in `GameplayState::OnEnter` and is not taken from the map file.
- **Entity placement.** Map objects and item pickups are spawned on `RenderLayer::Characters` (`MapLoader.cpp:181`, `236`). Wild creatures are too, through `makeWildPokemon`. Map JSON origins are in world pixels. `allowedTiles` are in tile coordinates (`MapLoader.cpp:204-207`).

### 6.2 `World` and `Map` lifetime

```mermaid
flowchart LR
    W0["World ctor: loader_ (scans maps)<br/>registry_ empty, active_map_ = Map{1, 1}"]
    W1["loadMap(1) from GameController ctor"]
    W2["session: systems read registry_ and active_map_ every frame"]
    W3["changeMap → loadMap(n): no caller at 8c8e9d2"]
    W4["~World with GameController<br/>(OnExit, also at shutdown from S07)"]
    W0 --> W1 --> W2 --> W4
    W2 -.-> W3 -.-> W2
```

Members are destroyed in reverse order: `active_map_`, then `registry_` (all components), then `loader_`. None of their destructors depends on another.

## 7. Other Architectural Considerations

### Passability model

`Map::isPassable` (`src/game/world/Map.cpp:39-63`) checks each tile the box overlaps:
- `Wall` blocks every mode.
- `Water` needs Surfing or Flying.
- Otherwise, the tile's `MovementMode` flags must intersect the entity's.

In practice, much of this model is inactive:
- **Terrain only ever becomes `Wall`.** `MapLoader` sets `Wall` only when the tile id has a solid `Collision` entry (`MapLoader.cpp:145-153`). It never sets `Water` or calls `setMovementFlags`, so every tile is Ground/Walking or Wall. The comment at `MapLoader.cpp:150-152` says traversal modes await game-side metadata.
- **No tiles are solid in the reachable content.** No tile id used by map 1 (`simple_summer.json`) or map 2 (`viridian_forest_small.json`) has a `Collision` entry. So **`isPassable` always returns `true` on the shipped maps**. All blocking comes from solid map-object entities, through `CollisionSystem`, and from `MovementSystem::mapBoundsCheck`.
- **Entities never have Surf or Fly.** No entity has a `MovementCapabilityComponent` ([game-ecs](game-ecs.md#observed-behaviour)), so every mover asks for `Walking`.
- **Call order matters.** `isPassable` is only safe after bounds checking. `tile_at` asserts in-bounds and aborts the process on failure, even in Release. `MovementSystem` relies on `&&` short-circuiting to call `mapBoundsCheck` first (`src/game/ecs/movement/MovementSystem.cpp:58`, `72`). Tile indices are computed by truncation (`static_cast<int>(box.x) / TILE_SIZE`, `Map.cpp:40-43`). That is correct only for non-negative coordinates, which the bounds check guarantees. *Changed in S05:* divides by `Map::getTileSize()`. *Changed in S15:* the guard is `Map::inBounds` (was `MovementSystem::mapBoundsCheck`), and `SessionNavigation::isPassable` checks it itself; `INavigationQuery` (`world/INavigationQuery.h`) is the port movement uses.

### Content as loaded (measured from the JSON at `8c8e9d2`)

| File | id | Size (tiles) | Map objects | Wild | Items | Notes |
|---|---|---|---|---|---|---|
| `simple_summer.json` | 1 | 11×7 (1408×896 px) | 36 | 1 | 0 | The only map loaded. One map object carries `giftInteraction`, which is ignored (below) |
| `viridian_forest_small.json` | 2 | 11×7 | 4 | 0 | 0 | Unreachable (no `changeMap` caller) |
| `steam_caves.json` | 3 | 33×26 | 25 | 0 | 0 | Unreachable. Its tile ids (e.g. `steam_caves_Ground_10_0`) and all 25 archetypes (`obj_001`…`obj_025`) are absent from the loaded metadata, so it would load as blank tiles and no objects, with an error per tile and per object |

The map 1 world (1408×896) is larger than the 1024×512 view, so the camera clamps within it (`GameplayState.cpp:24-29`). Horizontally, the camera can scroll 384 px.

### Design decisions and tradeoffs

| Decision | Benefit | Cost / tradeoff |
|---|---|---|
| Tiles are values in a `Map`, not entities | Compact, O(1) lookup by grid position, and the registry isn't flooded with static tiles | Two rendering paths (`submitTile` loop vs entity view). Tile behaviour can't use components |
| One persistent `Registry`, cleared per map | References to the registry stay valid across map changes | Everything is cleared, including the player and camera, so session code must respawn and rebind ([game-core §6.2](game-core.md#62-gameplay-session-gamecontroller-and-gameplayeventhandler)) |
| Maps are discovered by scanning a folder for an `"id"` | New maps need no registration | Every JSON in the folder is parsed, including large non-map metadata. Duplicate ids resolve in an unspecified order. The id-to-file mapping isn't visible in code |
| Tile terrain is derived from engine `Collision.solid` | Reuses existing data, so no extra schema is needed | Water, Surf and Fly can't be expressed in content yet. `TerrainType::Water` and `Tile::setMovementFlags` are unreachable |
| `MapLoader` spawns entities directly | One pass over the file | Map loading depends on game ECS details (`WorldItemComponent`, `InteractableComponent`, `makeWildPokemon`). This creates the `world → ecs` include edge |

### Threading

Single-threaded. Loading happens synchronously on the main thread inside the first frame's `StateMachine::Update`. Map 1 is small, but the full-folder parse is part of that frame's time.

### Observed behaviour

- **The `giftInteraction` on map objects is ignored.** `simple_summer.json:61` gives `SS_Object_BlueBanner` a `giftInteraction`. Only the `wild_pokemon` loop reads that key (`MapLoader.cpp:219-220`), and the `map_objects` loop reads only `type` and `origin` (`175-177`). No warning is logged. *Changed in S16:* every placed entity kind honours `interaction` (or the older `giftInteraction`), checked against the asset database.
- **`MapLoader.cpp:4` has a misleading comment.** It includes `TileRestrictionComponent.h` with the comment "not actually being used", but the same file uses `TileCoord`/`TileCoordHash` from that header for `allowedTiles` (`MapLoader.cpp:204-207`). The include is needed (it also arrives through `WildPokemonFactory.h:14`).
- **Stale comment.** `MapLoader.cpp:209-213` says "I don't have WildPokemon.cpp", which is an editing note. `makeWildPokemon` does handle its `Result` (`include/game/ecs/factories/WildPokemonFactory.h:25-36`).
- **Unused code:**
  - `MapLoader::maps_folder_` (`MapLoader.h:29`) is never read or written.
  - `Map::isWalkable` (`Map.cpp:35-37`) has no caller.
  - `Tile::setMovementFlags` has no caller.
  - `TerrainType::Water` is never assigned.
- **`Tile.h` has `#pragma once` twice** (lines 1 and 7).
- **Spawn levels are deterministic.** The wild creature level uses unseeded `std::rand()` (`MapLoader.cpp:198-199`), so it is the same on every run.

### Potential risks

- **Undefined behaviour on missing keys in map entries.** Entries are iterated as `const auto &entry`, and then `entry["speciesId"]`, `entry["origin"]["x"]`, `entry["type"]`, `entry["itemId"]` and similar are read (`MapLoader.cpp:173-177`, `192-202`, `226-231`). On a `const nlohmann::json`, `operator[]` with a missing key is undefined behaviour: an assertion in nlohmann debug builds, unspecified otherwise. The top-level `j["width"]` / `j["tiles"]` (`MapLoader.cpp:110-115`) are on a non-const object, so a missing key inserts `null` and the conversion then throws a `json::type_error`, which is not an `EngineException`. Neither case gets the friendly error messages used elsewhere in `loadInto`. *Changed in S03:* all keys are read with `at()` on `const json`, and `loadInto` turns any `json::exception` into an `EngineException` with the map path. `MapLoader` also takes an optional maps directory (tests use fixtures).
- **Silent tile holes.** A blank tile from an unknown id is walkable Ground, with an empty sprite name. `RenderSystem` logs the missing frame once per name ([engine-render](engine-render.md)), so a map with many bad tiles produces one log line, not one per tile.
- **The duplicate-id race** in map discovery (§6.1). Two files claiming the same id would make which map loads depend on filesystem enumeration order.
- **Pixel size is configured twice.** `Map::isPassable` and `MovementSystem::mapBoundsCheck` use `GameConstants::TILE_SIZE`, while tile *rendering* uses `EngineConfig::tileSize` through `RenderSystem`. They're equal today ([game-core §7](game-core.md#design-decisions-and-tradeoffs)). *Changed in S05:* both come from `GameConfig::tileSize` (the map stores it, `EngineConfig::tileSize` is derived from it).

## 8. Source References

| Topic | Location |
|---|---|
| World | `include/game/world/World.h:9-24`, `src/game/world/World.cpp:3-12` |
| Map grid and passability | `include/game/world/Map.h:8-31`, `src/game/world/Map.cpp:8-63` |
| Tile | `include/game/world/Tile.h:9-45` |
| MapLoader interface | `include/game/world/MapLoader.h:11-33` |
| Map discovery | `src/game/world/MapLoader.cpp:27-67` |
| Map loading: lookup, parse, tiles | `src/game/world/MapLoader.cpp:69-169` |
| Map loading: entities | `src/game/world/MapLoader.cpp:171-245` |
| Map paths | `include/game/assets/AssetPaths.h:14-15` |
| Bounds check before passability | `src/game/ecs/movement/MovementSystem.cpp:58`, `72`, `88-93` |
| Tile rendering and camera bounds | `src/game/state/GameplayState.cpp:24-29`, `156-167` |
| Session creation (map id, spawn point) | `src/game/state/GameplayState.cpp:66-71`, `src/game/gameplay/GameController.cpp:21-26` |

## 9. Unknowns and Limitations

- **Map transitions.** No warp or transition data exists in the map files, and `changeMap` has no caller. How maps are meant to connect, and whether the spawn point should come from the map, isn't established in code. *Changed in S13:* a map may name `"spawn": {"x","y"}` (`Map::spawn()`, fallback 200,800, D23); Debug F5 cycles maps 1 ⇄ 2 through `GameSession::requestMapChange`. Still no warp data.
- **Whether `steam_caves.json` is meant to load.** Its metadata (tiles and `obj_*` archetypes) may be in `object_metadatav3.json` or `tileset_metadatav2.json`, which are present but not loaded. This was not verified.
- **Water and traversal metadata.** The model (`TerrainType::Water`, `MovementMode` on tiles) is in place, but no data path feeds it. The intended schema is unknown.
- **The data audit is limited** to tile ids, archetype names and section presence in the three map files. Object positions and collision box sizes were not checked.
