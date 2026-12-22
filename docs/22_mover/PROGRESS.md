# Mover progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: MV04, knockback

Handover, 2026-12-22. MV01 and MV02 are done. MV03 is built, and **its tests are pending**: ask the owner for the result first.

**For the owner to run, for MV03**: `build-debug\engine\tests\engine_tests.exe` and `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe`, then 1, 2 and 5 of the smoke test in [PLAN.md](PLAN.md).

**Before the code**
1. Read MV04, *Invariants* and *Risks* in [PLAN.md](PLAN.md), [README §5 C](README.md#c-knockback) and [§6](README.md#6-how-a-step-is-resolved), and D240, D105 and D106. How it is done in D240 is still `Proposed`: the step follows it unless the owner says otherwise.
2. `git status` is clean, on `mover`. Build Debug and Release as the baseline: `cmake --build build-debug -j 6` and `cmake --build build-release -j 6`, both at once. Set MV04 to `in progress` below.

**The places** (checked against the source)

| Place | Change |
|---|---|
| `MoveMetadata.h` and `.cpp` | `float knockback = 0.f`, tiles. `read`: `in.optional("knockback", 0.f)`. `validate`: ≥ 0 |
| `Hurt` in `ActionComponent.h` | `engine::Vec2f push{0.f, 0.f}` after `left`: the tests' `Hurt{0.2f}` goes on compiling |
| `ActorAction` | `hurt(action, seconds, push = {})`; `pushOf(const ActionComponent *)`: 0 for anybody who isn't hurt, or has no component |
| `BattleDirector::hurt(EntityID)`, called at the end of the function that applies a hit | Gets the `MoveHit`. The push is worked out before `ActorAction::hurt` and before the position is put back: `MoveMotionSystem::centreOf` of both, `directionTo(attacker, target, {0, 0})`, × `knockback · config_.tileSize / config_.battle.hurtTime` |
| `MovementSystem::update` | The displacement is `(constraints.moveLocked ? pushOf(…) : walk) * dt`. Velocity and gait go by `walk`, as now, which is 0 while hurt |
| `SessionContent::checkKnockback(assets, hurtTime, tileSize, assetRoot)`, called in `load` after `checkMoveEffects` | One error per move faster than 480 px/s, as `checkMoveEffects` writes them. `manifest.battle.hurtTime` is at hand there; the tile size isn't: it is `GameConfig::tileSize` (128), in no manifest, so `load` needs it handed in, or the default of `GameConfig{}` |

**Watch out**
- **Two who hit each other in one step.** `resolveHits` applies the hits one after another, and the first may put its target, the other's attacker, back at its dash's origin. The second push then goes from there. By D106 the order decides nothing. The direction is the same if both are on one line, but not always: decide whether to take all places before the first hit is applied, and write a test.
- The `Hurt` begins in `BattleResolve`, after the movement of the step, and runs down in `BattleCommands`, after the movement of the next ones. So 0.2 s gives 12 or 13 steps of push: 64 px, or one step (5.3 px) more. The existing case "Hurt runs down with the cooldowns …" allows the same.
- A push isn't written into `VelocityComponent` (invariant 6), so the animation and the facing don't see it.
- Only what `MovementSystem` moves can be pushed: it needs an `ActorIntentComponent` and a `FreeMovementComponent`. Every fighter has both.
- `Slide` doesn't sweep: the limit at load is the only guard against a step that is too long.
- The working copies end their lines in CRLF, and Git Bash's `sed -i` turns them into LF.
- A test's name mustn't have a `;`: the build refuses it.

**Tests**: the list in [PLAN.md](PLAN.md). `ActorActionTests` (the push, `pushOf`, a second hit replaces it, `interrupt` ends it), `MovementSystemTests` beside "a hurt mover stands" (`JumpWorld` has walls, water, props and jumps), `BattleBoundsTests` (a battle's edge), `BattleDirectorTests` beside "a hit that leaves HP hurts its target …" (direction and speed, cut-short dash, faint, "No effect", the end of the battle), `SessionContentTests` (the limit), the tests of `MoveMetadata` (the key), `SessionScheduleTests` (its own turn, indexed there).

**For the owner to run**: `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe`, then the whole smoke test in [PLAN.md](PLAN.md). Tackle gets 0.25 to try; the values are the owner's.

**Docs**: FORMAT.md (Move, `hurtTime`), `game-battle.md`, `game-ecs.md`, `game-domain.md`, ARCHITECTURE.md §5.3 and §9, D240 (`Accepted` once the owner has seen it), the skill (no plan runs).

**Done when** both builds have no new warnings. Commit `[Mover MV04] Knockback`, then `[Docs] MV04 done, tests pending`. It is the last step: the plan ends with it, once the owner's tests pass.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| MV01 | Tests first | done | `f9fa26d0` | 2026-12-22 | No source changes, no behaviour change. 5 new test cases. The tests pass (owner) |
| MV02 | One question | done | `ac765a61` | 2026-12-22 | No behaviour change. 4 new test cases. The tests pass (owner) |
| MV03 | Slide ⚑ | done, tests pending | `84be132d` | 2026-12-22 | No behaviour change. 7 new test cases, in `engine_tests` |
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
| 2026-12-22 | MV03 | The owner ran the tests of MV02: they pass. `Slide::move` in `engine/physics`, `MovementSystem` uses it. The comparison, old `update` beside the new one outside the repo: 2060 random scenes, 12,360,000 mover steps, about 5 million of them blocked, place, velocity, height and gait the same to the bit. With the axes swapped 302 of 120,000 steps differ, so it notices. No existing test changed. Debug and Release build without warnings; tests and game not run (owner). The handover for MV04 checked against the source |
| 2026-12-22 | MV02 | The owner ran the tests of MV01: they pass. `StepRules::isFree`, both forms; `MovementSystem`, `MoveMotionSystem` and `FreeSpot` use it, and it is the only code in `ecs` that asks `isStepBlocked`. The dash hands over its box as it computed it, so nothing is rounded anew. No existing test changed. Debug and Release build without warnings; tests and game not run (owner). The handover for MV03 checked against the source |
| 2026-12-22 | MV01 | The five cases are in, as planned: three in `MovementSystem`, one in `MoveMotion`, one in `SessionSchedule`. Debug and Release build without warnings; tests and game not run (owner). The handover for MV02 checked against the source |
| 2026-12-22 | Planning | The owner accepted the smaller design, with knockback. The plan, D239 and D240. The five cases of MV01 tried outside the repo: they pass against today's code. No code changed; the suites and the game not run |
| 2026-12-22 | Planning | The proposal ([README.md](README.md)): the sketch compared with today's `MovementSystem` outside the repo, no difference in 360,000 steps. No code changed |
