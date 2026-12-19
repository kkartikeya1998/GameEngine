# Battle state progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D179, D181, D184–D188 accepted 2026-12-19; how they are done and D180, D182, D183 are proposed).
Before this: the [move effects](../15_move_effects/README.md) (steps 1 to 7b), finished.

## Next step

None: the plan is **finished** (2026-12-19). All steps are done, all tests pass and it works in the game (owner). Still open: the issue under *Discovered issues*.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → BSNNa/BSNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| BS01 | Take a certain state off the stack ⚑ | done | 64e3bd4 | 2026-12-19 | `StateMachine::remove`; nothing calls it yet. Tests passed (owner) |
| BS02 | Systems by group | done | 5984f01 | 2026-12-19 | `SystemGroup`, `BattleAftermath`. `KeepClear` (BS03) joins the battle group. Both builds without warnings |
| BS02b | The battle ends when its effects do | done | d3e5e0a | 2026-12-19 | Behaviour change, asked for by the owner (D186). `BattlePhase::Ending`, `game.json` `battle.ending`. Both builds without warnings |
| BS03 | Who isn't in the battle keeps clear of it | done | 7bd019a | 2026-12-19 | Behaviour change. `KeepClearSystem`, `BattleQuery::inBattle`, `DroppedComponent`. Both builds without warnings |
| BS04 | The controls can come from another state ⚑ | done | 0483d43 | 2026-12-19 | `GameSession::steer`, `tick(frameTime)`, `cameraView`; three keymaps. No behaviour change. Both builds without warnings |
| BS05 | `BattleState` ⚑ | done | a32e8e5 | 2026-12-19 | `BattleState`, `GameplayState::followBattle`, `StateFactory::makeBattle`. 14 tests in a new suite. Both builds without warnings |
| BS06 | The battle's HUD moves into it | done | 0adc524, a3ef767 | 2026-12-19 | `BattleHudRenderer`; `BattleState` owns the `SendOutNotice` and gets the font. A new suite, `BattleHudRenderer`, with `FrameRecorder.h` and `FrameFixture.h`. Both builds without warnings |
| BS07 | Drops ⚑ | done | 61925cb | 2026-12-19 | Behaviour change; a new feature. `DropService`, `Species::drops`, `teamDrops`, the item `coin`, `prefabs/items/<item>`, the popup of an item got. A new suite, `DropService`. Both builds without warnings |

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
| 2026-12-19 | BS07 | The owner ran the tests (all pass) and the game: it works. The plan is finished |
| 2026-12-19 | BS07 | The owner's answers (D187, D188): a potion at 25 %, coins from a team's members, a picture for each item, a popup. A drop's spot is looked for as the player, else the field's edge would push a team's out. A late event is known by its player, who is gone with the old map. The tests weren't run, nor was the game |
| 2026-12-19 | BS06 | The owner ran the tests (all pass, after a wrong check in a new one was fixed, a3ef767) and the game: it works |
| 2026-12-19 | BS06 | What is seen of a battle is drawn by `BattleState`. Read in the code: every tie in the draw order comes out as before, and the line at the next Pokemon (2 s) is over before the state goes (at least 1.5 s of `Ending` and 0.6 s of `Outro`); only a map change cuts it short. The tests weren't run, nor was the game |
| 2026-12-19 | BS05 | The owner ran the tests (all pass) and the game: it works |
| 2026-12-19 | BS05 | `BattleState` has the controls, the aim and the menus; `GameplayState` opens and closes it and goes on ticking. No older test had to change. Added to the plan: `GameplayState::session()`, for the tests; left out until BS06: the font. The tests weren't run, nor was the game |
| 2026-12-19 | BS04 | The owner ran the tests (all pass) and the game: it works |
| 2026-12-19 | BS04 | `steer` and `tick` apart, three keymaps polled as one, `cameraView()` in place of `lastView_` (checked in the code: the aim stays the same). No older GameSession, TeamBattle or GameplayRenderer test had to change. The tests weren't run, nor was the game |
| 2026-12-19 | BS03 | The owner ran the tests (all pass, after a too strict check in a new one was fixed, 0e3b2e5) and the game: it works |
| 2026-12-19 | BS03 | Wanderers leave the circle and stay out; they and the fighters pass through each other; in a battle only dropped items are picked up. Added to the plan: one that hops or lands does that first. Of the older tests only the order and group tests changed. The tests weren't run, nor was the game |
| 2026-12-19 | BS02, BS02b | The owner ran the tests (all pass) and the game: it looks as wanted |
| 2026-12-19 | BS02b | The owner: only another state may follow a battle's effects, nobody moves until then, a flight stops nobody. New phase `Ending`; `faintLeft()` is gone. The tests weren't run, nor was the game |
| 2026-12-19 | BS02 | Every system in one of three groups, switched by the director; `BattleAftermath` ends what a battle left, shared with `playOutEffects`. Three new tests. No older test had to change but the order test. The BS01 tests passed (owner); those of BS02 weren't run, nor was the game |
| 2026-12-19 | BS01 | `StateMachine::remove(const State *)` and seven tests. Debug and Release build without warnings; the tests weren't run (the owner does) |
| 2026-12-19 | Planning | The owner's answers to Q1–Q3: the others leave the circle and stay out (D181), only drops can be picked up in a battle (D185), each state has only its systems (D184). New steps BS02 (groups) and BS07 (drops, which the game doesn't have yet); the others moved up by one. No code changed |
| 2026-12-19 | Planning | The owner wants a battle state, above a gameplay state that goes on updating: the others don't freeze, and don't interfere (D179, D181). It replaces D146. The plan and its decisions are written from the source; no code changed, nothing built |
