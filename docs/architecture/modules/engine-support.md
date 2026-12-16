# engine-support

Folders: `engine/include/engine/{logging,utility,math}`, `engine/src/logging`, `engine/src/utility`.

## 1. Overview

Infrastructure every other folder uses: a static `Logger` with pluggable sinks, the error-handling trio (`Result`,
`ENGINE_ASSERT`, `EngineException`), the executable's directory, small math value types, and two helpers the games
share (R11): a seeded `Random` and a `LifetimeToken` for callbacks that capture `this`; and `TypeDispatcher`, handlers
keyed by the dynamic type of a polymorphic value (R10).

## 2. Important types

| Type | Role |
|---|---|
| `Logger` | Static: `setLevel`, `addSink`, `setFrameNumber`, `log`, `flush`. Guarded by a mutex; each record carries the frame number `Application` sets. |
| `ILogSink`, `FileSink`, `ConsoleSink` | Where records go. The game adds one `FileSink` (`game.log` next to the executable by default). |
| `LogLevel`, `LogRecord` | `Trace`, `Debug`, `Info`, `Warning`, `Error`, `Fatal`; one formatted record. |
| `Result<T, E>` | `[[nodiscard]]` value-or-error for expected failures: `Ok`, `Err`, `ok()`, `value()`, `error()`. Reading the wrong side asserts. |
| `ENGINE_ASSERT`, `ENGINE_ASSERT_MSG` | Broken invariants: log and `std::abort()`, in **every** build. |
| `ENGINE_ASSERT_DEBUG` | Expensive checks: compiled out when `NDEBUG` is set (Release). |
| `EngineException`, `AssetLoadException`, `RendererInitException` | Unrecoverable startup failures, caught once in `main`. |
| `Random` | Seeded `std::mt19937`: `range(lo, hi)` (int, inclusive), `chance(in)` (1 in `in`), `uniform(lo, hi)` (float). Not copyable. Each game owns one and seeds it (the RPG from `GameConfig::seed`, Flappy from `FlappyConfig`). The same seed gives the same draws for a given standard library. |
| `LifetimeToken` | A member of an object whose callbacks capture `this`: `guard(fn)` returns a callable that calls `fn` while the token exists and does nothing after; `watch()` gives a copyable `Watch` (`expired()`) for code outside the owner. Not copyable or movable; declared after what its callbacks reach. |
| `TypeDispatcher<TBase, R, Args...>` | A handler per type derived from `TBase`: `add<T>(handler)`, `find(value)` by `typeid(value)` (exact type; nullptr if none), `missing(types)` (the names of (name, `type_index`) pairs without a handler). The RPG's `StepHandlers`, `ItemEffectHandlers` and `MoveRunner` derive from it. |
| `executableDir()` | The running executable's folder (`ExecutablePath.h`), so paths don't depend on the working directory. |
| `Vec2<T>` (`Vec2f`, `Vec2i`, `Vec2u`), `Rect<T>` (`FloatRect`, `IntRect`), `Range<T>`, `AABB` | Math value types; `AABB::intersects`. |

## 3. Class relationships

```mermaid
classDiagram
    class Logger {
        <<static>>
        +setLevel(LogLevel)
        +addSink(unique_ptr~ILogSink~)
        +setFrameNumber(uint64_t)
        +log(LogLevel, string_view)
        +flush()
        -sinks_ vector~unique_ptr~ILogSink~~
        -minLevel_ LogLevel
    }
    class ILogSink {
        <<interface>>
    }
    class FileSink
    class ConsoleSink
    class LogRecord
    class EngineException
    class AssetLoadException
    class RendererInitException

    ILogSink <|.. FileSink
    ILogSink <|.. ConsoleSink
    Logger "1" *-- "0..*" ILogSink : unique_ptr
    Logger ..> LogRecord : builds per message
    EngineException <|-- AssetLoadException
    EngineException <|-- RendererInitException
```

## 4. Error policy

```mermaid
flowchart TD
    A["Something went wrong"] --> B{"Can the program continue?"}
    B -- "no, at startup (bad content, no window)" --> C["throw EngineException subtype"]
    C --> D["main: LOG_FATAL, return 1"]
    B -- "yes, an expected miss (unknown id, refused grant)" --> E["return Result#lt;T, E#gt;::Err"]
    E --> F["caller handles it or discards it with (void) and a comment"]
    B -- "the code broke its own invariant" --> G["ENGINE_ASSERT: log, abort (also in Release)"]
```

- Never assert on content: content errors are found at load time and reported as exceptions listing every problem.
- Per-frame paths log at TRACE or log once (a `warned_` set). `LOG_TRACE` and `LOG_DEBUG` compile to nothing unless
  `ENGINE_DEBUG` is defined (the Debug build).

## 5. Source references

| Topic | File |
|---|---|
| Logger and macros | `engine/include/engine/logging/Logger.h`, `engine/src/logging/Logger.cpp` |
| Sinks | `engine/src/logging/sinks/FileSink.cpp`, `engine/src/logging/sinks/ConsoleSink.cpp` |
| Asserts | `engine/include/engine/utility/Assert.h` |
| `Result` | `engine/include/engine/utility/Result.h` |
| Exceptions | `engine/include/engine/utility/EngineExceptions.h` |
| `Random` | `engine/include/engine/utility/Random.h` |
| `LifetimeToken` | `engine/include/engine/utility/LifetimeToken.h` |
| `TypeDispatcher` | `engine/include/engine/utility/TypeDispatcher.h` |
