# State cleanup progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: SC04 ⚑, "An overlay says how much it freezes"

**Where things stand.** Branch `state_cleanup`, the tree is clean, nothing pushed. SC01 to SC03 are done, and so is EI08 (plan 17 is finished); the owner's tests pass. Nothing is open before SC04.

**Goal.** Under a dialogue the effects, the popups and a bouncing drop play out; under a menu they hold. Today `GameplayState` knows which it is by `menuOpen_`, whether it opened a menu itself. After SC04 the overlay says it.
Plan: [SC04](PLAN.md#sc04-an-overlay-says-how-much-it-freezes--s). Decision: D199. Size S. ⚑: it changes the engine's `IGameState`, as the owner accepted with D199.

**What to change, in this order:**

1. `engine/state/IGameState.h`: `virtual bool stillsBelow() const { return false; }`: of a state that blocks, whether what it freezes doesn't even play out. `updateBlocked(const FrameTime &, bool stilled)`.
2. `engine/state/StateMachine.h`, `update`: when a state blocks, keep its `stillsBelow()`, and hand it to every `updateBlocked` below.
3. `PauseState` and `InventoryState` answer true. The dialogue, the choice and the evolution keep false.
4. `BattleState::stillsBelow()` returns `openedMenu_`, as its `blocksUpdateBelow()` does. The plan doesn't have this; see *Watch out*.
5. `GameplayState::updateBlocked`: `shake_.update` either way (D191), `tickUnderOverlay` only if not `stilled`. `menuOpen_` goes, with its comment: `update` returns if `PlayerMenus::open` says it opened one.

**Watch out:**

- **The frame in which a menu opens.** The menu isn't on the stack yet, so the state that opened it has to still the world. `GameplayState` does by returning before its tick. In a battle `BattleState` blocks, and `GameplayState` is asked by it, not by the menu: hence 4.
  While a battle runs `tickUnderOverlay` does nothing, so it only counts in the next case.
- **One small difference, a correction.** A map change ends a battle after the tick, and `BattleState` goes a frame later (D182). A menu opened by it in that frame leaves `menuOpen_` false, so today the effects play on under that menu. After SC04 they hold.
- `BattleState` lets updates through otherwise, so a menu over it is what blocks `GameplayState`: the answer is that of the state that blocks, not of the one right above.
- Only `GameplayState` and the `FakeState` of `StateMachineTests` override `updateBlocked`. Flappy doesn't. Use `override` everywhere: a forgotten old signature then doesn't compile.

**Tests:**

- `StateMachineTests` (engine), beside "updateBlocked reaches every state below the blocking one...": every state below gets the answer of the one that blocks, true and false; a state above it that lets updates through and stills isn't asked.
- `BattleStateTests`, with the real stack. No test covers this today. Outside a battle: `session().popUp(...)` and an entity with a `DropBounceComponent`, then frames under Pause (Escape) and under the inventory (I): the popup's `LifetimeComponent` and the bounce's
  `age` stay, and go on after the menu is closed. Under a dialogue (`StateFactory::makeDialogue(uiContextOf(f.ctx), "Hey.")`) both run.
  And the correction above: a map change in a battle, Escape in the next frame, and nothing plays out under the menu.
- "a shake runs out under a dialogue and a menu (D191)" passes without a change.

**Documents to correct:** `engine-core.md` (the row of `IGameState`, the class diagram, the sequence at `blocksUpdateBelow`); `game-state-ui.md` (the rows of `GameplayState` and `BattleState`, the class diagram, *Blocking*); ARCHITECTURE.md, a row in §9; the comments in `GameplayState.h`
(`updateBlocked`) and `PauseState.h`; D199, if 4 is kept.

**For the owner to run afterwards:**

```
build-debug\engine\tests\engine_tests.exe -ts="StateMachine"
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="BattleState,StateStackPresenter,GameSession"
build-debug\PokemonRPG.exe
```

In the game: flee with a move in the air, or beat one that drops something, and open Pause at once: numbers, effects and the bounce stand still, and go on when it closes. The same with the inventory. Under a dialogue they go on.

**After it:** SC05 ⚑, `ExplorationState`. Ask the owner before starting it: SC01 to SC04 are worth having without it.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| SC01 | Overlays get a small context | done | 9cfa176 | 2026-12-20 | `UiContext`, `uiContextOf`. One new test, for the font. The tests pass (owner) |
| SC02 | `BattleState` can steer, but not run the world | done | e45750e | 2026-12-20 | `PlayerInput`, `PlayerMenus`. Four new tests. The tests pass (owner) |
| SC03 | One table for when a system runs | done | bba8106 | 2026-12-20 | `RunsIn`, `tickUnderOverlay`, `OneShotAnimation`. Three new tests. The tests pass (owner) |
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
