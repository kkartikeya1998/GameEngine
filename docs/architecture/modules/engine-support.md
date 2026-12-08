# Engine Support

> *Changed in S20:* `main` parses `LaunchOptions` (`--assets`, `--log`, `POKEMON_ASSETS`) and logs to
> `<exe dir>/game.log` by default, not `PROJECT_ROOT/game.log`. `PokemonGame(assetRoot)` reads the content manifest;
> the tile sheet and asset root in `EngineConfig` come from it. `GameContext` carries `const ContentManifest&`.
>
> *Changed in S25:* input is event-driven (D35). `InputManager` has no SFML: it takes engine `WindowEvent`s
> (`engine/input/WindowEvent.h`) through `handleEvent` after `beginFrame`, keys are the engine `Key` enum
> (`engine/input/Key.h`), focus loss releases every key, and a tap within one frame counts as pressed and down for
> that frame. `PollEvents`/`ProcessEvent`/`sf::Keyboard::isKeyPressed` are gone; `MousePosition` is window pixels
> from `MouseMoved`. The SFML mapping is engine-private (`engine/src/input/SfmlInput`). The sections below that
> describe sampled, global keyboard state are out of date.

## 1. Overview

Four small infrastructure areas that the rest of the engine and the game build on. None of them depends on any other engine module.

| Area | Directory | What it provides |
|---|---|---|
| **Input** | `engine/include/engine/input/`, `engine/src/input/` | `InputManager` (raw keyboard state, quit flag), `KeyBindings<Context>` + `ICommand<Context>` (key → command mapping that builds a context value per state) |
| **Events** | `engine/include/engine/events/` | `EventQueue<T>`, a deferred queue of value events, drained with `std::visit`. *Changed in S09:* `EventBus` + `Subscription` (`EventBus.h`, `src/events/EventBus.cpp`) added alongside, unused until S12. *Changed in S12:* `EventQueue` deleted; the game uses `EventBus` |
| **Logging** | `engine/include/engine/logging/`, `engine/src/logging/` | Static `Logger` with pluggable sinks (`ConsoleSink`, `FileSink`), `LOG_*` macros, frame-number stamping |
| **Utility** | `engine/include/engine/utility/` | The engine's three error channels: `Result<T,E>` (recoverable), `ENGINE_ASSERT` (programmer error, aborts), `EngineException` hierarchy (fatal startup failures) |

The idea that unifies them: the engine provides **mechanisms that know nothing about game vocabulary**. `InputManager` doesn't know what any key means. `KeyBindings` and `EventQueue` are templates over game-defined types. The game decides the policy.

## 2. Build Structure

- **CMake project:** `PokemonProject` (root). This module is part of the `engine` static library (`engine/CMakeLists.txt:19, 33-35`).
- **Translation units:** `InputManager.cpp`, `Logger.cpp`, `sinks/ConsoleSink.cpp`, `sinks/FileSink.cpp`. `KeyBindings`, `ICommand`, `EventQueue`, `Result`, `Assert` and the exceptions are header-only.
- **Compile-time switches:**
  - `ENGINE_DEBUG` is PUBLIC and set in Debug configurations (`engine/CMakeLists.txt:46-48`). It controls `LOG_TRACE`/`LOG_DEBUG` and the default log level.
  - `NDEBUG` (standard) controls only `ENGINE_ASSERT_DEBUG`.
- **External:** SFML Window, for `sf::Keyboard`, `sf::Event` and `sf::Mouse` in `InputManager`.
- **Depends on (engine):** nothing outside this module, except that `Assert.h` uses `Logger`, which is inside it.
- **Used by:**
  - every engine module (logging, `Result`, asserts)
  - `Application` (`InputManager`)
  - game states (`KeyBindings`, game command classes)
  - `PokemonGame`/`GameContext` (`EventQueue<GameEvent>`)
  - `main` (sinks, `LOG_FATAL`)

## 3. Important Classes

