# Project overview

PokemonProject is a C++20 / SFML 3.1 2D engine (`engine/`) and a creature-collecting RPG built on it
(`games/pokemon_rpg/`). A second game, Flappy, runs on the same engine (`games/flappy/`,
[modules/flappy.md](modules/flappy.md)). This page shows how the pieces fit together. The module pages go into detail.

## 1. Build structure

One CMake project (`project(PokemonProject)` in the root `CMakeLists.txt`, which holds the options, FetchContent, the
checks and three `add_subdirectory` calls). `engine/CMakeLists.txt`, `games/pokemon_rpg/CMakeLists.txt` and
`games/flappy/CMakeLists.txt` (each with its `tests/CMakeLists.txt`) are added with `add_subdirectory`; none is a
separate project. `Flappy` and `PokemonRPG` are built into the build root, the test executables into
`<build>/<project folder>/tests/`.

| Target | Kind | Links | Sources |
|---|---|---|---|
| `engine` | static library | SFML Graphics/Window/System | `engine/include/engine/**`, `engine/src/**` |
| `pokemon_rpg` | static library | `engine` (public) | `games/pokemon_rpg/include/pokemon_rpg/**`, `games/pokemon_rpg/src/**` |
| `PokemonRPG` | executable, built into the build root | `pokemon_rpg` | `games/pokemon_rpg/app/main.cpp` |
| `flappy` | static library | `engine` (public) | `games/flappy/include/flappy/**`, `games/flappy/src/**` |
| `Flappy` | executable | `flappy` | `games/flappy/app/main.cpp` |
| `engine_tests` | doctest executable | `engine`, `engine_test_support` | `engine/tests` (defined in `engine/tests/CMakeLists.txt`) |
| `pokemon_rpg_tests`, `flappy_tests` | doctest executables | `pokemon_rpg` / `flappy`, each + `engine_test_support` | `games/pokemon_rpg/tests`, `games/flappy/tests` |
| `engine_test_support` | interface library | | `engine/tests/support` (`TempFolder.h`, `HeadlessRenderer.h`), for the engine's and the games' tests |
| `registry_death_test`, `registry_each_guard_death_test` (Debug only) | death tests | `engine` | `engine/tests` |
| `ecs_benchmark` | executable | `engine` | `engine/tests/EcsBenchmark.cpp` |
| `check_engine_boundary`, `check_layers`, `check_flappy_layers` | build-time checks | | `tools/*.cmake` |
| `copy_assets`, `copy_flappy_assets` | build steps | | copy `games/pokemon_rpg/assets/` next to `PokemonRPG`, and `games/flappy/assets/` (as `flappy_assets/`) plus the UI font next to `Flappy` |

Every source file is listed explicitly in CMake; nothing is globbed.

