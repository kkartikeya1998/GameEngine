# How Flappy reuses the engine

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Flappy (window title "Blockwing") is a second, unrelated 2D game built on the same `engine` static library as the
RPG: a one-button flapper drawn only with flat-coloured rectangles. This page answers two questions:

1. **What does Flappy take from the engine, and how?** (§2 to §4)
2. **What did Flappy write itself, and why does each part belong in the game?** (§5), plus what the engine itself had
   to change (§7) and the gaps Flappy worked around (§8).

§6 compares how the RPG and Flappy plug into the same seams. The architecture of Flappy itself (class, ownership and
lifecycle diagrams, one frame) is on the module page [modules/flappy.md](../01_architecture/modules/flappy.md).

Everything here was checked against the code on the `flappy` branch at 84892f2. Items marked **observed** describe the
code. Items marked **recommendation** are suggestions for the owner, not decisions.

## 1. In short

- Flappy is an `IGame` that `Application` runs. Everything around the game rules comes from the engine: the window,
  main loop, fixed-step clock, state stack, ECS and its scheduler, event bus, input bindings, asset loading and
  validation, font loading, draw sorting and logging.
- Flappy writes only its rules: 4 components, 8 systems of its own (7 scheduled + 1 render helper), 3 events, one
  content section, the score and difficulty rules, a file store for the best score, 4 states and the bootstrap.
- Movement is the engine's `VelocityIntegrationSystem`. Flappy's systems only set velocities.
- The engine changed in one place: the tile sheet became optional (§7). That was the only blocker.
- Seven gaps were worked around, not fixed (§8). Four of them (random source, launch options, coloured shapes, text
  measuring) are now duplicated or estimated in game code and are candidates for the engine.

## 2. Size (recounted)

| | Files | Lines | Notes |
|---|---|---|---|
| Engine change (commit 86cc722) | 3 source + 1 test | +26 / −7 in source, +21 in the test | `EngineConfig.h`, `RenderSystem.h`, `RenderSystem.cpp`; 1 test case in `RenderSystemTests.cpp` |
| Flappy game code: `include/flappy` (16 headers), `src/flappy` (6 sources), `src/flappy_main.cpp` | 23 | 1,495 (1,105 without blank and comment-only lines) | |
| Flappy tests: `tests/flappy` | 7 | 847 | 35 test cases |
| Flappy content: `flappy_assets/tuning.json` | 1 | 32 | The UI font is copied from the RPG's `assets/fonts/` at build time |

Counted with `wc -l` and `grep -c TEST_CASE`. The build wiring (root `CMakeLists.txt`, `tests/CMakeLists.txt`,
`tools/check_layers.cmake`, `tools/check_engine_boundary.cmake`) is not counted above.

## 3. Reuse map

How each engine piece is used:

- **Unchanged**: Flappy calls it as it is, with no game type involved.
- **Configured**: Flappy only hands it data (a config struct, a file, a parser function).
- **Extended**: Flappy implements an engine interface, or instantiates an engine template with its own type.

Line numbers are for the `flappy` branch at 84892f2.

### 3.1 Application, states and time

| Engine piece | What it provides | Flappy call site | How |
|---|---|---|---|
| `Application` | Window, main loop, event pumping, quit, shutdown order. Declares `game_` first, so the game's services outlive every state (`engine/include/engine/core/Application.h:75`) | `src/flappy_main.cpp:29` (`Application app(std::make_unique<FlappyGame>(...))`), `:31` (`app.Run()`) | Unchanged |
| `IGame` | The five hooks `Application` calls: `Config`, `RegisterAssets`, `CreateInitialState`, `OnFrameEnd`, `OnShutdown` | `include/flappy/app/FlappyGame.h:23` (`FlappyGame final : public IGame`). Flappy overrides the first four; `OnShutdown` keeps the empty default | Extended |
| `EngineConfig` | Window size and title, frame cap, fixed rate, tile sheet, asset root | `src/flappy/app/FlappyApp.cpp:88-99`: 480×720, "Blockwing", 60 fps cap, `fixedHz` 120, `tileSheetPath.clear()` (`:96`), `assetRoot` | Configured |
| `EngineServices` | Non-owning bundle: input, assets, state stack, clock, resources | Received in `FlappyApp.cpp:109`, embedded in `FlappyContext` (`include/flappy/state/FlappyContext.h:20`) | Unchanged |
| `StateMachine` | Deferred `Push` / `Pop` / `Replace`, overlay rules, `Clear` top-down at shutdown | `src/flappy/state/FlappyStates.cpp:74` (Ready from `PlayState::OnEnter`), `:82` (Pause), `:92` (Game over), `:133` and `:154` (`Pop`), `:185` (`Replace`) | Unchanged |
| `IGameState` | `OnEnter`/`OnExit`/`Update`/`Render`; default blocking freezes the state below and lets it render | `include/flappy/state/FlappyStates.h:25`, `:49`, `:65`, `:78` (four states). None overrides `BlocksUpdateBelow` / `BlocksRenderBelow` | Extended |
| `GameClock` / `FrameTime` | Fixed steps (`fixedSteps`, `fixedDt`) with at most `maxFixedSteps` (default 5) a frame | Built by `Application` from `fixedHz = 120`. Flappy reads `FrameTime` in `FlappySession::tick` (`src/flappy/session/FlappySession.cpp:105`) and `GameOverState::Update` (`FlappyStates.cpp:172`) | Configured |

