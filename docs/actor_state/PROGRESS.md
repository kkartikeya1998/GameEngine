# Actor state progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D89–D100, accepted 2026-12-17).
Before this: the [height plan](../height/PROGRESS.md) (H01–H09), finished.

## Next step

M01's tests are the owner's (see its row); then M02 (`ActionComponent` replaces `DashComponent`, ⚑).

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → MNNa/MNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| M01 | `ActorRules` over today's data | done, tests pending | (this commit) | 2026-12-17 | `ecs/actor/ActorRules` (`ActionRefusal`, `ActorConstraints {motionDriven, actionStart}`, `constraintsOf`); asked by MovementSystem, BattleAISystem, `BattleDirector::useMove` (order Busy, cooldown, Airborne kept); no behaviour change |
| M02 | `ActionComponent` replaces `DashComponent` ⚑ | todo | | | |
| M03a | The intent for move, sprint and jump ⚑ | todo | | | |
| M03b | The intent for attack and interact | todo | | | |
| M04 | The kept attack press ⚑ | todo | | | |
| M05 | Hurt and interruption | later | | | with hit reactions |
| M06 | Locomotion and surfing | later | | | with surfing |
| M07 | Flying | later | | | with flying |

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|

## Session log

Newest first. One entry per session.

| Date | Step | Summary |
|---|---|---|
| 2026-12-17 | M01 | `ActorRules::constraintsOf` over `has<DashComponent>` and `ElevationComponent::grounded()`, Busy over Airborne. MovementSystem returns on `motionDriven`; BattleAISystem skips a motion-driven combatant; `useMove` maps `Busy`/`Airborne` to its errors in today's order. No `jumpAllowed` flag yet (D93: a jump can't be reached while motion-driven). `ActorRulesTests` (6 cases). Debug and Release build clean, layer and boundary checks pass; tests not run (the owner's) |
| 2026-12-17 | — | Plan drafted from the owner's architecture review and accepted as recommended (D89–D100); branch `actor_state` from `height` (`b360fde`) |
