# Flappy — a second game on the engine

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

**Branch:** `flappy` (from `refactor/target-architecture` @ 5caf804).
**Goal:** An original one-button "flap through the gaps" game, built on the same `engine` target as the RPG, drawn
only with flat-coloured rectangles. It shows which parts of the engine a non-RPG 2D game can reuse as they are,
and which it can't.
**Progress:** [PROGRESS.md](PROGRESS.md) — read it first in every session, update it last.

The working title in the window is **"Blockwing"**. `flappy` is the code name for the folders, targets and namespace.
The game shares only the genre mechanic with the well-known original: no names, art or layout are copied.

## Owner decisions (2026-12-08)

| # | Decision |
|---|---|
| F1 | Lives on the git branch `flappy`, in this repo: `include/flappy`, `src/flappy`, `tests/flappy`, `flappy_assets/`, a `Flappy` executable next to `PokemonProject`. Both games keep building. |
| F2 | Engine changes fix **blockers only**. The one blocker known so far: the tile sheet is mandatory (`Atlas` throws, `Atlas.cpp`, deleted since). Every game mechanic stays in `flappy/`. Any other engine gap is documented, not fixed. |
| F3 | Score text uses the RPG's UI font (`assets/fonts/Pixfay.otf`, a demo font licensed for personal use only). The build copies it into Flappy's assets, so the repo holds no second copy. |
| F4 | Features: core loop (ready → flap → crash → game over → restart, with live score) + JSON tuning section + pause overlay + best score saved to a file + difficulty ramp. |

## Hard rules (in addition to the rules in `rpg-engine-dev`)

