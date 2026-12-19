# State cleanup progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: SC02 to be tested and seen, then SC03, "One table for when a system runs"

**For the owner first (SC02):**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="PlayerInput,GameSession,BattleState"
build-debug\PokemonRPG.exe
```

In the game: walk, then fight a wild Pokemon. Attack towards the mouse in all directions, and open Pause and the inventory in the battle and outside it.

**Goal of SC03.** The table in `SessionSchedule.cpp` is the only place that says when a system runs, also under an overlay. Plan: [SC03](PLAN.md#sc03-one-table-for-when-a-system-runs-m). Decision: D198. Size M.

**What to change, in this order,** all in `games/pokemon_rpg/`:

1. `session/SessionSchedule`: `RunsIn` in place of `SystemGroup`, and one `add` in place of the three. The order stays. Build here: nothing differs yet.
2. `SessionContext`: the flag for the overlay, last and false by default.
3. `GameSession::tickUnderOverlay(frameTime)` in place of `playOutEffects(dt)`, and the system `OneShotAnimation`. `GameplayState::updateBlocked` passes the `FrameTime` on.
4. The comment at `VelocityIntegration`.

**Watch out:**

- Today's list in `playOutEffects`: `BattleAftermath::endMoves`, `MoveEffectSystem`, `LifetimeSystem`, `FloatingTextSystem`, `OneShotEffect::animate`, in that order, and nothing while a battle runs.
- The player's presses must outlast the overlay: `ConsumeInputPresses` doesn't run under one.
- A pending map change isn't applied there. The flag goes back also if a system throws.
- What differs: lifetimes run in fixed steps under an overlay, no longer by the frame's dt.

**Tests and documents to correct:** see the plan.

**After it:** EI08 (plan 17) or SC04.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| SC01 | Overlays get a small context | done | 9cfa176 | 2026-12-20 | `UiContext`, `uiContextOf`. One new test, for the font. The tests pass (owner) |
| SC02 | `BattleState` can steer, but not run the world | done, tests pending | (this commit) | 2026-12-20 | `PlayerInput`, `PlayerMenus`. Four new tests. Both builds without warnings |
| SC03 | One table for when a system runs | todo | | | Stands alone; best before EI08 |
| SC04 | An overlay says how much it freezes ⚑ | todo | | | After SC03 |
| SC05 | `ExplorationState` ⚑ | todo | | | Needs SC02 and SC04. Ask the owner before starting |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, `[StateCleanup SCNN] <summary>`, then `[Docs] SCNN done`, without attribution, on the branch `state_cleanup`. Never push.
- A new game file goes into the CMake source list.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | The comment at `VelocityIntegration` in `SessionSchedule.cpp` says it moves the popups. `FloatingText` does; the system finds nothing to move in the RPG. `game-session.md` says the same | SC03 |
| Planning | `BattleState`'s plan left one open: E on a wild Pokemon in the very frame an evolution starts begins the battle under its dialogue ([battle state](../16_battle_state/PROGRESS.md#discovered-issues)) | None: not touched here |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-20 | SC02 | As planned. `StateFactory::makeBattle` still takes the context and the session, and is what picks the parts for `BattleState`, so `followBattle` didn't change. `BattleState` keeps getting `GameplayState`'s font. The tests weren't run, nor was the game |
| 2026-12-20 | SC01 | As planned. `StateStackPresenter` holds a reference to `GameConfig::evolution`, and the animation copies it, as before. The tests weren't run, nor was the game |
| 2026-12-20 | Planning | Plan written from the source, after the owner's questions about the states and their systems; D196–D200. No code changed, nothing built, no tests run |
