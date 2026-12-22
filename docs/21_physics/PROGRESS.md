# Physics toolkit progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: PH05, one place for arcs ⚑

Handover, 2026-12-22. PH01 to PH04 are done and their tests pass (owner). The tree is clean at the last `[Docs]` commit on `physics`.

**Before the code**
1. Read PH05, *Invariants* and *The code* in [PLAN.md](PLAN.md), and D234 and D236. The step is ⚑: it adds to the engine's public API, as written there. D236 (Flappy keeps its own gravity) is still `Proposed`: the step follows it unless the owner says otherwise.
2. `git status` is clean, on `physics`. Build Debug and Release as the baseline. Set PH05 to `in progress` below.

**The new code**: `Ballistics.h` and `.cpp` in `engine/include/engine/physics/` and `engine/src/physics/` (the source goes into the engine's `CMakeLists.txt`): `Arc` and `arcOf` (from `VerticalMotion`, with their comments), `heightAt`, `heightOnWay`, `fallTime`. Nothing in the engine has one of these names yet.

**The places**

| Place | Becomes |
|---|---|
| `VerticalMotion::Arc`, `arcOf`: `VerticalMotion.h` and `.cpp`, `MovementAnimationSystem.h` and `.cpp`; tests: `VerticalMotionTests`, `MovementSystemTests`, `MovementAnimationSystemTests`, `MoveMotionSystemTests` | `Ballistics::` (`engine::Ballistics::` in a header). `Jump` goes on holding an `arc` |
| `VerticalMotion::step`: `airborne.z0 + airborne.v0 * t - 0.5f * gravity * t * t` | `heightAt(airborne.z0, {airborne.v0, jump.arc.gravity}, t)` |
| `DropBounce::heightAt`: `4.f * height * way * (1.f - way)` | `heightOnWay(height, way)` |
| `ThrownBallSystem`, `arcHeight`: the last term | `heightOnWay(ball.rise, t)` |
| `ThrownBallSystem`, `beginFall`: the gravity and `ball.drop` | `arcOf(bounce.height * tileSize, bounce.airTime).gravity` and `fallTime(ball.z, gravity)` |

**Watch out**
- `MovementAnimationSystem.h` includes `VerticalMotion.h` only for `Arc`: it can include `Ballistics.h` instead, and the `.cpp`, which calls `progress`, then includes `VerticalMotion.h` itself.
- `DropBounce::heightAt` keeps its name: it is the height at an age, over all the bounces. Not to be confused with `Ballistics::heightAt`.
- A fall has `v0` 0: `step` takes `v0` from `Airborne`, not from `jump.arc`.
- `arcOf` needs an air time above 0: `beginFall` keeps its check of `bounce.airTime` (a drop without one, which `game.json` allows; a jump's must be above 0).
- Keep the order of the operations as it stands (invariant 5). `8.f * height * tileSize` and `8.f * (height * tileSize)` are the same, as 8 is a power of two.
- The fall of the ball itself (`fromZ * (1.f - down * down)`), `verticalSpeed` and `progress` stay.
- Flappy isn't touched (D236).
- The working copies end their lines in CRLF, and Git Bash's `grep` and `cat` hide it.

**Tests**
- The part of the first case of `VerticalMotionTests` that checks `arcOf` moves to a new `BallisticsTests.cpp` in `engine/tests`; the part about `jumpOf` stays.
- New: `heightAt` and `heightOnWay` agree on one arc; `fallTime`, and without gravity.
- For the owner to run: `engine_tests.exe`, `pokemon_rpg_tests.exe`, then of the smoke test 1, 3 and 7.

**Docs**: `engine-physics.md` (types, diagram, sources), its row in `docs/01_architecture/README.md` and in `project-overview.md`, `game-ecs.md` (the rows of `VerticalMotion`, `DropBounce` and `ThrownBallSystem`).

**Done when** both builds have no new warnings, a search for `VerticalMotion::Arc` and `VerticalMotion::arcOf` finds nothing in the code, and the docs above are written.
Commit `[Physics PH05] One place for arcs`, then `[Docs] PH05 done, tests pending`, and write the handover for the next step here.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| PH01 | One place for how high somebody is | done | `2ec98c5c` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH02 | The rules of who stops whom get names | done | `45ddf570` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH03 | `engine/physics`: volumes and boxes ⚑ | done | `cb65b32f` | 2026-12-22 | No behaviour change. 2 new test cases; 6 moved to `engine_tests`. The tests pass (owner) |
| PH04 | Sweeps and shapes ⚑ | done | `7a6be07b` | 2026-12-22 | No behaviour change. 3 new test cases; 7 moved to `engine_tests`. The tests pass (owner) |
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
| 2026-12-22 | PH04 | The owner ran the tests: they pass. The handover for PH05 checked against the source. No code changed |
| 2026-12-22 | PH04 | The owner ran the tests of PH03: they pass. `Sweep` and `Shapes` in `engine/physics`; `MoveMotionSystem::sweepEntry` and `HitShape` are gone. `MovePath` uses `Sweep::covering` too, which gives the same box. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | PH03 | `Volume.h` and `Boxes` in `engine/physics`; the RPG and Flappy use `Boxes::boxOf`. No existing test changed but for names. `check_engine_boundary` covers the folder for SFML; that it includes only `ecs`, `math` and `utility` is written down, not checked. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | PH02 | The owner ran the tests: they pass. The handover for PH03 checked against the source. No code changed |
| 2026-12-22 | PH02 | The owner ran the tests of PH01: they pass. `BodyRules`; `supportUnder` in place of `floorUnder`; the draw depth is now `SessionNavigation`'s. Two cases of `CollisionQueryTests` ask for the entity and its top, as planned. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | PH01 | `ElevationQuery::zOf` and `CollisionQuery::bodyOf` in place of 15 of the 18 lookups; the other three stay, as planned. No existing test changed. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | Planning | The analysis, then the plan, cut so that Mover can follow (owner). D234–D238. No code changed, nothing built, no tests run |
