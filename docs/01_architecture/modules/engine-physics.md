# engine-physics

Folders: `engine/include/engine/physics`, `engine/src/physics`.

## 1. Overview

Geometry for the games: functions and value types, no physics engine (D234). It says where an entity's box is,
whether it overlaps another box or a shape, and when it meets one on its way. What may overlap, who falls and who is pushed is each game's own.

What holds for everything in it:

1. **It knows no rules.** It answers "do these overlap?", never "may these overlap?".
2. **It has no state and no step.**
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
| `Shapes::ellipseOverlaps`, `convexOverlaps` | An upright ellipse, or any shape without a dent by its corners (`Triangle`, `Quad`), against a box. Shapes that only touch don't overlap. |
| `Shapes::boxTowards(from, dir, length, width)` | A box turned to a direction, as a `Quad`. |
| `Shapes::ellipseEdge`, `convexEdge` | Points on the edge, for drawing it. |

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
    class Shapes {
        <<namespace>>
        +ellipseOverlaps(Vec2f, Vec2f, AABB) bool
        +convexOverlaps(corners, AABB) bool
        +boxTowards(Vec2f, Vec2f, float, float) Quad
    }
    class CollisionComponent {
        +resolve(float x, float y) AABB
    }

    Volume *-- AABB
    Volume *-- ZSpan
    Boxes ..> Volume
    Boxes ..> CollisionComponent
    Sweep ..> AABB
    Shapes ..> AABB
```

## 4. Ownership and lifetime

Everything is a value. No function keeps a reference to what it is given.

## 5. Runtime flow

One step of a mover in the RPG, along one axis:

```mermaid
sequenceDiagram
    participant MS as "MovementSystem"
    participant B as "Boxes"
    participant NQ as "INavigationQuery (SessionNavigation)"
    participant CQ as "CollisionQuery"

    MS->>B: volumeOf(collider, x + dx, y, z)
    B-->>MS: Volume
    MS->>NQ: isStepBlocked(here, there, id)
    NQ->>CQ: isAreaBlocked(registry, index, there, id, here)
    loop "every candidate of the spatial index"
        CQ->>B: volumeOf(its collider, its position, its z)
        CQ->>CQ: intersects, then BodyRules
    end
    CQ-->>MS: blocked or not
```

Flappy's `CrashSystem` calls `boxOf` for the bird and for each pipe, and compares them with `AABB::intersects`
([flappy](flappy.md)).

## 6. Notes

- The RPG has two functions that look like `boxOf` and aren't: `SessionSpatial::boxOf` gives an item without a collider
  its tile, and `BattleAISystem`'s private one gives a point.
- What stops a move that is no body (walls, props) is the RPG's `MovePath`, which uses `Sweep`: it knows what a prop and a
  Pokemon are.
- An entity's `Volume` from its id alone is the RPG's `CollisionQuery::bodyOf`, as it has to ask for z.

## 7. Source references

| Topic | File |
|---|---|
| Volumes and spans | `engine/include/engine/physics/Volume.h` |
| Boxes of entities | `engine/include/engine/physics/Boxes.h`, `engine/src/physics/Boxes.cpp` |
| Sweeps | `engine/include/engine/physics/Sweep.h`, `engine/src/physics/Sweep.cpp` |
| Shapes | `engine/include/engine/physics/Shapes.h`, `engine/src/physics/Shapes.cpp` |
| Tests | `VolumeTests.cpp`, `BoxesTests.cpp`, `SweepTests.cpp`, `ShapesTests.cpp` in `engine/tests` |