### 3.2 ECS

| Engine piece | What it provides | Flappy call site | How |
|---|---|---|---|
| `Registry` | Entities, sparse-set pools, `each`, `collect`, `clear` | Value member of `FlappySession` (`include/flappy/session/FlappySession.h:69`). `clear` + `create`/`add` in `reset` (`FlappySession.cpp:73-98`). `each` in `src/flappy/ecs/Systems.cpp:47`, `:58`, `:147`, `:172`, `:195`. `collect` before adding or destroying (`:98`, `:124`) | Unchanged |
| `SystemScheduler<Ctx>` | Named, staged system order; `order()` for tests | `SystemScheduler<FlappySessionCtx>` member (`FlappySession.h:73`), 8 `add` calls (`FlappySession.cpp:23-51`), `runFrame` (`:109`). Order pinned in `tests/flappy/FlappySessionTests.cpp:51-59` | Extended (own `Ctx`) |
| `PositionComponent`, `VelocityComponent`, `CollisionComponent` | Position, motion, box; `CollisionComponent::resolve` gives the AABB from a centre-bottom position | Bird `FlappySession.cpp:89-91`, pipes `Systems.cpp:84-86`, `resolve` through `Boxes::boxOf` | Unchanged |
| `VelocityIntegrationSystem` | `pos += vel · dt` for every Position + Velocity entity | `FlappySession.cpp:44-45`, `update<>()` with no exclusions. It is the only thing that moves the bird and the pipes | Unchanged |
| `AABB` | `intersects` | `CrashSystem::detect`, `Systems.cpp:182` | Unchanged |
| `Boxes` (physics PH03) | `boxOf`: an entity's collider in the world, none without one | `CrashSystem::detect`, `Systems.cpp:168`, `:182`, in place of Flappy's own | Unchanged |

### 3.3 Events, input, assets, rendering, support

