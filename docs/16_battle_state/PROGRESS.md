# Battle state progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D179, D181, D184 and D185 accepted 2026-12-19; how they are done and D180, D182, D183 are proposed).
Before this: the [move effects](../15_move_effects/README.md) (steps 1 to 7b), finished.

## Next step

**BS02**: systems by group ([PLAN](PLAN.md#bs02-systems-by-group-m)). First ask whether the owner's run of the BS01 tests (`engine_tests.exe -ts=StateMachine`) passed.

Q1–Q3 are answered (D181, D184, D185). Q4–Q6 ([PLAN](PLAN.md#the-owners-decisions-and-questions)) are about drops: ask them before BS07.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → BSNNa/BSNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| BS01 | Take a certain state off the stack ⚑ | done, tests pending | 64e3bd4 | 2026-12-19 | `StateMachine::remove`; nothing calls it yet. Both builds without warnings |
| BS02 | Systems by group | todo | | | |
| BS03 | Who isn't in the battle keeps clear of it | todo | | | Behaviour change |
| BS04 | The controls can come from another state ⚑ | todo | | | |
| BS05 | `BattleState` ⚑ | todo | | | |
| BS06 | The battle's HUD moves into it | todo | | | |
| BS07 | Drops ⚑ | todo | | | Behaviour change; a new feature. Q4–Q6 first |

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
| 2026-12-19 | BS01 | `StateMachine::remove(const State *)` and seven tests. Debug and Release build without warnings; the tests weren't run (the owner does) |
| 2026-12-19 | Planning | The owner's answers to Q1–Q3: the others leave the circle and stay out (D181), only drops can be picked up in a battle (D185), each state has only its systems (D184). New steps BS02 (groups) and BS07 (drops, which the game doesn't have yet); the others moved up by one. No code changed |
| 2026-12-19 | Planning | The owner wants a battle state, above a gameplay state that goes on updating: the others don't freeze, and don't interfere (D179, D181). It replaces D146. The plan and its decisions are written from the source; no code changed, nothing built |
