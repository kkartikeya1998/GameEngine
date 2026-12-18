# Trainer battle progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D141–D146 and D156–D158
accepted 2026-12-18, D147–D155 proposed).
Before this: the [group battle plan](../13_group_battle/PROGRESS.md) (G01–G09), finished.

## Next step

**T06a: The stage: enter, send out, leave** ⚑. A "trainer" is a Pokemon that leads a team, not a person (D156).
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
| T06a | The stage: enter, send out, leave ⚑ | todo | | | |
| T06b | The stage: what is seen ⚑ | todo | | | |
| T07 | Beaten, and fighting again ⚑ | todo | | | |
| T08 | The first team ⚑ | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command,
  `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="<suites>"`.
- One commit per step, `[Trainer TNN] <summary>`, without attribution. Never push.
- The rules of PLAN.md, *A separate battlefield, later* and *More than one per side, later*, hold for every step.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| T01 | `IBattleStage` has no call for a beaten opponent, but T06a wants a beaten one away at once. Between a faint and the next `bringIn` (1 s), or `leave`, it would stand there. Either a call on the port (`takeOut`) or the stage listens to `OpponentDefeated`, which comes at the frame's end | T06a |
| T01 | `opponents()` is there from `start`, so the opponents' list shows in the first fade, before the field does (`area()` comes with `enter`) | T06b |
| T02 | `comeBack` asks the navigation, and from T03 that has the edge: in `leave` the stage must take the bounds away **before** the bystanders come back, or each is pushed out of the field. In `bringIn` the next one must count as a fighter before, or it lands outside | T06a |
| T02 | In `leave` the player goes back to their place first, then is re-indexed, then the bystanders come back: `comeBack` finds a free spot by the index as it is | T06a |
| T02 | `FreeSpot::settle` (after an evolution) checks at height 0: a player who evolves on a low top, or a flyer over one, is moved off it. `nearest` takes a `z` now, so it is one argument | none yet |
| T03 | `forget` must clear `GameSession`'s `BattleBounds` too: left over after a map change, the edge would stop the new player. The bounds need every opponent as a fighter from the start, or each before its `bringIn` | T06a |
| D156 | The leader is in its own party and stands in the map until `enter`: `makeParty` must not make it away, or it vanishes while the screen is still fading. It fights first, so `enter` moves it to the opponents' place. Beaten, it must go away but not be destroyed, and be back in its place with full HP after `leave`, won or lost | T06a |
| T04 | `import_tiled.py` ignores a class and custom properties on a spawn, and custom properties on a layer, without a word. On an area both are errors | none yet |
| T04 | `import_tiled.py` has no tests: T04 tried it by hand on temporary maps. They would need Python in the build | none yet |
| T04 | The plan puts the sides along the field's longer side, so a tall field is meant to be possible, but the smallest size is 3 wide and 2 high either way round: 2 x 3 is an error | T06a, if a tall field is wanted |
| T05 | The plan had the leader without `wander` and nothing in its place, so without a speed: it couldn't have walked in its battle. `team` requires `movement` now. In the map (T08): `wander` = `null`, `wild` = `null`, `movement.speed` = 60 | T08 |
| T05 | To make a member in `makeParty`: spawn it from `SessionContent::teams`, found by the leader's `targetKey`, then apply `SessionContent::forms` of its species | T06a |
| T05 | A team's flyer (a Spearow) would walk: a member has no `locomotion`, and the content no key for it | none yet |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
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