1. **Flappy depends on `engine` only.** It never includes `game/`, and the RPG never includes `flappy/`. Both rules are enforced in the build (Session 1).
2. **Flappy layer order** (same idea as the RPG's ARCHITECTURE §3.2):
   `core ← events ← content ← ecs ← domain ← session ← state ← app`. There is no `world` layer (no tile maps)
   and no `ui` layer (the HUD is drawn by states).
3. ECS systems are pure free functions (`Registry&` + explicit inputs). The RNG is passed in, never `std::rand`.
4. Persistence goes through a port: `domain/IBestScoreStore`, implemented in `app/` (the file system).
5. Tests: `tests/flappy/*Tests.cpp` in a `flappy_tests` executable. No test reads `flappy_assets/`: tests use inline
   JSON or fixtures.

## Engine reuse map (what the plan relies on)

| Engine piece | How Flappy uses it |
|---|---|
| `Application` + `IGame` | `FlappyGame : IGame` gives `Config()` (window 480×720, no tile sheet), `RegisterAssets`, `CreateInitialState`, `OnFrameEnd` (dispatches the bus). The main loop, shutdown order and states draining are all the engine's. |
| `StateMachine<IGameState>` | Ready → Play → GameOver / Pause. GameOver and Pause are overlays (they block updates below and render on top), the same rules as the RPG's `PauseState`. |
| `GameClock` / `FrameTime` | Bird physics runs in fixed steps (`Stage::FixedUpdate`), so jump height doesn't depend on the frame rate. |
| `SystemScheduler<Ctx>` | `FlappySession` registers its systems by stage, and the order is checked by a test. |
| `Registry` / `ComponentPool` | Bird, pipe pairs, ground and spawner are entities. `collect` destroys pipes that scrolled off screen. |
| `PositionComponent`, `VelocityComponent`, `CollisionComponent` | Reused as they are. `CollisionComponent::resolve` gives the AABBs. |
| `VelocityIntegrationSystem` | Moves the bird and the pipes (nothing in Flappy needs a game-side movement system). |
| `EventBus` | Facts: `Flapped`, `PipePassed`, `BirdCrashed`. The session subscribes, so systems don't reach into services. |
| `AssetDatabase` + `ValidationContext` | `FlappyTuning` is a section registered with `fromJson` + `validate`, from `flappy_assets/tuning.json`. |
| `FileSystemAssetResolver` / `assets://` | The tuning file and the font are references under Flappy's own asset root. |
| `RenderSystem::submitRect` / `submitText` | All drawing: coloured blocks in world space, text for the score and prompts in screen space. No sprites, no textures. |
| `InputManager` + `KeyBindings`/`ICommand` | Space / Up / W = flap (the engine's `Key` has no mouse buttons) (`TriggerMode::Press`), Esc = pause. |
| `Logger`, `Result`, `ENGINE_ASSERT`, `executableDir()` | Used as they are. |
| **Not used** | `TileAtlas`/`submitTile`, `AnimationSystem`, `CameraSystem` (the view is fixed), `EntityFactory`/archetypes (three entity kinds are built in code), render/animation metadata. |

## Sessions

Two sessions. Session 1 ends with a green build and the whole simulation covered by tests. Session 2 makes it
playable and writes the docs. If Session 1 runs long, its split point is after **1c** (the build is green and the
content is tested).

### Session 1 — Engine blocker, build wiring, simulation `[L]`

**1a. Engine: optional tile sheet (F2).**
- `RenderSystem` holds `std::optional<TileAtlas>`. An empty `tileSheetPath` means no atlas. `submitTile` without
  an atlas logs once and skips the tile, the same way an unknown tile name is handled now. A path that is set but
  fails to load still throws.
- Test in `tests/engine/RenderSystemTests.cpp`: construct with an empty path, then submit a rect and a tile.
- Update `docs/01_architecture/modules/engine-render.md` (and the overview's constructor note if it mentions the
  sheet).

**1b. Build wiring and boundaries.**
- Root CMake: a `flappy` static library (explicit source list). The `Flappy` executable and `copy_flappy_assets`
  moved to 2a (as built), since they need the app layer.
- `tests/CMakeLists.txt`: a `flappy_tests` executable linking only `flappy`.
- `tools/check_engine_boundary.cmake`: also forbid `flappy/` includes.
- `tools/check_layers.cmake`: also forbid `flappy/` includes from `game/`.
- As built: `tools/check_layers.cmake` takes `-DGAME=game|flappy` (one script, two layer tables) and rejects an
  include of the other game in either. A `check_flappy_layers` build target runs it for Flappy.

**1c. Core + content.**
- `flappy/core`: `FlappyConfig` (window, fixed Hz, seed), `Random` (a seeded `std::mt19937` wrapper).
  The RPG's own `Random` sits in `game/`, out of reach, so Flappy gets its own small copy (logged in PROGRESS as an engine
  candidate).
- `flappy/content/FlappyTuning`: gravity, flap impulse, max fall speed, bird size, pipe width, gap
  (start/min), scroll speed (start/max), spawn interval, ramp step (points per level), colours. `fromJson` +
  `validate` (positive sizes, min ≤ start, gap smaller than the playfield). Section `"FlappyTuning"`, one entry
  `"default"`.
- `flappy_assets/tuning.json`. As built: no manifest. The two references (tuning file, font) are fields of
  `FlappyConfig`.
- Tests: parse, defaults, each validator error.

**1d. ECS + domain + session (the simulation).**
- Components (plain structs): `BirdComponent`, `PipeComponent { bool scored; }`, `ShapeComponent { w, h, Color,
  layer }`, `SpawnerComponent { float timer; }`, `GroundComponent`.
- Systems (free functions; as built, all in `ecs/Systems.h/.cpp`, tested in one `SystemsTests.cpp`):
  - `FlapSystem` — a flap intent sets the bird's `vy` to `-flapImpulse` and publishes `Flapped`.
  - `GravitySystem` — `vy += g·dt`, clamped to the max fall speed.
  - engine `VelocityIntegrationSystem` — moves the bird and the pipes.
  - `PipeSpawnSystem` — counts down the timer, spawns a pipe pair (top + bottom entities) with the gap centre
    from the RNG and the gap/speed from the current difficulty.
  - `PipeCleanupSystem` — `collect`s pipes left of the screen and destroys them.
  - `CrashSystem` — bird AABB vs pipes, ground and ceiling → publishes `BirdCrashed` once.
  - `ScoreSystem` — the bird passes a pipe pair's right edge → marks it `scored`, publishes `PipePassed`.
  - `ShapeRenderSystem` — `Position + Shape` → `submitRect` (called from `PlayState::Render`, not scheduled).
- `flappy/events`: `Flapped`, `PipePassed`, `BirdCrashed`.
- `flappy/domain`: `ScoreService` (score, best, `Difficulty difficulty() const`), `Difficulty difficultyFor(int
  score, const FlappyTuning&)` (a pure function: gap and speed per ramp level, clamped to the min/max values),
  `IBestScoreStore` port.
- `flappy/session/FlappySession`: owns the `Registry`, the `SystemScheduler<FlappySessionCtx>` and the
  subscriptions. Holds non-owning references to tuning, `Random`, `EventBus` and `ScoreService` (all owned by
  `FlappyGame`, which outlives every state). Methods: `reset()`, `tick(FrameTime, bool flap)`, `isOver()`.
  Schedule (as built, all FixedUpdate at 120 Hz): `Flap`, `Gravity`, `Scroll`, `PipeSpawn`,
  `VelocityIntegration`, `Score`, `Crash`, `PipeCleanup`. Score runs before Crash, so a pipe passed in the crash step
  still counts. `ScrollSystem` sets every pipe's `vx` each step, so all pipes speed up together.
- Tests: one file per system, `difficultyFor` curve, `ScoreService` (best is kept, the store is called once per
  new best, using a fake store), the session schedule order, and a seeded session run (N steps with no flaps →
  `BirdCrashed` on the ground; a pipe passed → score 1).

**Done when:** Debug + Release build clean. `ctest` passes (engine, game, flappy). All three boundary checks pass
and are shown to fail when a forbidden include is added. RPG smoke test unchanged (the log has no new ERROR).

### Session 2 — States, app, persistence, docs `[M]`

**2a. App.** Root CMake: the `Flappy` executable (`src/flappy_main.cpp`) and `copy_flappy_assets` (copies
`flappy_assets/` and `assets/fonts/Pixfay.otf` next to `Flappy.exe`). `FlappyGame : IGame` (owns `FlappyConfig`, `Random`, `EventBus`, `ScoreService`,
`FileBestScoreStore`). `Config()`: title "Blockwing", 480×720, empty `tileSheetPath`, `assetRoot`. `OnFrameEnd`
dispatches the bus. `FileBestScoreStore` reads and writes `<exe dir>/flappy_best.txt` (a missing or bad file reads
as 0 and logs a warning; a failed write is logged, not fatal). `src/flappy_main.cpp`: `--assets <dir>`,
`--log <path>` (a small parser of its own; the RPG's `LaunchOptions` is game-side, logged as an engine
candidate).

**2b. States.** Each is built through a `FlappyStateFactory`.
- `ReadyState` — the bird bobs, "Press Space". A flap → `Replace(PlayState)`.
- `PlayState` — owns the `FlappySession` (value member). Renders the background, pipes, ground and bird, plus the
  score at the top centre. Esc → `Push(PauseState)`. When the session reports a crash →
  `Push(GameOverState)`.
- `PauseState` — an overlay with a dimmed rect and "Paused". Esc → `Pop`.
- `GameOverState` — an overlay with score, best and "Space to retry". Space → `Pop` + `session.reset()` (through a
  restart callback on `PlayState`, so it doesn't reach into the session). Esc → quit.
- Tests: the state flow, driven through `StateMachine` with a fake renderer (the same approach as
  `StateMachineTests`).
- As built: Ready is an overlay that `PlayState::OnEnter` pushes over the waiting world, so the world is drawn
  behind it and no second world exists. Ready pops and calls `PlayState::start()`. Game over's Space calls
  `PlayState::restart()` and replaces itself with a new Ready. Esc on Ready or Game over quits. Game over ignores
  input for 0.4 s. All four states are in `state/FlappyStates.h/.cpp` with `FlappyStates::make*` factory functions.
  Overlays hold `PlayState &` (it is below them on the stack). The state tests drive `Update` only, through real
  `InputManager` key events, so no renderer is needed.

**2c. Docs (cpp-architecture-docs).**
- `docs/01_architecture/modules/flappy.md` in the module template, with a class diagram, an ownership diagram
  (`Application → FlappyGame → services`, `PlayState → FlappySession → Registry`) and a lifecycle diagram (state
  flow + session reset).
- `docs/03_flappy/ENGINE-REUSE.md`: how the engine is reused (the table above, updated to what was actually built),
  what the engine had to change (1a), and the engine gaps found (candidates for promotion, not done).
- `docs/01_architecture/README.md` index + `project-overview.md`: a second consumer of `engine`, three executables,
  the boundary checks.

**Done when:** as in Session 1, plus a smoke test: run `build-debug\Flappy.exe`. Ready → flap → score goes up →
crash → game over → retry → best is kept after a restart of the exe; Esc pauses. `game.log` has no ERROR. If the
owner can't run it, say which checks were not done.

## Risks and things to watch

- `CollisionComponent::resolve` anchors at centre-bottom. Flappy positions are centre-bottom too, so the render
  rect and the collision box agree. `ShapeRenderSystem` must convert to top-left for `submitRect`.
- `VelocityIntegrationSystem` runs in FixedUpdate here, but in Update in the RPG. That's fine because each session
  owns its schedule; it's worth a line in the docs.
- Restarting with `registry.clear()` invalidates the bird's `EntityID`. The session looks it up again after
  `reset()`.
- The world view: `PlayState` sets a fixed `CameraView` (the playfield) each frame. What `RenderSystem` does
  with no camera set has not been checked; check it in Session 2.
- Pipes spawn off screen to the right. Culling applies only to sprites, not rects, so there's nothing to tune.
