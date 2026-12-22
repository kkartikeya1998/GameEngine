# Physics toolkit progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: PH04, sweeps and shapes ⚑

Handover, 2026-12-22. PH03 is done; the owner hasn't run its tests yet. The tree is clean at the last `[Docs]` commit on `physics`.

**First, for the owner: the tests of PH03,** then of the plan's smoke test 1, 5 and 7:
```powershell
build-debug\engine\tests\engine_tests.exe
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe
build-debug\games\flappy\tests\flappy_tests.exe
build-debug\PokemonRPG.exe
build-debug\Flappy.exe
```

**Before the code**
1. Read PH04, *Invariants* and *The code* in [PLAN.md](PLAN.md), and D234. The step is ⚑: it adds to the engine's public API, as written there.
2. `git status` is clean, on `physics`. Build Debug and Release as the baseline. Set PH04 to `in progress` below.

**The new code**, in `engine/include/engine/physics/` and `engine/src/physics/`
- `Sweep.h` and `.cpp`: `entry` (from `MoveMotionSystem::sweepEntry`, with its private `axisTimes`) and `covering` (the private `swept` there).
- `Shapes.h` and `.cpp`: `HitShape.h` and `.cpp`, moved with `git mv`. The sources leave the game's `CMakeLists.txt`.

**The places**

| Place | Becomes |
|---|---|
| `sweepEntry` in `MoveMotionSystem` (`firstContact`), `MovePath::firstObstacle`, `ProjectileSystem::firstTarget`, `ThrownBallSystem::firstBody` | `Sweep::entry`; `t >= 0.f` becomes `t`, the comparisons use `*t` |
| `sweepEntry` in `BattleAISystem::isInReach` (twice: `>= 0.f`) | `Sweep::entry(...).has_value()` |
| `way` in `MovePath::firstObstacle` | `Sweep::covering(point, delta)`: the same sums, as the point has no size |
| `HitShape` in `ConeSystem.h`, `WaveSystem.h` (`engine::Shapes::` in a header); `BattleAISystem`, `BurstSystem`, `ConeSystem`, `WaveSystem`, `MoveHitBoxRenderer`, `WaveRenderer` | `Shapes`, by a `namespace Shapes = engine::Shapes;` in each `.cpp` |
| Include of `MoveMotionSystem.h` in `MovePath`, `ProjectileSystem`, `ThrownBallSystem` | Goes: they used only `sweepEntry` |

**Watch out**
- 0 is a hit (touching already): test the `optional`, never `*t`, for truth.
- `centreOf` and `directionTo` stay in `MoveMotionSystem` (*Left alone*); `BattleAISystem`, `MoveRunner` and `ConeSystem` go on including it.
- `kInf` is used by `axisTimes` and by `Contact` in `MoveMotionSystem`: both need theirs.
- The working copies end their lines in CRLF. A script that searches for `\n` misses them, and Git Bash's `grep` and `cat` hide it.

**Tests**
- `HitShapeTests.cpp` moves to `engine/tests` as `ShapesTests.cpp`, and leaves the game's list. The case of `sweepEntry` in `MoveMotionSystemTests` moves to a new `SweepTests.cpp` there.
- New: a way that ends exactly at the other box, no way at all (apart, and overlapping), and `covering`.
- For the owner to run: `engine_tests.exe`, `pokemon_rpg_tests.exe`, then of the smoke test 1, 6 and 7.

**Docs**: `engine-physics.md` (types, diagram, sources), its row in `docs/01_architecture/README.md`, `game-battle.md` (`sweepEntry` twice in the diagram, `HitShape` once), `game-ecs.md` (the rows of `MoveMotionSystem` and `MovePath`).

**Done when** both builds have no new warnings, a search for `sweepEntry` and `HitShape` finds nothing in the code, and the docs above are written.
Commit `[Physics PH04] Sweeps and shapes`, then `[Docs] PH04 done, tests pending`, and write the handover for the next step here.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| PH01 | One place for how high somebody is | done | `2ec98c5c` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH02 | The rules of who stops whom get names | done | `45ddf570` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH03 | `engine/physics`: volumes and boxes ⚑ | done, tests pending | `cb65b32f` | 2026-12-22 | No behaviour change. 2 new test cases; 6 moved to `engine_tests` |
| PH04 | Sweeps and shapes ⚑ | todo | | | |
| PH05 | One place for arcs ⚑ | todo | | | |
| PH06 | The spatial grid ⚑ | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, `[Physics PHNN] <summary>`, then `[Docs] PHNN done`, without attribution, on the branch `physics`. Never push.
- A new file goes into the CMake source list; a moved one leaves its old list.
- Move first, then change: a moved file stays recognisable in the diff.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | "On the map, on passable tiles, in nobody's way" is asked in four places (`MovementSystem` twice, `MoveMotionSystem::isFree`, `FreeSpot`) | Mover, after this plan |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-22 | PH03 | `Volume.h` and `Boxes` in `engine/physics`; the RPG and Flappy use `Boxes::boxOf`. No existing test changed but for names. `check_engine_boundary` covers the folder for SFML; that it includes only `ecs`, `math` and `utility` is written down, not checked. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | PH02 | The owner ran the tests: they pass. The handover for PH03 checked against the source. No code changed |
| 2026-12-22 | PH02 | The owner ran the tests of PH01: they pass. `BodyRules`; `supportUnder` in place of `floorUnder`; the draw depth is now `SessionNavigation`'s. Two cases of `CollisionQueryTests` ask for the entity and its top, as planned. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | PH01 | `ElevationQuery::zOf` and `CollisionQuery::bodyOf` in place of 15 of the 18 lookups; the other three stay, as planned. No existing test changed. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | Planning | The analysis, then the plan, cut so that Mover can follow (owner). D234–D238. No code changed, nothing built, no tests run |
