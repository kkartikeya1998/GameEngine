# Flappy progress

Read this first in every Flappy session, and update it last. Plan: [PLAN.md](PLAN.md).

## Next step

**Session 2** — app (`FlappyGame`, `Flappy` executable, asset copy, best-score file), states (Ready, Play, Pause,
GameOver), docs (`docs/architecture/modules/flappy.md`, `docs/flappy/ENGINE-REUSE.md`, the overview's build and
boundary-check sections). Check first what `RenderSystem` and `SFMLRenderer::beginWorldView` do with no camera set
(`PlayState` should set the fixed playfield view every frame anyway).

## Status

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| P0 | Plan | done | 9e48677 | 2026-12-08 | Owner decisions F1–F4 |
| 1 | Engine blocker, wiring, simulation | done | (this commit) | 2026-12-08 | 408 ctest cases in Debug (383 + 25 flappy), 407 in Release. Not split |
| 2 | States, app, persistence, docs | todo | | | |

## As built in Session 1 (differences from the plan)

- The `Flappy` executable and the asset copy moved to Session 2: they need `FlappyGame` and `main`.
- One layer script for both games: `tools/check_layers.cmake -DGAME=game|flappy`. Each game rejects includes of the
  other. The engine boundary check also rejects `flappy/`. All three checks were shown to fail on a probe include.
- No content manifest: `FlappyConfig` names the tuning file and the font.
- Systems share one header/source (`ecs/Systems.h`) and one test file.
- Every system runs in FixedUpdate (120 Hz). The order is pinned by a test.
- Flap keys: Space / Up / W. There is no mouse flap (see the gaps below).

## Engine gaps found (document; fix only if a blocker, F2)

| Gap | Found in | Blocker? | Action |
|---|---|---|---|
| Tile sheet is mandatory (`Atlas` throws when it's missing) | Plan | yes | **Fixed in Session 1**: `RenderSystem` holds `std::optional<TileAtlas>`; an empty path builds none |
| No engine RNG: `Random` lives in `game/core` | Plan | no | Flappy has its own copy; candidate for promotion |
| Launch-option parsing (`--assets`, `--log`) lives in `game/app` | Plan | no | Flappy will have its own small parser; candidate |
| No coloured-shape component or render step | Plan | no | `ShapeComponent` + `ShapeRenderSystem` in Flappy; candidate |
| No collision query in the engine; only `AABB::intersects` | Plan | no | `CrashSystem` in Flappy |
| `Key` has no mouse buttons, and `InputManager` has no mouse-button state | Session 1 | no | Keyboard-only flap |
| `Registry::clear()` logs at INFO | Session 1 | no | Fine for Flappy (once per restart); noted only |

## Discovered issues (outside Flappy's scope)

- `doctest_discover_tests` splits a test name at `;` (a CMake list separator) into several CTest entries. Test names
  must not contain `;`. Worth a line in `tests/CMakeLists.txt`.

## Session log

- 2026-12-08 — Planned. Branch `flappy` created from 768c2a6.
- 2026-12-08 — Session 1. Engine: optional tile sheet + test. Build: `flappy` library, `flappy_tests`,
  `check_flappy_layers`, both boundary scripts know about the second game. Flappy: core (config, Random), events,
  `FlappyTuning` section, components, 8 systems, `difficultyFor`, `ScoreService` + `IBestScoreStore` port,
  `FlappySession`. Debug and Release build clean; ctest 408/408 (Debug) and 407/407 (Release). RPG smoke: started
  for 6 s, 0 ERROR/FATAL in `game.log`, tile sheet loaded. No visual check of the RPG window.
