# Trainer battle progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D141–D146 accepted 2026-12-18,
D147–D155 proposed).
Before this: the [group battle plan](../13_group_battle/PROGRESS.md) (G01–G09), finished.

## Next step

**T01: Phases, and a port for the stage** ⚑, on the new branch `trainer_battle` from `group_battle` (D155). The owner asked
for it on 2026-12-18 without changing the defaults of Q1–Q5 ([PLAN](PLAN.md), *Questions for the owner*), so they stand
until they say otherwise.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → TNNa/TNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| T01 | Phases, and a port for the stage ⚑ | todo | | | |
| T02 | Being away ⚑ | todo | | | |
| T03 | The edge | todo | | | |
| T04 | Areas in a scene ⚑ | todo | | | |
| T05 | A trainer in content ⚑ | todo | | | |
| T06a | The stage: enter, send out, leave ⚑ | todo | | | |
| T06b | The stage: what is seen ⚑ | todo | | | |
| T07 | Beaten, and fighting again ⚑ | todo | | | |
| T08 | The first trainer ⚑ | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command,
  `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="<suites>"`.
- One commit per step, `[Trainer TNN] <summary>`, without attribution. Never push.
- The rules of PLAN.md, *A separate battlefield, later*, hold for every step.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-18 | Planning | The plan, from the owner's D141–D146 and the code as of `e04dc50`. No code written |
