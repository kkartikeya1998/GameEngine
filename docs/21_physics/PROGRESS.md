# Physics toolkit progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: PH06, the spatial grid ⚑

Handover, 2026-12-22. PH01 to PH04 are done and their tests pass (owner). PH05 is built, and **its tests are pending**: ask for the result first.

**For the owner to run, for PH05**: `build-debug\engine\tests\engine_tests.exe`, `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe`, then of the smoke test 1, 3 and 7.

**Before the code**
1. Read PH06, *Invariants* and *The code* in [PLAN.md](PLAN.md), and D234 and D238. The step is ⚑: `SpatialIndex` joins the engine's public API, as it is. D238 is still `Proposed`: the step follows it unless the owner says otherwise.
2. `git status` is clean, on `physics`. Build Debug and Release as the baseline. Set PH06 to `in progress` below.

**The move**, with `git mv`, unchanged but for the namespace and the includes

| From `games/pokemon_rpg` | To `engine` | CMake |
|---|---|---|
| `include/pokemon_rpg/world/SpatialIndex.h` | `include/engine/physics/SpatialIndex.h` | |
| `src/world/SpatialIndex.cpp` | `src/physics/SpatialIndex.cpp` | out of `games/pokemon_rpg/CMakeLists.txt`, into `engine/CMakeLists.txt` |
| `tests/SpatialIndexTests.cpp` | `tests/SpatialIndexTests.cpp` | out of `games/pokemon_rpg/tests/CMakeLists.txt`, into `engine/tests/CMakeLists.txt` |

**Who names it** (checked against the source): besides its own two files, 17 headers and 14 sources, and 21 test files besides its own. 15 of the headers forward-declare it inside `namespace pokemon_rpg`: that becomes `namespace engine { class SpatialIndex; }` before it.

**Watch out**
- A forward declaration left in `pokemon_rpg` compiles by itself and names another class: the error shows up where it is used, or when linking. Search for `class SpatialIndex;` at the end.
- The comment at the top of `SpatialIndex.h` names `SessionSpatial` and the session: the engine doesn't name the game, not even in comments.
- `SessionSpatial` stays in the game (what is indexed, and when).
- The working copies end their lines in CRLF, and Git Bash's `grep`, `cat` and `sed` hide it; its `sed -i` even turns them into LF.
- A test's name mustn't have a `;`: the build refuses it.

**Docs**: `engine-physics.md` (the type, the diagram, the sources; its rule 2, "no state": only the `SpatialIndex` holds anything, and its owner fills it), `game-world.md` (its section on the query moves too), `game-session.md`, `docs/01_architecture/README.md` (both rows), `project-overview.md`, ARCHITECTURE.md (§5.5, §9, and the `world/` box of its diagram), the skill (no plan runs; `engine/physics` in its rules).

**Done when** both builds have no new warnings, a search for `world/SpatialIndex` finds nothing in the code, and the docs above are written.
Commit `[Physics PH06] The spatial grid`, then `[Docs] PH06 done, tests pending`. It is the last step: the plan ends with it, once the owner's tests pass.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| PH01 | One place for how high somebody is | done | `2ec98c5c` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH02 | The rules of who stops whom get names | done | `45ddf570` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH03 | `engine/physics`: volumes and boxes ⚑ | done | `cb65b32f` | 2026-12-22 | No behaviour change. 2 new test cases; 6 moved to `engine_tests`. The tests pass (owner) |
| PH04 | Sweeps and shapes ⚑ | done | `7a6be07b` | 2026-12-22 | No behaviour change. 3 new test cases; 7 moved to `engine_tests`. The tests pass (owner) |
| PH05 | One place for arcs ⚑ | done, tests pending | `597a8d4c` | 2026-12-22 | No behaviour change. 2 new test cases; the check of `arcOf` moved to `engine_tests` |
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
| 2026-12-22 | PH05 | `Ballistics` in `engine/physics`; `VerticalMotion`, `DropBounce` and `ThrownBallSystem` use it. No existing test changed but for names. A number in D236 and the README was wrong: Flappy's flap rises 82.5 px, not 85, so an exact arc would be 6% higher, not 3%. The owner asked what one way of falling for both would look like; D236 is still `Proposed`. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | PH04 | The owner ran the tests: they pass. The handover for PH05 checked against the source. No code changed |
| 2026-12-22 | PH04 | The owner ran the tests of PH03: they pass. `Sweep` and `Shapes` in `engine/physics`; `MoveMotionSystem::sweepEntry` and `HitShape` are gone. `MovePath` uses `Sweep::covering` too, which gives the same box. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | PH03 | `Volume.h` and `Boxes` in `engine/physics`; the RPG and Flappy use `Boxes::boxOf`. No existing test changed but for names. `check_engine_boundary` covers the folder for SFML; that it includes only `ecs`, `math` and `utility` is written down, not checked. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | PH02 | The owner ran the tests: they pass. The handover for PH03 checked against the source. No code changed |
| 2026-12-22 | PH02 | The owner ran the tests of PH01: they pass. `BodyRules`; `supportUnder` in place of `floorUnder`; the draw depth is now `SessionNavigation`'s. Two cases of `CollisionQueryTests` ask for the entity and its top, as planned. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | PH01 | `ElevationQuery::zOf` and `CollisionQuery::bodyOf` in place of 15 of the 18 lookups; the other three stay, as planned. No existing test changed. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | Planning | The analysis, then the plan, cut so that Mover can follow (owner). D234–D238. No code changed, nothing built, no tests run |
