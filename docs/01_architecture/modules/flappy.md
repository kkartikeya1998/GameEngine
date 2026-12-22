# flappy

Folders: `games/flappy/include/flappy`, `games/flappy/src`, plus `games/flappy/app/main.cpp`, `games/flappy/assets/` and `games/flappy/tests`. A second
game on the same `engine` library: a one-button flapper ("Blockwing") drawn only with flat-coloured rects. It depends
on `engine` alone. It never includes `pokemon_rpg/`, and `pokemon_rpg/` never includes it. Plan and log: [docs/03_flappy/](../../03_flappy/).
How it reuses the engine: [ENGINE-REUSE.md](../../03_flappy/ENGINE-REUSE.md).

## 1. Overview

The player flaps a square bird through gaps between pipe pairs that scroll in from the right. Passing a pair scores a
point. Hitting a pipe, the ground or the ceiling ends the round. Every few points the gap narrows and the scroll speeds
up. The best score is kept in a file next to the executable.

Flappy has the same shape as the RPG, just smaller: an `IGame` that owns the services, a session that owns the
`Registry` and a `SystemScheduler`, and states on the engine's `StateMachine`. There is no `world` layer (no tile maps)
and no `ui` layer (states draw their own text).

## 2. Build structure

- CMake project: the root `PokemonProject` project (not a separate one).
- Targets: `flappy` (static library, all of `games/flappy/src`), `Flappy` (executable, `games/flappy/app/main.cpp`),
  `flappy_tests` (doctest), `copy_flappy_assets` (copies `games/flappy/assets/` as `flappy_assets/` and the RPG's `games/pokemon_rpg/assets/fonts/Pixfay.otf`
  next to `Flappy.exe`), `check_flappy_layers` (layer check).
- Dependencies: `engine` (public). SFML comes only through the engine.
- Layers (checked by `tools/check_layers.cmake -DGAME=flappy` with the table `games/flappy/layers.cmake`; a layer includes only layers to its left):
  `core ← events ← content ← ecs ← domain ← session ← state ← app`. The includes that actually exist:

| Layer | Includes Flappy layers | Includes engine folders |
|---|---|---|
| `core` | none | none (standard library only) |
| `events` | none | none |
| `content` | none | `assets`, `render` (and `external/json.hpp`) |
| `ecs` | `core`, `events`, `content` | `ecs`, `events`, `math`, `physics`, `render`, `utility` |
| `domain` | `content` | none |
| `session` | `core`, `events`, `content`, `ecs`, `domain` | `ecs`, `events`, `time`, `utility` |
| `state` | `core`, `content`, `domain`, `session` | `state`, `input`, `render`, `resources`, `services`, `logging` |
| `app` | `core`, `content`, `domain`, `state` | `core`, `assets`, `events`, `logging`, `utility` |

## 3. Important classes

| Layer | Type | Role |
|---|---|---|
| core | `FlappyConfig`, `Playfield` | Window title, playfield size (= window), fixed rate (120 Hz), seed, content references. |
| app | `engine::Random` | Seeded `std::mt19937` (`uniform`), owned by `FlappyGame`. Not copyable. The engine's since R11. |
| events | `Flapped`, `PipePassed`, `BirdCrashed` | Facts published by systems. |
| content | `FlappyTuning` | Every gameplay number and colour. An `AssetDatabase` section with `fromJson` + `validate`. |
| ecs | `BirdComponent`, `PipeComponent`, `SpawnerComponent`, `ShapeComponent` | Plain structs. Entities also use the engine's `PositionComponent`, `VelocityComponent` and `CollisionComponent`. |
| ecs | `FlapSystem`, `GravitySystem`, `ScrollSystem`, `PipeSpawnSystem`, `PipeCleanupSystem`, `ScoreSystem`, `CrashSystem`, `ShapeRenderSystem` | Free functions over the `Registry`. `GravitySystem` moves the bird, by the engine's `Ballistics::step`; the engine's `VelocityIntegrationSystem` moves the pipes. |
| domain | `ScoreService` | The only code that changes the score and the best score. |
| domain | `IBestScoreStore` | Port: load/save the best score. |
| domain | `difficultyFor` | Pure function: score → gap and scroll speed. |
| session | `FlappySession` | One round: `Registry`, `SystemScheduler<FlappySessionCtx>`, event subscriptions. |
| state | `PlayState`, `ReadyState`, `PauseState`, `GameOverState` | The screens. `PlayState` owns the session; the rest are overlays. |
| app | `FlappyGame` | `IGame`: engine config, asset registration, first state, owns the services. |
| app | `FileBestScoreStore`, `FlappyLaunch` | The port's file implementation; `--assets` / `--log`. |

