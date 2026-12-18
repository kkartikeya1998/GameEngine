# game-world

Folders: `games/pokemon_rpg/include/pokemon_rpg/world`, `games/pokemon_rpg/src/world`. Layer `world`: may include `core` and `content` (of which it
uses `Tileset`).

## 1. Overview

The map and what lives on it, without gameplay rules: the `World` (registry + active `Map`), the tile grid, the
navigation interface movement uses (`INavigationQuery`), and the `SpatialIndex` broad phase. Scenes, which fill both,
are one layer up, in [game-session](game-session.md).

## 2. Important types

| Type | Role |
|---|---|
| `World` | Owns the `Registry` and the active `Map`. `replaceMap(Map)` clears the registry and assigns the map in place. |
| `Map` | `width × height` tiles of `tileSize` world pixels; `tile_at`, `addLayer`, `layers`, `tileOf`, `inBounds`, `isWalkable`, `isPassable(box, Traversal)`. |
| `TileLayer` | One layer of art: a name, its `Tileset` and one tile number per cell, row by row (`kEmpty` = -1 shows nothing). |
| `Tile` | What movement needs to know about a cell: its terrain and movement flags. |
| `Traversal` | Bit flags `Walking`, `Surfing`, `Flying`. |
| `INavigationQuery` | `inBounds(box)`, `isPassable(box, traversal)` (footprints), `isBlocked(volume, self)` (a solid entity, or the edge of a battle's field), `isStepBlocked(from, to, self)` (the same for a step, but a mover overlapped at `from` already is no obstacle), `floorUnder(volume, self)` (H03: the highest finite top under the feet, but never a mover's, or the ground): what `MovementSystem` asks. Implemented by `SessionNavigation`. |
| `Floor` (`Floor.h`) | What an entity stands on (H03, D79): `z` (world px above the map's ground, 0 for the ground) and `depth`, the draw depth of the thing whose top it is (`-inf` for the ground; used from H04). |
| `Volume`, `ZSpan` (`Volume.h`) | A footprint `AABB` and a vertical span in world px above the map's ground (`kUnbounded` top by default). Two volumes collide when both overlap. The constructor from an `AABB` is explicit. |
| `SpatialIndex` | Uniform grid of `(EntityID, AABB)` entries: `reset`, `clear`, `insert`, `remove`, `query(box, fn)`. |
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
        +addLayer(TileLayer) Result
        +layers() vector~TileLayer~
        +tileOf(TileLayer, int, int) TilesetTile_ptr
        +inBounds(AABB) bool
        +isPassable(AABB, Traversal) bool
        -tiles vector~Tile~
        -layers_ vector~TileLayer~
        -tileSize float
    }
    class Tile {
        -terrain_ TerrainType
        -movementFlags_ Traversal
    }
    class TileLayer {
        +name string
        +tileset Tileset
        +cells vector~int~
    }
    class INavigationQuery {
        <<interface>>
        +inBounds(AABB) bool*
        +isPassable(AABB, Traversal) bool*
        +isBlocked(Volume, EntityID) bool*
        +floorUnder(Volume, EntityID) Floor*
    }
    class SpatialIndex {
        +reset(int, int, float)
        +insert(EntityID, AABB)
        +remove(EntityID)
        +query(AABB, fn) bool
        -cells_ vector~vector~EntityID~~
        -entries_ unordered_map~EntityID, CellRange~
    }
    class Registry
    class SessionNavigation

    World "1" *-- "1" Registry
    World "1" *-- "1" Map
    Map "1" *-- "1..*" Tile
    Map "1" *-- "0..*" TileLayer
    INavigationQuery <|.. SessionNavigation : session layer
```

## 4. Ownership and lifetime

- `GameSession` owns the `World` and the `SpatialIndex` by value. The `Map` in it is a copy of the scene's.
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

- `Map::addLayer` rejects a layer with the wrong number of cells or a tile number its tileset doesn't have. It lists
  every bad cell and leaves the map unchanged. Layers draw in the order they were added.
- A cell gets the strongest terrain of all its layers: wall, then water, then ground. Order doesn't matter, so ground
  drawn over water doesn't make it walkable.
- `Map::tile_at` asserts on out-of-range coordinates; `isPassable` relies on `inBounds` being checked first.

## 7. Source references

| Topic | File |
|---|---|
| Registry + map | `games/pokemon_rpg/include/pokemon_rpg/world/World.h` |
| Grid and passability | `games/pokemon_rpg/include/pokemon_rpg/world/Map.h`, `games/pokemon_rpg/src/world/Map.cpp` |
| Broad phase | `games/pokemon_rpg/include/pokemon_rpg/world/SpatialIndex.h`, `games/pokemon_rpg/src/world/SpatialIndex.cpp` |
