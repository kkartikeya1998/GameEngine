# The engine gets a physics toolkit, not a physics engine

Status: **the toolkit is done (PH01–PH07), and Mover is the likely next change** (2026-12-22). This file describes the code before PH01, checked against `251a7e60`.

| Document | Role |
|---|---|
| This file | My reasons, and the three options I weighed, with diagrams of before and after |
| [PLAN.md](PLAN.md) | Steps PH01–PH07: the clean-up and the toolkit, and an outline of Mover |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D234–D238 (shared log) |

## 1. My position

**I don't want a physics engine here. I want a small `engine/physics` module** with the geometry and motion formulas the RPG already has
(option 1, *Toolkit*). Its box is x, y plus an optional height, and rotation is an optional component.

- **Neither game simulates anything.** There is no mass, force, impulse, friction or restitution in either of them. Everything moves by exact
  rules ("a jump is 0.5 tile high and takes 0.55 s"), which a physics engine would replace with approximations.
- **The RPG has reusable code in the wrong place.** The sweep test sits in `MoveMotionSystem` and is called from four other files. The formula of
  a thrown thing's arc is written out in three files. None of this knows about Pokemon.
- **Flappy hardly gains, and that is fine.** It uses about ten lines of the module. I'm doing this for a tidier RPG and a head start for a third game.

| Option | What the engine gets | My view |
|---|---|---|
| 1. **Toolkit** | Pure functions and value types: shapes, sweeps, arcs, the spatial grid | **Now**, as a small restructure |
| 2. **Mover** | Also "move this body and stop at what blocks it", with the game's rules plugged in | Next, on top of option 1, best together with knockback |
| 3. **Simulation** | A world that steps rigid bodies (own solver, or Box2D) | No. Only a game with pushing, stacking or joints would change my mind |

These are three separate choices: *how much* moves (options 1–3, §3–5), *how many axes* (§6) and *rotation* (§7).

## 2. Before: how it is today

### 2.1 Packages

Green is code that knows nothing about its game, so it can move.

```mermaid
flowchart TB
    subgraph RPG["pokemon_rpg"]
        direction TB
        SES["session<br/>SessionNavigation, SessionSpatial, SessionSchedule"]
        ECS["ecs<br/>MovementSystem, VerticalMotion, CollisionQuery,<br/>DropBounce, ThrownBall, Projectile, Wave, Cone, Burst"]
        ECSG["ecs/battle<br/>HitShape, sweepEntry"]
        WOR["world<br/>Map, Traversal, Floor, INavigationQuery"]
        WORG["world<br/>Volume, ZSpan, SpatialIndex"]
    end
    subgraph FLA["flappy"]
        FEC["ecs<br/>Flap, Gravity, Scroll, PipeSpawn, Score, Crash"]
    end
    subgraph ENG["engine"]
        EEC["ecs<br/>Position, Velocity, CollisionComponent,<br/>VelocityIntegrationSystem"]
        EMA["math<br/>AABB, Rect, Vec2"]
    end
    SES --> ECS
    SES --> WOR
    ECS --> ECSG
    ECS --> WOR
    ECS --> WORG
    ECS --> EEC
    WOR --> WORG
    WORG --> EMA
    ECSG --> EMA
    FEC --> EEC
    EEC --> EMA
    classDef movable fill:#2e7d32,color:#ffffff,stroke:#1b5e20
    class ECSG,WORG movable
```

### 2.2 Classes

