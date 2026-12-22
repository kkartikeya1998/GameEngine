# engine-physics

Folders: `engine/include/engine/physics`, `engine/src/physics`.

## 1. Overview

Geometry and arcs for the games: functions, value types and one grid, no physics engine (D234). It says where an entity's box is, who is near it,
whether it overlaps another box or a shape, when it meets one on its way, how far a step gets that slides along what is in its way, and how high something thrown up or falling is. What may overlap, who falls and who is pushed is each game's own.

What holds for everything in it:

1. **It knows no rules.** It answers "do these overlap?", never "may these overlap?".
2. **It has no state of its own and moves nothing by itself.** Only the `SpatialIndex` holds anything, and its owner fills it.
   `Ballistics::step` gives back the next height and speed, and `Slide::move` the next place; the game stores them (D236, D239).
3. **z is always handed in** (D235). The engine reads no height from a component. The RPG passes
   `ElevationQuery::zOf` ([game-ecs](game-ecs.md)); Flappy never mentions one.
4. **It includes only `engine/ecs`, `engine/math` and `engine/utility`,** and nothing else in the engine includes it.
   No check enforces this one; `check_engine_boundary` keeps SFML out of its headers.

## 2. Important types

| Type | Role |
|---|---|
| `ZSpan` | A vertical extent, `bottom` to `top`, in world px above the ground; from 0 up, unbounded, by default. `overlaps`: spans that only touch don't. |
| `kUnbounded` | The top of a box without a height (infinity): it reaches every z. |
| `Volume` | A footprint `AABB` on the ground plane and a `ZSpan`. `intersects` when both overlap. The constructor from an `AABB` is explicit, so that a 2D box doesn't turn into a volume unseen. |
| `Boxes::boxOf(registry, id)` | The entity's collider where it is now, as an `AABB`. None without a `PositionComponent` or a `CollisionComponent`. |
| `Boxes::volumeOf(collider, x, y, z)` | How a collider becomes a `Volume`: its footprint (`CollisionComponent::resolve`) and `spanOf`. Takes a reference, or a pointer: without a collider it is a point that reaches every height from z up. |
| `Boxes::spanOf(collider, z)` | The span alone: `z + offsetZ` up by `sizeZ`, unbounded without a height. |
| `Sweep::entry(box, delta, other)` | The fraction of `delta`, 0 to 1, at which the moving box first touches the other. 0 if they overlap already, which is a hit: test the `optional`, not its value. None if they don't meet. |
| `Sweep::covering(box, delta)` | The box around the whole way, to ask a spatial index with. |
| `Slide::move(from, delta, isFree)` | One step along x, then along y from where that ended (mover MV03, D239). An axis is taken whole or not at all. `isFree(from, to)` is the caller's: what is in the way, and for whom, isn't known here. Not asked for an axis without a way. It sweeps nothing: a step longer than the body can skip what is thin. |
| `Slide::Result` | Where the step ends (`at`), and which axis it asked for and couldn't take (`blockedX`, `blockedY`). |
| `Shapes::ellipseOverlaps`, `convexOverlaps` | An upright ellipse, or any shape without a dent by its corners (`Triangle`, `Quad`), against a box. Shapes that only touch don't overlap. |
| `Shapes::boxTowards(from, dir, length, width)` | A box turned to a direction, as a `Quad`. |
| `Shapes::ellipseEdge`, `convexEdge` | Points on the edge, for drawing it. |
| `SpatialIndex` | Who is near a box: a uniform grid of `(EntityID, AABB)` entries (S29, D39; D238). `reset(cols, rows, cellSize)`, `clear`, `insert` (again: moves it), `remove`, `query(box, fn)`. A broad phase only: a candidate shares a cell with the box, no more. |
| `Ballistics::Arc` | A launch speed `v0` (up) and a `gravity` (down). |
| `Ballistics::arcOf(height, airTime)` | The arc that rises `height` and is back after `airTime` s: `v0 = 4h/T`, `g = 8h/T²`. Both must be above 0. |
| `Ballistics::heightAt(from, arc, t)` | The height `t` s after leaving `from`: `from + v0·t − g·t²/2`. A fall has `v0` 0. |
| `Ballistics::heightOnWay(height, way)` | The same curve by the share of the way, 0 to 1, for an arc that ends as high as it began: `4·height·way·(1 − way)`. |
| `Ballistics::fallTime(height, gravity)` | How long a fall from rest takes: `√(2h/g)`, 0 without gravity. |
| `Ballistics::Fall` | Something in the air now: its `height` and its `speed`, up positive. |
| `Ballistics::step(now, gravity, maxFall, dt)` | The `Fall` `dt` s later, falling no faster than `maxFall`. It goes by the average of the speed before and after, so it is on `heightAt`'s curve, however long `dt` is, until it reaches `maxFall`. |

`boxOf` and the pointer form of `volumeOf` differ on purpose: an entity without a collider has no box to touch, but a
move can still be aimed at the point where it stands.

## 3. Class relationships

