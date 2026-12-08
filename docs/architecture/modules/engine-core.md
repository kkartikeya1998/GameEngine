# Engine Core

> *Changed in S25:* the frame loop calls `input_.beginFrame()`, then pumps `IRenderer::pollEvent()` (engine
> `WindowEvent`s, D35) into `input_.handleEvent()` through `Application::window_` (the backend, owned by
> `renderSystem_`); `PollEvents`/`ProcessEvent` and `RenderSystem::pollEvent` are gone.

## 1. Overview

Engine core is the engine's top layer. It owns every engine subsystem, runs the main loop, and defines how a game plugs in.

| Directory | Contents |
|---|---|
| `engine/include/engine/core/` | `Application`, `IGame`, `EngineConfig` |
| `engine/include/engine/services/` | `EngineServices` |
| `engine/include/engine/state/` | `IGameState`, `StateMachine<State>` |
| `engine/include/engine/time/` | `GameClock` |
| `engine/src/core/` | `Application.cpp`, the only non-header source in this module |

The design idea: **the engine owns control flow, and the game supplies data and behaviour through three hooks plus a stack of states.** The game never calls the engine's loop. The engine never names a game type.

## 2. Build Structure

- **CMake project:** `PokemonProject` (root). This module is part of the `engine` static library (`engine/CMakeLists.txt:12`).
- **Translation units:** `engine/src/core/Application.cpp`. `StateMachine`, `IGameState`, `GameClock`, `EngineServices`, `IGame` and `EngineConfig` are header-only.
- **Depends on (engine):**
  - engine-assets (`AssetDatabase`)
  - engine-render (`RenderSystem`, `SFMLRenderer`)
  - engine-support (`InputManager`, `Logger`)
  - engine-ecs, only incidentally: `IGameState.h:4` includes `Registry.h` but doesn't use it. *Changed in S06:* include removed
- **External:** SFML (`sf::Clock` in `Application`).
- **Used by (game):**
  - `PokemonGame` (implements `IGame`)
  - all states (implement `IGameState`)
  - `GameContext` (wraps `EngineServices`)
  - `main.cpp` (constructs `Application`)

## 3. Important Classes

| Class | Kind | Role |
|---|---|---|
| `Application` | concrete class | Owns config, assets, input, the state stack, the render system and the clock. Builds them in a fixed order from an `IGame`, then runs the frame loop. `engine/include/engine/core/Application.h:27-46` |
| `IGame` | interface | The game's three startup hooks: `Config()`, `RegisterAssets(AssetDatabase&)`, `CreateInitialState(EngineServices)`. `engine/include/engine/core/IGame.h:24-32` |
| `EngineConfig` | value struct | Window title and size, frame cap, world tile size, tile sheet path. Built by the game, so the engine never reads game constants. `engine/include/engine/core/EngineConfig.h:14-27` |
| `EngineServices` | struct of references | Non-owning handles to the input, assets (`const`), state stack and clock (`const`) that states need. `engine/include/engine/services/EngineServices.h:16-22` |
| `IGameState` | abstract class | A screen or mode: `Update`, `Render`, optional `OnEnter`/`OnExit`, and two flags that control whether states below it are updated or rendered. `engine/include/engine/state/IGameState.h:6-17` |
| `StateMachine<State>` | class template | A stack of `unique_ptr<State>`, with push, pop and replace deferred until the end of `Update`. `engine/include/engine/state/StateMachine.h:9-143` |
| `GameClock` | concrete class | The per-frame time source: delta (clamped and scaled), total time, frame number, plus a fixed-step accumulator. `engine/include/engine/time/GameClock.h:8-73` |

## 4. Class Relationships

