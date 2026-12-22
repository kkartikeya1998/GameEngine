# Physics toolkit progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: PH03, `engine/physics`: volumes and boxes ⚑

Handover, 2026-12-22. PH02 is committed and both builds have no new warnings. **The owner hasn't run its tests or the game yet:**

```powershell
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe
build-debug\PokemonRPG.exe
```

Of the plan's smoke test: 1, 2, 4 and 7. If something fails, it comes before PH03.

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
| `TriggerContacts::boxOf` (`TriggerContact.h`), its two callers in `InteractionSystem.cpp`, and `GameSessionTests` and `ShippedContentTests` | `engine::Boxes::boxOf` |
| Flappy's `boxOf` in `Systems.cpp` | `engine::Boxes::boxOf` |
| `CollisionQuery::bodyOf`, `isAreaBlocked`, `supportUnder` | Stay, and call `Boxes::volumeOf` |

**Watch out**
- `boxOf` gives none without a collider. Two that look like it are different and stay: `SessionSpatial::boxOf` gives an item a tile, `BattleAISystem`'s private one gives a point.
- `engine/physics` includes only `engine/ecs`, `engine/math` and `engine/utility`, and nothing else in the engine includes it.
- The comments of `Volume.h` name `CollisionQuery` and the RPG's height plan: they have to fit the engine.
- `check_engine_boundary`: `physics` goes into the `foreach(dir ...)` list and into the comment at the top.

**Tests**
- `VolumeTests.cpp` moves to `engine/tests` and leaves the game's list. The two cases of `volumeOf` in `CollisionQueryTests` move to a new `BoxesTests.cpp` there. New: `boxOf`, with both components, without a collider, without a position.
- For the owner, also `engine_tests` and Flappy's tests.

**Done when** both builds have no new warnings, a search for `CollisionQuery::volumeOf`, `CollisionQuery::spanOf`, `TriggerContacts::boxOf` and `world/Volume.h` finds nothing in the code, and the docs of PH03 in PLAN.md are written.
Commit `[Physics PH03] engine/physics: volumes and boxes`, then `[Docs] PH03 done, tests pending`, and write the handover for the next step here.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| PH01 | One place for how high somebody is | done | `2ec98c5c` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| PH02 | The rules of who stops whom get names | done, tests pending | `45ddf570` | 2026-12-22 | No behaviour change. 4 new test cases |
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
| 2026-12-22 | PH02 | The owner ran the tests of PH01: they pass. `BodyRules`; `supportUnder` in place of `floorUnder`; the draw depth is now `SessionNavigation`'s. Two cases of `CollisionQueryTests` ask for the entity and its top, as planned. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | PH01 | `ElevationQuery::zOf` and `CollisionQuery::bodyOf` in place of 15 of the 18 lookups; the other three stay, as planned. No existing test changed. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | Planning | The analysis, then the plan, cut so that Mover can follow (owner). D234–D238. No code changed, nothing built, no tests run |