`cmake/ProjectHelpers.cmake` (included by the root) holds what the targets share: `project_warnings` (`-Wall -Wextra`,
used by the test, death-test and benchmark executables only), `project_static_runtime` (MinGW static C++ runtime, D11),
`add_project_tests` (a doctest executable with the shared entry point `cmake/doctest_main.cpp`, registered with CTest
as `<target>: <case>`) and `copy_assets_next_to`
(the two copy steps above; the RPG's removes the old copy first).

## 2. Layers and dependencies

### 2.1 Engine

The engine never includes game code. `check_engine_boundary` fails the build on a `pokemon_rpg/` (or old `game/`) or `flappy/` include, a `../` include
or a game name, even in a comment. Every engine name is in `namespace engine` (R05, D72); the helpers that public
headers have to show (`ENGINE_ASSERT`'s `fail`, the event bus's channels) are in `engine::detail`. The check also fails
an engine header that doesn't open `namespace engine` or has a `using namespace`. Each game's names are in its own namespace
(`pokemon_rpg`, `flappy`), and `check_layers` applies the same two rules to its headers. The games qualify engine names in
their headers (`engine::Registry&`) and name the ones a `.cpp` file uses in `using engine::X;` lines after its
includes (a namespace alias for a namespace, `namespace SortKey = engine::SortKey;`), inside the game's namespace.
Forward declarations of engine types (`namespace engine { class Registry; }`) come before it. The `main()` functions are
global and name what they use the same way (`using pokemon_rpg::PokemonGame;`). Inside the engine, folders are grouped into modules but are not strictly layered:
the graph below is the real include graph between engine folders (`logging` and `utility`, which nearly every
folder uses, are left out).

```mermaid
flowchart LR
    subgraph core_mod["engine-core"]
        core["core"]
        state["state"]
        time["time"]
        services["services"]
    end
    subgraph render_mod["engine-render"]
        render["render"]
        resources["resources"]
    end
    ecs["ecs"]
    assets["assets"]
    events["events"]
    input["input"]
    math["math"]
    physics["physics"]

    core --> assets
    core --> input
    core --> render
    core --> resources
    core --> services
    core --> state
    core --> time
    services --> assets
    services --> input
    services --> resources
    services --> state
    services --> time
    state --> render
    state --> time
    render --> core
    render --> input
    render --> resources
    render --> math
    resources --> assets
    resources --> math
    ecs --> assets
    ecs --> render
    ecs --> time
    ecs --> math
    assets --> core
    assets --> ecs
    assets --> math
    input --> math
    physics --> ecs
    physics --> math
```

`events` depends only on `logging` and `utility`. Nothing in the engine includes `physics`: it is for the games. The cycles (`core` ↔ `render`, `core` ↔ `assets`, `assets` ↔ `ecs`)
are single headers: `SFMLRenderer` and `AssetDatabase` read `EngineConfig`, `DirectionNaming` reads the `Direction`
enum, and `ecs` reads `RenderLayer` and `FrameTime`.

### 2.2 Game

The game is layered (ARCHITECTURE.md §3.2). A layer includes only layers to its left:
`core ← events ← content ← world ← ecs ← domain ← session ← state/ui ← app`. `check_layers` enforces it on every
build, with the table in `games/pokemon_rpg/layers.cmake`; a file in an unknown folder, a `../` include or a `flappy/` include fails it too. The graph shows the includes that exist
today (an arrow means "includes").

```mermaid
flowchart RL
    app["app"] --> state["state"]
    app --> session["session"]
    app --> ecs["ecs"]
    app --> content["content"]
    app --> core["core"]
    state --> ui["ui"]
    state --> session
    state --> domain["domain"]
    state --> ecs
    state --> world["world"]
    state --> events["events"]
    state --> content
    state --> core
    session --> domain
    session --> ecs
    session --> world
    session --> events
    session --> content
    session --> core
    domain --> ecs
    domain --> events
    domain --> content
    domain --> core
    ecs --> world
    ecs --> events
    ecs --> content
    ecs --> core
    world --> content
    world --> core
    content --> core
    subgraph engine_lib["engine (static library)"]
        engine["engine"]
    end
    core -.-> engine
    events -.-> engine
```

Every game layer includes engine headers (dotted arrows shown for two only). `ui` includes no other game layer.

### 2.3 Flappy (second game)

Flappy depends on `engine` only and has its own layer table, checked by the same script
(`check_layers.cmake -DGAME=flappy` with `games/flappy/layers.cmake`, target `check_flappy_layers`): `core ← events ← content ← ecs ← domain ← session ←
state ← app`. Neither game includes the other, so the engine is their only shared code.

```mermaid
flowchart LR
    engine["engine"]
    game["pokemon_rpg (RPG)"]
    flappy["flappy"]
    PokemonRPG["PokemonRPG.exe"]
    Flappy["Flappy.exe"]
    game --> engine
    flappy --> engine
    PokemonRPG --> game
    Flappy --> flappy
```

Both executables follow the same pattern: `main` parses launch options, adds a file log sink and runs
`Application(std::make_unique<XGame>(...))`. Both games then plug into the same seams: an `IGame` that owns the game's
services and dispatches its `EventBus` in `onFrameEnd`, a session that owns a `Registry` and a `SystemScheduler`, states
on the engine's `StateMachine`, and their own asset sections. Both draw from `engine::Random` (R11). Flappy works
around what the engine leaves to each game or lacks: its own launch options, and a text width it
estimates instead of asking `RenderSystem::textWidth`. See
[modules/flappy.md](modules/flappy.md) and
[ENGINE-REUSE.md](../03_flappy/ENGINE-REUSE.md).

## 3. Main runtime objects

`main` builds a `PokemonGame` and hands it to `Application`, which owns everything else. `GameplayState` owns the
`GameSession`, which owns the world and the gameplay services.

```mermaid
classDiagram
    class Application
    class PokemonGame
    class IGame
    class AssetDatabase
    class ResourceCache
    class InputManager
    class StateMachine~IGameState~
    class IGameState
    class IInteractionPresenter
    class RenderSystem
    class GameClock
    class EventBus
    class GameplayState
    class ExplorationState
    class BattleState
    class GameSession
    class World
    class Registry
    class SpatialIndex
    class InventoryService
    class InteractionDirector
    class SessionScheduler
    class StateStackPresenter
    class SessionContent

    IGame <|.. PokemonGame
    Application "1" *-- "1" IGame : unique_ptr
    Application "1" *-- "1" AssetDatabase
    Application "1" *-- "1" ResourceCache
    Application "1" *-- "1" InputManager
    Application "1" *-- "1" StateMachine~IGameState~
    Application "1" *-- "1" RenderSystem : unique_ptr
    Application "1" *-- "1" GameClock
    PokemonGame "1" *-- "1" EventBus
    PokemonGame "1" *-- "0..1" SessionContent : prefabs, scenes, player
    StateMachine~IGameState~ "1" *-- "0..*" IGameState : unique_ptr stack
    IGameState <|-- GameplayState
    IGameState <|-- ExplorationState
    IGameState <|-- BattleState
    ExplorationState --> GameSession : const reference, steers by its PlayerInput outside a battle
    BattleState --> GameSession : const reference, steers by its PlayerInput and draws the HUD in a battle
    IInteractionPresenter <|.. StateStackPresenter
    GameplayState "1" *-- "0..1" GameSession : unique_ptr
    GameplayState "1" *-- "1" StateStackPresenter
    GameSession "1" *-- "1" World
    GameSession "1" *-- "1" SpatialIndex
    GameSession "1" *-- "1" InventoryService
    GameSession "1" *-- "1" InteractionDirector
    GameSession "1" *-- "1" SessionScheduler
    World "1" *-- "1" Registry
    GameSession --> SessionContent : const reference
    GameSession --> EventBus : reference
    InteractionDirector --> IInteractionPresenter : reference
    RenderSystem --> ResourceCache : reference
```

`SessionScheduler` is `SystemScheduler<SessionContext>`. States reach the engine through `EngineServices`
(references to input, assets, the state stack, the clock and the resource cache) inside `GameContext`, which adds
the game's `EventBus`, `GameConfig`, `Random`, `ContentManifest` and `SessionContent`. `ExplorationState`, `BattleState` and the overlays
get a `UiContext` (input, the state stack, the resource cache, the UI font) and what else they use (D196, D197).

Declaration order is the ownership argument. `Application` declares `game_` first, then `config_`, `assets_`,
`resources_`, ..., so the game outlives every subsystem and the asset database outlives every state and session.
`PokemonGame`'s prefabs also refer to the database, but nothing uses them once the states are cleared. `GameSession` declares `world_` and `spatial_` before `navigation_`, `inventory_` and `interactions_`, which
hold references to them.

## 4. Startup and asset load

```mermaid
flowchart TD
    A["main: LaunchOptions::parse (--assets, POKEMON_ASSETS, exe dir)"] --> B["PokemonGame ctor: ContentManifestLoader::load(game.json)"]
    B --> C["Application ctor: IGame::config"]
    C --> D["AssetDatabase ctor: engine kinds Sheet, AnimationSet"]
    D --> E["PokemonGame::registerAssets: GameAssets::registerAndLoad"]
    E --> F["registerSections: Interaction, Item, Tileset"]
    F --> G["loadFolder: every sheet, tileset, animation set, item and interaction file"]
    G --> H["finalize: parse every entry (images resolved and checked)"]
    H --> I["finalize: validate and link every entry (file: path: message)"]
    I --> J{"any errors?"}
    J -- "yes" --> X["AssetLoadException: main logs FATAL, exit 1"]
    J -- "no" --> K["build one ComponentAssetRepository per kind"]
    K --> L["ResourceCache, RenderSystem (opens the window)"]
    L --> M["createInitialState: SessionContent::load: every prefab, then every scene"]
    M -- "bad prefab or scene" --> X
    M --> N["Push GameplayState (applied at the end of the first StateMachine::update)"]
    N --> O["GameplayState::onEnter: GameSession enters the start scene; pushes ExplorationState"]
```

`game.json` names the start scene, the player prefab and the UI font. Every other asset has one file and is found by
folder and suffix: the path is the id, and a name that starts with `_` is skipped. Errors come in three stages, each with
its full list: resources (`finalize`), prefabs, then scenes.
References are `assets://` paths under one asset root; a reference that leaves the root or names a missing
file fails the load. The database is immutable after `finalize`, which is what makes the `const T*` and
`AssetHandle<T>` values handed out later safe to keep.

## 5. One frame

```mermaid
sequenceDiagram
    participant App as "Application::run"
    participant Clock as "GameClock"
    participant Input as "InputManager"
    participant SM as "StateMachine"
    participant CS as "ExplorationState or BattleState"
    participant GS as "GameplayState"
    participant Sess as "GameSession"
    participant Sched as "SessionScheduler"
    participant Game as "PokemonGame"
    participant Bus as "EventBus"
    participant RS as "RenderSystem"

    App->>Clock: beginFrame(wall dt) returns FrameTime
    App->>Input: beginFrame, handleEvent per WindowEvent
    App->>SM: update(frameTime)
    SM->>CS: update (top state first, stops at blocksUpdateBelow)
    CS->>CS: poll the keymap: a GameplayIntent
    CS->>Sess: PlayerInput: steer(intent.control)
    SM->>GS: update
    GS->>Sess: tick(frameTime)
    Sess->>Sched: runFrame(ctx)
    Note over Sched: Input, FixedUpdate x fixedSteps, Update, PostUpdate, Presentation
    Sess->>Sess: apply a pending map change (publishes MapLoaded)
    SM->>SM: apply queued push/pop/replace
    App->>Game: onFrameEnd(frameTime)
    Game->>Bus: dispatch()
    Bus->>Bus: deliver queued events in rounds (handlers may publish)
    App->>SM: render(renderSystem)
    SM->>RS: beginFrame, each visible state's render, endFrame
```

Facts published during the update (`InteractionRequested`, `ItemGranted`, `ItemUsed`, `MapLoaded`) are delivered
once per frame in `onFrameEnd`, never re-entrantly. Commands are plain method calls (`InventoryService::use`,
`GameSession::requestMapChange`). The fixed-step systems run `fixedSteps` times with `fixedDt` (60 Hz, at most 5 a
frame, `GameClock`).

## 6. Where to read next

| Topic | Page |
|---|---|
| Application, IGame, state stack, clock | [engine-core](modules/engine-core.md) |
| Registry, sparse sets, `each`, scheduler | [engine-ecs](modules/engine-ecs.md) |
| Volumes, boxes, sweeps, slides, shapes, arcs, who is near | [engine-physics](modules/engine-physics.md) |
| Draw commands, sort keys, culling, resource handles | [engine-render](modules/engine-render.md) |
| Sections, validation, link phase, resolver | [engine-assets](modules/engine-assets.md) |
| EventBus | [engine-events](modules/engine-events.md) |
| Window events, keys, bindings | [engine-input](modules/engine-input.md) |
| Logging, Result, asserts, math | [engine-support](modules/engine-support.md) |
| The game layers | [game-core](modules/game-core.md) to [game-app](modules/game-app.md), see the [index](README.md) |