## 4. Class relationships

```mermaid
classDiagram
    namespace engine {
        class IGame {
            <<interface>>
        }
        class IGameState {
            <<interface>>
        }
        class Application
        class Registry
        class SystemScheduler~FlappySessionCtx~
        class EventBus
    }
    namespace flappy_app {
        class FlappyGame
        class FileBestScoreStore
    }
    namespace flappy_state {
        class PlayState
        class ReadyState
        class PauseState
        class GameOverState
        class FlappyContext
    }
    namespace flappy_session {
        class FlappySession
        class FlappySessionCtx
    }
    namespace flappy_domain {
        class ScoreService
        class IBestScoreStore {
            <<interface>>
        }
    }

    IGame <|.. FlappyGame
    IGameState <|.. PlayState
    IGameState <|.. ReadyState
    IGameState <|.. PauseState
    IGameState <|.. GameOverState
    IBestScoreStore <|.. FileBestScoreStore

    Application "1" *-- "1" IGame : unique_ptr
    FlappyGame "1" *-- "1" EventBus
    FlappyGame "1" *-- "1" FileBestScoreStore
    FlappyGame "1" *-- "1" ScoreService
    ScoreService "1" --> "1" IBestScoreStore : reference

    PlayState "1" *-- "1" FlappySession
    PlayState "1" *-- "1" FlappyContext
    ReadyState "0..1" --> "1" PlayState : reference
    GameOverState "0..1" --> "1" PlayState : reference
    FlappyContext "1..*" --> "1" ScoreService : reference
    FlappyContext "1..*" --> "1" EventBus : reference

    FlappySession "1" *-- "1" Registry
    FlappySession "1" *-- "1" SystemScheduler~FlappySessionCtx~
    FlappySession "1" *-- "1" FlappySessionCtx
    FlappySessionCtx "1" --> "1" Registry : reference
    FlappySession "1" --> "1" ScoreService : reference
    FlappySession "1" ..> "1" EventBus : subscribes
```

Every state holds its own copy of `FlappyContext` (by value), so there is one per live state; all copies refer to the
same services. Ready and Game over exist at most once at a time, above the one `PlayState`. `FlappyContext` also
carries `EngineServices`, `FlappyConfig`, `FlappyTuning`, `Random` and the UI `FontHandle`. `FlappySessionCtx` also
refers to the tuning, the playfield, `Random` and the `EventBus`.

## 5. Ownership model

```mermaid
flowchart TD
    App["Application"] -->|"unique_ptr: owns (first member, destroyed last)"| Game["FlappyGame"]
    App -->|"value: owns"| SM["StateMachine"]
    App -->|"value: owns"| DB["AssetDatabase"]
    Game -->|"contains by value"| Cfg["FlappyConfig"]
    Game -->|"contains by value"| Rnd["Random"]
    Game -->|"contains by value"| Bus["EventBus"]
    Game -->|"contains by value"| Store["FileBestScoreStore"]
    Game -->|"contains by value"| Score["ScoreService"]
    Score -.->|"reference: non-owning"| Store
    SM -->|"unique_ptr: owns"| Play["PlayState"]
    SM -->|"unique_ptr: owns"| Overlay["Ready / Pause / GameOver"]
    Overlay -.->|"reference: non-owning (Ready, GameOver)"| Play
    Play -->|"contains by value"| Sess["FlappySession"]
    Sess -->|"contains by value"| Reg["Registry"]
    Sess -->|"contains by value"| Sched["SystemScheduler"]
    Sess -->|"contains by value"| Subs["SubscriptionSet (RAII)"]
    Subs -.->|"weak_ptr to the bus core: non-owning"| Bus
    Sess -.->|"references: non-owning"| Score
    Sess -.->|"const reference: non-owning"| Tuning["FlappyTuning (in AssetDatabase)"]
    DB -->|"owns"| Tuning
```

- **Services outlive states.** `Application` declares `game_` first, so `FlappyGame` and everything it owns is
  destroyed after the state stack. Every reference a state or session holds into `FlappyGame` is safe for the
  state's whole life.
- **Tuning** lives in the `AssetDatabase`, which is immutable after `finalize()`, so `const FlappyTuning &` stays valid.
- **Overlays refer to `PlayState`.** `ReadyState` and `GameOverState` hold `PlayState &`. They are always above it on
  the stack, and the stack pops and clears from the top down, so `PlayState` outlives them.
- **Subscriptions** are the last member of `FlappySession`, so they unsubscribe before the score reference and the
  registry go. They capture `this` (the session) and hold the bus weakly.
