# Battle state progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D179 accepted 2026-12-19; D181 accepted in part; D180, D182, D183 proposed).
Before this: the [move effects](../15_move_effects/README.md) (steps 1 to 7b), finished.

## Next step

**BS01**: `StateMachine::remove` in the engine ([PLAN](PLAN.md#bs01-take-a-certain-state-off-the-stack--s)). Small, no behaviour change. Then BS02.

The defaults of Q1–Q3 ([PLAN](PLAN.md#the-owners-decisions-and-questions)) stand until the owner says otherwise. Q1 and Q2 matter for BS02.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → BSNNa/BSNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| BS01 | Take a certain state off the stack ⚑ | todo | | | |
| BS02 | Who isn't in the battle doesn't get in its way | todo | | | Behaviour change |
| BS03 | The controls can come from another state ⚑ | todo | | | |
| BS04 | `BattleState` ⚑ | todo | | | |
| BS05 | The battle's HUD moves into it | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command,
  `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="<suites>"` (the engine's: `build-debug\engine\tests\engine_tests.exe`).
- One commit per step, `[BattleState BSNN] <summary>`, then `[Docs] BSNN done`, without attribution. Never push.
- A new game file goes into the CMake source list; `check_layers` allows `state/` to use `session/`.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | Read in the code, not tried: E on a wild Pokemon in the very frame in which an evolution starts begins the battle under the evolution's dialogue. `EvolutionCheck` looks at running scripts, and the request is delivered only after it. The battle then waits until the evolution is over | none yet |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-19 | Planning | The owner wants a battle state, above a gameplay state that goes on updating: the others don't freeze, and don't interfere (D179, D181). It replaces D146. The plan and its decisions are written from the source; no code changed, nothing built |
