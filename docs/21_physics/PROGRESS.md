# Physics toolkit progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: PH07, one law of falling ⚑

Handover, 2026-12-22. PH01 to PH06 are done and their tests pass (owner). The tree is clean at the last `[Docs]` commit on `physics`. This is the last step, and the only one that changes how a game plays: Flappy, by a few px in its first fall.

**Before the code**
1. Read PH07 and *Invariants* in [PLAN.md](PLAN.md), and D236 (accepted by the owner). The step is ⚑: `Ballistics::Fall` and `step` join the engine's public API, as written there.
2. `git status` is clean, on `physics`. Build Debug and Release as the baseline. Set PH07 to `in progress` below.

**The places**

| Place | Becomes |
|---|---|
| `engine/physics/Ballistics.h`, `.cpp` | `Fall` and `step`, the code in PLAN.md. The comment at the top says "from the time alone": that holds no longer |
| `GravitySystem::update`, `games/flappy/src/ecs/Systems.cpp`, and its comment in `Systems.h` | Also asks for the `PositionComponent` (every bird has one): `step({-pos.y, -vel.vy}, gravity, maxFallSpeed, dt)`, and both signs flip back. A dead bird returns early, as now |
| The comment at the top of `Systems.h` ("Movement itself is the engine's VelocityIntegrationSystem") | Pipes only; the bird by `GravitySystem` |
| `VelocityIntegration` in `FlappySession.cpp` (line 59), and its comment | `VelocityIntegrationSystem::update<BirdComponent>`: what is named there is left out |
| The comment at the top of `FlappySession.h` ("move (the engine's VelocityIntegrationSystem)") | The pipes only |
| `flapSpeed`, in `games/flappy/assets/tuning.json` and `FlappyTuning.h` | 552.5 |

**Watch out**
- Flappy runs at 120 steps/s (`FlappyConfig::fixedHz`), not the engine's default of 60: 552.5 is right for 120 only.
- Change `GravitySystem` and `VelocityIntegration` together, or the bird moves twice or not at all.
- No test compares `tuning.json` with the defaults in `FlappyTuning.h`: change both by hand, or the header goes stale unseen.
- `Scroll` and `PipeSpawn` run between the two and don't read where the bird is; `Score` and `Crash` come after both. So the bird may move earlier in the step.
- The schedule's names stay: `FlappySessionTests` lists them.
- The working copies end their lines in CRLF, and Git Bash's `grep`, `cat` and `sed` hide it; its `sed -i` even turns them into LF.
- A test's name mustn't have a `;`: the build refuses it.

**Tests**: as in PLAN.md. The case "Gravity accelerates live birds" in Flappy's `SystemsTests` has no check of the position yet. For the owner to run: `engine_tests.exe`, `build-debug\games\flappy\tests\flappy_tests.exe`, then 7 and 8 of the smoke test.

**Docs**: `engine-physics.md` (the type, the diagram, its rule 2 as in PLAN.md's invariant 2, and the note that Flappy uses none of `Ballistics` yet), `flappy.md` (the row of the systems; rows 2 and 5 of the schedule), ARCHITECTURE.md (§3.3: "no step" becomes "moves nothing by itself"), the skill (`engine/physics` has the law of falling).
Once the owner's tests pass, the plan is finished: say so at the top of PLAN.md and `README.md`, in the row of ARCHITECTURE.md's list of documents, and in the skill (no plan runs; Mover would be the next).

**Done when** both builds have no new warnings and the docs above are written.
Commit `[Physics PH07] One law of falling`, then `[Docs] PH07 done, tests pending`. It is the last step: the plan ends with it, once the owner's tests pass.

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
| PH07 | One law of falling ⚑ | todo | | | |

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
