# Project Overview

> *Changed in S20:* no `PROJECT_ROOT` define. The exe reads `<exe dir>/assets` (copied there on every build by the
> `copy_assets` target) or `--assets`/`POKEMON_ASSETS`, and logs to `<exe dir>/game.log`. `/assets/` is tracked in git.

## 1. What the project is

A C++20 2D game written as two layers:

- **`engine`**: a reusable static library. It owns the main loop, ECS, asset database, rendering, input, logging and a state stack. It knows nothing about the game.
- **`PokemonProject`**: an open-world creature-collecting RPG executable. It plugs into the engine through a small set of extension points (§6) and supplies all game rules, content and UI.

SFML 3.1 handles windowing, input, textures and text. Metadata is JSON, parsed by a vendored nlohmann::json.

## 2. Build structure

There is **one CMake project** (`project(PokemonProject)`, `CMakeLists.txt:3`). `engine/` is added with `add_subdirectory` rather than as a separately configured project, but it is a distinct library target with its own public include root. These docs treat engine and game as the two top-level modules.

| Target | Kind | Sources | Include roots | Links |
|---|---|---|---|---|
| `engine` | static library (`engine/CMakeLists.txt:12`) | `engine/src/**` | PUBLIC `engine/include` (`"engine/..."`), PUBLIC `engine/third_party/include` (`"external/json.hpp"`) | PUBLIC SFML Graphics/Window/System; PUBLIC `ENGINE_DEBUG` in Debug (`engine/CMakeLists.txt:46-48`) |
| `PokemonProject` | executable (`CMakeLists.txt:37`) | `src/main.cpp`, `src/game/**` | PRIVATE `include` (`"game/..."`) | `engine`, SFML; PRIVATE `PROJECT_ROOT` define |
| `check_engine_boundary` | custom target, `ALL` (`CMakeLists.txt:30`) | runs `tools/check_engine_boundary.cmake` | n/a | `PokemonProject` depends on it |
| `SFML` | external, `FetchContent` 3.1.0 (`CMakeLists.txt:16-25`) | n/a | n/a | n/a |

*Changed in S01/S02:* `src/game/**` moved into a `game` static library (PUBLIC `include/`, PUBLIC `PROJECT_ROOT`, links `engine`); `PokemonProject` is `src/main.cpp` linking `game`; `game` depends on `check_engine_boundary`. `tests/CMakeLists.txt` adds `engine_tests` and `game_tests` (doctest, CTest). See ARCHITECTURE.md §2.

```mermaid
flowchart LR
    subgraph External
        SFML["SFML 3.1<br/>(FetchContent)"]
        JSON["nlohmann::json<br/>(vendored, engine/third_party)"]
    end
    subgraph Build["CMake project: PokemonProject"]
        ENGINE["engine<br/>static library"]
        EXE["PokemonProject<br/>executable"]
        CHECK["check_engine_boundary<br/>custom target"]
    end
    ENGINE -->|PUBLIC link| SFML
    ENGINE -->|PUBLIC include| JSON
    EXE -->|PRIVATE link| ENGINE
    EXE -->|add_dependencies| CHECK
    CHECK -.->|scans engine/ sources| ENGINE
```

**How the boundary is enforced.** The game may depend on the engine, never the reverse. Two mechanisms enforce this:

1. **Include paths.** The engine's include roots don't contain `include/game`, so `#include "game/..."` from engine code fails to compile (`engine/CMakeLists.txt:1-10`).
2. **The `check_engine_boundary` script.** It fails the build on relative includes (`"../"`) and on game identifiers (`GameConstants`, `AssetPaths`) anywhere in `engine/include` or `engine/src`, including comments (`tools/check_engine_boundary.cmake:24`).

**Outside the build:**
- `assets/` is copied into the build directory at configure time (`CMakeLists.txt:78-79`).
- `scripts/*.py` are offline content tools: spritesheet slicing, PMD animation import, metadata generation and procedural maps. No target references them.

## 3. Module map

