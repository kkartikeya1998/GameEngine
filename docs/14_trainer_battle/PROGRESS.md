# Trainer battle progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D141–D146 and D156–D158
accepted 2026-12-18, D147–D155 and D159 proposed). How to use it: [README.md](README.md).
Before this: the [group battle plan](../13_group_battle/PROGRESS.md) (G01–G09), finished.

## Next step

None: T08 was the last step. The plan is finished once the owner has run T08's tests and played it ([PLAN](PLAN.md), *Smoke test*).
To judge in play: the levels, the exp (*Discovered issues*, T08), the field's size, and whether one against one gets stuck in a corner.
A "trainer" is a Pokemon that leads a team, not a person (D156).
The owner answered Q5–Q8 ([PLAN](PLAN.md), *The owner's decisions*); the defaults of Q1–Q4 stand until the owner says
otherwise. The leader fights first, then its team in order (D157).

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → TNNa/TNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| T01 | Phases, and a port for the stage ⚑ | done | 56ab2ac | 2026-12-18 | `BattlePhase`, `BattleVenue`, `IBattleStage`, `BattleSetup::venue` (was `area`) and `canFlee`; `BattleStage` does nothing until T06. No behaviour change |
| T02 | Being away ⚑ | done | ed0e060 | 2026-12-18 | `AwayComponent`, `Presence::leave / comeBack` (`ecs/presence`), the `npc` component on `characters/fox`. Nothing calls `Presence` yet. No behaviour change |
| T03 | The edge | done | 5a65ecc | 2026-12-18 | `BattleBounds` (session/), asked by `SessionNavigation::isBlocked`; `BattleArea::containsBox` and `overlapsBox`. Nothing sets bounds yet. No behaviour change |
| T04 | Areas in a scene ⚑ | done | 1c9342a | 2026-12-18 | `Scene::areas` (name → `FloatRect`, world px), optional in the file; rectangles in Tiled's object layer `areas`. No shipped map has one. No behaviour change |
| T05 | A team and its leader in content ⚑ | done | 5ce258e | 2026-12-18 | `team` (`TeamDef`, `TeamComponent` with the field in world px), checked against the scene's areas (`SceneParser`) and the forms; its members in `SessionContent::teams`, from the new template `creatures/trained_base`. No shipped map has a team. No behaviour change |
| T06a | The stage: enter, send out, leave ⚑ | done | 04024eb | 2026-12-19 | `BattleStage` does its work; `IBattleStage::takeOut`; `setupAgainst` for a leader; `BattleVenue::inField`; exp by `OpponentDefeated::team`. A battle against a placed team runs from end to end; its fade isn't drawn yet. No shipped map has one: no behaviour change in the game |
| T06b | The stage: what is seen ⚑ | done | f3b9176 | 2026-12-19 | The fade, the camera at rest, the line at the next Pokemon (`OpponentSentOut`), `battle.fade` and `battle.sendOut`; bars, marker and list wait for the field. No shipped map has a team: no behaviour change in the game |
| T07 | Beaten, and fighting again ⚑ | done | b6882de | 2026-12-19 | `InteractionFlags::beaten / markBeaten`, by the target's key; the `if` condition `beaten`, true or false (`IfStep::condition` is a variant). Only a won battle against a leader counts. No shipped script asks: no behaviour change in the game |
| T08 | The first team ⚑ | done, tests pending | | 2026-12-19 | `politoed_1` in viridian_forest leads a Charmander and a Bulbasaur in `meadow_field`, with the script `teams/politoed_battle` (D159). Content only. **Behaviour change: the first team battle** |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command,
  `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="<suites>"`.
- One commit per step, `[Trainer TNN] <summary>`, without attribution. Never push.
- The rules of PLAN.md, *A separate battlefield, later* and *More than one per side, later*, hold for every step.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| T02 | `FreeSpot::settle` (after an evolution) checks at height 0: a player who evolves on a low top, or a flyer over one, is moved off it. `nearest` takes a `z` now, so it is one argument | none yet |
| T04 | `import_tiled.py` ignores a class and custom properties on a spawn, and custom properties on a layer, without a word. On an area both are errors | none yet |
| T04 | `import_tiled.py` has no tests: T04 tried it by hand on temporary maps. They would need Python in the build | none yet |
| T04 | The plan puts the sides along the field's longer side, so a tall field is meant to be possible, but the smallest size is 3 wide and 2 high either way round: 2 x 3 is an error. `BattleVenue::inField` takes a tall field (3 x 4) as it is | none, unless a 2 x 3 field is wanted |
| T05 | The plan had the leader without `wander` and nothing in its place, so without a speed: it couldn't have walked in its battle. `team` requires `movement` now. In the map (T08): `wander` = `null`, `wild` = `null`, `movement.speed` = 60 | T08 |
| T05 | A team's flyer (a Spearow) would walk: a member has no `locomotion`, and the content no key for it | none yet |
| T06a | With several at a time, or someone on the place, the next one stands right beside it (the nearest free pixel). Fine for one at a time; several want a row of places | with the first `team.atOnce` |
| T06a | A beaten team gives its exp again in each battle. After a win T07's `beaten` ends that; after a loss the ones beaten before it count again | Closed in T07: it stays so after a loss (the owner, 2026-12-19) |
| T08 | The Politoed gives 225 exp (`baseExp` 225, level 7), the Charmander 44, the Bulbasaur 54. A new level 5 Squirtle is level 8 after the Politoed alone, 9 after the team, and 10 (the second evolution) after beating the Politoed in two lost battles | The owner's call: levels, `baseExp`, or leave it |
| T08 | By the formulas a level 5 Squirtle needs about 14 Tackles for the Politoed, which needs 4; at level 7 (Wartortle) about 10 against 7, at level 8 6 against 9 | The owner's call, after playing it |
| T08 | The line after a win, "You two are strong!", speaks to two, but the player is one Pokemon (D156). Kept as planned | The owner's call |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-19 | T08 | The first team, content only: no C++ outside the tests. The place differs a little from the plan's example (D159). New: [README](README.md) with *Make a team*; the pages that called trainer battles planned are up to date. Debug and Release build without warnings; tests not run (the owner's). 4 new cases in ShippedContent; one older expectation changed, the entity count of viridian_forest (15) |
| 2026-12-19 | T07 | The owner ran the tests: they pass. T07 done |
| 2026-12-19 | T07 | The session remembers the leaders beaten, and `if` can ask (D154). `"beaten": false` means "not beaten"; exactly one condition per `if`. Beaten is who the battle was against, and only a leader: `BattleSetup::team` says so, so the step looks at no component. `StepContext` got `targetBeaten` and `onTargetBeaten`; the engine, `BattleDirector` and `BattleStage` are unchanged. Debug and Release build without warnings; tests not run (the owner's). 6 new cases: 2 each in StepRegistry, InteractionDirector and TeamBattle; two older StepRegistry cases changed, one for the variant, one with a `beaten` in its broken script |
| 2026-12-19 | T06b | The owner ran the tests and the game: they pass, the open world looks as before, nothing in the log. T06b done |
| 2026-12-19 | T06b | What is seen of a battle in a field. The T01 issue is settled: the list waits for the field, and so do the health bars and the aim marker (D152). Beyond the plan's list: `BattleDirector::atVenue`, the event `OpponentSentOut`, both keys in the shipped `game.json` with the built-in values. Debug and Release build without warnings; tests not run (the owner's). 15 new cases: 4 in SendOutNotice, 3 in BattleFade, 3 in GameplayRenderer, 2 each in BattleDirector and TeamBattle, 1 in SessionSchedule, and the two about `battle` in ContentManifestLoader have the new keys |
| 2026-12-19 | T06a | The owner ran the tests: they pass. T06a done |
| 2026-12-19 | T06a | `BattleStage` does its work, its six T06a issues are settled (D147, D152, D153, D157). Not as planned: a sixth call on the port (`takeOut`); `GameSession::enterScene` calls `forget`, as `MapLoaded` comes too late for an evolved player's form; everyone in the setup leaves their place in `enter`, not only who is placed. Debug and Release build without warnings; tests not run (the owner's). 28 new cases: 16 in BattleStage, 3 in BattleVenue, 6 in TeamBattle (a whole battle in a session), 2 in BattleDirector, 1 in ProgressionService; the call lists in BattleDirector have `takeOut` now, no other older expectation changed |
| 2026-12-18 | T05 | The owner ran the tests: they pass. T05 done |
| 2026-12-18 | T05 | `team` in content, in three checks: the component's own, against the scene, against the forms. A leader needs `movement` (D151). The check of `moves` is shared with `creature`. The engine is unchanged: the leader's box comes from a spawn into a registry of its own. `import_tiled.py --check` and `import_pokemon.py --check`: nothing differs. Debug and Release build without warnings; tests not run (the owner's). 9 new cases: 3 in GameComponents, 2 each in SceneParser and SessionContent, 1 each in SceneSpawner and ShippedContent |
| 2026-12-18 | T04 | The owner ran the tests: they pass. T04 done |
| 2026-12-18 | T04 | Areas, read like the spawns. The 1e-3 tiles of slack are one constant now, for areas and swarms. A class or property on an area is an error (D150). The importer was tried on 22 temporary maps outside the repo, 2 good and 20 with an error; `--check`: 2 scenes match their maps. Debug and Release build without warnings; tests not run (the owner's). 6 new cases: 5 in SceneParser, 1 in SceneLibrary |
| 2026-12-18 | Planning | The owner: the leader fights first (D157, Q6). Plan, port comment and the line at the next Pokemon follow ("Charmander joins in!"). T04 doesn't change |
| 2026-12-18 | Planning | The owner's answers: the leader fights and starts the fight; only the active fighters are on the field; one against one for now, any number per side must stay possible (D158); the first team as proposed. Open: whether the leader fights first or last (Q6) |
| 2026-12-18 | T03 | The owner ran the tests: they pass. T03 done |
| 2026-12-18 | T03 | The edge, in the one question every walk, dash and free spot asks; no mover changed. `SessionNavigation` takes the bounds as an optional pointer, so the tests that build one by hand stay as they are. Debug and Release build without warnings; tests not run (the owner's). 11 new cases: 9 in BattleBounds (their own file, not SessionNavigation's), 2 in BattleArea |
| 2026-12-18 | Planning | The owner: a trainer battle is a group battle against a team of Pokemon with a leader, and no people for now (D156). The plan says so now; D157 and Q5–Q8 are what the session makes of it. T01–T04 don't change |
| 2026-12-18 | T02 | The owner ran the tests: they pass. T02 done |
| 2026-12-18 | T02 | `Presence` in a new area folder `ecs/presence`. Every lookup of a position by id was read: all expect none, but `SwarmQuery::partyOf` let one without a position join last, and a marker would have stayed until its time is up. Both settled (D148). `FreeSpot::nearest` got a `z`, or a flyer over a low rock would have come back beside it. Debug and Release build without warnings; tests not run (the owner's). 15 new cases: 10 in Presence, one each in SwarmQuery, FreeSpot, GameComponents, GameplayRenderer, SessionSchedule, and a check on the shipped fox |
| 2026-12-18 | T01 | The owner ran the tests: they pass. T01 done |
| 2026-12-18 | T01 | The owner fast-forwarded `main` to `group_battle` (`afa8c93`); branch `trainer_battle` from there. The phases and the port in the director. Beyond the plan's list: `PlayerIntent` gives an empty intent in Intro and Outro, and `ItemPickupTests` builds a director by hand too. The plan now says what T01 settled (*Phases*). Debug and Release build without warnings; tests not run (the owner's). 13 new BattleDirector cases, one new SessionSchedule case; the G09 case moved to `venue` and steps through the Intro and Outro, its expectations unchanged |
| 2026-12-18 | Planning | The plan, from the owner's D141–D146 and the code as of `e04dc50`. No code written |
