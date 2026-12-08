# engine-core

Folders: `engine/include/engine/{core,state,time,services}`, `engine/src/core`.

## 1. Overview

The application shell. `Application` owns every engine subsystem and drives the frame loop. A game plugs in through
`IGame`. Game screens are `IGameState`s on a `StateMachine` stack. `GameClock` turns wall time into a `FrameTime`
with a fixed-step count. `EngineServices` is the bundle of references a state gets.

## 2. Important types

| Type | Role |
|---|---|
| `Application` | Owns the game, config, asset database, resource cache, input, state stack, renderer and clock. `Run()` is the main loop. |
| `IGame` | What a game supplies: `Config`, `RegisterAssets`, `CreateInitialState`, `OnFrameEnd`, `OnShutdown`. |
| `EngineConfig` | Window size and title, frame cap, `fixedHz`, `maxFixedSteps`, tile size, tile sheet path (optional: empty = no grid tiles), asset root. |
| `EngineServices` | Non-owning references: `InputManager`, `const AssetDatabase`, `StateMachine<IGameState>`, `GameClock`, `ResourceCache`. Cheap to copy. |
| `StateMachine<State>` | A stack of `unique_ptr<State>`. Push/Pop/Replace are queued and applied at the end of `Update`. |
| `IGameState` | `OnEnter`, `OnExit`, `Update(const FrameTime&)`, `Render(RenderSystem&, const FrameTime&)`, `BlocksUpdateBelow` (default true), `BlocksRenderBelow` (default false). |
| `GameClock` | Clamps the raw delta to 0.25 s, scales it, and takes whole fixed steps out of an accumulator (at most `maxFixedSteps`, extra steps dropped). |
| `FrameTime` | `dt`, `fixedDt`, `fixedSteps`, `alpha`, `total`, `frame`. |

## 3. Class relationships

```mermaid
classDiagram
    class Application {
        +Application(unique_ptr~IGame~)
        +Run() int
        -Services() EngineServices
        -Shutdown()
    }
    class IGame {
        <<interface>>
        +Config() EngineConfig
        +RegisterAssets(AssetDatabase)
        +CreateInitialState(EngineServices) unique_ptr~IGameState~
        +OnFrameEnd(FrameTime)
        +OnShutdown()
    }
    class StateMachine~State~ {
        +Push(unique_ptr~State~)
        +Pop()
        +Replace(unique_ptr~State~)
        +Update(FrameTime)
        +Render(RenderSystem, FrameTime)
        +Clear()
    }
    class IGameState {
        <<interface>>
        +OnEnter()
        +OnExit()
        +Update(FrameTime)
        +Render(RenderSystem, FrameTime)
        +BlocksUpdateBelow() bool
        +BlocksRenderBelow() bool
    }
    class GameClock {
        +BeginFrame(double) FrameTime
    }
    class EngineServices
    class EngineConfig
    class FrameTime
    class AssetDatabase
    class ResourceCache
    class InputManager
    class RenderSystem
    class IRenderer

    Application "1" *-- "1" IGame : unique_ptr, declared first
    Application "1" *-- "1" EngineConfig
    Application "1" *-- "1" AssetDatabase
    Application "1" *-- "1" ResourceCache
    Application "1" *-- "1" InputManager
    Application "1" *-- "1" StateMachine~State~
    Application "1" *-- "1" RenderSystem : unique_ptr
    Application "1" *-- "1" GameClock
    Application --> IRenderer : window_ raw pointer, owned by RenderSystem
    StateMachine~State~ "1" *-- "0..*" IGameState : unique_ptr stack
    GameClock "1" *-- "1" FrameTime
    EngineServices --> InputManager
    EngineServices --> AssetDatabase
    EngineServices --> StateMachine~State~
    EngineServices --> GameClock
    EngineServices --> ResourceCache
```

## 4. Ownership and lifetime

Members are destroyed in reverse declaration order, and `Application` relies on that:

- `game_` is declared first, so the game (and the `EventBus` it owns) outlives every subsystem and every state.
- `assets_` comes before `resources_` (the cache uses the database's resolver) and before the renderer (which holds
  the render repository).
- `window_` is a non-owning `IRenderer*` into the backend owned by `renderSystem_`. `Application` uses it only to
  pump window events.
- `Application::Shutdown` calls `states_.Clear()` (every state's `OnExit`, top to bottom) and then
  `game_->OnShutdown()`, before any member is destroyed.

`EngineServices` holds references only. A state may copy it freely; the referenced subsystems outlive every state
because the state stack is cleared in `Shutdown`.

## 5. Runtime flow

### 5.1 Construction

```mermaid
flowchart TD
    A["Application(unique_ptr#lt;IGame#gt;)"] --> B["config_ = game.Config()"]
    B --> C["assets_ = LoadAssets: AssetDatabase(config), game.RegisterAssets, finalize"]
    C --> D["resources_(assets_.resolver())"]
    D --> E["renderSystem_ = MakeRenderSystem: SFMLRenderer opens the window"]
    E --> F["clock_(fixedHz, maxFixedSteps)"]
    F --> G["states_.Push(game.CreateInitialState(Services()))"]
```

Any exception from a constructor (bad content, no window) propagates out of `Application`'s constructor to `main`,
which logs it as FATAL and returns 1.

### 5.2 State stack update

```mermaid
sequenceDiagram
    participant App as "Application"
    participant SM as "StateMachine"
    participant Top as "top state"
    participant Below as "state below"

    App->>SM: Update(frameTime)
    SM->>Top: Update(frameTime)
    alt "top.BlocksUpdateBelow() is false"
        SM->>Below: Update(frameTime)
    end
    Note over Top: Push/Pop/Replace called here are only queued
    SM->>SM: ApplyPendingOperations (up to 8 rounds)
    SM->>Top: OnExit (Pop, Replace)
    SM->>Top: OnEnter (Push, Replace)
```

Operations queued from `OnEnter`/`OnExit` apply in the next round of the same `Update`; after 8 rounds the rest wait a
frame (logged once). A pushed state first updates in the next frame. `Render` collects states from the top down to
the first one whose `BlocksRenderBelow()` is true, then renders them bottom-up between `RenderSystem::beginFrame` and
`endFrame`.

### 5.3 Fixed step

`GameClock::BeginFrame(raw)` clamps `raw` to [0, 0.25] s, scales it by the time scale, adds it to the accumulator and
takes out up to `maxFixedSteps` whole `fixedDt` steps. Whole steps beyond that are dropped (counted in
`DroppedFixedSteps`), so the accumulator stays below one step. `alpha` is the remainder as a fraction of a step.
`SystemScheduler::runFrame` ([engine-ecs](engine-ecs.md)) runs the fixed stage `fixedSteps` times.

## 6. Notes and risks

- `FrameTime::alpha` is computed but nothing reads it: there is no render interpolation.
- The window opens before `CreateInitialState` runs, so a content error found there (the game's map check) shows
  the window briefly before the process exits.
- `IGameState::Render` takes a non-const `RenderSystem&`; states submit draw commands, they never draw directly.

## 7. Source references

| Topic | File |
|---|---|
| Members and their order | `engine/include/engine/core/Application.h` |
| Construction, main loop, shutdown | `engine/src/core/Application.cpp` |
| Hook order | `engine/include/engine/core/IGame.h` |
| Deferred stack operations, `Clear` | `engine/include/engine/state/StateMachine.h` |
| Fixed-step accumulator | `engine/include/engine/time/GameClock.h` |
