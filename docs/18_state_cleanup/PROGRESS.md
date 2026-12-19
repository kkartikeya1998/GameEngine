# State cleanup progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: SC01, overlays get a small context

**Goal.** Pause, dialogue, choice, inventory and evolution get what they use and no more. Plan: [SC01](PLAN.md#sc01-overlays-get-a-small-context-s). Decision: D196. Size S, no behaviour change.

**What to change, in this order,** all in `games/pokemon_rpg/`:

1. `state/UiContext.h` and `.cpp`: the struct, `font()`, `uiContextOf(const GameContext &)`. The `.cpp` goes into `CMakeLists.txt`.
2. `PauseState`, `DialogueState`, `ChoiceState`: `UiContext` in place of `GameContext`. `fontPath_`, `font_` and the constructor's `fontPath` go; `render` calls `ui_.font()`.
3. `InventoryState`: the same, and a `const AssetDatabase &` for the items' names.
4. `EvolutionState`: the `UiContext` and a `const EvolutionConfig &`. It draws nothing, so it needs no font.
5. `StateFactory` and `StateStackPresenter`. `GameplayState` and `BattleState` keep their `GameContext` and pass `uiContextOf(ctx_)` on.

**Watch out:**

- The presenter's callbacks run after its call is over: they capture the `UiContext` by value.
- `uiFont` is a reference to the manifest's path, not a copy: a test in `BattleStateTests` changes the manifest after the fixture is made.
- `ResourceCache::font` finds a font by its name without loading it again, also one that couldn't be loaded. So calling it at every draw is fine.

**Tests:** see the plan. **Documents to correct:** `game-state-ui.md`.

**For the owner to run:**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="BattleState,StateStackPresenter,PokemonGame"
build-debug\PokemonRPG.exe
```

Check the suites' names with `ctest --test-dir build-debug -N` first. In the game: a dialogue, a choice, Pause and the inventory all show their text.

**After it:** SC02, or SC03 if EI08 is wanted soon.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| SC01 | Overlays get a small context | todo | | | |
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
| 2026-12-20 | Planning | Plan written from the source, after the owner's questions about the states and their systems; D196–D200. No code changed, nothing built, no tests run |