| Module | Directories | Responsibility |
|---|---|---|
| [engine-core](modules/engine-core.md) | `engine/{core,services,state,time}` | Application, main loop, game plug-in interface, state stack, frame clock |
| [engine-ecs](modules/engine-ecs.md) | `engine/{ecs,math}` | Entities, component storage, archetype-driven entity construction, generic systems |
| [engine-assets](modules/engine-assets.md) | `engine/assets` | Type-keyed metadata repositories loaded once at startup |
| [engine-render](modules/engine-render.md) | `engine/render` | Per-frame draw queue sorted by layer and z, SFML backend, tile atlas |
| [engine-support](modules/engine-support.md) | `engine/{input,events,logging,utility}` | Keyboard state and bindings, typed event queue, logging, `Result`/asserts/exceptions |
| [game-core](modules/game-core.md) | `src/main.cpp`, `game/{core,gameplay,events}` | Bootstrap (`PokemonGame`), service context, per-frame gameplay orchestration, event handling |
| [game-states-ui](modules/game-states-ui.md) | `game/{state,ui}` | Concrete states (gameplay, pause, inventory, dialogue) and menu UI |
| [game-ecs](modules/game-ecs.md) | `game/ecs` | RPG components and systems: movement, collision, interaction, inventory, NPC AI, animation selection |
| [game-assets](modules/game-assets.md) | `game/assets` | RPG metadata types, asset paths, registration with the engine's database |
| [game-world](modules/game-world.md) | `game/world` | Tile map, map loading, the world's `Registry` |

## 4. Module dependencies

The edges below come from `#include` directives between directories, as compiled at `8c8e9d2`. Dotted edges are *incidental*: they pull in a single small header (an enum or config struct), not a subsystem.

```mermaid
flowchart TB
    subgraph Game["Game (PokemonProject executable)"]
        GCORE[game-core]
        GSTATE[game-states-ui]
        GECS[game-ecs]
        GWORLD[game-world]
        GASSETS[game-assets]
    end
    subgraph Engine["Engine (engine static library)"]
        ECORE[engine-core]
        EECS[engine-ecs]
        ERENDER[engine-render]
        EASSETS[engine-assets]
        ESUP[engine-support]
    end

    GCORE --> GSTATE
    GCORE --> GECS
    GCORE --> GWORLD
    GCORE --> GASSETS
    GSTATE --> GCORE
    GSTATE --> GECS
    GECS --> GSTATE
    GECS --> GWORLD
    GWORLD --> GECS
    GWORLD --> GASSETS

    GCORE ==> ECORE
    GSTATE ==> ECORE
    GSTATE ==> ERENDER
    GECS ==> EECS
    GECS ==> ESUP
    GWORLD ==> EECS
    GASSETS ==> EASSETS

    ECORE --> EASSETS
    ECORE --> ERENDER
    ECORE --> ESUP
    ECORE -.->|IGameState.h includes Registry.h| EECS
    EECS --> EASSETS
    EECS -.->|RenderLayer enum| ERENDER
    ERENDER --> EASSETS
    EASSETS -.->|EngineConfig| ECORE
    EASSETS --> ESUP
```

Thick arrows (`==>`) cross the engine/game boundary. Only the main crossing edges are drawn. In practice every game module also uses `engine-ecs` and `engine-support`.

**What the graph shows:**

- **No edge points from the engine to the game.** The build enforces this (§2).
- **Within the engine**, the only cycles go through small headers:
  - `engine-assets` needs `EngineConfig` (`engine/include/engine/assets/AssetDatabase.h:8`) for the tile size.
  - `IGameState.h` includes `Registry.h` but doesn't use it (`engine/include/engine/state/IGameState.h:4`). *Changed in S06:* removed.