```mermaid
classDiagram
    direction LR
    class CollisionComponent {
        <<engine>>
        offset, width, height, solid
        offsetZ, sizeZ stored only
        resolve(x, y) AABB
    }
    class Volume {
        <<world>>
        AABB footprint
        ZSpan span
        intersects(Volume) bool
    }
    class SpatialIndex {
        <<world>>
        insert(id, box)
        query(box, fn)
    }
    class INavigationQuery {
        <<world, interface>>
        inBounds(box)
        isPassable(box, traversal)
        isBlocked(volume, self)
        isStepBlocked(from, to, self)
        floorUnder(volume, self) Floor
    }
    class SessionNavigation {
        <<session>>
    }
    class CollisionQuery {
        <<ecs>>
        volumeOf(collider, x, y, z)
        isAreaBlocked(...)
        floorUnder(...)
    }
    class ElevationComponent {
        <<ecs>>
        z, Floor floor
        Grounded or Airborne or Hovering
        jumpBuffer, recovery
    }
    class MovementSystem {
        <<ecs>>
        update(id, navigation, jump, hover, dt)
    }
    class VerticalMotion {
        <<ecs>>
        takeOff()
        step()
        hover()
    }
    class CrashSystem {
        <<flappy>>
        detect(bird, groundY)
    }
    INavigationQuery <|.. SessionNavigation
    SessionNavigation ..> CollisionQuery
    CollisionQuery ..> SpatialIndex
    CollisionQuery ..> Volume
    CollisionQuery ..> CollisionComponent
    CollisionQuery ..> ElevationComponent
    MovementSystem ..> INavigationQuery
    MovementSystem ..> VerticalMotion
    VerticalMotion ..> ElevationComponent
    CrashSystem ..> CollisionComponent
```

### 2.3 Runtime: one fixed step

The movers take turns, and each sees where the ones before it ended up (D39, D96). This matters for options 2 and 3.

```mermaid
sequenceDiagram
    participant S as SessionSchedule
    participant M as MovementSystem
    participant N as SessionNavigation
    participant V as VerticalMotion
    participant I as SpatialIndex
    S->>I: rebuild
    S->>M: update(player)
    M->>V: takeOff if jump pressed
    M->>N: x step free? then y step free?
    N->>I: query, then test volumes
    M->>N: floorUnder
    M->>V: step or hover
    S->>I: reindex(player)
    Note over S: Swarm, CreatureAI, BattleAI and KeepClear decide,<br/>seeing the player's new place
    loop each other Pokemon
        S->>M: update(id), same as the player
        S->>I: reindex(id)
    end
    Note over S: Then the battle: dash, wave, projectile, burst, cone, hits
```

Flappy: `Flap → Gravity → Scroll → PipeSpawn → VelocityIntegration → Score → Crash → PipeCleanup`. Nothing blocks anything. The only collision
question is "does the bird's box overlap a pipe's?".

### 2.4 What moves with each option, and what never should

| Piece | Today | 1 Toolkit | 2 Mover | 3 Simulation |
|---|---|---|---|---|
| **RPG** `Volume`, `ZSpan`, `volumeOf(collider, x, y, z)` | world, ecs | engine | engine | dropped (2D library) |
| `HitShape` (ellipse, turned box, convex overlap) | ecs/battle | engine | engine | library shapes |
| `sweepEntry` (when does a moving box touch another) | `MoveMotionSystem` | engine | engine | library casts |
| Arc formulas in `VerticalMotion`, `DropBounce`, `ThrownBallSystem` | ecs | engine | engine | stay: no z there |
| `SpatialIndex` | world | engine | engine | library's own |
| "Try x, then y, stop when blocked" | `MovementSystem` | stays | engine | solver |
| z, falling and landing | `ElevationComponent`, `VerticalMotion` | stays | stays: z is handed in | stays |
| Jump buffer, recovery, hover, locomotion | ecs | stays | stays | stays |
| Tiles, water, a battle's edge, who passes through whom | session, world | stays | stays, as the game's policy | stays, as callbacks |
| Moves, hits, sides, AI, swarms | ecs, domain | stays | stays | stays |
| **Flappy** `boxOf` | ecs | engine | engine | library |
| `GravitySystem` | ecs | stays (one line of maths) | stays | solver |
| Flap, scroll, spawn, score, cleanup, crash causes | ecs | stays | stays | stays |

## 3. Option 1: Toolkit (my choice)

Only functions and values. No world object and no step: the games' schedules stay in charge.

### 3.1 Packages

```mermaid
flowchart TB
    subgraph RPG["pokemon_rpg"]
        SES["session: unchanged"]
        ECS["ecs<br/>systems, CollisionQuery (the rules only)"]
        WOR["world<br/>Map, Traversal, Floor, INavigationQuery"]
    end
    subgraph FLA["flappy"]
        FEC["ecs: unchanged but for boxOf"]
    end
    subgraph ENG["engine"]
        PHY["physics (new)<br/>Volume, Shapes, Sweep, Ballistics, SpatialIndex"]
        EEC["ecs"]
        EMA["math"]
    end
    SES --> ECS
    SES --> WOR
    ECS --> WOR
    ECS --> PHY
    WOR --> PHY
    FEC --> PHY
    FEC --> EEC
    ECS --> EEC
    PHY --> EEC
    PHY --> EMA
    EEC --> EMA
    classDef added fill:#1565c0,color:#ffffff,stroke:#0d47a1
    class PHY added
```