- **`ScoreService → IBestScoreStore`**: `store_` is declared before `score_` in `FlappyGame`.
- **Entities** are owned by the session's `Registry`. `reset()` calls `registry.clear()`, which invalidates every
  `EntityID`. The session sets the bird's id again right after.

## 6. Lifecycle

```mermaid
flowchart TD
    A["main: FlappyLaunch::parse, FileSink, seed from random_device"] --> B["Application(FlappyGame)"]
    B --> C["FlappyGame: ScoreService loads the best (FileBestScoreStore)"]
    C --> D["config(): window 480x720"]
    D --> E["registerAssets: FlappyTuning section + tuning.json, then finalize"]
    E --> F["createInitialState: find tuning, load font, PlayState (session reset)"]
    F --> G["PlayState::onEnter pushes ReadyState"]
    G -->|"Space"| H["Ready pops, PlayState::start: playing"]
    H -->|"Esc"| P["PauseState pushed (Play frozen)"]
    P -->|"Esc"| H
    H -->|"bird crashes"| I["GameOverState pushed, BirdCrashed dispatched: finishRun saves a new best"]
    I -->|"Space after 0.4 s"| J["PlayState::restart (session reset), Replace GameOver with Ready"]
    J --> G2["ReadyState"]
    G2 -->|"Space"| H
    I -->|"Esc"| Q["InputManager::requestQuit"]
    G -->|"Esc"| Q
    Q --> R["Application: StateMachine::clear (onExit top to bottom), destroy states, then FlappyGame"]
```

**One frame while playing.** The diagram separates engine calls from Flappy calls. Before it, `Application` pumps
window events into `InputManager` (not shown). With an overlay on top, `StateMachine::update` stops at the overlay, so
`PlayState` and its session are frozen while it still renders.

```mermaid
sequenceDiagram
    box engine
        participant App as "Application::run"
        participant SM as "StateMachine"
        participant Sched as "SystemScheduler"
        participant VI as "VelocityIntegrationSystem"
        participant Bus as "EventBus"
        participant RS as "RenderSystem"
    end
    box flappy
        participant Play as "PlayState"
        participant Sess as "FlappySession"
        participant Sys as "Flappy systems"
        participant Game as "FlappyGame"
        participant Score as "ScoreService"
    end

    App->>SM: update(frameTime)
    SM->>Play: update(frameTime)
    Play->>Play: input_.poll(input) returns FlappyIntent
    Play->>Sess: tick(frameTime, flap)
    Sess->>Score: score() for difficultyFor
    Sess->>Sched: runFrame(ctx_, frameTime)
    loop fixedSteps times, fixedDt = 1/120 s
        Sched->>Sys: Flap, Gravity, Scroll, PipeSpawn
        Sched->>VI: update(registry, fixedDt)
        Sched->>Sys: Score, Crash, PipeCleanup
        Sys->>Bus: publish Flapped, PipePassed or BirdCrashed (queued)
    end
    Play->>SM: push(GameOverState) once the bird is dead (queued)
    SM->>SM: apply queued stack operations
    App->>Game: onFrameEnd(frameTime)
    Game->>Bus: dispatch()
    Bus->>Sess: PipePassed and BirdCrashed handlers
    Sess->>Score: addPoint() or finishRun()
    App->>SM: render(renderSystem, frameTime)
    SM->>RS: beginFrame()
    SM->>Play: render
    Play->>RS: setCameraView(fixed playfield view)
    Play->>RS: submitRect per Position + Shape entity
    Play->>RS: submitText(score)
    SM->>RS: endFrame() sorts and draws
```

`FlappySession::tick` runs the schedule, every system in FixedUpdate (120 Hz, as many steps as the frame needs, at
most `maxFixedSteps` = 5):

| # | System | Does |
|---|---|---|
| 1 | `Flap` | A pending press sets `vy = -flapSpeed`, publishes `Flapped`. Consumed in the first step. |
| 2 | `Gravity` | `engine::Ballistics::step`: `vy += g·dt`, clamped, and moves the bird by the average of the old and the new `vy` (D236). Live birds only. |
| 3 | `Scroll` | Every pipe's `vx = -speed` (0 after a crash). |
| 4 | `PipeSpawn` | One pair per `pipeSpacing` scrolled; the gap centre from `Random`. |
| 5 | `VelocityIntegration` | Engine system: moves the pipes. The bird is left out (`update<BirdComponent>`), or it would move twice. |
| 6 | `Score` | Bird centre past a bottom pipe's right edge: `scored`, publishes `PipePassed`. |
| 7 | `Crash` | Ground, ceiling or pipe overlap (`engine::Boxes::boxOf`): bird dead, publishes `BirdCrashed` once. |
| 8 | `PipeCleanup` | Destroys pipes fully left of the screen (`collect`, then `destroy`). |

