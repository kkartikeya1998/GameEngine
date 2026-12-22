# Physics toolkit progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: PH03, `engine/physics`: volumes and boxes ⚑

Handover, 2026-12-22. PH01 and PH02 are done and their tests pass (owner). The tree is clean at the last `[Docs]` commit on `physics`.

**Before the code**
1. Read PH03, *Invariants* and *The code* in [PLAN.md](PLAN.md), and D234 and D235. The step is ⚑: it adds to the engine's public API, as written there.
2. `git status` is clean, on `physics`. Build Debug and Release as the baseline. Set PH03 to `in progress` below.

**The new code**, in `engine/include/engine/physics/` and `engine/src/physics/` (new folders; the source goes into the engine's `CMakeLists.txt`)
- `Volume.h`: `ZSpan`, `Volume` and `kUnbounded`, moved with `git mv` from the game's `world/Volume.h`.
- `Boxes.h` and `.cpp`: `spanOf` and both `volumeOf`, moved from `CollisionQuery` without forwarders, and `boxOf`.

**The places**

| Place | Becomes |
|---|---|
| 47 files that name `Volume`, `ZSpan`, `kUnbounded`, `volumeOf` or `spanOf` (21 of them tests, 9 headers), besides `Volume.h` | The new include; `using engine::Volume;` and so on in a `.cpp`, `engine::` in a header |
| `volumeOf` and `spanOf`: called in `AreaHits.h`, `MoveMotionSystem`, `MovePath`, `ProjectileSystem`, `WaveSystem`, `FreeSpot`, `MovementSystem`, `GameplayRenderer`, `PresenceTests` | `engine::Boxes::`, and the include of `CollisionQuery.h` goes where nothing else needs it |
| `TriggerContacts::boxOf` (`TriggerContact.h`): two calls in that header, two in `InteractionSystem.cpp`, the others in `GameSessionTests` and `ShippedContentTests` | `engine::Boxes::boxOf` |
| Flappy's `boxOf` in `Systems.cpp` | `engine::Boxes::boxOf` |
| `CollisionQuery::bodyOf`, `isAreaBlocked`, `supportUnder` | Stay, and call `Boxes::volumeOf` |

**Watch out**
- `boxOf` gives none without a collider. Two that look like it are different and stay: `SessionSpatial::boxOf` gives an item a tile, `BattleAISystem`'s private one gives a point.
- `engine/physics` includes only `engine/ecs`, `engine/math` and `engine/utility`, and nothing else in the engine includes it.
- The comments of `Volume.h` name `CollisionQuery` and the RPG's height plan: they have to fit the engine.
- The comments in `ElevationComponent.h` and `MoveMotionSystem.h` name `CollisionQuery::volumeOf` or `spanOf`, so a search finds them too.
- Nothing in the engine is called `Volume`, `ZSpan` or `Boxes` yet, so no name clashes.
- Move first, then change: `git mv` for `Volume.h` and `VolumeTests.cpp`, so that they stay recognisable in the diff.
- `check_engine_boundary`: `physics` goes into the `foreach(dir ...)` list and into the comment at the top.

**Tests**
- `VolumeTests.cpp` moves to `engine/tests` and leaves the game's list. The two cases of `volumeOf` in `CollisionQueryTests` move to a new `BoxesTests.cpp` there. New: `boxOf`, with both components, without a collider, without a position.
- For the owner to run, then of the plan's smoke test 1, 5 and 7:
  ```powershell
  build-debug\engine\tests\engine_tests.exe
  build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe
  build-debug\games\flappy\tests\flappy_tests.exe
  build-debug\PokemonRPG.exe
  build-debug\Flappy.exe
  ```

**Docs**
- New: `docs/01_architecture/modules/engine-physics.md` with the invariants, and its row in `docs/01_architecture/README.md` and in the table of `project-overview.md`.
- `game-ecs.md`: the rows of `volumeOf` and `bodyOf`. `game-world.md`: the row of `Volume`. `flappy.md`: the row of `Crash`.
- ARCHITECTURE.md §3.3: `physics` among the headers without SFML, and what `engine/physics` may include.
- `docs/03_flappy/ENGINE-REUSE.md`: the rows of `CrashSystem` and "No collision query" (still true: there is a box now, but no query).

**Done when** both builds have no new warnings, a search for `CollisionQuery::volumeOf`, `CollisionQuery::spanOf`, `TriggerContacts::boxOf` and `world/Volume.h` finds nothing in the code, and the docs above are written.
Commit `[Physics PH03] engine/physics: volumes and boxes`, then `[Docs] PH03 done, tests pending`, and write the handover for the next step here.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| PH01 | One place for how high somebody is | done | `2ec98c5c` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH02 | The rules of who stops whom get names | done | `45ddf570` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH03 | `engine/physics`: volumes and boxes ⚑ | todo | | | |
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
| 2026-12-22 | PH02 | The owner ran the tests: they pass. The handover for PH03 checked against the source. No code changed |
| 2026-12-22 | PH02 | The owner ran the tests of PH01: they pass. `BodyRules`; `supportUnder` in place of `floorUnder`; the draw depth is now `SessionNavigation`'s. Two cases of `CollisionQueryTests` ask for the entity and its top, as planned. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | PH01 | `ElevationQuery::zOf` and `CollisionQuery::bodyOf` in place of 15 of the 18 lookups; the other three stay, as planned. No existing test changed. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | Planning | The analysis, then the plan, cut so that Mover can follow (owner). D234–D238. No code changed, nothing built, no tests run |