```mermaid
classDiagram
    namespace EngineCore {
        class Application {
            -EngineConfig config_
            -AssetDatabase assets_
            -InputManager input_
            -StateMachine~IGameState~ states_
            -unique_ptr~RenderSystem~ renderSystem_
            -sf_Clock wallClock_
            -GameClock clock_
            +Application(unique_ptr~IGame~)
            +Run()
            -Services() EngineServices
            -Update()
            -Render()
        }
        class IGame {
            <<interface>>
            +Config() EngineConfig*
            +RegisterAssets(AssetDatabase&)*
            +CreateInitialState(EngineServices) unique_ptr~IGameState~*
        }
        class EngineConfig {
            <<struct>>
            +string windowTitle
            +uint windowWidth
            +uint windowHeight
            +uint frameRateLimit
            +int tileSize
            +path tileSheetPath
        }
        class EngineServices {
            <<struct>>
            +InputManager& input
            +const AssetDatabase& assets
            +StateMachine~IGameState~& states
            +const GameClock& clock
        }
        class StateMachine~State~ {
            -vector~unique_ptr~State~~ states_
            -vector~PendingOperation~ pending_
            +Push(unique_ptr~State~)
            +Pop()
            +Replace(unique_ptr~State~)
            +Update(const FrameTime&)
            +Render(RenderSystem&, const FrameTime&)
            +Top() State_ptr
            +FindFirst(getter)
            +Empty() bool
        }
        class PendingOperation {
            <<struct>>
            +Operation operation
            +unique_ptr~State~ state
        }
        class IGameState {
            <<abstract>>
            +OnEnter()
            +OnExit()
            +Update(const FrameTime&)*
            +Render(RenderSystem&, const FrameTime&)*
            +BlocksUpdateBelow() bool
            +BlocksRenderBelow() bool
        }
        class GameClock {
            +BeginFrame(double) FrameTime
            +DeltaTime() double
            +TotalTime() double
            +FrameNumber() uint64
            +SetTimeScale(double)
        }
    }
    namespace OtherEngineModules {
        class AssetDatabase
        class InputManager
        class RenderSystem
        class SFMLRenderer
    }
    namespace Game {
        class PokemonGame
        class GameContext
        class GameplayState
    }

    Application "1" *-- "1" EngineConfig : config_
    Application "1" *-- "1" AssetDatabase : assets_
    Application "1" *-- "1" InputManager : input_
    Application "1" *-- "1" StateMachine : states_
    Application "1" *-- "1" RenderSystem : renderSystem_ (unique_ptr)
    Application "1" *-- "1" GameClock : clock_
    Application ..> IGame : ctor only, not stored
    Application ..> EngineServices : Services() creates
    Application ..> SFMLRenderer : creates, hands to RenderSystem
    StateMachine "1" *-- "0..*" IGameState : states_
    StateMachine "1" *-- "0..*" PendingOperation : pending_
    PendingOperation "1" *-- "0..1" IGameState : state (null for Pop)
    StateMachine ..> RenderSystem : Render() param
    IGameState ..> RenderSystem : Render() param
    IGame ..> EngineConfig : returns
    IGame ..> EngineServices : receives
    IGame ..> IGameState : creates
    EngineServices --> InputManager
    EngineServices --> AssetDatabase
    EngineServices --> StateMachine
    EngineServices --> GameClock
    IGame <|.. PokemonGame
    IGameState <|-- GameplayState
    GameContext "1" *-- "1" EngineServices : engine (by value)
```

Notes on the diagram:

- **`IGameState` subclasses.** Only `GameplayState` is drawn. `PauseState`, `InventoryState` and `DialogueState` also derive from `IGameState` (see [game-states-ui](game-states-ui.md)).
- **`StateMachine` is generic.** It is a template over `State`, but the only instantiation in the codebase is `StateMachine<IGameState>` (`Application.h:38`). It needs `State` to provide `Update`, `Render(RenderSystem&, const FrameTime&)`, `OnEnter`, `OnExit`, `BlocksUpdateBelow` and `BlocksRenderBelow`. `RenderSystem` is hard-coded in its `Render` signature, so the template is generic in the state type only, not in the renderer.
- **`EngineServices` is a dependency, not composition.** `Application` creates a fresh `EngineServices` value each time `Services()` is called (`engine/src/core/Application.cpp:29-32`). Today that happens once, for the initial state.

## 5. Ownership Model

