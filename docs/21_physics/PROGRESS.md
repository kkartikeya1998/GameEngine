# Physics toolkit progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: the owner's tests of PH07, then the plan is finished

PH01 to PH06 are done and their tests pass (owner). PH07, the last step, is committed; both builds have no warnings. Its tests and the smoke test are the owner's to run:

- `build-debug\engine\tests\engine_tests.exe` and `build-debug\games\flappy\tests\flappy_tests.exe`.
- 7 and 8 of the smoke test in [PLAN.md](PLAN.md#smoke-test): `build-debug\Flappy.exe`. A flap feels as before, a crashed bird stays where it hit, no `ERROR` or `FATAL` in the log.

**Once they pass**, set PH07 to `done` and say that the plan is finished, in: the status at the top of PLAN.md and of `README.md`, the row of ARCHITECTURE.md's list of documents ("in progress"), and the skill (no plan runs). Commit `[Docs] PH07 tests pass, the plan is finished`.
The likely next plan is Mover: its outline is in [PLAN.md](PLAN.md#next-mover), and what to decide first is at its end.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| PH01 | One place for how high somebody is | done | `2ec98c5c` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH02 | The rules of who stops whom get names | done | `45ddf570` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH03 | `engine/physics`: volumes and boxes ⚑ | done | `cb65b32f` | 2026-12-22 | No behaviour change. 2 new test cases; 6 moved to `engine_tests`. The tests pass (owner) |
| PH04 | Sweeps and shapes ⚑ | done | `7a6be07b` | 2026-12-22 | No behaviour change. 3 new test cases; 7 moved to `engine_tests`. The tests pass (owner) |
| PH05 | One place for arcs ⚑ | done | `597a8d4c` | 2026-12-22 | No behaviour change. 2 new test cases; the check of `arcOf` moved to `engine_tests`. The tests pass (owner) |
| PH06 | The spatial grid ⚑ | done | `421b269e` | 2026-12-22 | No behaviour change. No new test case; 10 moved to `engine_tests`. The tests pass (owner) |
| PH07 | One law of falling ⚑ | done, tests pending | `af9fbb32` | 2026-12-22 | Behaviour change in Flappy: about 4 px less in the first fall. 3 new test cases, 1 extended |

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
| 2026-12-22 | PH07 | `Ballistics::Fall` and `step`; Flappy's `GravitySystem` moves the bird by it, `VelocityIntegration` only the pipes; `flapSpeed` 552.5. A small program outside the repo compared the old and the new way at 120 steps/s: a flap rises 84.79 px in both and differs by at most 0.01 px in the second after it; the first fall is 3.75 px shorter after half a second. The flap's height is tested through the whole schedule, as only that shows a bird that moves twice. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | PH06 | The owner ran the tests: they pass. `game.log` of that run has no warning or error. The handover for PH07 checked against the source. No code changed |
| 2026-12-22 | PH06 | The owner ran the tests of PH05: they pass. `SpatialIndex` in `engine/physics`; the RPG names it as `engine::SpatialIndex`. No test changed but for names. The description of a query moved from `game-world.md` to `engine-physics.md`. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | Planning | The owner replaced D236: the engine has one law of falling, in two forms. PH07 added for Flappy, after PH06. No code changed |
| 2026-12-22 | PH05 | `Ballistics` in `engine/physics`; `VerticalMotion`, `DropBounce` and `ThrownBallSystem` use it. No existing test changed but for names. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | PH04 | The owner ran the tests: they pass. The handover for PH05 checked against the source. No code changed |
| 2026-12-22 | PH04 | The owner ran the tests of PH03: they pass. `Sweep` and `Shapes` in `engine/physics`; `MoveMotionSystem::sweepEntry` and `HitShape` are gone. `MovePath` uses `Sweep::covering` too, which gives the same box. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | PH03 | `Volume.h` and `Boxes` in `engine/physics`; the RPG and Flappy use `Boxes::boxOf`. No existing test changed but for names. `check_engine_boundary` covers the folder for SFML; that it includes only `ecs`, `math` and `utility` is written down, not checked. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | PH02 | The owner ran the tests: they pass. The handover for PH03 checked against the source. No code changed |
| 2026-12-22 | PH02 | The owner ran the tests of PH01: they pass. `BodyRules`; `supportUnder` in place of `floorUnder`; the draw depth is now `SessionNavigation`'s. Two cases of `CollisionQueryTests` ask for the entity and its top, as planned. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | PH01 | `ElevationQuery::zOf` and `CollisionQuery::bodyOf` in place of 15 of the 18 lookups; the other three stay, as planned. No existing test changed. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | Planning | The analysis, then the plan, cut so that Mover can follow (owner). D234–D238. No code changed, nothing built, no tests run |
