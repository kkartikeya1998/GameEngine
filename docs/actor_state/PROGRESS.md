# Actor state progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D89–D100, accepted 2026-12-17).
Before this: the [height plan](../height/PROGRESS.md) (H01–H09), finished.

## Next step

M03a (the intent for move, sprint and jump, ⚑).

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → MNNa/MNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| M01 | `ActorRules` over today's data | done | 1c4d3eb | 2026-12-17 | `ecs/actor/ActorRules` (`ActionRefusal`, `ActorConstraints {motionDriven, actionStart}`, `constraintsOf`); asked by MovementSystem, BattleAISystem, `BattleDirector::useMove` (order Busy, cooldown, Airborne kept); no behaviour change |
| M02 | `ActionComponent` replaces `DashComponent` ⚑ | done | c263d55 | 2026-12-17 | `DashState.h` (renamed, no `move`/`clip`); `ecs/actor/ActionComponent.h` (`Ready \| UsingMove {move, clip, MotionState}`), `ActorAction` (`start` from Ready, `finish`, `usingMove`, `motion<T>`, `homeOf`); `ActorRules::locksOf(DashState)` via `std::visit`; `MoveRunner::prepare` (was `begin`) returns `optional<MotionState>` from a `const Registry &`; `useMove` order NotInBattle → CannotAct → Busy → OnCooldown → Airborne → NoSuchMove → NoMotion; `MoveMotionSystem` over `each<ActionComponent>`; `creature` and `PlayerCarryOver` add a Ready action |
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
| 2026-12-17 | M02 | Tests and smoke test passed (owner). Marked done |
| 2026-12-17 | M02 | `DashComponent` → `DashState` nested in `ActionComponent`'s `UsingMove` (D91); `ActorAction` the only writer of the action (D92); `MoveRunner::prepare` builds the motion and adds nothing, `useMove` commits it (`CannotAct` without an action, checked right after `NotInBattle`) and drops its combatant re-lookup; `MoveMotionSystem` walks `each<ActionComponent>` and finishes the action at the origin (also a dasher without a position or no longer a combatant); animation plays `UsingMove::clip`, the camera holds `homeOf`; `creature` spawn and `PlayerCarryOver` add a Ready `ActionComponent` (D94). One ordering detail: of two dashes in one step, they advance in `ActionComponent` pool order (spawn order) where they advanced in dash-start order (the old pool's add order), which only matters when both connect in the same step. Tests: `ActorActionTests` (7), `ActorRulesTests` migrated (+ `locksOf`), new `CannotAct` and a carried player arriving Ready, `creature` adds a Ready action; MoveMotion, BattleDirector, BattleAISystem, MovementAnimationSystem, GameSession, SessionSchedule migrated. Debug and Release build clean, layer and boundary checks pass; tests not run (the owner's) |
| 2026-12-17 | M01 | Tests passed (owner). Marked done |
| 2026-12-17 | M01 | `ActorRules::constraintsOf` over `has<DashComponent>` and `ElevationComponent::grounded()`, Busy over Airborne. MovementSystem returns on `motionDriven`; BattleAISystem skips a motion-driven combatant; `useMove` maps `Busy`/`Airborne` to its errors in today's order. No `jumpAllowed` flag yet (D93: a jump can't be reached while motion-driven). `ActorRulesTests` (6 cases). Debug and Release build clean, layer and boundary checks pass; tests not run (the owner's) |
| 2026-12-17 | — | Plan drafted from the owner's architecture review and accepted as recommended (D89–D100); branch `actor_state` from `height` (`b360fde`) |