```mermaid
flowchart TD
    MAIN["main()"]
    GAME["PokemonGame (IGame)"]
    APP[Application]
    CFG[EngineConfig]
    ADB[AssetDatabase]
    INPUT[InputManager]
    SM["StateMachine#lt;IGameState#gt;"]
    STACK["active states<br/>(states_)"]
    PEND["queued ops + states<br/>(pending_)"]
    RS[RenderSystem]
    SFR[SFMLRenderer]
    WALL[sf::Clock]
    CLOCK[GameClock]
    SVC["EngineServices<br/>(copied into each state's context)"]

    MAIN -->|value: owns| GAME
    MAIN -->|value: owns| APP
    APP -.->|"ref: ctor parameter only"| GAME
    APP -->|value: owns| CFG
    APP -->|value: owns| ADB
    APP -->|value: owns| INPUT
    APP -->|value: owns| SM
    APP -->|unique_ptr: owns| RS
    APP -->|value: owns| WALL
    APP -->|value: owns| CLOCK
    RS -->|"unique_ptr#lt;IRenderer#gt;: owns"| SFR
    SM -->|"vector#lt;unique_ptr#gt;: owns"| STACK
    SM -->|"vector#lt;PendingOperation#gt;: owns"| PEND
    PEND -->|"transfers ownership on apply"| STACK
    SVC -.->|ref: non-owning| INPUT
    SVC -.->|const ref: non-owning| ADB
    SVC -.->|ref: non-owning| SM
    SVC -.->|const ref: non-owning| CLOCK
    STACK -->|value: owns copy| SVC
```

### Ownership decisions

- **`Application` owns everything by value, except `RenderSystem`.** `RenderSystem` is held by `unique_ptr` (`Application.h:39`) and is always constructed in the initializer list (`Application.cpp:20-24`). Its pointer is never reset or moved, so in practice it behaves like a value member. Holding it by pointer lets `Application.h` avoid depending on the concrete `SFMLRenderer`.
- **The game object isn't stored.** `IGame&` is used only inside the constructor (`Application.cpp:17-27`). The engine doesn't need the game to outlive it. The *game's states* do, because they hold references into the game, such as `PokemonGame::events_`. That requirement is documented in `IGame.h:20-22` and in the `PokemonGame`-before-`Application` order in `src/main.cpp:15-16`. *Changed in S07:* `Application(std::unique_ptr<IGame>)` owns the game as its first member, so it outlives every state by type; `main` is `Application app(std::make_unique<PokemonGame>()); return app.Run();` and the `IGame.h` lifetime comment is gone.
- **States are exclusively owned by the stack.** `Push` and `Replace` take `unique_ptr<State>` by value. The state first lives in `pending_` and is moved into `states_` when the operation is applied (`StateMachine.h:106-133`). Popping destroys it immediately after `OnExit` (`StateMachine.h:117-118`). Nothing else holds an owning handle. `Top()` returns a raw, non-owning pointer.
- **`EngineServices` holds only references.** Copying it is cheap, but every copy is only valid while its `Application` is alive. Two of the four references are `const`: assets are read-only after startup, and states may read the clock but not drive it. `input` and `states` are mutable, so states can request quit and push or pop other states.
- **`EngineConfig` is copied in.** `Application::config_` holds the game's value returned from `Config()`. Subsystems receive it as `const EngineConfig&` (`AssetDatabase`, `SFMLRenderer`) or as individual fields (`RenderSystem` gets `tileSheetPath` and `tileSize`). Its declaration order (first member) guarantees it outlives them.

## 6. Lifecycle

### 6.1 Application

```mermaid
flowchart TD
    C0["Application(unique_ptr&lt;IGame&gt; game)"]
    C1["config_ = game.Config()"]
    C2["assets_ = LoadAssets(config_, game):<br/>AssetDatabase(config) registers engine sections<br/>→ game.RegisterAssets(db)<br/>→ db.finalize()"]
    C3["input_, states_ default-constructed (empty stack)"]
    C4["renderSystem_ = RenderSystem(SFMLRenderer(config_), render repo, tile sheet, tile size)<br/>window opens here"]
    C5["wallClock_ starts; clock_ = GameClock(60 Hz)"]
    C6["states_.Push(game.CreateInitialState(Services()))<br/>queued in pending_"]
    R0["Run()"]
    R1{"renderSystem_->isOpen()"}
    R2["one frame (see 6.3)"]
    R3{"input_.ShouldQuit()"}
    D0["~Application: reverse member order<br/>clock_ → wallClock_ → renderSystem_ (window closes)<br/>→ states_ (remaining states destroyed, no OnExit)<br/>→ input_ → assets_ → config_"]
    X["exception from any step → propagates to main"]

    C0 --> C1 --> C2 --> C3 --> C4 --> C5 --> C6 --> R0 --> R1
    R1 -->|yes| R2 --> R3
    R3 -->|no| R1
    R3 -->|yes| D0
    R1 -->|no| D0
    C2 -.->|AssetLoadException| X
    C4 -.->|RendererInitException| X
```