- **Within the game, the directories form cycles:**
  - `game-ecs ⇄ game-states-ui`: `InteractionManager` (in `game/ecs/interaction`) includes `StateFactory` and `DialogueState` (`include/game/ecs/interaction/InteractionManager.h:5-6`) and pushes states. The states, in turn, include ECS components.
  - `game-ecs ⇄ game-world`: `MovementSystem.h` includes `Map.h` (`include/game/ecs/movement/MovementSystem.h:6`). `Tile.h` includes `MovementMode.h` (`include/game/world/Tile.h:5`), and `MapLoader.cpp` spawns entities with ECS components. *Changed in S15:* the movement side is gone (`INavigationQuery`, `world/Traversal.h`); only `MapLoader.cpp` still includes `game/ecs` (S16). *Changed in S16:* gone; `MapSpawner` (`session/`) spawns, and `game/world` includes nothing from `game/ecs`.
  - `game-states-ui ⇄ game-core`: states take `GameContext` and `GameplayState` owns `GameController`. `PokemonGame` creates the first state through `StateFactory`.

  These are include-level cycles only. Every target still compiles, because the cycle is broken by headers. They show where responsibilities are mixed (see §8).

## 5. Top-level class structure across the boundary

### 5.1 Bootstrap and services

This diagram shows how the game plugs into the engine and how services reach the states.

```mermaid
classDiagram
    namespace Engine {
        class IGame {
            <<interface>>
            +Config() EngineConfig
            +RegisterAssets(AssetDatabase&)
            +CreateInitialState(EngineServices) unique_ptr~IGameState~
        }
        class Application {
            -EngineConfig config_
            -AssetDatabase assets_
            -InputManager input_
            -StateMachine~IGameState~ states_
            -unique_ptr~RenderSystem~ renderSystem_
            -GameClock clock_
            +Application(unique_ptr~IGame~)
            +Run()
        }
        class EngineServices {
            <<struct>>
            +InputManager& input
            +const AssetDatabase& assets
            +StateMachine& states
            +const GameClock& clock
        }
        class StateMachine~State~ {
            +Push(unique_ptr~State~)
            +Pop()
            +Replace(unique_ptr~State~)
            +Update(dt)
            +Render(RenderSystem&, dt)
        }
        class IGameState {
            <<abstract>>
            +OnEnter()
            +OnExit()
            +Update(dt)*
            +Render(RenderSystem&, dt)*
            +BlocksUpdateBelow() bool
            +BlocksRenderBelow() bool
        }
        class EngineConfig {
            <<struct>>
        }
        class AssetDatabase
        class RenderSystem
        class InputManager
        class GameClock
        class EventQueue~T~
    }
    namespace Game {
        class PokemonGame {
            -EventQueue~GameEvent~ events_
        }
        class GameContext {
            <<struct>>
            +EngineServices engine
            +EventQueue~GameEvent~& events
        }
        class StateFactory {
            <<namespace>>
            +MakeGameplay(GameContext)
            +MakePause(GameContext)
            +MakeInventory(GameContext, Registry&, EntityID)
            +MakeDialogue(GameContext, string)
        }
        class GameplayState
        class PauseState
        class InventoryState
        class DialogueState
    }

    IGame <|.. PokemonGame
    Application ..> IGame : calls hooks during construction only
    Application "1" *-- "1" EngineConfig
    Application "1" *-- "1" AssetDatabase
    Application "1" *-- "1" InputManager
    Application "1" *-- "1" StateMachine
    Application "1" *-- "1" RenderSystem : unique_ptr
    Application "1" *-- "1" GameClock
    Application ..> EngineServices : creates
    StateMachine "1" *-- "0..*" IGameState : unique_ptr stack
    IGameState <|-- GameplayState
    IGameState <|-- PauseState
    IGameState <|-- InventoryState
    IGameState <|-- DialogueState
    EngineServices --> InputManager
    EngineServices --> AssetDatabase
    EngineServices --> StateMachine
    EngineServices --> GameClock
    PokemonGame "1" *-- "1" EventQueue : events_
    GameContext "1" *-- "1" EngineServices : by value
    GameContext --> EventQueue : reference
    PokemonGame ..> StateFactory : CreateInitialState
    StateFactory ..> IGameState : creates
    GameplayState "1" *-- "1" GameContext
    PauseState "1" *-- "1" GameContext
    InventoryState "1" *-- "1" GameContext
    DialogueState "1" *-- "1" GameContext
```

