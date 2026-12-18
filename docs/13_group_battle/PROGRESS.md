# Group battle progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D127–D138, accepted 2026-12-18).
Before this: the [swarm plan](../12_swarm/PROGRESS.md) (W01–W05), finished.

## Next step

The owner's run of GameplayRenderer (its G07 test is corrected again) and of the engine's tests for G08. Then nothing is
left but the owner's calls under *Discovered issues* and on D140. After that: the [trainer battle plan](../14_trainer_battle/PLAN.md).

The flock battle is the place to judge the numbers; all but the 3 s turn limit are content (see the [README](README.md)).

G01–G05 give a playable flock battle. G06 and G07 add the HUD.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → GNNa/GNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| G01 | A defeat is its own fact ⚑ | done | aa0f641 | 2026-12-18 | `OpponentDefeated`, published by the new `BattleDirector::defeat`; `BattleEnded` is `{player, outcome}`; `ProgressionService` subscribes to the former. No behaviour change |
| G02 | Several opponents in the director ⚑ | done | e55b0f8 | 2026-12-18 | `BattleSetup {player, opponents, atOnce}`, `ReserveComponent`, `opponents()`, `NoOpponent`; `settle()` decides defeats, Won, Lost, Aborted and who joins. The battle step still passes one opponent. No behaviour change |
| G03 | Taking turns ⚑ | done | dbf2850, f42931b | 2026-12-18 | `BattleTurn` in `BattleAIComponent`, which reserves have too; `BattleAISystem::update` takes a `Tuning` (`tuningOf`); `game.json` `battle`: `attackers`, `circle`, `reserveCircle`, `linger`. No behaviour change: no shipped battle has more than one opponent |
| G04 | A swarm that fights together ⚑ | done | 42793f3 | 2026-12-18 | `swarm.battle.atOnce` (`SwarmComponent::fightAtOnce`), `SwarmQuery::partyOf`, `BattleDirector::setupAgainst`, used by the battle step. No behaviour change: no shipped swarm has the key yet |
| G05 | The flock of viridian_forest fights ⚑ | done | 39e814b | 2026-12-18 | `swarm.battle.atOnce` 3, Spearow 2–4, Fearow 6–7, `swarm_ambush` and `swarm_battle`. Content only. **Behaviour change (intended): the flock fights together** |
| G06 | The player's HP in the HUD ⚑ | done | 1a86b74 | 2026-12-18 | `PlayerHudRenderer` draws the HP bar between the name and the exp bar; `HudBar`, shared with G07; `game.json` `playerHud.hpBarSize`. **Behaviour change (intended): the HUD is one bar taller (12 px), also outside battles** |
| G07 | The opponents' list ⚑ | done, tests pending | fa30453 | 2026-12-18 | `OpponentListRenderer`, drawn after the player HUD; `game.json` `opponentList`. **Behaviour change (intended): every battle shows its opponents at the bottom right** |
| G08 | The battle's area ⚑ | done, tests pending | 43cf47f | 2026-12-18 | `BattleArea`, `BattleDirector::area`, `BattleAreaRenderer`; `game.json` `battle.areaMargin` and `battleArea`; `submitRing` in the engine. **Behaviour change (intended): every battle has a circle on the ground** |
| G09 | A fixed area, also a rectangle ⚑ | done | 365e2e3 | 2026-12-18 | `BattleSetup::area`, `BattleArea::Shape`. No behaviour change: no shipped battle gives an area |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command,
  `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="<suites>"`.