- **Construction order is declaration order** (`Application.h:35-41`). C3 and C5 aren't explicit steps: those members are default-initialized between their neighbours, and `wallClock_` starts timing at construction. As a result, the first frame's delta covers the time spent creating the initial state, clamped to 0.25 s.
- **Startup failures are fatal.** `AssetLoadException` (from `AssetDatabase::loadFile`) and `RendererInitException` (`engine/src/render/SFMLRenderer.cpp:24`) leave the constructor. `main` logs them with `LOG_FATAL` (`src/main.cpp:20-24`). The exception hierarchy says these are never caught mid-frame (`engine/include/engine/utility/EngineExceptions.h:5-10`).
- **There are two ways to quit:**
  1. The window's `Closed` event sets `InputManager::shouldQuit_` (`engine/src/input/InputManager.cpp:36-38`). It's checked immediately after the event pump.
  2. A state calls `input.RequestQuit()`. The pause menu's Quit does this (`src/game/state/PauseState.cpp:25`). The request is made during `Update`, so the current frame still renders, and the loop exits at the next frame's `ShouldQuit()` check.

  `Application` never explicitly closes the window. It closes when `SFMLRenderer`'s `unique_ptr<sf::RenderWindow>` is destroyed with `renderSystem_`.
- **There is no shutdown hook.** `IGame` has no `Shutdown()` and `Run()` doesn't drain the state stack. States still on the stack get destructors but not `OnExit`. *Changed in S07:* `Run()` ends with `states_.Clear()` (`OnExit` top → bottom, queued states discarded) and then `IGame::OnShutdown()`. `IGame::OnFrameEnd(ft)` runs each frame after `states_.Update` (D5, D9).

### 6.2 State lifecycle in `StateMachine`

```mermaid
flowchart TD
    S0["created by caller<br/>(StateFactory / IGame)"]
    S1["Push/Replace(unique_ptr):<br/>queued in pending_"]
    S2["end of StateMachine::Update:<br/>ApplyPendingOperations()"]
    S3["moved into states_ → OnEnter()"]
    S4["active: Update(dt) if not blocked by a state above<br/>Render() if not hidden by a state above"]
    S5["Pop() or Replace() by anyone:<br/>queued"]
    S6["applied: OnExit() → unique_ptr destroyed"]
    S7["Application destroyed:<br/>destructor only, no OnExit"]
    S8["never applied (still in pending_ at shutdown):<br/>destroyed without OnEnter/OnExit"]

    S0 --> S1 --> S2 --> S3 --> S4 --> S5 --> S6
    S4 --> S7
    S1 --> S8
```

How the stack works (`StateMachine.h`):

- **Update traverses top-down** and stops after the first state whose `BlocksUpdateBelow()` is `true`, which is the default (`StateMachine.h:31-42`). Pending operations are applied **only** at the end of `Update`, never during `Render`.
- **Render collects top-down** until a state's `BlocksRenderBelow()` is `true` (default `false`), then calls `Render` **bottom-up** between `renderSystem.beginFrame()` and `endFrame()` (`StateMachine.h:49-68`). With the defaults, every state on the stack renders and only the top one updates. The game's overlays (pause, inventory, dialogue) rely on that to draw over a frozen world.
- **Edge cases:**
  - `Pop` on an empty stack is ignored.
  - `Replace` on an empty stack behaves like `Push` (`StateMachine.h:113-134`).
  - Operations are applied in the order they were queued, so a `Pop` followed by a `Push` in the same frame does what it looks like.

