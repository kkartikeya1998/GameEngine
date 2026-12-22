# Mover progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: none, once the owner's tests pass

Handover, 2026-12-22. MV01 to MV03 are done. MV04, the last step, is built, and **its tests are pending**: ask the owner for the result first.

**For the owner to run**: `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe`, then the whole smoke test in [PLAN.md](PLAN.md), with Tackle at 0.25 tiles.

**For the owner to decide**
1. How far Tackle pushes, and which other moves push (`knockback` in `assets/moves/<id>.move.json`, at most 0.75 with a `hurtTime` of 0.2). `ShippedContentTests` pins Tackle's 0.25: change it there too.
2. Whether an even push is right, or one that starts fast and slows down ([README §10](README.md#10-trade-offs-and-decisions), 6).
3. D240: how it is done is still `Proposed`.

**Then**
- MV04 to `done`, D240 to `Accepted`, the status of [PLAN.md](PLAN.md), the line in ARCHITECTURE.md and the skill to finished.
- `assets/moves/` isn't in git (`.gitignore`): Tackle's `knockback` is only in the owner's folder. FORMAT.md shows it.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| MV01 | Tests first | done | `f9fa26d0` | 2026-12-22 | No source changes, no behaviour change. 5 new test cases. The tests pass (owner) |
| MV02 | One question | done | `ac765a61` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| MV03 | Slide ⚑ | done | `84be132d` | 2026-12-22 | No behaviour change. 7 new test cases, in `engine_tests`. The tests pass (owner) |
| MV04 | Knockback | done, tests pending | `4a63f938` | 2026-12-22 | Behaviour change only for moves with a `knockback`: Tackle, 0.25. 15 new test cases |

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
| MV04 | Two hits on one target in one step: the later one's push stays, so their order decides there, against the spirit of D106. Only with several attackers, or something still in the air | None so far. Adding them up would need a limit of its own, as the sum can be faster than 480 px/s |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-22 | MV04 | The owner ran the tests of MV03: they pass, and wants the pushes of a step worked out before its first hit is applied (D240). `knockback` in a move, `Hurt::push`, `BattleDirector::pushOf`, `MovementSystem` goes by it, `SessionContent::checkKnockback` (the tile size is the asset database's, so `load` needed nothing new). The end of a battle was checked: `begin(Ending)` interrupts everybody, so no push goes on through it. No existing test changed but for Tackle's new key. Debug and Release build without warnings; tests and game not run (owner) |
| 2026-12-22 | MV03 | The owner ran the tests of MV02: they pass. `Slide::move` in `engine/physics`, `MovementSystem` uses it. The comparison, old `update` beside the new one outside the repo: 2060 random scenes, 12,360,000 mover steps, about 5 million of them blocked, place, velocity, height and gait the same to the bit. With the axes swapped 302 of 120,000 steps differ, so it notices. No existing test changed. Debug and Release build without warnings; tests and game not run (owner). The handover for MV04 checked against the source |
| 2026-12-22 | MV02 | The owner ran the tests of MV01: they pass. `StepRules::isFree`, both forms; `MovementSystem`, `MoveMotionSystem` and `FreeSpot` use it, and it is the only code in `ecs` that asks `isStepBlocked`. The dash hands over its box as it computed it, so nothing is rounded anew. No existing test changed. Debug and Release build without warnings; tests and game not run (owner). The handover for MV03 checked against the source |
| 2026-12-22 | MV01 | The five cases are in, as planned: three in `MovementSystem`, one in `MoveMotion`, one in `SessionSchedule`. Debug and Release build without warnings; tests and game not run (owner). The handover for MV02 checked against the source |
| 2026-12-22 | Planning | The owner accepted the smaller design, with knockback. The plan, D239 and D240. The five cases of MV01 tried outside the repo: they pass against today's code. No code changed; the suites and the game not run |
| 2026-12-22 | Planning | The proposal ([README.md](README.md)): the sketch compared with today's `MovementSystem` outside the repo, no difference in 360,000 steps. No code changed |
