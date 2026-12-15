# Battle system progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Target: [ARCHITECTURE.md](ARCHITECTURE.md) ·
Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D50 onwards), shared with the refactor and the asset plan.
Before this: the [asset format plan](../assets/PROGRESS.md) (A01–A12) and the [refactor](../refactor/PROGRESS.md)
(S01–S30), both finished.

## Next step

**B01: Mouse buttons and window → world.** D55 is `Proposed`; it may go ahead.
B02, B04, B06 and B10 wait on the `Open` questions in D56 (Q1–Q5): ask the owner before the step that names one.
**The owner runs the tests**: see *How to use this plan* in the plan.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → BNNa/BNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| B01 | Mouse buttons and window → world ⚑ | todo | | | D55 |
| B02 | Types and species; `creature` names a species ⚑ | todo | | | D55, D56 Q3 |
| B03 | Moves and the motion registry | todo | | | D52 |
| B04 | Several interactions in reach: the pick menu ⚑ | todo | | | D53, D56 Q4 |
| B05 | The `proximity` trigger | todo | | | D53, D48 |
| B06 | `BattleDirector` and the real `battle` step ⚑ | todo | | | D50, D51, D54, D56 Q1–Q2. Split point in the plan |
| B07 | Health bars | todo | | | D50 |
| B08 | Damage | todo | | | D51 |
| B09 | Tackle: the dash | todo | | | D52 |
| B10 | The player attacks with the mouse | todo | | | D55, D56 Q5 |
| B11 | The opponent fights back | todo | | | D54 |
| B12 | Content, and the docs refresh | todo | | | |

## Discovered issues (not yet assigned to a step)

| Found in | Issue | Proposed step |
|---|---|---|
| planning | `HealthComponent` is written by `ItemEffectHandlers` (heal) and will be by `BattleDirector` (damage): two writers. Acceptable while heals happen only through items; a `HealthService` would make it one if a third writer appears | when a third writer appears |
| planning | `ChoiceState` was built for 2–4 script options. The pick menu caps at 3 candidates + Cancel to fit it (D53); more needs a scrolling list | when needed |
| planning (A10) | The player can walk away while a script runs without an overlay. In a battle that is wanted (real-time, and fleeing is an outcome), but a `wait` step still has the old problem | owner |

## Session log

Newest first. One entry per session.

```
### YYYY-MM-DD — BNN <title> — <done | done, tests pending | partial | split>
- Changed: <files/areas, 1–3 bullets>
- Behaviour change: <none | describe>
- Tests: <command, new test names>
- Not verified: <what and why>
- Next: <step>
```

### 2026-12-15 — Plan — done
- Changed: new `docs/battle/` (README, ARCHITECTURE, PLAN, PROGRESS); D50–D56 in DECISIONS.md; pointers from
  ARCHITECTURE.md, the asset progress and the `rpg-engine-dev` skill. No code.
- Behaviour change: none.
- Next: B01, after the owner answers D56 for the steps that need it.