| Type | Kind | Role |
|---|---|---|
| `InputManager` | class | Current and previous keyboard snapshot (`IsKeyDown`, `WasKeyPressed`), a quit flag set by the window's `Closed` event or `RequestQuit()`, and desktop mouse position. `engine/include/engine/input/InputManager.h:20-41` |
| `KeyBindings<Context>` | class template | Ordered list of `{Key, shared_ptr<ICommand<Context>>, TriggerMode}`. `poll(input)` default-constructs a `Context` and lets every triggered command mutate it. `engine/include/engine/input/KeyBindings.h:13-46` |
| `ICommand<Context>` | interface template | `execute(Context&) const`, "what a key means" in one state's vocabulary. `engine/include/engine/input/ICommand.h:7-12` |
| `EventQueue<T>` | class template | `Push(T)`. `Drain(handler)` takes the current batch and `std::visit`s each event. `engine/include/engine/events/EventQueue.h:5-27` |
| `Logger` | static class | Level filter, sink list, current frame number, mutex. `Log(level, message, source_location)`. `engine/include/engine/logging/Logger.h:15-54`, `engine/src/logging/Logger.cpp` |
| `ILogSink` | interface | `Write(const LogRecord&)`, `Flush()`. `engine/include/engine/logging/ILogSink.h:9-23` |
| `ConsoleSink` / `FileSink` | classes | Format `[time] [Frame#n] [LEVEL] [file:line] (function) - message`. `FileSink` truncates its file on open and flushes on `Error` and above. `engine/src/logging/sinks/` |
| `LogRecord` | value struct | Level, `string_view` message, `source_location`, timestamp, frame number. `engine/include/engine/logging/LogRecord.h:11-22` |
| `Result<T,E>` / `Result<void,E>` | class templates | `variant<T,E>` (or `optional<E>`) with `Ok`/`Err` factories. Reading the wrong side asserts. `engine/include/engine/utility/Result.h:18-84` |
| `ENGINE_ASSERT` / `ENGINE_ASSERT_MSG` | macros | Log `FATAL` and then `std::abort()`. **Active in release.** `engine/include/engine/utility/Assert.h:22-38`, failure path at `:49-64` |
| `EngineException` → `AssetLoadException`, `RendererInitException` | exception classes | Unrecoverable startup failures, caught only in `main`. `engine/include/engine/utility/EngineExceptions.h:11-34` |

## 4. Class Relationships

### 4.1 Input and events, with game instantiations

```mermaid
classDiagram
    namespace EngineSupport {
        class InputManager {
            -bool shouldQuit_
            -array~bool~ currentKeys_
            -array~bool~ previousKeys_
            +ProcessEvent(sf_Event)
            +PollEvents()
            +IsKeyDown(Key) bool
            +WasKeyPressed(Key) bool
            +ShouldQuit() bool
            +RequestQuit()
            +MousePosition() Vec2
        }
        class KeyBindings~Context~ {
            -vector~Binding~ bindings_
            +bind(Key, shared_ptr~ICommand~, TriggerMode)
            +poll(InputManager) Context
        }
        class Binding {
            <<struct>>
            +Key key
            +shared_ptr~ICommand~ command
            +TriggerMode mode
        }
        class ICommand~Context~ {
            <<interface>>
            +execute(Context&)*
        }
        class EventQueue~T~ {
            -vector~T~ pending_
            +Push(T)
            +Drain(handler)
        }
    }
    namespace EngineCore {
        class Application
        class EngineServices
    }
    namespace Game {
        class GameplayState
        class MenuStates {
            <<Pause, Inventory, Dialogue states>>
        }
        class MoveCommand
        class CancelCommand
        class PlayerControlComponent
        class MenuContext
        class PokemonGame
        class GameEvent {
            <<variant>>
        }
    }

    KeyBindings "1" *-- "0..*" Binding : bindings_
    Binding "0..*" o-- "1" ICommand : shared_ptr (shared across keys)
    KeyBindings ..> InputManager : poll() reads
    Application "1" *-- "1" InputManager : input_
    EngineServices --> InputManager : ref
    ICommand <|.. MoveCommand : Context = PlayerControlComponent
    ICommand <|.. CancelCommand : Context = MenuContext
    GameplayState "1" *-- "1" KeyBindings : KeyBindings~PlayerControlComponent~
    MenuStates "1" *-- "1" KeyBindings : KeyBindings~MenuContext~
    KeyBindings ..> PlayerControlComponent : produces
    KeyBindings ..> MenuContext : produces
    PokemonGame "1" *-- "1" EventQueue : EventQueue~GameEvent~
    EventQueue ..> GameEvent : T
```

Game command classes:
- `MoveCommand`, `SprintCommand`, `JumpCommand` and `InteractCommand` are in `include/game/state/GameplayCommands.h`.
- `CancelCommand` and the other menu commands are in `include/game/ui/MenuCommands.h`.

Only one of each is drawn.

### 4.2 Logging and error handling

