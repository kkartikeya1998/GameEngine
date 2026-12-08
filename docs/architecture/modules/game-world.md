# game-world

Folders: `include/game/world`, `src/game/world`. Layer `world`: may include `core` and `content`; today it
includes only `core` (and engine headers).

## 1. Overview

The map and what lives on it, without gameplay rules: the `World` (registry + active `Map`), the tile grid, map
files as plain data (`MapParser` → `MapDescription`), the id → file list (`MapCatalog`), the navigation interface
movement uses (`INavigationQuery`), and the `SpatialIndex` broad phase. Resolving ids against the asset database
and spawning entities happen one layer up, in [game-session](game-session.md).

## 2. Important types

| Type | Role |
|---|---|
| `World` | Owns the `Registry` and the active `Map`. `replaceMap(Map)` clears the registry and assigns the map in place. |
| `Map` | `width × height` tiles of `tileSize` world pixels; `tile_at`, `set_tile`, `inBounds`, `isWalkable`, `isPassable(box, Traversal)`. |
| `Tile`, `TerrainType` | A tile's sprite components, terrain (`Wall` blocks walking) and movement flags. |
| `Traversal` | Bit flags `Walking`, `Surfing`, `Flying`. |
| `INavigationQuery` | `inBounds(box)`, `isPassable(box, traversal)`, `isBlocked(box, self)`: what `MovementSystem` asks. Implemented by `SessionNavigation`. |
| `SpatialIndex` | Uniform grid of `(EntityID, AABB)` entries: `reset`, `clear`, `insert`, `remove`, `query(box, fn)`. |
| `MapDescription` | One map file: size, tile render ids, optional spawn, `objects`, `creatures`, `items` (placements). |
| `MapParser` | `parseFile(path)` → `Result<MapDescription, AssetError>`. Pure: checks shape, not ids. |
| `MapCatalog` | Map id → file, from the manifest's `maps`. |
| `SpawnPoint` | Player spawn in world pixels. |

## 3. Class relationships

```mermaid
classDiagram
    class World {
        +getActiveMap() Map
        +registry() Registry
        +replaceMap(Map)
        -registry_ Registry
        -active_map_ Map
    }
    class Map {
        +tile_at(int, int) Tile
        +set_tile(int, int, Tile)
        +inBounds(AABB) bool
        +isPassable(AABB, Traversal) bool
        -tiles vector~Tile~
        -tileSize float
    }
    class Tile {
        -spriteAsset_ SpriteAssetComponent
        -spriteFrame_ SpriteFrameComponent
        -terrain_ TerrainType
        -movementFlags_ Traversal
    }
    class INavigationQuery {
        <<interface>>
        +inBounds(AABB) bool*
        +isPassable(AABB, Traversal) bool*
        +isBlocked(AABB, EntityID) bool*
    }
    class SpatialIndex {
        +reset(int, int, float)
        +insert(EntityID, AABB)
        +remove(EntityID)
        +query(AABB, fn) bool
        -cells_ vector~vector~EntityID~~
        -entries_ unordered_map~EntityID, CellRange~
    }
    class MapCatalog {
        +find(int) path_ptr
        -maps_ vector~MapRef~
    }
    class MapParser {
        <<namespace>>
        +parseFile(path) Result~MapDescription, AssetError~
    }
    class MapDescription {
        +id int
        +tiles vector~string~
        +spawn optional~SpawnPoint~
        +objects vector~PlacedObject~
        +creatures vector~PlacedCreature~
        +items vector~PlacedItem~
    }
    class Registry
    class SessionNavigation

    World "1" *-- "1" Registry
    World "1" *-- "1" Map
    Map "1" *-- "1..*" Tile
    INavigationQuery <|.. SessionNavigation : session layer
    MapParser ..> MapDescription : builds
```

## 4. Ownership and lifetime

- `GameSession` owns the `World`, the `SpatialIndex` and the `MapCatalog` by value.
- `World::replaceMap` assigns the new `Map` into the existing member, so `const Map&` references held by
  `SessionContext` and `SessionNavigation` stay valid across map changes. It clears the registry first: every
  `EntityID` from the old map becomes invalid.
- The `SpatialIndex` stores ids and boxes only. It is refilled from components (see [game-session](game-session.md));
  an id destroyed since the last rebuild is a stale candidate that the caller's component lookup skips.

## 5. Runtime flow: a `SpatialIndex` query

```mermaid
flowchart TD
    A["query(box, fn)"] --> B{"already inside a query?"}
    B -- "yes" --> X["assert (every build)"]
    B -- "no" --> C["cells the box covers, clamped to the grid border"]
    C --> D["gather each entry in those cells once, sorted by (index, generation)"]
    D --> E["for each candidate: fn(id)"]
    E --> F{"fn returned true?"}
    F -- "yes" --> G["stop, return true"]
    F -- "no" --> E
    E -- "done" --> H["return false"]
```

The index is a broad phase: a candidate only shares a cell with the box. Callers (collision, pickups, interaction)
check the real overlap against the entity's live `PositionComponent` and `CollisionComponent`. Inserting, removing or
querying from inside `fn` asserts, so callers gather hits first and act after the query.

## 6. Notes and risks

- `Map::tile_at` asserts on out-of-range coordinates; `isPassable` relies on `inBounds` being checked first.
- `MapParser` reads `interaction` and the older `giftInteraction` key for placements (both in one entry is an error).
- Map ids are plain `int`s.

## 7. Source references

| Topic | File |
|---|---|
| Registry + map | `include/game/world/World.h` |
| Grid and passability | `include/game/world/Map.h`, `src/game/world/Map.cpp` |
| Broad phase | `include/game/world/SpatialIndex.h`, `src/game/world/SpatialIndex.cpp` |
| Map file format | `include/game/world/MapDescription.h`, `src/game/world/MapParser.cpp` |