### 6.3 Frame and `GameClock`

```mermaid
flowchart LR
    A["clock_.BeginFrame(wallClock_.restart())<br/>frame++, dt = min(raw, 0.25) × timeScale,<br/>total += dt, accumulator += dt"]
    B["Logger::SetFrameNumber(frame)"]
    C["pump window events → InputManager::ProcessEvent"]
    D{ShouldQuit?}
    E["input_.PollEvents()<br/>previous = current; sample keyboard"]
    F["states_.Update(dt)"]
    G["states_.Render(*renderSystem_, dt)"]
    H["clock_.EndFrame()<br/>alpha = accumulator / fixedDt"]
    A --> B --> C --> D
    D -->|no| E --> F --> G --> H
    D -->|yes| Q[exit loop]
```

*Changed in S06:* `BeginFrame` returns a `FrameTime` (`engine/time/FrameTime.h`) and also takes the fixed steps out of
the accumulator (at most `EngineConfig::maxFixedSteps`, excess dropped, D4) and sets `alpha`. States get
`Update(const FrameTime&)` / `Render(RenderSystem&, const FrameTime&)`. `EndFrame`, `ShouldRunFixedUpdate` and
`ConsumeFixedStep` are gone. Negative and NaN deltas count as 0. Nothing runs the fixed steps yet (S11).

- **States see `dt` as a `float`.** It is `clock_.DeltaTime()` cast from `double` (`Application.cpp:36, 41`). Variable timestep only: the clock's fixed-step API (`ShouldRunFixedUpdate`, `ConsumeFixedStep`) and `InterpolationAlpha` are never called, so `accumulator_` only ever grows.
- **The 0.25 s spike clamp** (`GameClock.h:52-56`) protects gameplay from long pauses, such as debugger breaks or window drags. Time spent paused this way is lost, not caught up.
- **The frame rate cap comes from `EngineConfig::frameRateLimit`.** It is enforced by SFML's `setFramerateLimit` (`engine/src/render/SFMLRenderer.cpp:28`). `GameClock` doesn't throttle.

## 7. Other Architectural Considerations

### Design patterns

- **Hooks called in a fixed order, from a constructor.** `IGame` is a hook interface that `Application`'s constructor calls in a fixed order (config → assets → first state). The game can't change the order or skip a step, which keeps startup deterministic.
- **The state stack uses commands for its operations.** Push, pop and replace are recorded as `PendingOperation` commands and applied later. This is what lets a state push or pop states, including itself, from inside its own `Update` without invalidating the loop.
- **Services are a reference bundle (context object), not a service locator.** States receive exactly the four services through a value type. There is no global registry to look things up in. The game adds its own services by wrapping, not by inheritance (`GameContext`, see [game-core](game-core.md)).

### Design decisions and tradeoffs

| Decision | Why | Tradeoff |
|---|---|---|
| `Application` takes `IGame&` instead of templating on the game type | The engine compiles once, and the game is a normal subclass | A virtual call per hook, which is negligible at startup only |
| `IGame` hooks are called from the constructor, not from `Run()` | An `Application` that exists is fully initialized. There's no "half-built" state | Construction can't be retried or staged, and exceptions are the only error path |
| `EngineServices` holds references, not pointers or `shared_ptr` | Can't be null, cheap to copy, no shared ownership | Lifetime is enforced only by member declaration order and by `main`. Nothing stops a state from holding a context past `Application`'s death |
| `const AssetDatabase&` in services | Assets are finalized before any state exists, so states can't mutate them | No runtime reload path, as noted in `AssetDatabase.cpp:71-76` |
| Deferred state operations | Safe to mutate the stack from inside `Update` | The first state's `OnEnter` runs during the first frame, not in the constructor. The state pushed in the constructor isn't on the stack yet |
| `StateMachine<State>` is a template | Reusable for other state hierarchies | Only one instantiation exists, and `Render` hard-codes `RenderSystem`, so the genericity has no real use today |
| `BlocksUpdateBelow` defaults to `true`, `BlocksRenderBelow` to `false` | Overlays freeze the world but still show it, the common case for menus | A state that should both update and render beneath, such as a HUD, must override `BlocksUpdateBelow` |

