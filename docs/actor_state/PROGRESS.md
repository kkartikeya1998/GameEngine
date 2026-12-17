# Actor state progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D89–D100, accepted 2026-12-17).
Before this: the [height plan](../height/PROGRESS.md) (H01–H09), finished.

## Next step

M03b's tests and smoke test are the owner's (see its row); then M04 (the kept attack press ⚑: confirm `battle.attackBuffer`, 0.25 s proposed in D99).

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → MNNa/MNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| M01 | `ActorRules` over today's data | done | 1c4d3eb | 2026-12-17 | `ecs/actor/ActorRules` (`ActionRefusal`, `ActorConstraints {motionDriven, actionStart}`, `constraintsOf`); asked by MovementSystem, BattleAISystem, `BattleDirector::useMove` (order Busy, cooldown, Airborne kept); no behaviour change |
| M02 | `ActionComponent` replaces `DashComponent` ⚑ | done | c263d55 | 2026-12-17 | `DashState.h` (renamed, no `move`/`clip`); `ecs/actor/ActionComponent.h` (`Ready \| UsingMove {move, clip, MotionState}`), `ActorAction` (`start` from Ready, `finish`, `usingMove`, `motion<T>`, `homeOf`); `ActorRules::locksOf(DashState)` via `std::visit`; `MoveRunner::prepare` (was `begin`) returns `optional<MotionState>` from a `const Registry &`; `useMove` order NotInBattle → CannotAct → Busy → OnCooldown → Airborne → NoSuchMove → NoMotion; `MoveMotionSystem` over `each<ActionComponent>`; `creature` and `PlayerCarryOver` add a Ready action |
| M03a | The intent for move, sprint and jump ⚑ | done | 1f4bc65 | 2026-12-17 | `ecs/actor/ActorIntentComponent` (`move`, `sprint`, `jump`, `clearPresses`), added by `addMotion`; `wander` adds `FreeMovementComponent{speed, 1}`, `wanderSpeed` and `BattleAIComponent::speed` gone, `movement` + `wander` a load error; `MovementSystem::update` without `input`, one path for every mover; `PlayerIntent` stage; `ConsumeInputPresses` clears every intent's presses; CreatureAI and BattleAI write intents only. Behaviour change D98 |
| M03b | The intent for attack and interact | done, tests pending | (this commit) | 2026-12-17 | `ActorIntentComponent` gains `attack` (`optional<AttackRequest{slot, aim}>`) and `interact`, cleared by `clearPresses`; it is also the frame bridge (`GameplayIntent::control`, `GameSession::intent_`, the `tick` parameter, `SessionContext::intent`); `PlayerIntent` copies the whole intent; `CombatIntent`, `CombatantComponent::intent` and the copy in `battleCommands` gone; `BattleDirector::useIntent` reads and clears the intent's attack; `InteractionSystem::update` without `control`, reads the player's `interact`; `PlayerControlComponent` an empty marker. No behaviour change |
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
| 2026-12-17 | M03b | The bridge's shape confirmed with the owner first: the session's input is an `ActorIntentComponent` too. `AttackCommand` sets `attack = AttackRequest{slot, {}}`; `GameplayState` fills `attack->aim` from the mouse only when a press is present; `tick` merges as before (move and sprint replaced, jump and interact OR'd, a later attack replaces the earlier); `applyMapChange` and `ConsumeInputPresses` call `clearPresses`. `BattleAISystem` writes `intent->attack = AttackRequest{0, aim}`; `BattleDirector::useIntent` tries it once (a refusal dropped; a combatant without an intent is not used). `InteractionSystem::update(registry, index, player, events)`: a player without an intent doesn't interact (the shipped player has `movement`, so it has one; FORMAT's `playerControl` row says so). Docs: ARCHITECTURE §4 (tick), §5.3 (PlayerIntent, BattleCommands, InteractionDetect, BattleDirector rows), a §9 row for M03a + M03b; game-battle, game-domain, game-ecs, game-session, game-state-ui; FORMAT. Added to the skill's "movers move by their intent" pitfall (local, git-ignored). Tests: new InteractionSystem (no intent: no interaction), BattleDirector (a combatant without an intent is not used), SessionSchedule (PlayerIntent copies interact and attack, ConsumeInputPresses clears them on every intent); BattleDirector, BattleAISystem, InteractionSystem, GameplayBindings, GameComponents, SessionSchedule, GameSession migrated. Debug and Release build clean, layer and boundary checks pass; tests not run (the owner's) |
| 2026-12-17 | M03a | Tests and smoke test passed (owner). Marked done |
| 2026-12-17 | M03a | Owner's run: 1 of 206 cases failed, the new SessionSchedule "PlayerIntent copies..." case: it held a reference to the player's `ActorIntentComponent` across an `add` to the same pool (another entity's intent), so it read freed memory after the pool grew (the pitfall in `registry.get<T>()` pointers). Fixed in the test (looked up after the frame); the system code was right. SessionSchedule suite re-run: 11/11 pass |
| 2026-12-17 | M03a | `ActorIntentComponent` for every mover (D94, D95). `MovementSystem` moves the player and the AI by intent × `FreeMovementComponent` speed, zeroes a blocked axis and writes the gait for everyone (D98), and takes off from the intent's `jump` for any mover. `PlayerIntent` (new stage after `SpatialIndex`, D96) copies the session's move, sprint and jump; `ConsumeInputPresses` calls `clearPresses` on every intent. `CreatureAISystem` writes `move` (unit direction or zero) and, for a hop, `jump` only when the take-off can happen at once; `takeOffHop` and its velocity and gait writes went. `BattleAISystem` walks and stands by `move`. `wander` gives the speed (D97), so `BattleDirector::start` no longer copies it; `movement` with `wander` is a load error. Removed the skill's "input non-null is the player" pitfall (the skill file is git-ignored, so that edit is local). Tests: MovementSystem rewritten around intents (one path; scaled move and sprint; no intent or speed does nothing; blocked on both axes or one; any mover's jump press), CreatureAISystem (intents, hop airborne after AIMovement, wander path through MovementSystem), BattleAISystem (move intents), SessionSchedule (the new stage; the copied press takes off and is cleared), GameComponents (intent, wander speed, the conflict error), BattleDirector, GameSession, ShippedContent, MoveMotion migrated. Debug and Release build clean, layer and boundary checks pass; tests not run (the owner's) |
| 2026-12-17 | M02 | Tests and smoke test passed (owner). Marked done |
| 2026-12-17 | M02 | `DashComponent` → `DashState` nested in `ActionComponent`'s `UsingMove` (D91); `ActorAction` the only writer of the action (D92); `MoveRunner::prepare` builds the motion and adds nothing, `useMove` commits it (`CannotAct` without an action, checked right after `NotInBattle`) and drops its combatant re-lookup; `MoveMotionSystem` walks `each<ActionComponent>` and finishes the action at the origin (also a dasher without a position or no longer a combatant); animation plays `UsingMove::clip`, the camera holds `homeOf`; `creature` spawn and `PlayerCarryOver` add a Ready `ActionComponent` (D94). One ordering detail: of two dashes in one step, they advance in `ActionComponent` pool order (spawn order) where they advanced in dash-start order (the old pool's add order), which only matters when both connect in the same step. Tests: `ActorActionTests` (7), `ActorRulesTests` migrated (+ `locksOf`), new `CannotAct` and a carried player arriving Ready, `creature` adds a Ready action; MoveMotion, BattleDirector, BattleAISystem, MovementAnimationSystem, GameSession, SessionSchedule migrated. Debug and Release build clean, layer and boundary checks pass; tests not run (the owner's) |
| 2026-12-17 | M01 | Tests passed (owner). Marked done |
| 2026-12-17 | M01 | `ActorRules::constraintsOf` over `has<DashComponent>` and `ElevationComponent::grounded()`, Busy over Airborne. MovementSystem returns on `motionDriven`; BattleAISystem skips a motion-driven combatant; `useMove` maps `Busy`/`Airborne` to its errors in today's order. No `jumpAllowed` flag yet (D93: a jump can't be reached while motion-driven). `ActorRulesTests` (6 cases). Debug and Release build clean, layer and boundary checks pass; tests not run (the owner's) |
| 2026-12-17 | — | Plan drafted from the owner's architecture review and accepted as recommended (D89–D100); branch `actor_state` from `height` (`b360fde`) |
