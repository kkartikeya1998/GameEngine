# Trainer battle progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D141–D146 accepted 2026-12-18,
D147–D155 proposed).
Before this: the [group battle plan](../13_group_battle/PROGRESS.md) (G01–G09), finished.

## Next step

**The owner runs T01's tests and smoke test 1** ([PLAN](PLAN.md), *Smoke test*): the flock and a wild fight as before. Then **T02: Being
away** ⚑. The defaults of Q1–Q5 ([PLAN](PLAN.md), *Questions for the owner*) stand until the owner says otherwise.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → TNNa/TNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| T01 | Phases, and a port for the stage ⚑ | done, tests pending | see `git log` | 2026-12-18 | `BattlePhase`, `BattleVenue`, `IBattleStage`, `BattleSetup::venue` (was `area`) and `canFlee`; `BattleStage` does nothing until T06. No behaviour change |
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
| T01 | `IBattleStage` has no call for a beaten opponent, but T06a wants a beaten one away at once. Between a faint and the next `bringIn` (1 s), or `leave`, it would stand there. Either a call on the port (`takeOut`) or the stage listens to `OpponentDefeated`, which comes at the frame's end | T06a |
| T01 | `opponents()` is there from `start`, so the opponents' list shows in the first fade, before the field does (`area()` comes with `enter`) | T06b |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-18 | T01 | The owner fast-forwarded `main` to `group_battle` (`afa8c93`); branch `trainer_battle` from there. The phases and the port in the director. Beyond the plan's list: `PlayerIntent` gives an empty intent in Intro and Outro, and `ItemPickupTests` builds a director by hand too. The plan now says what T01 settled (*Phases*). Debug and Release build without warnings; tests not run (the owner's). 13 new BattleDirector cases, one new SessionSchedule case; the G09 case moved to `venue` and steps through the Intro and Outro, its expectations unchanged |
| 2026-12-18 | Planning | The plan, from the owner's D141–D146 and the code as of `e04dc50`. No code written |
