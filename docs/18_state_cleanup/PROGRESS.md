# State cleanup progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: the owner's tests of SC05, then the plan is finished

**Where things stand.** Branch `state_cleanup`, nothing pushed. SC01 to SC04 are done and tested. SC05 is built, Debug and Release without warnings; its tests and the game haven't been run.

**For the owner to run:**

```
build-debug\engine\tests\engine_tests.exe -ts="StateMachine"
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="BattleState,StateStackPresenter,GameSession"
build-debug\PokemonRPG.exe
```

In the game ([smoke test](PLAN.md#smoke-test) 1 and 6): lose a battle, the dialogue opens and closes, and you can walk. F5 in a battle: the new map, and you can walk. Keys 1–4 outside a battle do nothing. Pause and the inventory open in both.
`build-debug/game.log`: no `ERROR` or `FATAL`, and every `BattleState` enter has an `ExplorationState` exit, and the other way round.

**After it:** set SC05 to `done` here, the status in PLAN.md to finished, and the rows of the skill and of ARCHITECTURE.md that name the active plan. Then merge the branch, if the owner says so.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| SC01 | Overlays get a small context | done | 9cfa176 | 2026-12-20 | `UiContext`, `uiContextOf`. One new test, for the font. The tests pass (owner) |
| SC02 | `BattleState` can steer, but not run the world | done | e45750e | 2026-12-20 | `PlayerInput`, `PlayerMenus`. Four new tests. The tests pass (owner) |
| SC03 | One table for when a system runs | done | bba8106 | 2026-12-20 | `RunsIn`, `tickUnderOverlay`, `OneShotAnimation`. Three new tests. The tests pass (owner) |
| SC04 | An overlay says how much it freezes ⚑ | done | 9aeb935 | 2026-12-20 | `stillsBelow`, `updateBlocked(frameTime, stilled)`. Three new tests, and one extended. The tests pass (owner) |
| SC05 | `ExplorationState` ⚑ | done, tests pending | (this commit) | 2026-12-20 | `StateMachine::replace(which, state)`, `followMode`. Six new tests, one rewritten, and the fixture of `BattleStateTests` checks after every frame that one state is in control |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, `[StateCleanup SCNN] <summary>`, then `[Docs] SCNN done`, without attribution, on the branch `state_cleanup`. Never push.
- A new game file goes into the CMake source list.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | The comment at `VelocityIntegration` in `SessionSchedule.cpp` says it moves the popups. `FloatingText` does; the system finds nothing to move in the RPG. `game-session.md` says the same | Corrected in SC03 |
| SC05 | No game uses `StateMachine::remove(state)` any more: `followBattle` was its only caller. It is tested and harmless | None: the owner may want it gone |
| Planning | `BattleState`'s plan left one open: E on a wild Pokemon in the very frame an evolution starts begins the battle under its dialogue ([battle state](../16_battle_state/PROGRESS.md#discovered-issues)) | None: not touched here |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-20 | SC05 | As planned. The test "a menu opened in the frame the state is pushed lands on top of it" is rewritten, as the plan changes that: the menu opens over `ExplorationState`, and `BattleState` comes after it. The tests weren't run, nor was the game |
| 2026-12-20 | SC04 | The owner's tests pass; they said to start SC05 |
| 2026-12-20 | SC04 | As planned, and `BattleState::stillsBelow()` besides: it blocks in the frame it opens a menu. So effects now hold under a menu opened in the frame after a map change ended a battle; before, they played on. The tests weren't run, nor was the game |
| 2026-12-20 | SC03 | As planned. The check whether a set has a mode is `contains(set, mode)`. The documents of plans 15 and 17 that named `playOutEffects` are corrected too. The tests weren't run, nor was the game |
| 2026-12-20 | SC02 | As planned. `StateFactory::makeBattle` still takes the context and the session, and is what picks the parts for `BattleState`, so `followBattle` didn't change. `BattleState` keeps getting `GameplayState`'s font. The tests weren't run, nor was the game |
| 2026-12-20 | SC01 | As planned. `StateStackPresenter` holds a reference to `GameConfig::evolution`, and the animation copies it, as before. The tests weren't run, nor was the game |
| 2026-12-20 | Planning | Plan written from the source, after the owner's questions about the states and their systems; D196–D200. No code changed, nothing built, no tests run |