| Engine piece | What it provides | Flappy call site | How |
|---|---|---|---|
| `EventBus` / `Subscription` | Queued typed facts, dispatched by the owner; RAII unsubscribe | Owned by `FlappyGame` (`FlappyGame.h:42`). `publish` at `Systems.cpp:41`, `:153`, `:190`. `subscribe` at `FlappySession.cpp:60-61`, kept in `subs_` (`FlappySession.h:74`). `dispatch` in `OnFrameEnd` (`FlappyApp.cpp:121`) | Extended (own event types) |
| `InputManager` | Focus-aware key state from window events; `RequestQuit` | `KeyBindings::poll(ctx.engine.input)` in every state; `RequestQuit` at `FlappyStates.cpp:128`, `:179` | Unchanged |
| `KeyBindings<Ctx>` / `ICommand<Ctx>` / `TriggerMode` | Key → command, press or hold | `KeyBindings<FlappyIntent>`, `FlapCommand` and `BackCommand` (`FlappyStates.cpp:14-24`), bound as presses (`:53-60`) | Extended |
| `AssetDatabase` | Sections with parser and validator, file loading, `finalize`, `find` | `registerSection<FlappyTuning>` (`FlappyApp.cpp:103`), `loadFile` with `JsonMetadataSource` (`:104-105`), `find` (`:111`) | Extended (own section) |
| `ValidationContext` | Collects errors as `file:id: Section: message`; `finalize` throws once with all of them | `FlappyTuning::validate` (`src/flappy/content/FlappyTuning.cpp:76-100`) | Unchanged |
| `IAssetResolver` / `FileSystemAssetResolver` | `assets://x` → a path under `EngineConfig::assetRoot` | `assets.resolver().resolve(config_.tuningFile)` (`FlappyApp.cpp:105`); the font reference is resolved by the cache | Unchanged |
| `ResourceCache` / `FontHandle` | Loads a font once, hands out a handle | `engine.resources.font(config_.uiFont)` (`FlappyApp.cpp:115`), kept in `FlappyContext::font` | Unchanged |
| `RenderSystem` | `submitRect`, `submitText`, `SetCameraView`, `viewportSize`; sorted by pass, layer, z | World rects: `ShapeRenderSystem::submit` (`Systems.cpp:199`). Screen rect: `dim` (`FlappyStates.cpp:42`). Text: `centredText` (`:36`). Fixed view every frame: `PlayState::Render` (`:100`) | Unchanged |
| `Color`, `RenderLayer` | Colour and draw-layer types | `ShapeComponent` (`include/flappy/ecs/Components.h:36-37`), `FlappyTuning` colours | Unchanged |
| `Logger`, `FileSink` | Logging to a file | `Logger::AddSink` (`src/flappy_main.cpp:24`); `LOG_INFO` / `LOG_WARNING` / `LOG_FATAL` in `FlappyApp.cpp` and `flappy_main.cpp` | Unchanged |
| `Result<T, E>` | Expected failures without exceptions | `FlappyLaunch::parse` (`include/flappy/app/FlappyLaunch.h:25`) | Unchanged |
| `AssetLoadException` | Startup failure on bad content | `FlappyApp.cpp:113` (no `"default"` tuning entry) | Unchanged |
| `executableDir()` | The executable's folder | `flappy_main.cpp:17` | Unchanged |

Flappy uses `ENGINE_ASSERT` and `EngineException` only indirectly, through engine code; it does not call them itself.

### 3.4 The same picture as a graph

Arrows go from Flappy to the engine piece it uses. Labels say how.

```mermaid
flowchart LR
    subgraph engine["engine"]
        App["Application"]
        IG["IGame"]
        SM["StateMachine"]
        IGS["IGameState"]
        Sched["SystemScheduler"]
        Reg["Registry"]
        VI["VelocityIntegrationSystem"]
        Bus["EventBus"]
        DB["AssetDatabase"]
        Res["ResourceCache"]
        RS["RenderSystem"]
        KB["KeyBindings"]
    end
    subgraph flappy["flappy"]
        Main["flappy_main"]
        Game["FlappyGame"]
        States["PlayState, ReadyState, PauseState, GameOverState"]
        Session["FlappySession"]
        Systems["Flappy systems"]
        Tuning["FlappyTuning"]
    end
    Main -->|"constructs and runs"| App
    Game -->|"implements"| IG
    Game -->|"owns, dispatches"| Bus
    Game -->|"registers section"| DB
    Game -->|"loads font"| Res
    States -->|"implement"| IGS
    States -->|"push, pop, replace"| SM
    States -->|"poll"| KB
    States -->|"submitRect, submitText, SetCameraView"| RS
    Session -->|"owns"| Reg
    Session -->|"owns, runs"| Sched
    Session -->|"schedules"| VI
    Session -->|"subscribes"| Bus
    Systems -->|"query and mutate"| Reg
    Systems -->|"publish"| Bus
    Tuning -->|"parsed and validated by"| DB
```

## 4. Engine pieces Flappy does not use

| Engine piece | Why Flappy doesn't need it |
|---|---|
| `TileAtlas` / `RenderSystem::submitTile` | There are no grid tiles. `tileSheetPath` is empty, so no atlas is built (§7) |
| `RenderSystem::submit` (sprites), `SpriteAssetComponent`, `SpriteFrameComponent`, `ResourceCache::texture` | Nothing is textured: every object is a `submitRect` |
| `AnimationSystem`, `AnimationComponent` | Nothing animates. Motion is velocity only |
| `CameraSystem`, `CameraComponent` | The view never moves: world space is the playfield. `PlayState` sets one fixed `CameraView` instead |
| `DirectionSystem`, `DirectionComponent` | The bird has no facing |
| `EntityFactory` and archetypes | Three entity kinds (bird, pipe, static block) are built in code in `FlappySession::reset` and `PipeSpawnSystem::spawnPair`. A data-driven factory would add a content format for three fixed shapes |
| The engine's `Render`, `Collision` and `Animation` metadata sections | No content uses them. `AssetDatabase` still registers them (`engine/src/assets/AssetDatabase.cpp:54-67`); they stay empty |
| A content manifest | Flappy loads one file. `FlappyConfig` names the tuning file and the font (`include/flappy/core/FlappyConfig.h:29-30`). (The manifest is RPG code, not engine code) |
| `KeyBindings` hold triggers, `InputManager::MousePosition` | Every input is a press. There is no mouse input (§8) |
| `GameClock` read directly (`EngineServices::clock`) | `FrameTime` passed to `Update` is enough |

