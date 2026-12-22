# Mover progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: MV02, one question

Handover, 2026-12-22. MV01 is built, and **its tests are pending**: ask the owner for the result first. One that fails is a finding: write it under *Discovered issues* and ask before MV02.

**For the owner to run, for MV01**: `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts=MovementSystem,MoveMotion,SessionSchedule`. No smoke test: the game doesn't change.

**Before the code**
1. Read MV02 and *Invariants* in [PLAN.md](PLAN.md), the API in [README §4](README.md#rpg-ecsmovementsteprulesh), and D239.
2. `git status` is clean, on `mover`. Build Debug and Release as the baseline: `cmake --build build-debug -j 6` and `cmake --build build-release -j 6`, both at once. Set MV02 to `in progress` below.

**The new code**: `include/pokemon_rpg/ecs/movement/StepRules.h` and `src/ecs/movement/StepRules.cpp` in `games/pokemon_rpg`; the source goes into its `CMakeLists.txt`, beside `FreeSpot.cpp`. Two forms, both in the order bounds, tiles, bodies:
- `isFree(navigation, from, to, self, modes)`: `inBounds(to.footprint)`, `isPassable(to.footprint, modes)`, not `isStepBlocked(from, to, self)`.
- `isFree(navigation, at, self, modes)`: the same with `isBlocked(at, self)`.

**The places** (checked against the source)

| Place | Becomes |
|---|---|
| `MovementSystem::update`, the conditions of x and of y | `StepRules::isFree(navigation, here, testX, id, allowedModes)`, and `testY`. The rest of the two blocks stays until MV03 |
| `MoveMotionSystem.cpp`, the private `isFree` and its three calls in `advanceOut` | The first form. The private one goes |
| `FreeSpot.cpp`, the private `isFree` | Keeps its two callers and builds the `Volume`; its condition becomes the second form |

**Watch out**
- The dash's boxes stay as they are computed: `moved(from, delta)` adds the way to the box, `volumeOf(collision, x + dx, …)` resolves the collider at the new place. The two can differ in the last bit. So hand over `Volume{box, Boxes::spanOf(collision, z)}`, and don't rebuild the box from a position.
- The dash's `t == 0` contact is a hit without asking whether it is free: that check stays in front.
- `MovementSystem::changeMode` and `MovePath` ask only `isPassable`, about a landing and a path: both stay.
- "tiles are not queried for a box that is out of bounds" pins that bounds come before tiles.
- The default `INavigationQuery::isStepBlocked` ignores `from`, and most test fakes use it. A test of the difference between the two forms needs the real `SessionNavigation`, over a `Map`, a `Registry` and a `SpatialIndex`.
- A mover is an entity with an `ElevationComponent` (`BodyRules::isMover`). Fill the index with `SessionSpatial::rebuild` after placing one.
- `ecs` may not include `session`; a test may.
- The working copies end their lines in CRLF, and Git Bash's `sed -i` turns them into LF.
- A test's name mustn't have a `;`: the build refuses it.

**Tests**: `StepRulesTests.cpp`, suite `StepRules`, into `games/pokemon_rpg/tests/CMakeLists.txt` beside `FreeSpotTests.cpp`: free when all three allow it; each of the three refuses by itself, in both forms; no tile is asked for off the map; a mover overlapped at the start lets out in the first form and blocks in the second; a prop overlapped at the start blocks in both. The other tests pass unchanged.

**For the owner to run**: `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe`, then 1, 2 and 5 of the smoke test in [PLAN.md](PLAN.md).

**Docs**: `game-ecs.md` (a row for `StepRules`, the rows of `MovementSystem` and `FreeSpot`, the sources), the sequence diagram in §5 of `engine-physics.md` (`MovementSystem` asks `StepRules`, which asks the navigation).

**Done when** both builds have no new warnings, and a search for `isStepBlocked(` in `games/pokemon_rpg/src/ecs` finds only `StepRules.cpp`. Commit `[Mover MV02] One question`, then `[Docs] MV02 done, tests pending`, and write the handover for MV03 here in place of this one.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| MV01 | Tests first | done, tests pending | `f9fa26d0` | 2026-12-22 | No source changes, no behaviour change. 5 new test cases |
| MV02 | One question | todo | | | |
| MV03 | Slide ⚑ | todo | | | |
| MV04 | Knockback | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, `[Mover MVNN] <summary>`, then `[Docs] MVNN done`, without attribution, on the branch `mover`. Never push.
- A new file goes into the CMake source list; a header-only one goes into none.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | D86 says creatures have no height and can't be jumped over. All 70 forms have one, and a test has a jumper that clears a creature | A note at D86, with the owner's word on which is meant |
| Planning | `INavigationQuery::isPassable` promises to be false off the map, so asking `inBounds` as well is needless | None: harmless, and a test pins it |
| MV01 | `game-ecs.md` gives `MovementSystem::update` without its `hover` parameter | MV02, which rewrites that row |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-22 | MV01 | The five cases are in, as planned: three in `MovementSystem`, one in `MoveMotion`, one in `SessionSchedule`. Debug and Release build without warnings; tests and game not run (owner). The handover for MV02 checked against the source |
| 2026-12-22 | Planning | The owner accepted the smaller design, with knockback. The plan, D239 and D240. The five cases of MV01 tried outside the repo: they pass against today's code. No code changed; the suites and the game not run |
| 2026-12-22 | Planning | The proposal ([README.md](README.md)): the sketch compared with today's `MovementSystem` outside the repo, no difference in 360,000 steps. No code changed |
