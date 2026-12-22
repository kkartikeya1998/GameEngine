# Physics toolkit plan

Status: **done** (2026-12-22). Progress: [PROGRESS.md](PROGRESS.md). Why: [README.md](README.md). Decisions: D234–D238 in
[DECISIONS.md](../02_refactor/DECISIONS.md). Branch: `physics`. Commits: `[Physics PHNN] <summary>`. ⚑ marks a public API change of the engine.
The general step rules (definition of done, sizes) are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).

## Goal

1. **One place says how high somebody is,** and one says who stops whom. Today that is spread over the RPG.
2. **The engine has the geometry and the arcs:** `engine/physics`, only functions and value types.
3. **Mover can come next** without undoing any of it. Mover is "move this body and stop at what blocks it", the most likely next change ([below](#next-mover)).

**Unchanged:** what a player sees, every system and its order, the content, the results of every calculation. PH07 is the exception, in Flappy only: one tuning value, and a fall before the first flap that is a few px shorter.

**Not in this plan:** Mover itself, knockback, rotation, any library.

## What is there today (checked against the source, 2026-12-22)

| Finding | Where |
|---|---|
| `elevation ? elevation->z : 0.f` is written out in 18 places | 17 files of `ecs` and `state` |
| "Has an `ElevationComponent`" also means "is a Pokemon, not a prop" | `CollisionQuery` (three times), `MovePath`, `ThrownBallSystem` |
| The search for the floor also answers how deep to draw it | `CollisionQuery::floorUnder`, `Floor::depth` |
| The sweep test belongs to the dash, but four other files call it | `MoveMotionSystem::sweepEntry`: `MovePath`, `ProjectileSystem`, `ThrownBallSystem`, `BattleAISystem` |
| An arc's formula is written out in three files | `VerticalMotion`, `DropBounce`, `ThrownBallSystem` |
| `Volume`, `SpatialIndex` and `HitShape` include only engine headers | `world`, `ecs/battle` |
| "On the map, on passable tiles, in nobody's way" is asked in four places | `MovementSystem` (x and y), `MoveMotionSystem::isFree`, `FreeSpot` |

The last one is Mover's job and stays as it is here.

## The model

```
 Game     rules        BodyRules: who is a mover, who passes whom, what can be stood on
                       SessionNavigation: map, tiles, a battle's edge, the floor's draw depth
          height       ElevationComponent, read through ElevationQuery::zOf
 Engine   physics      Volume · Boxes · Sweep · Shapes · Ballistics · SpatialIndex
          ecs, math    components, AABB, Vec2
```

### Invariants

1. **`engine/physics` knows no rules.** It answers "do these overlap?", never "may these overlap?".
2. **It has no state of its own and moves nothing by itself.** Only the `SpatialIndex` holds anything, and its owner fills it. `Ballistics::step` gives back the next height and speed; the game stores them (D236).
3. **z is always handed in.** The engine reads no height from a component, so it needs none, and Flappy never mentions one.
4. **It includes only `engine/ecs`, `engine/math` and `engine/utility`,** and nothing in the engine includes it.
5. **The same operations in the same order.** Moved formulas aren't rearranged, so results don't change by rounding either. PH07 moves no formula: it gives Flappy another one.

### The code

```cpp
// ecs/movement/ElevationQuery.h (PH01)
namespace ElevationQuery { float zOf(const engine::Registry &registry, engine::EntityID id); }     // 0 without an elevation

// ecs/collision/CollisionQuery.h (PH01). Its collider at its place and height; a point without a collider, none without a position.
std::optional<Volume> bodyOf(const engine::Registry &registry, engine::EntityID id);

// ecs/collision/BodyRules.h (PH02)
namespace BodyRules
{
    bool isMover(const engine::Registry &registry, engine::EntityID id);                           // a Pokemon, not a prop
    bool passEachOther(const engine::Registry &registry, engine::EntityID a, engine::EntityID b);  // D181
    bool canStandOn(const engine::Registry &registry, engine::EntityID id);                        // solid, and no mover (D86)
}

// ecs/collision/CollisionQuery.h (PH02): what is under a volume, without how it is drawn
struct Support
{
    engine::EntityID entity = engine::NullEntity;  // none: the map's ground
    float top = 0.f;
};
Support supportUnder(const engine::Registry &, const SpatialIndex &, const Volume &, engine::EntityID self);

// engine/physics (PH03 to PH07), all in namespace engine
struct ZSpan; struct Volume; inline constexpr float kUnbounded;                                    // Volume.h

namespace Boxes                                                                                    // Boxes.h
{
    std::optional<AABB> boxOf(const Registry &registry, EntityID id);                              // none without a position and a collider
    ZSpan spanOf(const CollisionComponent *collider, float z = 0.f);
    Volume volumeOf(const CollisionComponent &collider, float x, float y, float z = 0.f);
    Volume volumeOf(const CollisionComponent *collider, float x, float y, float z = 0.f);
}

namespace Sweep                                                                                    // Sweep.h
{
    std::optional<float> entry(const AABB &box, Vec2f delta, const AABB &other);                   // 0..1 of the way; 0 if they overlap already
    AABB covering(const AABB &box, Vec2f delta);                                                   // the box and where it goes, for a query
}

namespace Shapes { /* HitShape as it is */ }                                                       // Shapes.h

namespace Ballistics                                                                               // Ballistics.h
{
    struct Arc { float v0 = 0.f; float gravity = 0.f; };
    Arc arcOf(float height, float airTime);
    float heightAt(float from, const Arc &arc, float t);                                           // from + v0·t − g·t²/2
    float heightOnWay(float height, float way);                                                    // 4·height·way·(1 − way), way 0..1
    float fallTime(float height, float gravity);                                                   // 0 without gravity

    struct Fall { float height = 0.f; float speed = 0.f; };                                        // up is positive (PH07)
    Fall step(Fall now, float gravity, float maxFall, float dt);                                   // the curve of heightAt, step by step
}

class SpatialIndex;                                                                                // SpatialIndex.h, as it is
```

## Steps

Every step leaves Debug and Release building without warnings, and the game playable. The owner runs the tests and the game.

### PH01: One place for how high somebody is `[S]`

- `ElevationQuery::zOf`, inline in its header. It takes the place of the private helpers in `CollisionQuery`, `MoveMotionSystem`, `WaveSystem` and `FloatingTextSystem`, and of the lookups in `BattleAISystem`, `ConeSystem`, `ProjectileSystem`, `CatchEffect`, `Presence`, `MoveHitBoxRenderer`, `AreaHits.h`, `CastWindup.h` and `HeadHeight.h`.
- `CollisionQuery::bodyOf`, for whoever has only the id: `ThrownBallSystem` (its private `bodyOf`), `OneShotEffect` (`bodyMiddle`), and `BattleAISystem::boxOf`, which becomes its footprint. Who holds the collider and the position already goes on calling `volumeOf`, with `zOf`.
- **Three of the 18 lookups stay:** `MovementSystem` and `GameplayRenderer` (twice) hold the component anyway and use the rest of it.
- Tests, new: `zOf` with and without an elevation; `bodyOf` at a height, without a collider, without a position.
- Docs: `game-ecs.md`. The skill: this plan runs.
- No behaviour change.

### PH02: The rules of who stops whom get names `[S]`

- `BodyRules`, in place of the private `passEachOther` and of the other checks for an elevation in `CollisionQuery` and `MovePath`. `isMover` still asks for an `ElevationComponent`; only this function knows that now.
- `ThrownBallSystem::eachBody` goes on walking the elevations: they are its Pokemon, and another order could change which of two is hit. A comment says so.
- `CollisionQuery::supportUnder` in place of `floorUnder`. `SessionNavigation::floorUnder` makes the `Floor` from it and looks up the draw depth.
- `Floor`, `INavigationQuery`, `VerticalMotion` and the ten test fakes don't change.
- Tests: the cases of `floorUnder` in `CollisionQueryTests` ask for the entity and its top. The two checks of the depth move to `SessionNavigationTests`. New: each of the `BodyRules`.
- Docs: `game-ecs.md`, `game-session.md`.
- No behaviour change.

### PH03: `engine/physics`: volumes and boxes ⚑ `[M]`

- The folder, with `Volume.h` and `Boxes`. `spanOf` and both `volumeOf` move from `CollisionQuery`, without forwarders. `bodyOf` stays in the game, as it asks for z.
- `Boxes::boxOf` in place of `TriggerContacts::boxOf` and Flappy's own. `SessionSpatial::boxOf` stays: it gives items a tile.
- 48 files name something that moves here; most need only a `using engine::Volume;` or `engine::` in a header.
- `check_engine_boundary`: `physics` joins the folders without SFML, in the list and in the comment at its top.
- Tests: `VolumeTests` and the two cases of `volumeOf` move to `engine/tests`. New: `boxOf`.
- Docs: a new page `engine-physics.md` with the invariants above and a row in the index; ARCHITECTURE.md §3.3; `game-world.md`, `game-ecs.md`, `flappy.md`; `ENGINE-REUSE.md` for Flappy's `boxOf`.
- No behaviour change.

### PH04: Sweeps and shapes ⚑ `[S]`

- `Sweep::entry` in place of `MoveMotionSystem::sweepEntry`. It gives no value in place of −1, as `MovePath::firstObstacle` does already. Its five callers follow. `Sweep::covering` is the dash's private `swept`.
- `HitShape` becomes `engine::Shapes`, unchanged, with the functions that give points on an edge.
- `MovePath` stays in the game: it knows about walls, props and Pokemon. It no longer needs `MoveMotionSystem.h`.
- Tests: `HitShapeTests` moves as `ShapesTests`, the case of `sweepEntry` as `SweepTests`. New: a way that ends exactly at the other box, and no way at all.
- Docs: `engine-physics.md`, `game-battle.md`, `game-ecs.md`.
- No behaviour change.

### PH05: One place for arcs ⚑ `[S]`

- `VerticalMotion::Arc` and `arcOf` become `Ballistics`'. `VerticalMotion::step` uses `heightAt`.
- `DropBounce::heightAt` and the ball's arc use `heightOnWay`; the ball's fall uses `arcOf` and `fallTime`.
- `arcOf` needs an air time above 0. The ball's check for a drop without one stays with the ball.
- **Flappy isn't touched.** It adds gravity to a speed each step, which is another calculation. PH07 brings it in (D236).
- Tests: the case of `arcOf` moves as `BallisticsTests`. New: `heightAt` and `heightOnWay` agree on one arc; `fallTime` without gravity. `VerticalMotionTests`, `DropBounceTests` and `ThrownBallSystemTests` pass without a change but for the names.
- Docs: `engine-physics.md`, `game-ecs.md`.
- No behaviour change.

### PH06: The spatial grid ⚑ `[M]`

- `SpatialIndex` moves, unchanged. 33 source files and 22 test files name it, 15 of them by a forward declaration, which goes into `namespace engine`.
- `SessionSpatial` stays in the game: it decides what is indexed, and when.
- Only the RPG uses it so far. It moves now because Mover has to look up who is near (D238).
- Tests: `SpatialIndexTests` moves.
- Docs: `engine-physics.md`, `game-world.md`, `game-session.md`, `project-overview.md`, ARCHITECTURE.md (§5.5, §9), the skill (`engine/physics` in its rules).
- No behaviour change.

### PH07: One law of falling ⚑ `[S]`

- `Ballistics::Fall` and `step` (D236). Up is positive, as in the rest of `Ballistics`:

```cpp
Fall step(Fall now, float gravity, float maxFall, float dt)
{
    const float speed = std::max(now.speed - gravity * dt, -maxFall);
    return {now.height + (now.speed + speed) / 2.f * dt, speed}; // by the average speed: exact, whatever dt is
}
```

- Flappy's `GravitySystem` uses it, and so moves the live bird too, not only its speed. y points down there, so both signs flip on the way in and out.
- `VelocityIntegration` then leaves the bird out (`VelocityIntegrationSystem::update<BirdComponent>`), or it would move twice. The schedule's names and order stay: nothing between `Gravity` and `VelocityIntegration` reads where the bird is. A crashed bird still stays where it hit.
- `flapSpeed` goes from 560 to 552.5, in `tuning.json` and as the default in `FlappyTuning.h`. That is half a step of gravity less (1800 / 120 / 2), which is what the present way takes off a flap. It holds for 120 steps/s (`FlappyConfig::fixedHz`), not 60.
- **The RPG isn't touched.** Its jump stays with `heightAt`, which is the same curve.
- Tests, new: `step` agrees with `heightAt`, with long steps and with short ones; the speed stops at `maxFall`; a flap at 552.5 rises as high as one at 560 did (84.8 px). The case of `GravitySystem` in Flappy's `SystemsTests` also checks where the bird is, and that a dead one stays.
- Docs: `engine-physics.md`, `flappy.md`, the comments in Flappy's `Systems.h`, the skill (no plan runs).
- Behaviour change, Flappy only: before the first flap the bird falls about 4 px less in half a second. After a flap it is the same to about 0.01 px.

### Order

PH01 → PH02 → PH03, then PH04, PH05 and PH06 in any order. PH07 needs PH05. PH01 and PH02 are worth having without the rest.

## Next: Mover

Not planned in detail yet: its steps get their own plan once this one is done. This is the outline the steps above are cut for.
**Replaced** (owner, 2026-12-22, D239) by a smaller design with a plan of its own: [docs/22_mover](../22_mover/README.md). What follows is kept as a record.

| Mover needs | Prepared by |
|---|---|
| Everybody's height without knowing the game's component | PH01: one function to hand in |
| The game's rules in one place, to plug in | PH02: `BodyRules`, and the map's side in `SessionNavigation` |
| "What am I standing on?" without drawing | PH02: `Support` |
| Boxes with a height, and who is near | PH03, PH06 |

**The outline:**

1. **In the RPG first.** One function for "one step along x, then along y, stop where it isn't free". `MovementSystem` calls it, and the dash and `FreeSpot` share its "is it free here?".
2. **A second user:** knockback. That is a feature of its own, and changes D101.
3. **Then into the engine,** with the game's rules handed in:

```cpp
// engine/physics/BodyMover.h: a sketch, not decided
template <typename T>
concept BodyPolicy = requires(const T &policy, const AABB &footprint, EntityID self, EntityID other)
{
    { policy.mayBeAt(footprint, self) } -> std::same_as<bool>;     // the map, its tiles, a battle's edge
    { policy.passEachOther(self, other) } -> std::same_as<bool>;
    { policy.isMover(other) } -> std::same_as<bool>;               // one it overlaps already lets it out
    { policy.canStandOn(other) } -> std::same_as<bool>;
    { policy.zOf(other) } -> std::same_as<float>;                  // so the engine needs no height component
};
```

It moves one body per call, never all at once: each Pokemon decides after it has seen where the one before it went (D39, D96). Taking off, landing and hovering stay with the game; the engine has the law of falling (D236).

**To decide then:** whether the policy is a concept or an interface (`INavigationQuery` is one, with ten test fakes); whether the mover re-indexes the body itself; and what knockback feels like.

If knockback isn't wanted soon, do 1, and 3 when a third game needs it: with one user the policy would fit walking only.

## Left alone

| What | Why |
|---|---|
| `INavigationQuery` and its three questions | Mover replaces or keeps it. Changing it twice is work for nothing |
| `ElevationComponent` | It also holds the jump's state. z is read through one function, which is all Mover needs |
| `MoveMotionSystem::centreOf`, `directionTo` | About a move's aim |
| `KeepClearSystem`, swarms, `FreeSpot` | Rules of the RPG |
| `VelocityIntegrationSystem` | Works, and Flappy depends on it |
| `CollisionComponent` stays in `engine/ecs` | It is a component, and content names it as `collider` |

## Risks

- **A tie falls the other way.** Of two that are hit at once, the first in the walk wins. No step changes what is walked, or in which order.
- **`bodyOf` of one without a collider** is a point that reaches every height, not nothing (PH01). Who must skip such an entity checks for the collider, as today.
- **−1 becomes "no value"** (PH04). `if (t)` on an `optional` is true at 0, which is right: touching already is a hit. `if (*t)` would be wrong.
- **The bird moves twice, or not at all** (PH07), if only one of `GravitySystem` and `VelocityIntegration` is changed. The test of where the bird is after a step shows it.
- **An include that came along by chance** is missing after a move. Both builds show it.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Straight to Mover, in one plan | It rewrites the path that every creature takes in every step, while 48 files change their includes. A mistake would be hard to find |
| Toolkit only, `SpatialIndex` stays in the RPG | Right without Mover, as one game uses it. With Mover next it would be moved then, in a riskier step |
| A height component in the engine now | Nothing in the engine reads z, and Mover can be handed it |
| `volumeOf` forwarders left in `CollisionQuery` | Two names for one thing |
| A separate library target `engine_physics` | The engine is one library; `check_engine_boundary` guards its folders |

## Smoke test

Run `build-debug\PokemonRPG.exe`:

1. (Every step) Walk, sprint and jump against trees, fences and the map's edge. Fight a wild Pokemon with each of the four moves; win and flee.
2. (PH01, PH02) Jump onto the low fence on `route_1`, stand on it, walk off. You are drawn in front of it, and the shadow lies on it. Jump over a Tackle.
3. (PH01, PH05) Throw a ball at a Pokemon on the ground and at one that flies; miss one: it bounces and lies still. Beat one that drops something.
4. (PH02) Start a battle with others near: those outside it walk through the fighters, and the other way round.
5. (PH03) Walk into a warp and come back. Run `build-debug\Flappy.exe`: hit a pipe, the ground and the ceiling.
6. (PH04) Use a projectile, a wave, a cone and a burst, also at somebody behind a tree. In Debug their hit areas are drawn.
7. `game.log`: no `ERROR` or `FATAL`.
8. (PH07) Run `build-debug\Flappy.exe`: flap through a few pipes, hold still until it falls at full speed, crash. A flap feels as before, and a crashed bird stays where it hit.
