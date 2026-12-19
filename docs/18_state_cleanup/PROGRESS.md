# State cleanup progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: SC03, "One table for when a system runs"

**Where things stand.** Branch `state_cleanup`, the tree is clean, nothing pushed. SC01 and SC02 are done, and the owner's tests pass. Nothing is open before SC03.

**Goal.** The table in `SessionSchedule.cpp` is the only place that says when a system runs, also under an overlay. Today `GameSession::playOutEffects` is a second list, by hand. Plan: [SC03](PLAN.md#sc03-one-table-for-when-a-system-runs-m) and
[When a system runs](PLAN.md#when-a-system-runs-d198). Decision: D198. Size M.

**What to change, in this order,** all in `games/pokemon_rpg/`:

1. `session/SessionSchedule`: `RunsIn`, a set (`Exploration = 1, Battle = 2, Overlay = 4, World = Exploration | Battle`), with a `constexpr` `operator|` and a check whether a set has a mode. It replaces `SystemGroup`, also in `SessionSystem`.
   `Table` gets one `add(stage, name, runsIn, fn)` in place of `world`, `battle` and `exploration`. Each system asks for the mode anew when it runs, as today (D184). Build here: nothing differs yet.
2. `SessionContext`: a `bool` for the overlay, **last** and `= false`. `GameSession` and the fixture of `SessionScheduleTests` fill the struct by position, so neither changes.
3. The mode of a frame: the overlay if that flag is set, else the battle or exploration, by the director.
4. `GameSession::tickUnderOverlay(const FrameTime &)` in place of `playOutEffects(float)`: nothing while a battle runs; else set the flag, `scheduler_.runFrame(ctx_, frameTime)`, and clear the flag in a guard's destructor, so also if a system throws.
5. In the table: `Lifetime`, `FloatingText` and `MoveEffect` are `World | Overlay`, `BattleAftermath` is `Exploration | Overlay`, and the new `OneShotAnimation` (Presentation, right after `Animation`) is `Overlay` only: `OneShotEffect::animate`.
6. `GameplayState::updateBlocked` passes its `frameTime` on. `menuOpen_` stays until SC04.
7. `logSessionSchedule` says which systems run only in a battle, only outside one, and under an overlay.
8. The comment at `VelocityIntegration`: nothing in the RPG drifts today, and `FloatingText` places the popups (D200).

**Watch out:**

- The player's presses must outlast the overlay, so `ConsumeInputPresses` doesn't run under one, nor does `PlayerIntent`. `InteractionDirector` doesn't either: a script's `wait` holds, as today.
- A pending map change isn't applied in `tickUnderOverlay`; it waits for the next `tick`.
- The order under an overlay changes a little, to that of a tick: `Lifetime` now runs before `MoveEffect`, so an effect that is made in a frame isn't aged in the same one.
- **The one intended difference:** lifetimes run in fixed steps under an overlay, no longer by the frame's dt. The frame's `FrameTime` has the same steps there (`StateMachine` hands every state the same one). A frame without a fixed step ages nothing, and a
  battle's leftovers end in the first frame that has one.

**Tests:**

- `SessionScheduleTests`: the order with `OneShotAnimation` (35 systems, the count is checked), the systems of each mode in place of the case "every system belongs to...", and that exactly the five have `Overlay`.
- `GameSessionTests` calls `playOutEffects` in two cases: "cameraView is the camera entity's..." and "playOutEffects ends what a battle left...". With the file's `frame(dt, fixedSteps)`, whose `fixedDt` is 1/60: 0.3 s is `frame(0.3, 18)`, 0.5 s 30 steps, 0.7 s 42,
  2 s 120. The numbers they check stay.
- New there: under an overlay held keys move nobody, a press is still there in the next `tick`, a map change that was asked for waits, and the first `tick` after one runs everything again.
- `BattleStateTests` should pass without a change.

**Documents to correct:** ARCHITECTURE.md §5.3 (the stages and *Groups*) and a row in §9; `game-session.md` (the types, the stages, *Groups*, the diagram's "VelocityIntegration (popups)"); `game-battle.md` and `game-state-ui.md` (`playOutEffects`, `updateBlocked`); the
comments in `FaintEffect.h`, `OneShotEffect.h` and `BattleAftermath.h`; the recipe *Add a system* in `.claude/skills/rpg-engine-dev/SKILL.md` (not in git). To find the rest: `git grep -n "playOutEffects\|SystemGroup"`. Finished plans keep the old names.

**For the owner to run afterwards:**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="SessionSchedule,GameSession,BattleState"
build-debug\PokemonRPG.exe
```

In the game: flee with a move in the air, into a dialogue: the move ends, and the numbers rise and fade under it at their usual speed. F7 until an evolution: the popups fade under it. They stand still under Pause and the inventory.

**After it:** EI08 (plan 17, [its handover](../17_effect_improvements/PROGRESS.md)), or SC04 ⚑.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| SC01 | Overlays get a small context | done | 9cfa176 | 2026-12-20 | `UiContext`, `uiContextOf`. One new test, for the font. The tests pass (owner) |
| SC02 | `BattleState` can steer, but not run the world | done | e45750e | 2026-12-20 | `PlayerInput`, `PlayerMenus`. Four new tests. The tests pass (owner) |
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