### 3.2 Classes

```mermaid
classDiagram
    direction LR
    class Volume {
        <<engine physics>>
        AABB footprint
        ZSpan span
        intersects(Volume) bool
    }
    class Boxes {
        <<engine physics>>
        boxOf(registry, id) optional~AABB~
        volumeOf(collider, x, y, z) Volume
    }
    class Sweep {
        <<engine physics>>
        entry(box, delta, other) optional~float~
    }
    class Shapes {
        <<engine physics>>
        ellipseOverlaps(...)
        convexOverlaps(...)
        boxTowards(...)
    }
    class Ballistics {
        <<engine physics>>
        arcOf(height, airTime) Arc
        heightAt(from, arc, t) float
        heightOnWay(height, way) float
        fallTime(height, gravity) float
    }
    class SpatialIndex {
        <<engine physics>>
    }
    class CollisionQuery {
        <<rpg>>
        isAreaBlocked()
        floorUnder()
    }
    class MoveSystems {
        <<rpg>>
        Dash, Projectile, Wave, Cone, Burst
    }
    class VerticalMotion {
        <<rpg>>
    }
    class DropBounce {
        <<rpg>>
    }
    class ThrownBallSystem {
        <<rpg>>
    }
    class CrashSystem {
        <<flappy>>
    }
    Boxes ..> Volume
    CollisionQuery ..> Boxes
    CollisionQuery ..> SpatialIndex
    MoveSystems ..> Sweep
    MoveSystems ..> Shapes
    ThrownBallSystem ..> Sweep
    ThrownBallSystem ..> Ballistics
    VerticalMotion ..> Ballistics
    DropBounce ..> Ballistics
    CrashSystem ..> Boxes
```

### 3.3 Runtime

The same as §2.3: same systems, order and results. Only the callee of the leaf calls changes.

```mermaid
sequenceDiagram
    participant S as SessionSchedule
    participant M as MovementSystem
    participant N as SessionNavigation
    participant V as VerticalMotion
    participant P as engine physics
    S->>M: update(id)
    M->>V: takeOff
    V->>P: Ballistics arc
    M->>N: x free? y free?
    N->>P: SpatialIndex query, Volume intersects
    M->>V: step
    V->>P: Ballistics heightAt
```

### 3.4 Effect