## 5. What Flappy implements itself

Each item gives one reason it is game code. Grouped by Flappy's layers (`core ← events ← content ← ecs ← domain ←
session ← state ← app`, checked by `tools/check_layers.cmake -DGAME=flappy`).

### core

| Type | Why it is game code |
|---|---|
| `FlappyConfig`, `Playfield` | Flappy's own startup values (title, 480×720 playfield, 120 Hz, seed, file names). The engine receives them as `EngineConfig` |
| `Random` | **Workaround.** The engine has no random source and the RPG's is out of reach (`game/core`). A 30-line copy (§8) |

### events

| Type | Why it is game code |
|---|---|
| `Flapped`, `PipePassed`, `BirdCrashed` (+ `CrashCause`) | Facts about this game's rules. The engine only carries them. **Observed:** `Flapped` is published but nothing subscribes to it outside the tests, so the bus drops it at dispatch. It is a hook for sound or effects |

### content

| Type | Why it is game code |
|---|---|
| `FlappyTuning` (`fromJson`, `validate`) | Every gameplay number and colour, and the rules that make them valid (`gapMin > birdSize`, `min ≤ start`). Only the section mechanism is the engine's |

### ecs

| Type | Why it is game code |
|---|---|
| `BirdComponent`, `PipeComponent`, `SpawnerComponent` | Game concepts: alive flag, top/bottom and scored flags, distance to the next pair |
| `ShapeComponent` | A coloured block. **Generic**, kept in the game because of F2 (fix blockers only). Candidate (§8) |
| `FlapSystem`, `GravitySystem` | The bird's physics: a flap sets an upward speed, gravity accelerates to a clamped fall speed |
| `ScrollSystem` | Sets every pipe's `vx` from the current difficulty, so all pipes speed up together |
| `PipeSpawnSystem`, `PipeCleanupSystem` | Level generation: a pair per `pipeSpacing` scrolled, random gap centre; destroy pipes that left the screen |
| `ScoreSystem`, `CrashSystem` | Scoring and losing rules. `CrashSystem` loops over the pipes, with the engine's `Boxes::boxOf` and `AABB::intersects`; the engine has no collision query |
| `ShapeRenderSystem` | Submits every `Position + Shape` as a rect, converting centre-bottom to top-left. Not scheduled: `PlayState::Render` calls it through `FlappySession::render`. **Generic**, candidate with `ShapeComponent` |

### domain

| Type | Why it is game code |
|---|---|
| `difficultyFor`, `Difficulty` | The difficulty curve: score → gap and scroll speed |
| `ScoreService` | The only code that changes the score and the best score. Commands: `startRun` (from `FlappySession::reset`), `addPoint`, `finishRun` (from the bus subscriptions) |
| `IBestScoreStore` | Port, so the domain doesn't touch files and tests use a fake |

### session

| Type | Why it is game code |
|---|---|
| `FlappySession`, `FlappySessionCtx`, `buildFlappySchedule` | How this game assembles the engine pieces: one `Registry`, one `SystemScheduler<FlappySessionCtx>` with 8 fixed-step systems, and two subscriptions that turn facts into `ScoreService` calls |

### state

| Type | Why it is game code |
|---|---|
| `PlayState`, `ReadyState`, `PauseState`, `GameOverState` | This game's screens and flow. Ready and Game over hold `PlayState &` to start or restart the round |
| `FlappyContext` | What every state gets: `EngineServices` plus Flappy's services (same pattern as the RPG's `GameContext`) |
| `FlappyIntent`, `FlappyInput::bindDefaults`, `FlapCommand`, `BackCommand` | Flappy's keys (Space / Up / W = flap, Esc = back) |
| `centredText`, `dim` (file-local helpers) | Layout. `centredText` estimates the text width (characters × 0.6 × size) because the engine can't measure text (§8) |

### app

| Type | Why it is game code |
|---|---|
| `FlappyGame` | The `IGame`: Flappy's config, its asset section, its first state, and the owner of its services |
| `FileBestScoreStore` | The port's file implementation (`<exe dir>/flappy_best.txt`) |
| `FlappyLaunch` | **Workaround.** `--assets` / `--log` parsing with Flappy's defaults. The RPG has its own `LaunchOptions` in `game/app`; the engine has none (§8) |
| `main` (`src/flappy_main.cpp`) | Parses options, adds the file log sink, seeds from `std::random_device`, runs `Application` |

## 6. The RPG and Flappy on the same seams

| Seam | RPG | Flappy |
|---|---|---|
| `IGame` | `PokemonGame` (`src/game/app/PokemonGame.cpp`). `Config` sets the tile sheet and tile size from the manifest, keeps the default 60 Hz. `CreateInitialState` also link-checks the maps (`MapLinks::checkAll`) | `FlappyGame`. `Config` clears the tile sheet, sets 120 Hz. No link phase |
| Bus dispatch | `OnFrameEnd` → `events_.dispatch()` (`PokemonGame.cpp:40-43`) | The same (`FlappyApp.cpp:119-122`) |
| Services owned by the game | `GameConfig`, `ContentManifest`, `Random`, `EventBus` | `FlappyConfig`, `Random`, `EventBus`, `FileBestScoreStore`, `ScoreService` |
| Context handed to states | `GameContext` (`include/game/core/GameContext.h:17`): `EngineServices` + game services | `FlappyContext`: the same idea, plus the tuning and the font handle |
| Who owns the session | `GameplayState` holds `std::unique_ptr<GameSession>` (`include/game/state/GameplayState.h:37`) | `PlayState` holds `FlappySession` by value |
| Registry | Inside `World` (`include/game/world/World.h:30`), owned by `GameSession`; cleared on every map load | Direct member of `FlappySession`; cleared on every restart |
| Scheduler | `SystemScheduler<SessionContext>` with 15 systems in 4 stages (`src/game/session/SessionSchedule.cpp:104-143`) | `SystemScheduler<FlappySessionCtx>` with 8 systems, all in `FixedUpdate` |
| `VelocityIntegrationSystem` | `FixedUpdate`, excluding entities with `MovementStateComponent` (moved with collision by the game) | `FixedUpdate`, no exclusions: it moves everything |
| Event subscriptions | In domain services, for example `InteractionDirector` (`src/game/domain/interaction/InteractionDirector.cpp:19-21`) | In the session (`FlappySession.cpp:60-61`) |
| Port | `IInteractionPresenter` (domain), implemented on the state stack by `StateStackPresenter` (state) | `IBestScoreStore` (domain), implemented by `FileBestScoreStore` (app: it is file I/O, not UI) |
| States | `GameplayState` + overlays (`PauseState`, `DialogueState`, `InventoryState`) built through `StateFactory`; overlays get services, never the `Registry` | `PlayState` + three overlays built through `FlappyStates::make*`; two overlays hold `PlayState &` |
| Asset sections | Several game sections (items, interactions, animation sets) plus the engine's, from files listed in `assets/manifest.json` (`GameAssets::registerAndLoad`) | One section, `FlappyTuning`, from one file named in `FlappyConfig`. No manifest |
| Camera | `CameraSystem` in `Presentation`, following the player | Fixed view set in `PlayState::Render` |

## 7. What the engine had to change

**Observed.** One change, commit 86cc722. It was the only blocker under decision F2 (fix blockers only).

**Since then (A05 of the [asset plan](../04_assets/PLAN.md)):** the engine has no tile sheet at all. `tileSheetPath` and the
optional atlas described here and in §1 to §6 are gone, and Flappy no longer clears the path.
A09 also deleted `TileAtlas`, `EntityFactory`, the archetypes and the engine's `Render`, `Collision` and `Animation`
sections, which §4 lists as unused. The RPG has no file list any more: it finds its files by folder.

- **Why it blocked.** `RenderSystem` held a `TileAtlas` by value, and its constructor always built it from
  `EngineConfig::tileSheetPath`. `Atlas` throws when the sheet doesn't load, so a game with no tile sheet could not
  start.
- **What changed.** `RenderSystem` now holds `std::optional<TileAtlas>` (`engine/include/engine/render/RenderSystem.h:122`).
  The constructor builds it only when the path is non-empty (`engine/src/render/RenderSystem.cpp:18-19`).
  `submitTile` with no atlas logs one ERROR and skips the tile (`:90-98`). `EngineConfig` documents that an empty
  path means no atlas.
- **How the RPG keeps its behaviour.** The RPG always sets `tileSheetPath` from its manifest (`PokemonGame.cpp:30`), so
  it still gets an atlas, and a set path that fails to load still throws at startup as before.
- **Test.** `tests/engine/RenderSystemTests.cpp`, "no tile sheet: nothing is loaded, tiles are skipped, other draws
  still work".

In the same commit the build rules learned about the second game: `check_engine_boundary` rejects `flappy/` includes
in the engine, and `tools/check_layers.cmake` takes `-DGAME=game|flappy`, checks each game's layer table and rejects an
include of one game from the other.

## 8. Engine gaps Flappy worked around

Each gap is **observed** in the code. The suggested API is a **recommendation** only; none of it exists.

| Gap | What Flappy does instead | Suggested engine API (recommendation) |
|---|---|---|
| No random source in the engine | Own `Random` (`include/flappy/core/Random.h`), a copy of the RPG's idea in `game/core` | `engine/core/Random`: seeded `std::mt19937`, non-copyable, `uniform(lo, hi)` for float and int. Both games would delete their copy |
| No launch-option parsing | Own `FlappyLaunch` (`--assets`, `--log`, defaults next to the exe); the RPG has `LaunchOptions` | `engine/core/LaunchOptions::parse(args, exeDir, Defaults{assetDir, logFile, envVar})` returning `Result<LaunchOptions, std::string>` |
| No coloured-shape component or render step | `ShapeComponent` + `ShapeRenderSystem` | `engine/ecs/components/ShapeComponent` (size, colour, layer, z, anchor) and `ShapeRenderSystem::submit(const Registry &, RenderSystem &)`, next to the sprite path |
| No text measuring | `centredText` estimates width as characters × 0.6 × size | `Vec2f RenderSystem::measureText(FontHandle, std::string_view, unsigned size) const`, through a new `IRenderer` call. Fake renderers in tests would need it too |
| No mouse buttons (`Key` has none, `WindowEvent` has no button events) | Keyboard-only flap | `WindowEvent::MouseButtonPressed/Released`, `InputManager::WasMouseButtonPressed(MouseButton)`, and a way for `KeyBindings` to bind them |
| No camera set means a zero-size world view | `PlayState::Render` sets the fixed playfield view every frame | When no camera is set (`!Culling::hasView`), `RenderSystem::endFrame` uses the viewport as the world view |
| No collision query (only `Boxes::boxOf` and `AABB::intersects`) | `CrashSystem` loops over the pipes; the RPG has its own `SpatialIndex` | Leave in the games until a third one needs it |

About the camera gap: the code passes the default `CameraView` (all zeros, `engine/include/engine/render/CameraView.h`)
to `SFMLRenderer::beginWorldView`, which builds an `sf::View` of size 0. That nothing is drawn then was observed in
Session 2 (`PROGRESS.md`); it was not re-run for this page.

Smaller observations, not gaps:

- `Registry::clear()` logs at INFO (`engine/include/engine/ecs/Registry.h:57`), once per Flappy restart. Harmless at
  that rate. **Recommendation:** DEBUG.
- Flappy keeps the default `maxFixedSteps = 5`. At 120 Hz that is 41.7 ms of simulation per frame, so the game slows
  down below about 24 fps instead of jumping. Whether that is wanted is a tuning question for Flappy, not an engine
  gap.

## 9. What this shows about the engine

**Observed:**

- The main loop, fixed-step clock, ECS, scheduler, event bus, state stack, input bindings and asset pipeline carried
  a different genre without a change.
- The one RPG assumption that blocked a second game was the mandatory tile sheet.
- Using the same seams as the RPG (an `IGame`, a session that owns a `Registry` and a `SystemScheduler`, facts on the
  bus, a port for I/O) let Flappy test its simulation, state flow, content and app without a window: 35 test cases.

**Recommendations** (for the owner to decide):

- Promote `Random` and launch options first: both games already carry a copy.
- Promote `ShapeComponent` + `ShapeRenderSystem` and add `measureText` if a third game or the RPG's UI would use them.
- Default the world view to the viewport, so a game without a camera draws without extra code.