```mermaid
classDiagram
    class Volume {
        +footprint AABB
        +span ZSpan
        +intersects(Volume) bool
    }
    class ZSpan {
        +bottom float
        +top float
        +overlaps(ZSpan) bool
    }
    class AABB {
        +intersects(AABB) bool
    }
    class Boxes {
        <<namespace>>
        +boxOf(Registry, EntityID) optional~AABB~
        +spanOf(CollisionComponent_ptr, float z) ZSpan
        +volumeOf(CollisionComponent, float x, float y, float z) Volume
    }
    class Sweep {
        <<namespace>>
        +entry(AABB, Vec2f, AABB) optional~float~
        +covering(AABB, Vec2f) AABB
    }
    class Slide {
        <<namespace>>
        +move(Vec2f from, Vec2f delta, isFree) Result
    }
    class Result {
        +at Vec2f
        +blockedX bool
        +blockedY bool
    }
    class Shapes {
        <<namespace>>
        +ellipseOverlaps(Vec2f, Vec2f, AABB) bool
        +convexOverlaps(corners, AABB) bool
        +boxTowards(Vec2f, Vec2f, float, float) Quad
    }
    class Ballistics {
        <<namespace>>
        +arcOf(float height, float airTime) Arc
        +heightAt(float from, Arc, float t) float
        +heightOnWay(float height, float way) float
        +fallTime(float height, float gravity) float
        +step(Fall, float gravity, float maxFall, float dt) Fall
    }
    class Arc {
        +v0 float
        +gravity float
    }
    class Fall {
        +height float
        +speed float
    }
    class SpatialIndex {
        +reset(int, int, float)
        +insert(EntityID, AABB)
        +remove(EntityID)
        +query(AABB, fn) bool
        -cells_ vector~vector~EntityID~~
        -entries_ unordered_map~EntityID, CellRange~
    }
    class CollisionComponent {
        +resolve(float x, float y) AABB
    }

    Volume *-- AABB
    Volume *-- ZSpan
    Boxes ..> Volume
    Boxes ..> CollisionComponent
    Sweep ..> AABB
    Slide ..> Result
    Shapes ..> AABB
    Ballistics ..> Arc
    Ballistics ..> Fall
    SpatialIndex ..> AABB
```

## 4. Ownership and lifetime

Everything is a value. No function keeps a reference to what it is given, `Slide::move` neither: it calls `isFree` only while it runs.

The `SpatialIndex` stores ids and boxes only, and belongs to whoever fills it: in the RPG the `GameSession`, by value, which
refills it from the components once per fixed step (`SessionSpatial`, [game-session](game-session.md)). An id destroyed since then is a
stale candidate, which the caller's component lookup skips.

## 5. Runtime flow

One step of a mover in the RPG, along x and then y:

```mermaid
sequenceDiagram
    participant MS as "MovementSystem"
    participant S as "Slide"
    participant B as "Boxes"
    participant SR as "StepRules"
    participant NQ as "INavigationQuery (SessionNavigation)"
    participant CQ as "CollisionQuery"

    MS->>S: move(place, way, isFree)
    loop "x, then y from where x ended, each if it has a way"
    S->>MS: isFree(from, to)
    MS->>B: volumeOf(collider, from, z), volumeOf(collider, to, z)
    B-->>MS: here, there
    MS->>SR: isFree(navigation, here, there, id, modes)
    SR->>NQ: inBounds(there), isPassable(there, modes)
    Note over SR,NQ: a no ends it here
    SR->>NQ: isStepBlocked(here, there, id)
    NQ->>CQ: isAreaBlocked(registry, index, there, id, here)
    loop "every candidate of the spatial index"
        CQ->>B: volumeOf(its collider, its position, its z)
        CQ->>CQ: intersects, then BodyRules
    end
    CQ-->>NQ: blocked or not
    NQ-->>SR: blocked or not
    SR-->>MS: free or not
    MS-->>S: free or not
    end
    S-->>MS: where it ends, which axis was blocked
```

A query of the `SpatialIndex`:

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

Callers check the real overlap against the entity's live components. Inserting, removing or querying from inside `fn`
asserts, so they gather hits first and act after the query. Boxes off the grid count for its border cells, so somebody
off the map is still found from there.

Flappy's `CrashSystem` calls `boxOf` for the bird and for each pipe, and compares them with `AABB::intersects`
([flappy](flappy.md)).

## 6. Notes

- The RPG has two functions that look like `boxOf` and aren't: `SessionSpatial::boxOf` gives an item without a collider
  its tile, and `BattleAISystem`'s private one gives a point.
- What stops a move that is no body (walls, props) is the RPG's `MovePath`, which uses `Sweep`: it knows what a prop and a
  Pokemon are.
- `Ballistics` has one law of falling in two forms (D236). `heightAt` goes by the time, for an arc known from its start: the RPG's
  (`VerticalMotion`, `DropBounce`, `ThrownBallSystem`). `step` goes on by `dt`, for a speed that can change in mid-air: Flappy's
  `GravitySystem`, where y points down, so both signs flip on the way in and out. When something takes off, what it lands on and
  what happens then is each game's own.
- An entity's `Volume` from its id alone is the RPG's `CollisionQuery::bodyOf`, as it has to ask for z.

## 7. Source references

| Topic | File |
|---|---|
| Volumes and spans | `engine/include/engine/physics/Volume.h` |
| Boxes of entities | `engine/include/engine/physics/Boxes.h`, `engine/src/physics/Boxes.cpp` |
| Sweeps | `engine/include/engine/physics/Sweep.h`, `engine/src/physics/Sweep.cpp` |
| Slides | `engine/include/engine/physics/Slide.h` (header only) |
| Shapes | `engine/include/engine/physics/Shapes.h`, `engine/src/physics/Shapes.cpp` |
| Arcs and falls | `engine/include/engine/physics/Ballistics.h`, `engine/src/physics/Ballistics.cpp` |
| The spatial grid | `engine/include/engine/physics/SpatialIndex.h`, `engine/src/physics/SpatialIndex.cpp` |
| Tests | `VolumeTests.cpp`, `BoxesTests.cpp`, `SweepTests.cpp`, `SlideTests.cpp`, `ShapesTests.cpp`, `BallisticsTests.cpp`, `SpatialIndexTests.cpp` in `engine/tests` |
