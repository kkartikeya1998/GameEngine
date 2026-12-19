# State cleanup progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: SC01 to be tested and seen, then SC02, "`BattleState` can steer, but not run the world"

**For the owner first (SC01):**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="BattleState,StateStackPresenter,PokemonGame"
build-debug\PokemonRPG.exe
```

In the game: a dialogue, a choice, Pause and the inventory all show their text, and work as before. F7 until an evolution: its dialogues and the animation.

**Goal of SC02.** `BattleState` can read the session and steer the player, and nothing else. Plan: [SC02](PLAN.md#sc02-battlestate-can-steer-but-not-run-the-world-s). Decision: D197. Size S, no behaviour change.

**What to change, in this order,** all in `games/pokemon_rpg/`:

1. `session/PlayerInput.h` and `.cpp`: `steer` is today's `GameSession::steer`, `pending()` the intent. `GameSession::intent_` becomes a `PlayerInput`, before `ctx_`, which refers to it; `GameSession::steer` forwards, and
   `GameSession::playerInput()` gives it out.
2. `SessionContext::intent` stays an `ActorIntentComponent &`, now `pending()`, so the schedule and its tests don't change. `applyMapChange` clears the presses through it.
3. `state/PlayerMenus`: one function for what `GameplayState::update` and `BattleState::update` both do for `openPause` and `openInventory`. It says whether it opened one.
4. `BattleState`: `const GameSession &`, `PlayerInput &`, `InventoryService &`, the `UiContext`, and the assets, events and config for its HUD and its `SendOutNotice`. Then `StateFactory::makeBattle` and `GameplayState::followBattle`.

**Watch out:**

- `GameSession::inventory()` isn't const, so the service is passed beside the session.
- The player's id changes with a map: ask the session for it when the inventory is opened, don't keep it.
- A menu opened in a battle stops the world in that same frame (`openedMenu_`).

**Tests:** `PlayerInput` alone; `BattleStateTests` passes unchanged. **Documents to correct:** `game-state-ui.md`, `game-session.md`, ARCHITECTURE.md §5.6 and §9.

**After it:** SC03, best before EI08.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| SC01 | Overlays get a small context | done, tests pending | (this commit) | 2026-12-20 | `UiContext`, `uiContextOf`. One new test, for the font. Both builds without warnings |
| SC02 | `BattleState` can steer, but not run the world | todo | | | Needs SC01 |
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
| 2026-12-20 | SC01 | As planned. `StateStackPresenter` holds a reference to `GameConfig::evolution`, and the animation copies it, as before. The tests weren't run, nor was the game |
| 2026-12-20 | Planning | Plan written from the source, after the owner's questions about the states and their systems; D196–D200. No code changed, nothing built, no tests run |
