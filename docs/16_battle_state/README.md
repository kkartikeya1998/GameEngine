# Battle state

A battle gets a screen state of its own, `BattleState`, on the stack above `GameplayState`. It doesn't freeze the world: `GameplayState` goes on
running it below. `BattleState` has the player's controls, the menus and the battle's HUD for as long as the battle lasts. Who isn't in the battle
goes on living, but leaves the battle's circle and stays out of it. Outside a battle `ExplorationState` is in its place
([state cleanup](../18_state_cleanup/README.md) SC05, D199).

| Document | Role |
|---|---|
| [PLAN.md](PLAN.md) | Why, what is there today, the model, steps BS01–BS07, risks, smoke test |
| [PROGRESS.md](PROGRESS.md) | Status of each step, next step, discovered issues, session log |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D179–D188 (shared log); D179 replaces D146 and part of D50 |

## What is where

All in `games/pokemon_rpg/src/state/` unless it says otherwise.

| What | Where |
|---|---|
| When the state opens and closes | `GameplayState::followMode`, which swaps it with `ExplorationState`, by `BattleDirector::isRunning()` |
| Keys, aim, menus in a battle | `BattleState::update`; the keys in `GameplayBindings::makeBattle` |
| What is seen of a battle, and in what order | `BattleHudRenderer`: area, health bars, aim marker, opponents' list, send-out line, fade. Each has a renderer of its own |
| The world, the fighters, the player's HUD | `GameplayRenderer`, in a battle too |
| The rules and the phases | `BattleDirector` (`src/domain/battle/`) |
| What a beaten one drops | `DropService` (`src/domain/items/`); what and how often: `drops` in `assets/species/`, `teamDrops` in `assets/game.json` |
| What the world does at black | `BattleStage` (`src/session/`): places, bystanders, the field |

## Change the transition

Only a battle with a venue (a led team) has one, in its `Intro` and its `Outro`.

| To change | Do this |
|---|---|
| How long it takes | `battle.fade` in `assets/game.json`: seconds for each half, so a phase lasts two. 0: none is seen |
| How it looks | `BattleFadeRenderer`. It gets the phase and its progress from 0 to 1 and draws what it likes. The world changes in the first step past 0.5, so the screen must be covered there and a little after (`kBlack`) |
| Another one for the way out, or for some battles | Choose in `BattleHudRenderer::render`, the only caller: `battles.phase()` tells `Intro` from `Outro` |
| What waits for the field | `fieldToCome` in `BattleHudRenderer::render` |

A fade for a battle in the open world needs phases it doesn't have: that is a change in `BattleDirector`, not here.

## Status

Finished (2026-12-19): BS01 to BS07, with BS02b, are done, tested and seen in the game.
