# Flappy progress

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Read this first in every Flappy session, and update it last. Plan: [PLAN.md](PLAN.md).

## Next step

**Owner smoke test** of `build-debug\Flappy.exe` (PowerShell): Ready shows the title and "Space to flap"; Space
flaps and the round starts; pipes scroll in and the score rises as pairs are passed; a crash shows Game over with
score and best; after a moment Space returns to Ready with a fresh round; Esc pauses and resumes in play and quits
from Ready and Game over; the best score is still there after restarting the exe (`flappy_best.txt` next to it);
`flappy.log` has no ERROR. Then tune `flappy_assets/tuning.json` to taste (no rebuild of code needed, only the copy).
After that the owner decides on the engine gaps below (promote any of them, or leave them).

## Status

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| P0 | Plan | done | 4c35b4e | 2026-12-08 | Owner decisions F1–F4 |
| 1 | Engine blocker, wiring, simulation | done | 86cc722 | 2026-12-08 | 408 ctest cases in Debug (383 + 25 flappy), 407 in Release. Not split |
| 2 | States, app, persistence, docs | done (smoke test: owner) | f961d5e, docs: this commit | 2026-12-08 | 418 ctest cases in Debug (383 + 35 flappy), 417 in Release |

## As built in Session 1 (differences from the plan)

- The `Flappy` executable and the asset copy moved to Session 2: they need `FlappyGame` and `main`.
- One layer script for both games: `tools/check_layers.cmake -DGAME=game|flappy`. Each game rejects includes of the
  other. The engine boundary check also rejects `flappy/`. All three checks were shown to fail on a probe include.
- No content manifest: `FlappyConfig` names the tuning file and the font.
- Systems share one header/source (`ecs/Systems.h`) and one test file.
- Every system runs in FixedUpdate (120 Hz). The order is pinned by a test.
- Flap keys: Space / Up / W. There is no mouse flap (see the gaps below).

## As built in Session 2 (differences from the plan)

- Ready is an overlay pushed by `PlayState::OnEnter`, not the first state: the waiting world is drawn behind it.
- Game over: Space → `PlayState::restart()` + `Replace` with Ready. Esc on Ready or Game over quits. Input is
  ignored for 0.4 s after the crash.
- One file for the four states (`state/FlappyStates.h/.cpp`, `FlappyStates::make*`) and one for the app layer
  (`app/FlappyApp.cpp`: `FlappyGame`, `FileBestScoreStore`, `FlappyLaunch`).
- State tests drive `Update` with real `InputManager` key events; no renderer needed.
- With no camera set, `SFMLRenderer::beginWorldView` makes a zero-size view and the world pass draws nothing, so
  `PlayState::Render` sets the fixed playfield view every frame.

## Engine gaps found (document; fix only if a blocker, F2)

| Gap | Found in | Blocker? | Action |
|---|---|---|---|
| Tile sheet is mandatory (`Atlas` throws when it's missing) | Plan | yes | **Fixed in Session 1**: `RenderSystem` holds `std::optional<TileAtlas>`; an empty path builds none |
| No engine RNG: `Random` lives in `game/core` | Plan | no | Flappy has its own copy; candidate for promotion |
| Launch-option parsing (`--assets`, `--log`) lives in `game/app` | Plan | no | Flappy has its own (`FlappyLaunch`); candidate |
| No coloured-shape component or render step | Plan | no | `ShapeComponent` + `ShapeRenderSystem` in Flappy; candidate |
| No collision query in the engine; only `AABB::intersects` | Plan | no | `CrashSystem` in Flappy |
| `Key` has no mouse buttons, and `InputManager` has no mouse-button state | Session 1 | no | Keyboard-only flap |
| `Registry::clear()` logs at INFO | Session 1 | no | Fine for Flappy (once per restart); noted only |
| No text measuring (`RenderSystem` / `IRenderer`) | Session 2 | no | Text centred with a width estimate |
| No camera means nothing in the world pass (zero-size view) | Session 2 | no | `PlayState` sets the view; the engine could default to the viewport |

## Discovered issues (outside Flappy's scope)

- `doctest_discover_tests` splits a test name at `;` (a CMake list separator) into several CTest entries. Test names
  must not contain `;`. Worth a line in `tests/CMakeLists.txt`.

## Session log

- 2026-12-08 — Planned. Branch `flappy` created from 5caf804.
- 2026-12-08 — Session 1. Engine: optional tile sheet + test. Build: `flappy` library, `flappy_tests`,
  `check_flappy_layers`, both boundary scripts know about the second game. Flappy: core (config, Random), events,
  `FlappyTuning` section, components, 8 systems, `difficultyFor`, `ScoreService` + `IBestScoreStore` port,
  `FlappySession`. Debug and Release build clean; ctest 408/408 (Debug) and 407/407 (Release). RPG smoke: started
  for 6 s, 0 ERROR/FATAL in `game.log`, tile sheet loaded. No visual check of the RPG window.
- 2026-12-08 — Session 2. App: `FlappyGame`, `FileBestScoreStore`, `FlappyLaunch`, `Flappy` executable,
  `copy_flappy_assets`. States: Play, Ready, Pause, GameOver. 10 new tests (state flow, app). Docs:
  `docs/01_architecture/modules/flappy.md`, `docs/03_flappy/ENGINE-REUSE.md`, the README index and the overview (build
  table, §2.3). Debug and Release build clean; ctest 418/418 (Debug) and 417/417 (Release). Flappy launch: 5 s,
  font loaded, no tile sheet, 0 ERROR/FATAL. Not checked: the window's contents and gameplay (owner smoke test).
- 2026-12-08 — Docs pass. `ENGINE-REUSE.md` rewritten (reuse map with call sites, unused engine pieces, game code by
  layer, RPG vs Flappy seams, engine change, gap table with suggested APIs, recounted sizes). `modules/flappy.md`
  corrected: the score on screen is not a frame behind (the bus is dispatched before render; the difficulty lags),
  layer table from the real includes, multiplicities, a one-frame sequence diagram. Docs only; nothing built or run.