### Threading

Single-threaded. The loop, state updates and rendering all run on the thread that calls `Run()`. Nothing in this module locks or uses atomics.

### Potential risks

These are observed in code. None of them is triggered by current game code.

- **Re-entrant stack operations can invalidate the loop in `ApplyPendingOperations`.** The function iterates `pending_` with a range-for (`StateMachine.h:102`) and calls `OnEnter`/`OnExit` inside the loop. If an `OnEnter` or `OnExit` calls `Push`/`Pop`/`Replace`, `pending_.push_back` can reallocate the vector and invalidate the loop's iterator. That is undefined behaviour. No current state does this: no `OnEnter`/`OnExit` in `src/game/state/*.cpp` touches the stack. But nothing guards against it. *Changed in S07:* fixed. `ApplyPendingOperations` swaps `pending_` out per round and loops until empty, at most `kMaxPendingRounds` (8) rounds; the rest waits for the next `Update` (one ERROR log).
- **The shutdown path skips `OnExit`** (§6.1). Any future save-on-exit logic placed in `OnExit` would not run when the window closes. *Changed in S07:* it no longer does, unless `Run()` exits by exception.
- **Unused API:**
  - `StateMachine::Top`, `FindFirst`, `Replace` and `Empty`
  - `GameClock::SetTimeScale`, the fixed-step methods and `InterpolationAlpha`

  None of them has a caller in the engine or the game. Calls to `TotalTime()` exist (`InteractionManager.h:51,98`), and `DeltaTime`/`FrameNumber` are used by `Application`.
- **Header coupling:**
  - `IGameState.h` includes `Registry.h` without using it (`IGameState.h:4`). *Changed in S06:* removed.
  - `StateMachine.h` includes the full `RenderSystem.h`.

  Every state and every `EngineServices` user transitively includes the ECS and render headers.
- **Stale comments** refer to the deleted `Game` class: `EngineServices.h:11`, `GameClock.h:14`, `EngineExceptions.h:7-8`.

## 8. Source References

| Topic | Location |
|---|---|
| `Application` declaration and members | `engine/include/engine/core/Application.h:27-46` |
| Construction and asset loading | `engine/src/core/Application.cpp:6-27` |
| Frame loop | `engine/src/core/Application.cpp:44-70` |
| Game hooks and lifetime contract | `engine/include/engine/core/IGame.h:11-32` |
| Engine configuration | `engine/include/engine/core/EngineConfig.h:14-27` |
| Service bundle | `engine/include/engine/services/EngineServices.h:16-22` |
| State interface | `engine/include/engine/state/IGameState.h:6-17` |
| Deferred stack operations | `engine/include/engine/state/StateMachine.h:13-29`, `100-139` |
| Update / render traversal | `engine/include/engine/state/StateMachine.h:31-68` |
| Clock | `engine/include/engine/time/GameClock.h:8-73` |
| Quit handling | `engine/src/input/InputManager.cpp:34-40`, `src/game/state/PauseState.cpp:25` |
| Startup exceptions | `engine/include/engine/utility/EngineExceptions.h:5-34` |
| Game-side counterpart | `include/game/core/PokemonGame.h:15-24`, `include/game/core/GameContext.h:12-16` |

## 9. Unknowns and Limitations

- **Intent of the fixed-step API.** The code doesn't say whether `GameClock`'s accumulator is a planned feature or left over. Its comments discuss slow motion and physics, but nothing consumes it. *Changed in S06:* it is the planned fixed step (D4); the accumulator is bounded and `FrameTime::fixedSteps` reports the steps, consumed from S11.
- **Whether `OnExit` is meant to run at shutdown** isn't settled in code (see also [project-overview §12](../project-overview.md#12-unknowns-and-limitations)). *Changed in S07:* yes (D9).
- **Window creation is confirmed.** The window opens in `SFMLRenderer`'s constructor (`engine/src/render/SFMLRenderer.cpp:13-25`), before `RenderSystem`'s initializer list finishes. Renderer internals are covered in [engine-render](engine-render.md).