```mermaid
classDiagram
    class Logger {
        <<static>>
        -LogLevel minLevel_$
        -vector~unique_ptr~ILogSink~~ sinks_$
        -mutex mutex_$
        -uint64 currentFrame_$
        +AddSink(unique_ptr~ILogSink~)$
        +SetLevel(LogLevel)$
        +SetFrameNumber(uint64)$
        +Log(LogLevel, string_view, source_location)$
        +Flush()$
    }
    class ILogSink {
        <<interface>>
        +Write(LogRecord)*
        +Flush()
    }
    class ConsoleSink
    class FileSink {
        -ofstream file_
    }
    class LogRecord {
        <<struct>>
        +LogLevel level
        +string_view message
        +source_location location
        +time_point timestamp
        +uint64 frameNumber
    }
    class Result~T, E~ {
        -variant~T, E~ data_
        +Ok(T)$
        +Err(E)$
        +ok() bool
        +value() T
        +error() E
        +valueOr(T) T
    }
    class AssertDetail {
        <<namespace>>
        +Fail(expr, msg, loc)$
    }
    class EngineException
    class AssetLoadException
    class RendererInitException
    class std_runtime_error

    Logger "1" *-- "0..*" ILogSink : sinks_ (unique_ptr)
    ILogSink <|.. ConsoleSink
    ILogSink <|.. FileSink
    Logger ..> LogRecord : creates per call
    ILogSink ..> LogRecord : Write param
    AssertDetail ..> Logger : LOG_FATAL then abort
    Result ..> AssertDetail : wrong-side access
    std_runtime_error <|-- EngineException
    EngineException <|-- AssetLoadException
    EngineException <|-- RendererInitException
```

## 5. Ownership Model

```mermaid
flowchart TD
    APP[Application]
    IM[InputManager]
    SVC["EngineServices (copies)"]
    STATE["a game state"]
    KB["KeyBindings#lt;Ctx#gt;"]
    CMD["ICommand#lt;Ctx#gt; instances"]
    GAME[PokemonGame]
    EQ["EventQueue#lt;GameEvent#gt;"]
    EV["GameEvent values"]
    CTX["GameContext (copies)"]
    STATIC["Logger static storage"]
    SINKS["ILogSink instances"]
    MAIN["main()"]
    FILE["game.log (ofstream)"]

    APP -->|value: owns| IM
    SVC -.->|ref: non-owning| IM
    STATE -->|value: owns| KB
    KB -->|"shared_ptr: shares"| CMD
    GAME -->|value: owns| EQ
    EQ -->|value: owns| EV
    CTX -.->|ref: non-owning| EQ
    STATIC -->|"static vector#lt;unique_ptr#gt;: owns"| SINKS
    MAIN -->|"transfers ownership (AddSink)"| SINKS
    SINKS -->|value: owns| FILE
```

### Ownership decisions

- **`InputManager` has a single owner.** `Application::input_` owns it by value, and states reach it through `EngineServices::input`. It is the only engine object that states may both read and mutate, because of `RequestQuit()`.
- **Commands are shared, not owned per binding.** `KeyBindings` holds `shared_ptr<ICommand<Ctx>>` because one command object is bound to several keys. For example, `GameplayState` binds the same `MoveCommand` to `W` and `Up` (`src/game/state/GameplayState.cpp:41-56`). Commands are stateless (`execute` is `const`), so sharing is safe.
- **Events are values owned by the queue.** `EventQueue` owns its pending events. `Drain` moves the whole batch into a local first (`EventQueue.h:17-18`), so the batch's lifetime is the `Drain` call. The queue itself is owned by the game (`PokemonGame::events_`). The engine owns no event queue.
- **The logger is process-global.** `Logger`'s sinks live in function-external static storage (`engine/src/logging/Logger.cpp:10`). `main` transfers a `FileSink` in with `AddSink(std::make_unique<FileSink>(...))` (`src/main.cpp:12`). The sinks are destroyed during static destruction, after `main` returns.
- **`LogRecord::message` is a `string_view`.** It points at the caller's string, which is often a temporary built by `std::format` in the macro argument. It is valid only during `Write`, so sinks must format immediately and never store records. Both existing sinks do this.

## 6. Lifecycle

### 6.1 Input within a frame

```mermaid
flowchart LR
    I1["window events → ProcessEvent<br/>(only Closed is handled: shouldQuit_ = true)"]
    I2{"ShouldQuit()?"}
    I3["PollEvents():<br/>previousKeys_ = currentKeys_<br/>currentKeys_[k] = sf::Keyboard::isKeyPressed(k) for every key"]
    I4["states query:<br/>IsKeyDown (held) · WasKeyPressed (edge)<br/>or KeyBindings::poll → Context"]
    I5["state may call RequestQuit()<br/>(seen next frame)"]
    I1 --> I2 -->|no| I3 --> I4 --> I5
    I2 -->|yes| Q[loop exits]
```