Evidence:
- `IGame` hooks: `engine/include/engine/core/IGame.h:24-32`.
- `Application` members: `engine/include/engine/core/Application.h:35-41`.
- `EngineServices`: `engine/include/engine/services/EngineServices.h:16-22`.
- `GameContext`: `include/game/core/GameContext.h:12-16`.
- `PokemonGame::events_`: `include/game/core/PokemonGame.h:23`.
- State stack: `engine/include/engine/state/StateMachine.h:141`.

`Application` keeps no `IGame&` member: the reference is used only inside its constructor (`engine/src/core/Application.cpp:17-27`). *Changed in S07:* `Application` owns the game (`std::unique_ptr<IGame> game_`, first member) and calls `OnFrameEnd`/`OnShutdown` on it.

### 5.2 Gameplay session

This diagram shows what exists while `GameplayState` is entered, and where it reaches into engine types.

```mermaid
classDiagram
    namespace Engine {
        class Registry
        class EntityFactory {
            +addFieldBuilder(field, FieldBuilder)
            +populate(Registry&, EntityID, archetypeId, x, y, layer) Result
        }
        class AnimationSystem {
            +update(Registry&, dt)
        }
        class AssetDatabase
        class RenderSystem
        class KeyBindings~Context~
        class EventQueue~T~
    }
    namespace Game {
        class GameplayState {
            -GameContext ctx_
            -InteractionManager interactions_
            -AnimationSystem animationSystem_
            -unique_ptr~GameplayEventHandler~ eventHandler_
            -KeyBindings~PlayerControlComponent~ bindings_
            -unique_ptr~GameController~ controller_
            -EntityID cameraEntity_
        }
        class GameController {
            -EntityFactory entityFactory_
            -World world_
            -EntityID playerId_
            +update(dt, PlayerControlComponent)
            +changeMap(mapId, x, y)
        }
        class World {
            -MapLoader loader_
            -Registry registry_
            -Map active_map_
            +loadMap(mapId)
        }
        class MapLoader
        class Map
        class GameplayEventHandler {
            +Process()
        }
        class InteractionManager {
            +HandleRequested(InteractionRequested)
            +Update()
        }
    }

    GameplayState "1" *-- "0..1" GameController : unique_ptr, set in OnEnter
    GameplayState "1" *-- "0..1" GameplayEventHandler : unique_ptr, set in OnEnter
    GameplayState "1" *-- "1" InteractionManager
    GameplayState "1" *-- "1" AnimationSystem
    GameplayState "1" *-- "1" KeyBindings
    GameplayState ..> RenderSystem : submits draws in Render()
    GameController "1" *-- "1" EntityFactory
    GameController "1" *-- "1" World
    GameController --> AssetDatabase
    GameController --> EventQueue
    World "1" *-- "1" MapLoader
    World "1" *-- "1" Registry
    World "1" *-- "1" Map
    MapLoader --> EntityFactory
    MapLoader --> AssetDatabase
    EntityFactory --> AssetDatabase
    AnimationSystem --> AssetDatabase
    GameplayEventHandler --> EventQueue
    GameplayEventHandler --> Registry
    GameplayEventHandler --> InteractionManager
    GameplayEventHandler --> AssetDatabase
```

Evidence:
- `GameplayState` members: `include/game/state/GameplayState.h:28-38`.
- Session objects created in `OnEnter`: `src/game/state/GameplayState.cpp:66-74`.
- `GameController`: `include/game/gameplay/GameController.h:31-35`.
- `World`: `include/game/world/World.h:21-23`.
- `MapLoader` references: `include/game/world/MapLoader.h:27-28`.
- `GameplayEventHandler` references: `include/game/events/GameplayEventHandler.h:23-26`.

## 6. Engine extension points used by the game

The engine has no compile-time knowledge of the game. Each game feature enters through one of these seams:

