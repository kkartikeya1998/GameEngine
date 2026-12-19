# State cleanup progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: SC03 to be tested and seen, then EI08 (plan 17) or SC04 ⚑

**For the owner first (SC03):**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="SessionSchedule,GameSession,BattleState"
build-debug\PokemonRPG.exe
```

In the game: flee with a move in the air, into a dialogue: the move ends, and the numbers rise and fade under it at their usual speed. F7 until an evolution: the popups fade under it. They stand still under Pause and the inventory.

**EI08** (dropped items bounce) is now one line in the table, `RunsIn::World | RunsIn::Overlay`: [its handover](../17_effect_improvements/PROGRESS.md).

**Goal of SC04.** An overlay says itself how much it freezes, so `GameplayState` needn't remember who opened what. Plan: [SC04](PLAN.md#sc04-an-overlay-says-how-much-it-freezes--s). Decision: D199. Size S. ⚑: it changes the engine's `IGameState`.

**What to change, in this order:**

1. `engine/state/IGameState.h`: `virtual bool stillsBelow() const { return false; }`, and `updateBlocked(const FrameTime &, bool stilled)`.
2. `engine/state/StateMachine.h`, `update`: ask `stillsBelow()` of the state that blocks, right after its `blocksUpdateBelow()`, and hand the answer to every `updateBlocked` below it.
3. `PauseState` and `InventoryState` answer true. The dialogue, the choice and the evolution keep false.
4. `GameplayState::updateBlocked`: the shake runs out either way (D191), `tickUnderOverlay` runs only if not `stilled`. `menuOpen_` goes: `update` then returns on what `PlayerMenus::open` says.

**Watch out:**

- `BattleState::blocksUpdateBelow()` is true in the frame in which it opened a menu. `GameplayState` is then blocked by `BattleState`, not by the menu. Nothing plays out there today either, as a battle runs.
- `StateMachineTests` overrides `updateBlocked` in its test state. Flappy doesn't override it.

**Tests and documents to correct:** see the plan.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| SC01 | Overlays get a small context | done | 9cfa176 | 2026-12-20 | `UiContext`, `uiContextOf`. One new test, for the font. The tests pass (owner) |
| SC02 | `BattleState` can steer, but not run the world | done | e45750e | 2026-12-20 | `PlayerInput`, `PlayerMenus`. Four new tests. The tests pass (owner) |
| SC03 | One table for when a system runs | done, tests pending | (this commit) | 2026-12-20 | `RunsIn`, `tickUnderOverlay`, `OneShotAnimation`. Three new tests. Both builds without warnings |
| SC04 | An overlay says how much it freezes ⚑ | todo | | | After SC03 |
| SC05 | `ExplorationState` ⚑ | todo | | | Needs SC02 and SC04. Ask the owner before starting |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, `[StateCleanup SCNN] <summary>`, then `[Docs] SCNN done`, without attribution, on the branch `state_cleanup`. Never push.
- A new game file goes into the CMake source list.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | The comment at `VelocityIntegration` in `SessionSchedule.cpp` says it moves the popups. `FloatingText` does; the system finds nothing to move in the RPG. `game-session.md` says the same | Corrected in SC03 |
| Planning | `BattleState`'s plan left one open: E on a wild Pokemon in the very frame an evolution starts begins the battle under its dialogue ([battle state](../16_battle_state/PROGRESS.md#discovered-issues)) | None: not touched here |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-20 | SC03 | As planned. The check whether a set has a mode is `contains(set, mode)`. The documents of plans 15 and 17 that named `playOutEffects` are corrected too. The tests weren't run, nor was the game |
| 2026-12-20 | SC02 | As planned. `StateFactory::makeBattle` still takes the context and the session, and is what picks the parts for `BattleState`, so `followBattle` didn't change. `BattleState` keeps getting `GameplayState`'s font. The tests weren't run, nor was the game |
| 2026-12-20 | SC01 | As planned. `StateStackPresenter` holds a reference to `GameConfig::evolution`, and the animation copies it, as before. The tests weren't run, nor was the game |
| 2026-12-20 | Planning | Plan written from the source, after the owner's questions about the states and their systems; D196–D200. No code changed, nothing built, no tests run |
