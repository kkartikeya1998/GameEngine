# engine-core

Folders: `engine/include/engine/{core,state,time,services}`, `engine/src/core`.

## 1. Overview

The application shell. `Application` owns every engine subsystem and drives the frame loop. A game plugs in through
`IGame`. Game screens are `IGameState`s on a `StateMachine` stack. `GameClock` turns wall time into a `FrameTime`
with a fixed-step count. `EngineServices` is the bundle of references a state gets.

## 2. Important types

| Type | Role |
|---|---|
| `Application` | Owns the game, config, asset database, resource cache, input, state stack, renderer and clock. `run()` is the main loop. The backend comes from a `RendererFactory` (`std::function<unique_ptr<IRenderer>(const EngineConfig&, ResourceCache&)>`, R15), by default `makeSfmlRenderer` (opens the window); a null backend is an `EngineException`. Tests pass `headless(run)` (`engine/tests/support/HeadlessRenderer.h`): no window, scripted `WindowEvent`s per frame, draws counted, closed after N frames, so `run()` ends as with a closed window. |
| `IGame` | What a game supplies: `config`, `registerAssets`, `createInitialState`, `onFrameEnd`, `onShutdown`. |
| `EngineConfig` | Window size and title, frame cap, `fixedHz`, `maxFixedSteps`, tile size, asset root. |
| `EngineServices` | Non-owning references: `InputManager`, `const AssetDatabase`, `StateMachine<IGameState>`, `GameClock`, `ResourceCache`. Cheap to copy. |
| `StateMachine<State>` | A stack of `unique_ptr<State>`. `push`/`pop`/`replace`/`remove` are queued and applied at the end of `update`. `pop` takes off whatever is on top by then; `remove(state)` takes off that state wherever it is, and the ones above stay and aren't told (nothing if it is gone already). `replace(state)` swaps the top; `replace(which, state)` swaps `which` where it stands, wherever that is (D199): if it is gone already, the new one is dropped and never entered. |
| `IGameState` | `onEnter`, `onExit`, `update(const FrameTime&)`, `render(RenderSystem&, const FrameTime&)`, `updateBlocked(const FrameTime&, bool stilled)` (default nothing; called instead of `update` under a state that blocks it, with that state's `stillsBelow()`), `blocksUpdateBelow` (default true), `stillsBelow` (default false; asked only of the state that blocks: what it freezes shouldn't even play out, D199), `blocksRenderBelow` (default false). |
| `GameClock` | Clamps the raw delta to 0.25 s, scales it, and takes whole fixed steps out of an accumulator (at most `maxFixedSteps`, extra steps dropped). |
| `FrameTime` | `dt`, `fixedDt`, `fixedSteps`, `alpha`, `total`, `frame`. |

## 3. Class relationships

```mermaid
classDiagram
    class Application {
        +Application(unique_ptr~IGame~, RendererFactory = makeSfmlRenderer)
        +run() int
        -services() EngineServices
        -shutdown()
    }
    class IGame {
        <<interface>>
        +config() EngineConfig
        +registerAssets(AssetDatabase)
        +createInitialState(EngineServices) unique_ptr~IGameState~
        +onFrameEnd(FrameTime)
        +onShutdown()
    }
    class StateMachine~State~ {
        +push(unique_ptr~State~)
        +pop()
        +replace(unique_ptr~State~)
        +remove(const State*)
        +update(FrameTime)
        +render(RenderSystem, FrameTime)
        +clear()
    }
    class IGameState {
        <<interface>>
        +onEnter()
        +onExit()
        +update(FrameTime)
        +render(RenderSystem, FrameTime)
        +updateBlocked(FrameTime, bool stilled)
        +blocksUpdateBelow() bool
        +stillsBelow() bool
        +blocksRenderBelow() bool
    }
    class GameClock {
        +beginFrame(double) FrameTime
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
- `Application::shutdown` calls `states_.clear()` (every state's `onExit`, top to bottom) and then
  `game_->onShutdown()`, before any member is destroyed.

`EngineServices` holds references only. A state may copy it freely; the referenced subsystems outlive every state
because the state stack is cleared in `shutdown`.

## 5. Runtime flow

### 5.1 Construction

```mermaid
flowchart TD
    A["Application(unique_ptr#lt;IGame#gt;, makeRenderer)"] --> B["config_ = game.config()"]
    B --> C["assets_ = loadAssets: AssetDatabase(config), game.registerAssets, finalize"]
    C --> D["resources_(assets_.resolver())"]
    D --> E["renderSystem_ = makeRenderSystem: makeRenderer(config, resources) (default: SFMLRenderer opens the window)"]
    E --> F["clock_(fixedHz, maxFixedSteps)"]
    F --> G["states_.push(game.createInitialState(services()))"]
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

    App->>SM: update(frameTime)
    SM->>Top: update(frameTime)
    alt "top.blocksUpdateBelow() is false"
        SM->>Below: update(frameTime)
    end
    Note over Top: push/pop/replace/remove called here are only queued
    SM->>SM: applyPendingOperations (up to 8 rounds)
    SM->>Top: onExit (Pop, Replace, or Remove and Replace on the state they name)
    SM->>Top: onEnter (Push, Replace)
```

Operations queued from `onEnter`/`onExit` apply in the next round of the same `update`; after 8 rounds the rest wait a
frame (logged once). A pushed state first updates in the next frame. `render` collects states from the top down to
the first one whose `blocksRenderBelow()` is true, then renders them bottom-up between `RenderSystem::beginFrame` and
`endFrame`.

### 5.3 Fixed step

`GameClock::beginFrame(raw)` clamps `raw` to [0, 0.25] s, scales it by the time scale, adds it to the accumulator and
takes out up to `maxFixedSteps` whole `fixedDt` steps. Whole steps beyond that are dropped (counted in
`droppedFixedSteps`), so the accumulator stays below one step. `alpha` is the remainder as a fraction of a step.
`SystemScheduler::runFrame` ([engine-ecs](engine-ecs.md)) runs the fixed stage `fixedSteps` times.

## 6. Notes and risks

- `FrameTime::alpha` is computed but nothing reads it: there is no render interpolation.
- The window opens before `createInitialState` runs, so a content error found there (the game's map check) shows
  the window briefly before the process exits.
- `IGameState::render` takes a non-const `RenderSystem&`; states submit draw commands, they never draw directly.

## 7. Source references

| Topic | File |
|---|---|
| Members and their order | `engine/include/engine/core/Application.h` |
| Construction, main loop, shutdown | `engine/src/core/Application.cpp` |
| Headless backend for tests | `engine/tests/support/HeadlessRenderer.h` (`ApplicationTests`, and the games' `PokemonGameTests`, `FlappyAppTests`) |
| Hook order | `engine/include/engine/core/IGame.h` |
| Deferred stack operations, `clear` | `engine/include/engine/state/StateMachine.h` |
| Fixed-step accumulator | `engine/include/engine/time/GameClock.h` |