| | |
|---|---|
| Architecture | One new engine folder. `layers.cmake` doesn't change. `check_engine_boundary` gets `physics` in its list of SFML-free folders |
| Decisions to amend | D79 ("the engine stays 2D") and D80 (the engine stores a box's height but never interprets it) |
| Size | 48 source files and 27 test files name something that moves |
| Risk | Low. Tests of the moved units move with them; the rest should pass unchanged |
| Weak spot | Only the RPG uses most of it. ARCHITECTURE §10 keeps the tile map out of the engine for that reason. By the same rule `SpatialIndex` has the weakest case. It moves because Mover needs it (D238) |

**One law of falling, in two forms** (D236, PH07). The RPG computes an arc's height directly from its time; Flappy adds gravity to a speed each step.
I first wanted to keep them apart, for this reason:
With Flappy's way at the RPG's 60 steps/s, the 0.5 tile jump would reach only about 0.47. With the RPG's way, Flappy's flap would rise about 87 px in place
of 85, and its top fall speed wouldn't fit the formula.
But a step that goes by the average speed gives the RPG's curve and still has a top speed. So Flappy takes that one from the engine, with a slightly lower
`flapSpeed` for the same flap, and the RPG keeps its formula.

## 4. Option 2: Mover (next)

The engine also answers "move this body by this much and stop at what blocks it". The game passes in a policy: what may block whom, and how high
everybody is. Taking off and landing stay with each game (D236). The outline is in [PLAN.md](PLAN.md#next-mover).

### 4.1 Packages

```mermaid
flowchart TB
    subgraph RPG["pokemon_rpg"]
        SES["session<br/>RpgBodyPolicy (was SessionNavigation)"]
        ECS["ecs<br/>MovementSystem (intent, locomotion),<br/>VerticalMotion, BodyRules"]
        WOR["world<br/>Map, Traversal"]
    end
    subgraph FLA["flappy"]
        FEC["ecs: as in option 1"]
    end
    subgraph ENG["engine"]
        PHY["physics (new)<br/>Toolkit + BodyMover, BodyPolicy"]
        EEC["ecs"]
        EMA["math"]
    end
    SES --> ECS
    SES --> WOR
    SES -. implements policy .-> PHY
    ECS --> PHY
    FEC --> PHY
    PHY --> EEC
    PHY --> EMA
    EEC --> EMA
    classDef added fill:#1565c0,color:#ffffff,stroke:#0d47a1
    class PHY added
```

### 4.2 Classes

```mermaid
classDiagram
    direction LR
    class BodyMover {
        <<engine physics>>
        move(registry, index, id, delta, policy) MoveResult
    }
    class BodyPolicy {
        <<engine concept>>
        mayBeAt(footprint, self) bool
        passEachOther(self, other) bool
        isMover(other) bool
        canStandOn(other) bool
        zOf(other) float
    }
    class MoveResult {
        <<engine physics>>
        blockedX, blockedY
        Support under
    }
    class SpatialIndex {
        <<engine physics>>
    }
    class RpgBodyPolicy {
        <<rpg session>>
        Map tiles, BattleBounds
    }
    class BodyRules {
        <<rpg>>
        isMover, passEachOther, canStandOn
    }
    class VerticalMotion {
        <<rpg>>
        jump, fall, hover
    }
    class MovementSystem {
        <<rpg>>
        intent to velocity
    }
    class Knockback {
        <<rpg, new feature>>
    }
    BodyMover ..> BodyPolicy : asks
    BodyMover ..> MoveResult
    BodyMover ..> SpatialIndex
    BodyPolicy <|.. RpgBodyPolicy
    RpgBodyPolicy ..> BodyRules
    MovementSystem ..> BodyMover
    MovementSystem ..> VerticalMotion
    Knockback ..> BodyMover
```

### 4.3 Runtime

The mover has to be called **per body, by the game**. One `physics.step()` for everybody would run before or after all the AI, and break the turn-taking
of §2.3.

```mermaid
sequenceDiagram
    participant S as SessionSchedule
    participant M as MovementSystem
    participant B as engine BodyMover
    participant P as RpgBodyPolicy
    S->>M: update(id)
    M->>M: intent, locomotion, take-off
    M->>B: move(id, delta, policy)
    B->>P: mayBeAt(tiles, battle edge)?
    B->>B: candidates from SpatialIndex
    B->>P: passEachOther(id, other)? zOf(other)?
    B-->>M: MoveResult (blocked axes, what is under it)
    M->>M: VerticalMotion, fall or hover
```

### 4.4 Effect

| | |
|---|---|
| Gain | Walking and the dash share one test for "is the way free". Knockback, which D101 put off because it "needs its own collision", could use the same one |
| Architecture | `INavigationQuery` and `CollisionQuery` shrink into a policy. The engine then has rules about bodies, not only maths |
| Decisions to reopen | D25 (the navigation port), and D101 for knockback. D39 too, if the mover re-indexes. D86 stays: what can be stood on is the RPG's rule |
| Untangle first | `ElevationComponent` also means "is a Pokemon" in five places (three in `CollisionQuery`, one each in `MovePath` and `ThrownBallSystem`): give that its own name. `Floor::depth` is a drawing value inside a physics answer. PH02 does both |
| Risk | Medium. It rewrites the code that every step of every creature runs through |
| Weak spot | Flappy never blocks a body and wouldn't use it. Walking alone shapes the interface badly, so I want knockback before it goes into the engine |

## 5. Option 3: Simulation (rejected)

A world owns bodies and steps them together: mass, impulses, contacts. It would be a solver of my own, or a library such as Box2D as a new
dependency. I've drawn it to show what it would cost.

### 5.1 Packages

```mermaid
flowchart TB
    subgraph RPG["pokemon_rpg"]
        SES["session<br/>filters, contact handling"]
        ECS["ecs<br/>intent to velocity, own z, hover, arcs"]
        WOR["world<br/>Map to static bodies"]
    end
    subgraph FLA["flappy"]
        FEC["ecs<br/>bird and pipes as bodies"]
    end
    subgraph ENG["engine"]
        PHY["physics (new)<br/>PhysicsWorld, BodyComponent,<br/>BodySync, contact events"]
        EEC["ecs"]
        EMA["math"]
    end
    B2["Box2D<br/>(private to the engine)"]
    SES --> ECS
    SES --> WOR
    SES --> PHY
    ECS --> PHY
    WOR --> PHY
    FEC --> PHY
    PHY --> EEC
    PHY --> EMA
    PHY -. hidden .-> B2
    EEC --> EMA
    classDef added fill:#1565c0,color:#ffffff,stroke:#0d47a1
    classDef external fill:#b26a00,color:#ffffff,stroke:#7a4900
    class PHY added
    class B2 external
```

### 5.2 Classes

```mermaid
classDiagram
    direction LR
    class PhysicsWorld {
        <<engine>>
        step(dt)
        createBody(desc) BodyHandle
        contacts() span~Contact~
        -unique_ptr~Impl~ impl
    }
    class BodyHandle {
        <<engine, move only>>
        destroys its body
    }
    class BodyComponent {
        <<engine>>
        BodyHandle body
    }
    class BodySync {
        <<engine>>
        toWorld(registry)
        fromWorld(registry)
    }
    class PositionComponent {
        <<engine>>
        a copy of the body's place
    }
    class SpinComponent {
        <<engine>>
        a copy of the body's angle
    }
    class ContactFilter {
        <<rpg>>
        low fence, heights, battle sides
    }
    class ElevationComponent {
        <<rpg>>
        still needed for z
    }
    BodyComponent *-- BodyHandle
    PhysicsWorld ..> BodyHandle
    BodySync ..> PhysicsWorld
    BodySync ..> BodyComponent
    BodySync ..> PositionComponent
    BodySync ..> SpinComponent
    PhysicsWorld ..> ContactFilter : asks
    ContactFilter ..> ElevationComponent
```

### 5.3 Runtime

```mermaid
sequenceDiagram
    participant S as SessionSchedule
    participant A as Player and all AI
    participant Y as BodySync
    participant W as PhysicsWorld
    participant F as ContactFilter
    S->>A: everyone decides, from last step's places
    A->>Y: wanted velocities
    Y->>W: toWorld
    S->>W: step(dt), all bodies at once
    W->>F: may these two touch? (z, battle)
    W-->>Y: new places, angles
    Y->>A: fromWorld: write PositionComponent
    W-->>S: contacts
    S->>S: contacts to hits, pickups, warps
```

### 5.4 Effect

| | |
|---|---|
| Gain | Pushing, stacking, bouncing, joints and spinning bodies, all well tested in a library |
| Architecture | Two copies of every position to keep in step. The world must outlive the registry's bodies and be emptied with it at each map change |
| What breaks | Turn-taking (D39, D96); exact stops, landings and dash contacts; the low fence, as a 2D library has no height, so every jump needs a filter |
| Risk | High: it replaces the tested core of the RPG with something no feature asks for |
| Flappy | Heavier than the game itself: it has one moving box to test against a few pipes |

## 6. The box is x, y with an optional height

**The two games fall along different axes.** In Flappy y is up and down, and gravity pulls along it. In the RPG x, y is the ground, and gravity pulls along z.
So a 2D-only module can share boxes and sweeps with the RPG, but not its jumps. Anything that owns gravity needs a z, and takes gravity as a
direction, not as "y gets faster".

| | x, y | **x, y + optional height** (as the RPG does now) | full x, y, z |
|---|---|---|---|
| A box | `AABB` | `AABB` + `ZSpan`, endless if not given | 3D box |
| Position | `{x, y}` | `{x, y}`, and z in its own component if it has one | `{x, y, z}` for everybody |
| Flappy | Fits | Fits: never mentions z | Carries a z that is always 0 |
| RPG jump, low fence, flyers, dodging | Not possible in the engine, stays in the game | Fits | Fits |
| Spatial grid, draw order, camera | As now | As now: they use the ground only | Must choose which axes they mean |
| Turning | One angle | One angle | Three axes: quaternions, which flat sprites can't show |
| Cost | None | Small: the RPG has it already | `PositionComponent` is named in 59 RPG source files and 47 test files |
| Typical mistake | Two unrelated ideas of height | Forgetting the z of the other body | Mixing up "y is depth" and "y is height" |

**I take the middle one.** 145 of the RPG's 365 prefab colliders already have a height; the other 220 leave it out, which means every height. That is the "optional
axis" working today. Full x, y, z pays off with real 3D scenes, or bodies that pass over and under each other on several floors.

One clean-up I would do even without a physics module: 18 places in the RPG write `elevation ? elevation->z : 0.f`. Two functions,
one for the height and one for the whole body, remove 15 of them (PH01), and with them the typical mistake of this column.

## 7. Rotation is optional, and so is every axis but x and y

In an ECS, optional means **a component that is there or not**. A system walks only the entities that have it, so the others pay nothing:

```cpp
struct SpinComponent                       // engine/physics
{
    float degrees = 0.f;                   // clockwise on the screen, as SpriteDraw::rotation
    float speed = 0.f;                     // degrees per second
};

namespace SpinSystem
{
    void update(Registry &registry, float dt)
    {
        registry.each<SpinComponent>([dt](EntityID, SpinComponent &spin)
        { spin.degrees = std::fmod(spin.degrees + spin.speed * dt, 360.f); });
    }
}
```

```mermaid
classDiagram
    direction LR
    class Entity
    class PositionComponent {
        x, y
    }
    class VelocityComponent {
        vx, vy
    }
    class ElevationComponent {
        the RPG's own
        z, jump or hover
    }
    class SpinComponent {
        new, if ever needed
        degrees, speed
    }
    Entity *-- "1" PositionComponent
    Entity o-- "0..1" VelocityComponent
    Entity o-- "0..1" ElevationComponent : off the ground
    Entity o-- "0..1" SpinComponent : turns
    note for Entity "Pipe and bird: velocity\nPokemon: velocity, elevation\nA spinning coin: spin\nTree: position only"
```

I prefer this to an engine-wide 2D/3D switch or a `Body<Dim>` template: both make the choice for a whole game, and here it is made for each entity.

**How far rotation goes matters more than whether it is there:**

| Level | Meaning | Today | Cost |
|---|---|---|---|
| R1 Drawn | The picture turns | Sprites: yes (the ball, move effects). `submitRect`, which draws Flappy's bird: no | Small |
| R2 Spin | The angle changes over time; the box doesn't turn | Only the thrown ball, in its own code | Small: the component above |
| R3 Turned hit areas | A turned shape is tested against upright boxes | Yes: cones and waves (`boxTowards`, `convexOverlaps`) | None: moves with option 1 |
| R4 Turned bodies | A turned box is blocked by walls and others | No | Large: a new sweep, and a rule for turning *into* a wall |
| R5 Torque | Hits make things spin | No | Option 3 only |

**I stop at R3.** What I keep in mind:

- **The RPG has two kinds of turning.** The ball's picture turns on the screen; a cone turns on the ground, around the vertical. They never share one field.
- **The ball uses a spin only in flight.** As it falls, its turning is timed to end upright, so that part stays its own.
- **A tilting bird in Flappy needs no spin.** The usual tilt comes straight from its fall speed. It needs only R1 for rects.

## 8. What I do, in order

1. **The clean-up and the toolkit:** PH01 to PH07 in [PLAN.md](PLAN.md). Nothing changes in play, but for a few px of Flappy's first fall (PH07).
2. **Mover, with knockback:** the likely next change, with a plan of its own. The steps above are cut for it ([outline](PLAN.md#next-mover)).
3. **Rotation**, only when something turns: `SpinComponent`, and rotation for `submitRect`.

**What would change my mind**

- **No knockback, wind or ice after all:** then *Mover* waits for a third game with walls, such as a platformer.
- **Crates that push each other, ropes, piles or ragdolls:** *Simulation* with a library, for that game only. The RPG can stay as it is.