- One commit per step, `[Group GNN] <summary>`, without attribution. Never push.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | The bar over a head starts full and drains to the real HP (`HealthBarComponent::shown` is 1), so a survivor with damage looks unhurt for a moment when the next battle starts | Start it at the real HP. A visible change in one-opponent battles too, so the owner's call |
| Planning | Losing is better than fleeing: it restores the player's HP, and the opponents keep their damage either way (D54, D130) | The owner's call, if it feels wrong |
| Planning | `2 · level / 5` is cut to whole steps, so damage jumps at levels 3, 5, 8 and 10 and hardly changes in between | None; keep it in mind when choosing wild levels |
| Planning | The `rpg-engine-dev` skill's table still has the old folder names and names actor_state as the active plan (also in docs/12_swarm, *Discovered issues*). `.claude` isn't in the repository | With G01, if the owner agrees |
| G05 | At the top of its circle a reserve is drawn out of view: 2 tiles above the player plus the 0.75 tile it flies at is more than the 2.25 tiles in view. Only its shadow stays, for about a quarter of the round | The owner's call after playing: a smaller `reserveCircle`, or leave it |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-18 | G07, G09 | Owner's run: 103 of 104 passed, all of BattleArea and BattleDirector, so G09 is done. The one that failed was G07's GameplayRenderer case, the test's fault again: its recorder didn't go back to the world at a new frame, so in the second frame it took a text of the world for one of the HUD. The owner decided what a fixed field's edge does (D142); it belongs to the trainer battles' plan |
| 2026-12-18 | G09 | The owner's answer to D139: follow in the open world, a fixed rectangle for trainer battles later, so the code supports both. The test programs no longer print SFML's "Failed to load image" (fixtures name images that don't exist; the game's log has no such error). Tests: BattleArea, BattleDirector. Debug and Release build; tests and game not run (the owner's) |
| 2026-12-18 | G07, G08 | Owner's run of the game's suites: 196 of 197 passed. The one that failed, also in the G07 run, was G07's GameplayRenderer case, and the test was wrong: it expected the HUD's bars and texts part by part, but at one depth rects come before texts (`SortKey`). Nothing overlaps, so the screen is right. It now checks the texts' order and the number of rects. The engine's suites weren't reported |
| 2026-12-18 | G08 | The battle's area, the owner's wish after G07. Settled in the code (D139, D140): the circle is measured from the player's position, as the flee distance, and stays put during its dash, as the camera; its margin of 0.2 tiles keeps all of it in view (281.6 of 288 px); it is not used by any rule. A bird in reserve is drawn 0.75 tiles above its place, so at the top of its round it looks outside; its shadow is inside. Tests: the new BattleArea, RenderSystem, BattleDirector, GameplayRenderer, ContentManifestLoader, ShippedContent. Debug and Release build; tests and game not run (the owner's) |
| 2026-12-18 | G07 | Owner's run: the game looks good, no errors in the log, tests pass "except the one mentioned before". No record of a failing test was found, so G07 stays pending until it is named |
| 2026-12-18 | G07 | The opponents' list. Settled in the code: the outline's width and the colours are `playerHud`'s, so the HUD has one look; the bar is 180 px wide, as "Charmander" with its level is wider than 160 at text size 18; an opponent destroyed since the last step is left out. `readPlayerHud`'s checks became helpers both sections use. Tests: OpponentList (one and five entries, the order, dimmed, no battle, no font, one gone), GameplayRenderer (after the player HUD), ContentManifestLoader, ShippedContent (every species' name fits). Debug and Release build; tests and game not run (the owner's) |
| 2026-12-18 | G06 | Tests passed (owner). G06 marked done |
| 2026-12-18 | G06 | The player's HP in the HUD. Settled in the code: the HP bar uses the HUD's outline and background and the thresholds and colours of `healthBar`; `gap` is also the space between the bars; a player without HP data has an empty bar, as without exp. Tests: PlayerHud (the layout, the parts' order, the fraction and colour at full, half, low and no HP, the notice still above the name), ContentManifestLoader (`hpBarSize`). Debug and Release build; tests and game not run (the owner's) |
| 2026-12-18 | G05 | Tests passed (owner). G05 marked done |
| 2026-12-18 | G05 | The flock of viridian_forest fights. Content only: the map (imported), two scripts, no C++ but tests. New README. Tests: ShippedContent (the limit, levels and scripts; the two scripts' steps and lines; the circle out of every dash's reach for the largest boxes, the reserves' circle inside the view). Debug and Release build; tests and game not run (the owner's) |
| 2026-12-18 | G04 | Tests passed (owner). G04 marked done |
| 2026-12-18 | G04 | A swarm that fights together. Settled in the code: a member without HP gives no party, so the target stands alone and `start` refuses it as before; members equally near join in the swarm's order; `battle` without `atOnce` is an error. Tests: the new SwarmQuery, GameComponents, SceneParser, BattleDirector (`setupAgainst`), GameSession (a member's script brings the swarm and goes on after that member fainted; without `battle` one opponent). Debug and Release build; tests not run (the owner's) |
| 2026-12-18 | G03 | Tests passed (owner), after the battle_circles fixture got its font (f42931b). G03 marked done |
| 2026-12-18 | G03 | Taking turns. Settled in the code: the circling state is in `BattleAIComponent`, so a reserve has one (its `ReserveComponent` stays empty) and is stopped at the end; blocked is read from the velocity `MovementSystem` zeroed, and turning round rests 0.5 s; a turn given up after 3 s has no linger; a move cut in the very step it began doesn't end the turn; one without a reach takes no turn. The PLAN's GameSession case (60 s, never two in a move at once) is in SessionSchedule, as a session can't start a group before G04. Tests: BattleAISystem (one opponent against a copy of the old code, step for step), BattleDirector, CreatureAISystem, SwarmSystem, ContentManifest, SessionSchedule. Debug and Release build; tests not run (the owner's) |
| 2026-12-18 | G02 | Tests passed (owner). G02 marked done |
| 2026-12-18 | G02 | Several opponents in the director. Settled in the code: `atOnce` 0 counts as 1; an entity named twice is `SameEntity`; a reserve whose HP other code took is defeated where it waits; `Fled` is checked after the reserves joined; a battle `onDone` starts isn't touched by the rest of the old one's step. `afterCombatantsStep` now gathers reserves too: one destroyed in the step would have stayed in the spatial index until the next. Tests: BattleDirector (the PLAN's list, every one-opponent case kept), SessionSchedule (the index when opponents are destroyed and another joins). Debug and Release build; tests not run (the owner's) |
| 2026-12-18 | G01 | Tests passed (owner). G01 marked done |
| 2026-12-18 | G01 | A defeat is its own fact. Tests: BattleDirector (what `OpponentDefeated` carries, once, also for HP lowered by other code; the order of the four facts; a tame opponent; none on Lost, Fled, Aborted), ProgressionService (its cases use the new event; `BattleEnded` gives nothing; exp is kept when the battle is then lost). Debug and Release build; tests not run (the owner's) |
| 2026-12-18 | Plan | Read the battle, swarm, interaction and progression code. Simulated the fight to compare rules and levels (PLAN *The numbers*). The owner decided D127–D135. `main` fast-forwarded to `swarm` (`bfd3598`), branch `group_battle` created; nothing pushed. Wrote the plan and proposed D136–D138, accepted with the plan. No code or content change |