| Seam | Engine side | Game side | Mechanism |
|---|---|---|---|
| Bootstrap | `IGame` (`engine/include/engine/core/IGame.h:24`) | `PokemonGame` (`include/game/core/PokemonGame.h:15`) | Virtual interface, called by `Application`'s constructor |
| Engine config | `EngineConfig` (`engine/include/engine/core/EngineConfig.h:14`) | `PokemonGame::Config` (`src/game/core/PokemonGame.cpp:10-20`) | Value struct returned by the game |
| Asset kinds | `AssetDatabase::registerSection<T>` (`engine/include/engine/assets/AssetDatabase.h:49-63`) | `GameAssets::registerAndLoad` registers `PmdAnimation`, `Interaction`, `Item` (`src/game/assets/GameAssets.cpp:14-16`) | Type-keyed repositories (`std::type_index`) with a parser per section |
| Archetype fields | `EntityFactory::addFieldBuilder` (`engine/include/engine/ecs/EntityFactory.h:26-31`) | `makeGameEntityFactory` adds `interaction`, `pmdAnimation` (`include/game/ecs/factories/GameEntityFactory.h:7-13`) | `std::function` keyed by JSON field name |
| Animation formats | `ClipResolver` (`engine/include/engine/ecs/systems/AnimationSystem.h:32`) | `PmdClipResolver::make` (`include/game/ecs/animation/PmdClipResolver.h:12-14`) | `std::function` tried before the engine's packed-strip resolver |
| States | `IGameState` (`engine/include/engine/state/IGameState.h:6`) | Gameplay, Pause, Inventory, Dialogue | Virtual interface on a deferred stack |
| Events | `EventQueue<T>` (`engine/include/engine/events/EventQueue.h:5`) | `EventQueue<GameEvent>`, where `GameEvent` is a `std::variant` (`include/game/events/GameEvents.h:20-24`) | Template; the game supplies the variant and the `std::visit` handler |
| Input commands | `KeyBindings<Ctx>`, `ICommand<Ctx>` (`engine/include/engine/input/`) | `GameplayCommands`, `MenuCommands` | Template on a game-defined context struct; commands held by `shared_ptr` |
| Components | `Registry::add<T>` (`engine/include/engine/ecs/Registry.h:56`) | All `game/ecs/**/…Component.h` | Any type; pools are created lazily per `type_index` |

## 7. Ownership across the whole program

```mermaid
flowchart TD
    MAIN["main() stack frame"]
    LOGGER["Logger (static)"]
    SINK[FileSink]
    GAME[PokemonGame]
    EVQ["EventQueue#lt;GameEvent#gt;"]
    APP[Application]
    CFG[EngineConfig]
    ADB[AssetDatabase]
    REPOS["ComponentAssetRepository#lt;T#gt; × N"]
    INPUT[InputManager]
    SM["StateMachine#lt;IGameState#gt;"]
    STATES["IGameState stack<br/>GameplayState, Pause/Inventory/Dialogue overlays"]
    RS[RenderSystem]
    REND["SFMLRenderer<br/>(window, texture cache)"]
    ATLAS[TileAtlas]
    CLOCK[GameClock]
    CTX["GameContext (copy per state)"]
    CTRL[GameController]
    EF[EntityFactory]
    WORLD[World]
    REG[Registry]
    MAP[Map]
    EH[GameplayEventHandler]
    IM[InteractionManager]

    MAIN -->|value: owns, declared 1st| GAME
    MAIN -->|value: owns, declared 2nd| APP
    LOGGER -->|"static vector#lt;unique_ptr#gt;: owns"| SINK
    GAME -->|value: owns| EVQ
    APP -->|value: owns| CFG
    APP -->|value: owns| ADB
    APP -->|value: owns| INPUT
    APP -->|value: owns| SM
    APP -->|value: owns| CLOCK
    APP -->|unique_ptr: owns| RS
    ADB -->|unique_ptr: owns| REPOS
    RS -->|unique_ptr: owns| REND
    RS -->|value: owns| ATLAS
    ATLAS -.->|ref: non-owning| REPOS
    SM -->|unique_ptr: owns| STATES
    STATES -->|value: owns| CTX
    CTX -.->|ref: non-owning| EVQ
    CTX -.->|refs: non-owning| ADB
    CTX -.->|refs: non-owning| SM
    STATES -->|"unique_ptr: owns (GameplayState)"| CTRL
    STATES -->|"unique_ptr: owns (GameplayState)"| EH
    STATES -->|"value: owns (GameplayState)"| IM
    CTRL -->|value: owns| EF
    CTRL -->|value: owns| WORLD
    WORLD -->|value: owns| REG
    WORLD -->|value: owns| MAP
    EF -.->|ref: non-owning| ADB
    EH -.->|ref: non-owning| REG
    EH -.->|ref: non-owning| IM
```

