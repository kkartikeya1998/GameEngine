# How Flappy reuses the engine

Flappy ("Blockwing") is a second, unrelated 2D game built on the same `engine` library as the RPG. This page sets out
what it took from the engine unchanged, what it had to add itself, and what the engine had to change. Architecture
detail: [modules/flappy.md](../architecture/modules/flappy.md).

## Size

| | Files | Lines (approx.) |
|---|---|---|
| Engine changes | 3 source files + 1 test | ~30 (26 added, 7 removed, plus the test) |
| Flappy game code (`include/flappy`, `src/flappy`, `src/flappy_main.cpp`) | 23 | ~1,500 (with comments) |
| Flappy tests (`tests/flappy`) | 7 | ~850 |
| Flappy content (`flappy_assets/tuning.json`) | 1 | 32 |

Everything else — window, main loop, timing, ECS, scheduling, events, input, asset loading and validation, resource
loading, draw sorting, logging and error handling — is the engine's.

## What Flappy uses as it is

```mermaid
flowchart LR
    subgraph engine["engine (unchanged except the tile sheet)"]
        App["Application + IGame"]
        SM["StateMachine / IGameState"]
        Clock["GameClock / FrameTime"]
        Sched["SystemScheduler"]
        Reg["Registry + components"]
        VI["VelocityIntegrationSystem"]
        Bus["EventBus"]
        DB["AssetDatabase + ValidationContext"]
        Res["ResourceCache"]
        RS["RenderSystem"]
        In["InputManager + KeyBindings"]
    end
    subgraph flappy["flappy"]
        Game["FlappyGame"]
        States["Play / Ready / Pause / GameOver"]
        Session["FlappySession"]
        Systems["8 systems"]
        Tuning["FlappyTuning"]
        Score["ScoreService"]
    end
    Game -->|implements| App
    States -->|derive from, pushed on| SM
    Session -->|owns| Reg
    Session -->|owns| Sched
    Sched -->|runs at 120 Hz via| Clock
    Session -->|schedules| VI
    Systems -->|query and mutate| Reg
    Systems -->|publish facts| Bus
    Session -->|subscribes| Bus
    Tuning -->|registered section| DB
    States -->|submitRect / submitText| RS
    Game -->|font| Res
    States -->|poll| In
```

| Engine piece | What Flappy gets from it |
|---|---|
| `Application` + `IGame` | The window, the main loop, event pumping, quitting, and the shutdown order (states exit top-down, then the game's services go). `FlappyGame` implements four hooks. |
| `EngineConfig` | Window size and title, frame cap, the fixed step rate (120 Hz) and the asset root, all from the game. |
| `StateMachine` / `IGameState` | Deferred push/pop/replace and overlay rules. Ready, Pause and Game over are overlays that freeze Play and draw on top of it, with no extra code. |
| `GameClock` / `FrameTime` | A fixed step with a spiral-of-death cap. Jump height doesn't depend on the frame rate. |
| `SystemScheduler<Ctx>` | Named, staged system order; the order is pinned by a test (`FlappySessionTests`). |
| `Registry` | Entities and sparse-set component pools; `collect` makes destroying off-screen pipes safe. |
| `PositionComponent`, `VelocityComponent`, `CollisionComponent` | Position, motion and hit boxes for the bird and the pipes. `CollisionComponent::resolve` gives the AABB. |
| `VelocityIntegrationSystem` | All movement. Flappy has no movement system of its own; it only sets velocities. |
| `AABB::intersects` | The crash test. |
| `EventBus` / `Subscription` | `Flapped`, `PipePassed` and `BirdCrashed` facts, delivered at the end of the frame; RAII unsubscribe. |
| `AssetDatabase` + `ValidationContext` | `FlappyTuning` is a section like the RPG's: parse, validate, `file:id: Section: message` errors, one exception listing all of them. |
| `IAssetResolver` / `assets://` | The tuning file and the font are references under Flappy's own asset root. |
| `ResourceCache` | Loads the UI font once and hands out a `FontHandle`. |
| `RenderSystem` | `submitRect` (all game graphics) and `submitText` (score and prompts), sorted by pass, layer and z. `SetCameraView` fixes the view on the playfield. |
| `InputManager` + `KeyBindings` + `ICommand` | Focus-aware key presses, mapped to a `FlappyIntent` per state. |
| `Logger` + `FileSink`, `Result`, `ENGINE_ASSERT`, `EngineException`, `executableDir()` | Used as they are. |

## What Flappy added (game-specific)

| Piece | Why it's in the game, not the engine |
|---|---|
| `BirdComponent`, `PipeComponent`, `SpawnerComponent` | Game concepts. |
| `ShapeComponent` + `ShapeRenderSystem` | A coloured block drawn from a component. Generic enough to promote (see below). |
| `FlapSystem`, `GravitySystem`, `ScrollSystem` | Flappy's physics rules: an impulse, a clamped fall, a shared scroll speed. |
| `PipeSpawnSystem`, `PipeCleanupSystem` | Level generation for this game. |
| `ScoreSystem`, `CrashSystem` | Rules for scoring and losing. |
| `difficultyFor`, `ScoreService`, `IBestScoreStore` | Game rules and persistence behind a port (implemented by `FileBestScoreStore` in `app/`). |
| `FlappySession`, `FlappyContext`, the four states | How this game puts the engine pieces together. |
| `Random`, `FlappyLaunch` | Small copies of things the RPG also has in its own code (see below). |

## What the engine had to change

One blocker: a game without textures could not start. `Application` always built a tile atlas, and `Atlas` throws when
the sheet doesn't load. Now `RenderSystem` holds `std::optional<TileAtlas>`. An empty `EngineConfig::tileSheetPath`
builds none, and `submitTile` then skips and logs once. A sheet that is set but missing still fails startup, so the
RPG behaves exactly as before. (Commit `22354d5`, test in `tests/engine/RenderSystemTests.cpp`.)

The build rules were extended at the same time: `check_engine_boundary` rejects `flappy/` includes as well as
`game/`, and `check_layers` checks both games and rejects an include of one game from the other.

## Engine gaps found (not fixed)

These didn't block Flappy, so Flappy works around them. Each is a candidate for promotion into the engine, now that a
second game shows it is generic.

| Gap | Both games have their own | Suggested engine piece |
|---|---|---|
| No random source | `game/core/Random`, `flappy/core/Random` | `engine/core/Random` (seeded, non-copyable) |
| No launch options | `LaunchOptions`, `FlappyLaunch` | `engine/core/LaunchOptions` with a per-game default asset folder and env var |
| No coloured-shape component | `ShapeComponent` (Flappy only) | `engine/ecs/components/ShapeComponent` + a submit helper |
| No text measuring | Flappy centres text with a width estimate | `RenderSystem::measureText(font, text, size)` through `IRenderer` |
| No mouse buttons in `Key` / `InputManager` | Flappy is keyboard-only | Mouse button press/hold state in `InputManager` |
| No collision query | Flappy loops over pipes; the RPG has its own `SpatialIndex` | Leave in games until a third one needs it |

## What this shows about the engine

- The core loop, ECS, scheduler, event bus, state stack and asset pipeline carried a different genre with no change.
- RPG assumptions were limited to one place, the mandatory tile sheet. Grid tiles are now optional.
- Using the engine's seams (an `IGame`, a session that owns a `Registry` + `SystemScheduler`, facts on the bus, ports
  for I/O) gave Flappy the same testable structure as the RPG: 35 test cases run its simulation, state flow and app
  without a window.