- **Keyboard state is sampled, not event-driven.** `PollEvents` polls the OS keyboard state once per frame for every key (`engine/src/input/InputManager.cpp:23-32`). Key events from the window are ignored. Two consequences:
  - A key pressed and released between two samples is never seen.
  - `sf::Keyboard::isKeyPressed` reads global keyboard state, so keys register even when the window isn't focused.
- **Edge detection is per frame.** `WasKeyPressed` is true for exactly one frame, the frame of the down-transition. Overlay states rely on this: the key that opened a menu has already "been pressed", so it doesn't immediately trigger an action in the new state.
- **`KeyBindings::poll` runs the triggered commands in insertion order** on a fresh `Context{}`. When two opposing keys are held, the later binding wins for fields both commands write (documented in `KeyBindings.h:42-45`).

### 6.2 Event queue

```mermaid
flowchart LR
    E1["producers Push(event)<br/>(systems, states, InteractionManager)"]
    E2["pending_"]
    E3["consumer calls Drain(handler)<br/>batch = move(pending_)"]
    E4["std::visit(handler, event) for each"]
    E5["events pushed by handlers<br/>→ new pending_ → next Drain"]
    E1 --> E2 --> E3 --> E4 --> E5 --> E2
```

Moving the batch out before visiting makes re-entrant `Push` from a handler safe. Those events wait until the next `Drain`, so there is no unbounded cascade within a frame. In this codebase the only consumer is `GameplayEventHandler::Process()`, called from `GameplayState::Update` (see [project-overview §8](../project-overview.md#8-application-lifecycle)).

### 6.3 Logger

```mermaid
flowchart TD
    L0["static init: minLevel_ = Trace (ENGINE_DEBUG) / Warning (otherwise);<br/>no sinks"]
    L1["main: AddSink(FileSink(PROJECT_ROOT/game.log)) — file truncated"]
    L2["any LOG_* call:<br/>lock → level check → read frame → unlock<br/>build LogRecord → lock → Write to every sink"]
    L3["Application::Run: SetFrameNumber(n) each frame"]
    L4["Error/Fatal: FileSink flushes immediately"]
    L5["ENGINE_ASSERT failure: LOG_FATAL → abort()<br/>(no destructors run)"]
    L6["main returns → static destruction: sinks destroyed, file closed"]
    L0 --> L1 --> L2 --> L6
    L3 --> L2
    L2 --> L4
    L2 --> L5
```

- **Messages logged before `AddSink` are dropped.** There are no sinks yet. In practice `AddSink` is the first statement of `main` (`src/main.cpp:12`), so nothing is lost.
- **`LOG_TRACE` and `LOG_DEBUG` disappear entirely without `ENGINE_DEBUG`** (`Logger.h:43-49`), including the string-building expressions in their arguments. `LOG_INFO` and above are always compiled. In release they're filtered at runtime by `minLevel_ = Warning`, so the string building still happens for `LOG_INFO` calls in release.

## 7. Other Architectural Considerations

### The three error channels

The engine sets a deliberate policy and documents it in each header (`Result.h:6-17`, `Assert.h:7-21`, `EngineExceptions.h:5-10`):

| Channel | Meaning | Behaviour | Examples |
|---|---|---|---|
| `Result<T,E>` | Expected, recoverable failure | Caller decides; execution continues | `IMetadataSource::load`, `EntityFactory::populate`, `TileAtlas::getTileSprite` |
| `ENGINE_ASSERT[_MSG]` | Programmer error / broken invariant | Log `FATAL`, `std::abort()`, **in every build** | `AssetDatabase` phase checks, `RenderSystem` null renderer, `Result::value()` on `Err`, `Map::tile_at` bounds (`src/game/world/Map.cpp:19`) |
| `EngineException` subclasses | The engine can't start | Thrown during construction, caught once in `main` | Missing metadata file or tile sheet, window creation failure |

The table describes intended use. Observed deviations are listed under risks below.
*Changed in S03:* `Result` is `[[nodiscard]]`. Ignore one only with an explicit `(void)` and a comment.

### Design decisions and tradeoffs

| Decision | Benefit | Cost / tradeoff |
|---|---|---|
| Polled keyboard snapshot instead of event-driven input | Simple, deterministic per-frame state. Edge detection is trivial | Misses sub-frame taps. Not focus-aware. Text input isn't supported |
| `KeyBindings` builds a **value** context per state (Command pattern) | Each state has its own input vocabulary. Rebinding is data-only. States read one struct instead of keys | Requires `Context` to be default-constructible. A virtual call per triggered binding. `shared_ptr` overhead for stateless commands |
| `EventQueue<T>` with `T` = a `std::variant` | No heap allocation per event. Handlers are type-checked. The engine stays independent of game events | Adding an event type recompiles every includer of the variant. Delivery timing is up to whoever calls `Drain` |
| Static global `Logger` | Usable everywhere, including static helpers and headers, with no plumbing | Hidden global state. Logging during static destruction (after the sinks die) would be unsafe. Tests can't isolate sinks |
| Asserts stay on in release | Broken invariants fail loudly with a log line instead of corrupting state | Release builds can abort on conditions that are actually content errors, if a content path reaches an assert |

### Threading

`Logger` is the only thread-aware component: every public method locks `mutex_`. `Log` takes the lock twice per call: once for the level and frame read, once around the sink writes (`Logger.cpp:14-36`). Nothing else in the module is thread-safe, and nothing in the codebase starts threads.

### Potential risks and observations

- **Unused API:**
  - `InputManager::MousePosition` (desktop coordinates, not window or world)
  - `Logger::SetLevel`
  - `Logger::Flush`
  - `ENGINE_ASSERT_DEBUG`

  None of them has a caller.
- **Two separate debug switches.** `ENGINE_DEBUG` (logging) is defined only for the CMake `Debug` config. `NDEBUG` (`ENGINE_ASSERT_DEBUG`) follows the standard per-config CMake defaults. In `RelWithDebInfo` both are "release". The two switches are independent, so a custom configuration could disagree.
- **`Result<T,E>` is ambiguous when `T` and `E` are the same type.** The private constructors `Result(T)` and `Result(E, Tag)` stay distinct, but `std::variant<T,E>` with `T == E` makes `holds_alternative`/`get` ill-formed. No such instantiation exists today.
- **Duplicated code:** `LevelName` is implemented twice, once in each sink (`ConsoleSink.cpp:8-26`, `FileSink.cpp:7-17`).
- **Timestamps:** each sink calls `std::chrono::current_zone()` per record. The comment `[HH:MM:SS.sss]` / `[YYYY-MM-DD ...]` doesn't match the actual `{:%H:%M:%S}` format string.
- **The `ConsoleSink` is disabled.** It is commented out in `main` (`src/main.cpp:11`), so all output goes to `game.log` only, which is truncated on each run.
- **Stale comments:** `EventQueue.h:11` ("by Game, after states_.Update"), `EngineExceptions.h:7-8` (`Game::Run`/`Game::Update`), and paths to `exceptions/…` in `Result.h:10-12`.

## 8. Source References

| Topic | Location |
|---|---|
| Keyboard snapshot and quit flag | `engine/include/engine/input/InputManager.h:20-41`, `engine/src/input/InputManager.cpp:3-40` |
| Key bindings and commands | `engine/include/engine/input/KeyBindings.h:8-46`, `engine/include/engine/input/ICommand.h:7-12` |
| Event queue | `engine/include/engine/events/EventQueue.h:5-27` |
| Logger | `engine/include/engine/logging/Logger.h:15-54`, `engine/src/logging/Logger.cpp:3-63` |
| Sinks | `engine/src/logging/sinks/ConsoleSink.cpp`, `engine/src/logging/sinks/FileSink.cpp` |
| Result | `engine/include/engine/utility/Result.h:6-84` |
| Assertions | `engine/include/engine/utility/Assert.h:7-64` |
| Exceptions | `engine/include/engine/utility/EngineExceptions.h:5-34` |
| Game usage | `src/main.cpp:11-24`, `src/game/state/GameplayState.cpp:41-59`, `include/game/state/GameplayCommands.h`, `include/game/ui/MenuCommands.h`, `include/game/state/MenuInput.h` |

## 9. Unknowns and Limitations

- **The game's command classes and the menu contexts they build** (`MenuContext`, `MenuInput::BindDefaults`) were only located, not analysed. They are covered in [game-states-ui](game-states-ui.md).
- **Whether the `Logger` mutex anticipates future threads** or is defensive isn't stated. `LogRecord` has a commented-out `threadId` field (`LogRecord.h:20`).