**Lifetime rules that hold the graph together.** All of these are enforced by declaration order or construction sequence, not by the type system:

1. **`PokemonGame` outlives `Application`.** States hold `GameContext::events`, a reference to `PokemonGame::events_`. `main` declares `game` before `app` (`src/main.cpp:15-16`), and the rule is stated in `IGame.h:20-22`.
2. **Assets outlive render and states.** `RenderSystem`'s `TileAtlas` keeps a reference to the `Render` repository (`engine/include/engine/render/atlases/TileAtlas.h:22`), and states keep `const AssetDatabase&` through `EngineServices`. Members are destroyed in reverse declaration order (`Application.h:35-41`), so `renderSystem_` and `states_` are destroyed before `assets_`.
3. **References into `AssetDatabase` stay valid after `finalize()`.** Repositories are heap objects held by `unique_ptr` (`AssetDatabase.h:116`), and the database is read-only after startup. So `const T*` from `find<T>()`, the `TileAtlas` reference and the references captured by `PmdClipResolver` don't dangle. This holds even though `LoadAssets` returns the database by value (`engine/src/core/Application.cpp:8-14`).
4. **`EntityFactory` is declared before `World`.** `World`'s `MapLoader` holds a reference to the factory (`include/game/gameplay/GameController.h:33`). *Changed in S16:* `World` no longer uses the factory; `GameSession` passes it to `MapSpawner`.
5. **The `GameplayEventHandler` holds `Registry&`, but only for one gameplay session.** It is created after `GameController` in `OnEnter` and reset before it in `OnExit` (`src/game/state/GameplayState.cpp:72-74`, `105-106`). At `8c8e9d2`, `OnExit` is never reached, so in practice both are destroyed by `~GameplayState` in reverse member order, which destroys the controller first (see [game-core §6.2](modules/game-core.md#62-gameplay-session-gamecontroller-and-gameplayeventhandler)).

## 8. Application lifecycle

```mermaid
flowchart TD
    A["main: Logger::AddSink(FileSink → game.log)"]
    B["main: construct PokemonGame<br/>(EventQueue#lt;GameEvent#gt; default-constructed)"]
    C["Application ctor: config_ = game.Config()"]
    D["AssetDatabase ctor registers engine sections<br/>Render, Collision, Animation, archetypes"]
    E["game.RegisterAssets → GameAssets::registerAndLoad<br/>register PmdAnimation/Interaction/Item; loadFile × 5"]
    F["assets.finalize(): build one repository per section, drop raw JSON"]
    G["RenderSystem: SFMLRenderer opens window; TileAtlas loads tile sheet"]
    H["states_.Push(game.CreateInitialState(services))<br/>queued, not yet applied"]
    I["Run(): frame loop while window open"]
    J["First Update(): pending Push applied → GameplayState::OnEnter<br/>creates GameController (loads map 1, spawns player), event handler, camera"]
    K["Steady state: Update + Render each frame"]
    L["Exit: window closed or InputManager::ShouldQuit()"]
    M["Application destroyed (reverse member order):<br/>clock → renderSystem_ (window) → states_ → input_ → assets_ → config_"]
    N["PokemonGame destroyed (event queue)"]
    O["Static Logger sinks destroyed at program exit"]
    X["Exception escapes → LOG_FATAL, return 1"]

    A --> B --> C --> D --> E --> F --> G --> H --> I --> J --> K --> L --> M --> N --> O
    C -.->|AssetLoadException etc.| X
    K -.-> X
```

### Frame loop (`engine/src/core/Application.cpp:44-70`)

```mermaid
flowchart LR
    F1["clock_.BeginFrame(wall dt)<br/>Logger::SetFrameNumber"] --> F2["pump RenderSystem::pollEvent<br/>→ InputManager::ProcessEvent"]
    F2 --> F3{ShouldQuit?}
    F3 -->|yes| EXIT[leave loop]
    F3 -->|no| F4["input_.PollEvents()<br/>key edge state"]
    F4 --> F5["states_.Update(dt)<br/>top-down until BlocksUpdateBelow,<br/>then apply pending Push/Pop/Replace"]
    F5 --> F6["states_.Render(renderSystem, dt)<br/>beginFrame → states bottom-up → endFrame"]
    F6 --> F7["clock_.EndFrame()"]
    F7 --> F1
```

What the lifecycle code establishes:

- **Initialization is all-or-nothing.** Every startup failure is an exception that propagates out of the `Application` constructor to `main`'s catch block (`src/main.cpp:20-24`). There is no partial-start recovery.
- **Gameplay content loads lazily.** The map and player are created in `GameplayState::OnEnter`, which first runs at the end of the first frame's `Update`, not during application construction (`src/game/state/GameplayState.cpp:62-74`).
- **`OnExit` isn't called at shutdown.** States still on the stack are destroyed by `std::vector<std::unique_ptr<State>>`'s destructor (`StateMachine.h:141`). Only `Pop`/`Replace` call `OnExit` (`StateMachine.h:113-133`). `GameplayState`'s members are still released through its destructor. *Changed in S07:* `Application::Run` drains the stack with `StateMachine::Clear()` (top → bottom), then calls `IGame::OnShutdown()`.
- **Game events are drained in only one place.** `GameplayEventHandler::Process()` runs from `GameplayState::Update` (`src/game/state/GameplayState.cpp:139-140`). While an overlay that blocks updates is on top (Pause, Inventory, Dialogue all keep the default `BlocksUpdateBelow() == true`), events those overlays push, such as `DialogueFinished` and `ItemConsumed`, wait until the overlay pops and gameplay updates again.

## 9. Design decisions and tradeoffs

| Decision | Benefit | Cost / tradeoff |
|---|---|---|
| **Game plugs in through `IGame` hooks.** `Application` owns the subsystems and the loop. | The engine controls startup order and destruction order. The game supplies only data and its first state. | The game's lifetime requirement ("outlive `Application`") is a convention in `main`. Nothing in the types enforces it. |
| **`EngineServices` is a non-templated bundle of references.** The game extends it by composition (`GameContext`). | The engine doesn't need to be templated on the game's event type. Contexts are cheap to copy, and a copy can't dangle because of a temporary wrapper. | Every copy is a set of raw references. Any object that stores a context relies on rules 1–2 in §7. |
| **`AssetDatabase` is keyed by `std::type_index`.** Sections are registered at runtime. | New asset kinds need no engine change. The `find<T>()` lookup is type-safe at the call site. | A missing section is detected at runtime (`ENGINE_ASSERT_MSG`, `AssetDatabase.h:75-77`). One metadata type maps to one section. |
| **Archetype fields are extended with string-keyed builders.** | The engine never names a game component. Bad content degrades to warnings, not lost entities. | Field names are unchecked strings. A typo in content or code fails silently apart from a log line. |
| **State stack operations are deferred.** | States can push or pop during their own `Update` without invalidating the loop. | The first state's `OnEnter` happens inside the first frame. Shutdown skips `OnExit`. |
| **Gameplay objects are scoped to the session.** `GameController` and the event handler are created in `OnEnter` and reset in `OnExit`. | The registry and map exist only while gameplay is active, so handlers can hold `Registry&` without null checks. | `GameplayState::Render` dereferences `controller_` unconditionally (`src/game/state/GameplayState.cpp:147`). This relies on `Render` never running before `OnEnter`, which the deferred stack guarantees today. |
| **Typed events are a `std::variant` drained by the game.** | No virtual dispatch or heap allocation per event. Handlers are checked at compile time through `std::visit`. | Every new event recompiles every includer of `GameEvents.h`. Delivery is tied to `GameplayState` being updated (§8). |
| **The boundary is enforced in the build.** | Architectural drift is caught at build time, not in review. | The grep-based check can't distinguish an identifier in a comment from real usage, by design. |

## 10. Cross-cutting observations

All of the following are observed in the code, not inferred.

- **The engine is single-threaded.** No `std::thread`, `std::async` or atomics appear in engine or game code. `Logger` has a mutex (`engine/include/engine/logging/Logger.h:39`), but nothing calls it from another thread.
- **Only variable timestep is used.** `GameClock` keeps a fixed-step accumulator (`ShouldRunFixedUpdate`, `ConsumeFixedStep`), but `Application::Run` never calls them (`engine/src/core/Application.cpp:44-70`).
- **Four `GameEvent` alternatives are never pushed:** `PlayerJumped`, `InventoryOpened`, `GamePaused` and `GameResumed` have handlers but no producer. The only `Push` call sites are `ItemPickupSystem.cpp:14`, `DialogueState.cpp:43`, `InventoryState.cpp:20`, `InteractionManager.h:94,101` and `InteractionSystem.h:59`.
- **The tile size is configured twice.** The engine gets it through `EngineConfig::tileSize`, but `GameplayState` computes camera bounds from `GameConstants::TILE_SIZE` directly (`src/game/state/GameplayState.cpp:27-28`). Both come from the same constant today (`src/game/core/PokemonGame.cpp:17`).
- **`InteractionManager` lives in `game/ecs/interaction/`** but holds no components. It is a session-level orchestrator that pushes states (`include/game/ecs/interaction/InteractionManager.h:84`), and it causes the `game-ecs → game-states-ui` cycle in §4.
- **Some comments still name the deleted `Game` class:**
  - `engine/include/engine/events/EventQueue.h:11`
  - `engine/include/engine/services/EngineServices.h:11`
  - `engine/include/engine/time/GameClock.h:14`
  - `engine/include/engine/utility/EngineExceptions.h:7`, `engine/src/render/SFMLRenderer.cpp:21`
  - `engine/src/render/RenderSystem.cpp:15`

## 11. Source references

| Topic | Location |
|---|---|
| Entry point | `src/main.cpp:9-25` |
| Plug-in interface | `engine/include/engine/core/IGame.h:24-32` |
| Application construction and loop | `engine/include/engine/core/Application.h:27-46`, `engine/src/core/Application.cpp:8-70` |
| Service bundles | `engine/include/engine/services/EngineServices.h:16-22`, `include/game/core/GameContext.h:12-16` |
| State stack | `engine/include/engine/state/StateMachine.h:9-143`, `engine/include/engine/state/IGameState.h:6-17` |
| Game bootstrap | `include/game/core/PokemonGame.h:15-24`, `src/game/core/PokemonGame.cpp:10-30` |
| Gameplay session | `include/game/state/GameplayState.h:15-39`, `src/game/state/GameplayState.cpp:32-143` |
| Gameplay orchestration | `include/game/gameplay/GameController.h:18-39`, `src/game/gameplay/GameController.cpp:21-58` |
| Asset registration | `engine/src/assets/AssetDatabase.cpp:37-52`, `src/game/assets/GameAssets.cpp:12-25` |
| Boundary check | `tools/check_engine_boundary.cmake`, `CMakeLists.txt:30-35` |

## 12. Unknowns and limitations

- **Intended `OnExit` behaviour at shutdown.** The `TODO` in `GameplayState::OnExit` (`src/game/state/GameplayState.cpp:104`) suggests saving will go there. Whether `OnExit` is meant to run at shutdown isn't settled in code. *Changed in S07:* settled by D9: it runs.
- **The intended home for events produced while overlays are active** (§8) is not documented in code. It's unclear whether the delay is deliberate.
- **`changeMap` is never called.** `GameController::changeMap` (`src/game/gameplay/GameController.cpp:60-64`) is defined, but nothing calls it at `8c8e9d2`, so map transitions are not exercised.
- The module dependency graph comes from `#include` directives. It doesn't capture link-time-only dependencies, but none were found.
