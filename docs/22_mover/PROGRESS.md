# Mover progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: MV03, Slide ⚑

Handover, 2026-12-22. MV01 is done. MV02 is built, and **its tests are pending**: ask the owner for the result first.

**For the owner to run, for MV02**: `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe`, then 1, 2 and 5 of the smoke test in [PLAN.md](PLAN.md).

**Before the code**
1. Read MV03 and *Invariants* in [PLAN.md](PLAN.md), [README §4](README.md#engine-enginephysicsslideh), [§5 A](README.md#a-walking) and [§8](README.md#8-tests-and-acceptance), and D239. The step is ⚑: it adds `engine::Slide` to the engine's public API, as written there and accepted.
2. `git status` is clean, on `mover`. Build Debug and Release as the baseline: `cmake --build build-debug -j 6` and `cmake --build build-release -j 6`, both at once. Set MV03 to `in progress` below.
3. Copy `MovementSystem.h` and `.cpp` as they are now out of the repo, for the comparison. (`git show` gives them later too.)

**The new code**: `engine/include/engine/physics/Slide.h`, header only, so it goes into no CMake list. It includes `<concepts>` and `engine/math/Vec2.h`, no more.

**`MovementSystem::update`**: from `velocity->vx = move.x * speed` to the end of the y block becomes README §5 A without the push:
- `walk` is `move * speed`; `Slide::move` goes by `walk * dt`; the velocity is `walk`, 0 on a blocked axis; `moved` is "a velocity is left".
- The lambda `isFree(from, to)` builds both volumes with `Boxes::volumeOf` at `z` and asks `StepRules::isFree`.
- What comes before (`changeMode`, the take-off) and after (the vertical step, the gait) stays.

**Watch out**
- Today an axis is asked if its velocity isn't 0; `Slide` asks if its way, velocity × `dt`, isn't 0. The same for any `dt` above 0 (but for a way too small for a float), and `dt` is the session's fixed step. No test steps by 0.
- `from` and `to` in the lambda must not be swapped: one who came down on a Pokemon would be stuck. The case "a jumper clears a creature with a height, …" has it.
- The engine may not name the game, not even in a comment: `check_engine_boundary` fails the build.
- The working copies end their lines in CRLF, and Git Bash's `sed -i` turns them into LF.
- A test's name mustn't have a `;`: the build refuses it.

**The comparison**, in a program outside the repo, linked to the libraries of `build-release`: the old `update` under another namespace beside the new one, each in its own copy of the same random scene (walls, water, props with and without a top, jumps, flyers, fighters), with the same intents. After each step compare place, velocity, height and gait exactly. Count the blocked steps, so that it is known to have tested something. Swap the axes once in a copy of `Slide` to see that it notices. Planning did 60 scenes with 10 movers, 360,000 mover steps.

**Tests**: `SlideTests.cpp`, suite `Slide`, into `engine/tests/CMakeLists.txt` beside `SweepTests.cpp`: a free diagonal; x blocked, y goes on, and the reverse; both blocked; y is tried from where x ended; a corner where only the order decides; an axis without a way isn't asked; `from` and `to` are the right ones. `MovementSystemTests` passes unchanged.

**For the owner to run**: `build-debug\engine\tests\engine_tests.exe` and `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe`, then 1, 2 and 5 of the smoke test.

**Docs**
- `engine-physics.md`: the overview, the type, the class diagram, the sequence diagram in §5 (one axis: `Slide` calls back into `MovementSystem`'s function), the sources and tests. Its rule 2 ("moves nothing by itself") stays true: `Slide` gives back a place.
- `game-ecs.md` (the row of `MovementSystem`, the class diagram), ARCHITECTURE.md §3.3, `docs/01_architecture/README.md` (its row of `engine-physics`), `project-overview.md` (the row near its end).
- The skill: rule 1 of its §4 lists what `engine/physics` has.

**Done when** both builds have no new warnings and the comparison finds no difference. Commit `[Mover MV03] Slide`, then `[Docs] MV03 done, tests pending`, and write the handover for MV04 here in place of this one.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| MV01 | Tests first | done | `f9fa26d0` | 2026-12-22 | No source changes, no behaviour change. 5 new test cases. The tests pass (owner) |
| MV02 | One question | done, tests pending | `ac765a61` | 2026-12-22 | No behaviour change. 4 new test cases |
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
| MV01 | `game-ecs.md` gives `MovementSystem::update` without its `hover` parameter | Fixed in MV02, in the class diagram too |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-22 | MV02 | The owner ran the tests of MV01: they pass. `StepRules::isFree`, both forms; `MovementSystem`, `MoveMotionSystem` and `FreeSpot` use it, and it is the only code in `ecs` that asks `isStepBlocked`. The dash hands over its box as it computed it, so nothing is rounded anew. No existing test changed. Debug and Release build without warnings; tests and game not run (owner). The handover for MV03 checked against the source |
| 2026-12-22 | MV01 | The five cases are in, as planned: three in `MovementSystem`, one in `MoveMotion`, one in `SessionSchedule`. Debug and Release build without warnings; tests and game not run (owner). The handover for MV02 checked against the source |
| 2026-12-22 | Planning | The owner accepted the smaller design, with knockback. The plan, D239 and D240. The five cases of MV01 tried outside the repo: they pass against today's code. No code changed; the suites and the game not run |
| 2026-12-22 | Planning | The proposal ([README.md](README.md)): the sketch compared with today's `MovementSystem` outside the repo, no difference in 360,000 steps. No code changed |