Then `FlappyGame::onFrameEnd` dispatches the bus: the session's subscriptions call `ScoreService::addPoint` /
`finishRun`. Then `StateMachine::render`: `PlayState` sets the fixed playfield view and submits every
`Position + Shape` as a rect, then the score text. Overlays draw their dimming rect and text on top.
`Application::run` calls `onFrameEnd` between `states_.update` and `states_.render`
(`engine/src/core/Application.cpp:92-94`).

## 7. Other architectural considerations

- **Events and commands.** Systems only publish facts; they never touch the score. The session turns facts into
  `ScoreService` calls; `FlappySession::reset` calls `startRun` directly (a command). The bus is dispatched after the
  states update and **before** they render, so the score drawn in a frame already includes the pipes passed in that
  frame. What lags is the difficulty: `tick` reads the score once, before the fixed steps, so a point scored in this
  frame changes the gap and speed from the next frame on.
- **`Flapped` has no subscriber.** `FlapSystem` publishes it, but only the tests subscribe, so the bus drops it at
  dispatch. It is a hook for sound or effects.
- **Score before Crash.** A pair passed in the step the bird crashes still counts. `ScoreService` ignores points that
  arrive after `finishRun`.
- **Input.** All states use the engine's `KeyBindings<FlappyIntent>` with press triggers (Space/Up/W = flap,
  Esc = back). A press that pushes an overlay can't reach it the same frame (stack operations are deferred).
  `GameOverState` also ignores input for 0.4 s, so a flap mashed at the crash doesn't restart at once.
- **No textures.** Everything is drawn with `submitRect`. Culling applies only to sprites, never to rects, so a pipe pair spawned just right of the
  screen is still submitted and drawn off screen. With at most a few pairs alive, that costs little.
- **No camera.** The default `CameraView` is all zeros, and the world pass would use a zero-size view, so
  `PlayState::render` sets the fixed playfield view every frame.
- **Fixed-step cap.** Flappy keeps `maxFixedSteps` = 5, which is 41.7 ms of simulation a frame at 120 Hz. Below about
  24 fps the game slows down rather than skipping ahead.
- **Positions are centre-bottom**, like `CollisionComponent::resolve`. `ShapeRenderSystem` converts to top-left for
  `submitRect`, so the drawn block and the collision box are the same rectangle.
- **Text centring is estimated** (character count × 0.6 × size, `kGlyphWidth`). The engine can measure text
  (`RenderSystem::textWidth`), but Flappy doesn't use it.
- **Keyboard only.** It binds no mouse button.

## 8. Source references

| Topic | File |
|---|---|
| Bootstrap, config, bus dispatch | `games/flappy/src/app/FlappyApp.cpp` (`FlappyGame::config` line 100, `onFrameEnd` line 130) |
| Service ownership order | `games/flappy/include/flappy/app/FlappyGame.h` (lines 41–46) |
| `game_` declared first, `onFrameEnd` before `render` (engine) | `engine/include/engine/core/Application.h` (line 62), `engine/src/core/Application.cpp` (lines 92–94) |
| Session members and their order | `games/flappy/include/flappy/session/FlappySession.h` (lines 73–78) |
| Schedule, subscriptions, reset | `games/flappy/src/session/FlappySession.cpp` (`buildFlappySchedule` line 35, subscriptions lines 76–77, `reset` line 86) |
| Systems | `games/flappy/src/ecs/Systems.cpp` |
| States and stack operations | `games/flappy/include/flappy/state/FlappyStates.h`, `games/flappy/src/state/FlappyStates.cpp` (`PlayState::onEnter` line 85, fixed view line 114) |
| Tuning parse and validation | `games/flappy/src/content/FlappyTuning.cpp`, `games/flappy/assets/tuning.json` |
| Layer check | `tools/check_layers.cmake`, table `games/flappy/layers.cmake` |
| Entry point | `games/flappy/app/main.cpp` |

## 9. Unknowns and limitations

- The window's contents and the feel of the game (jump height, speed, ramp) have not been checked by eye in the
  sessions that built it. Only startup was run.
- `Registry::clear()` logs at INFO on every restart. Fine at that rate, but it is noise.
- `FlappyContext` is copied into each state. It holds only references and a handle, so the copies can't diverge.
- That a zero-size world view draws nothing is recorded from a Session 2 run (`docs/03_flappy/PROGRESS.md`); the code
  shows the zero-size view, but it was not re-run for these docs.
- The code comment in `games/flappy/include/flappy/session/FlappySession.h` names a `FlappySchedule.cpp`; the schedule is in
  `games/flappy/src/session/FlappySession.cpp` (`buildFlappySchedule`). The comment is stale; the code is not changed here.
