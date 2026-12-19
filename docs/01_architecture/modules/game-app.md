# game-app

Folders: `games/pokemon_rpg/include/pokemon_rpg/app`, `games/pokemon_rpg/src/app`, plus `games/pokemon_rpg/app/main.cpp`. Layer `app`: may include every game layer.

## 1. Overview

The top of the game: `main` works out where assets and the log live, adds the file log sink, and runs an engine
`Application` with a `PokemonGame`. `PokemonGame` implements the engine's `IGame` hooks: it reads `game.json`,
supplies the `EngineConfig`, registers and loads the game's assets, then the prefabs and scenes, and creates the first
state. It also owns the game-wide services that states reach through `GameContext`, and overlays through the smaller `UiContext` made from it.

## 2. Important types

| Type | Role |
|---|---|
| `LaunchOptions` | `parse(args, envAssets, exeDir)` → `Result<LaunchOptions, std::string>`. Asset root: `--assets <dir>`, else `POKEMON_ASSETS`, else `<exe dir>/assets`. Log: `--log <path>`, else `<exe dir>/game.log`. Both made absolute. |
| `PokemonGame` | `IGame`. Owns `GameConfig`, the asset root, the `ContentManifest`, `Random` (seeded from `GameConfig::seed`), the `ComponentRegistry` with the engine's and the game's components, the `SessionContent` (prefabs, scenes, player) and the `EventBus`. |
| `IGame` (engine) | `config`, `registerAssets`, `createInitialState`, `onFrameEnd`, `onShutdown`. |
| `GameConfig` (core) | Window title and size, frame-rate limit, tile size, seed. |

## 3. Class relationships

```mermaid
classDiagram
    class IGame {
        <<interface>>
        +config() EngineConfig*
        +registerAssets(AssetDatabase)*
        +createInitialState(EngineServices) IGameState_ptr*
        +onFrameEnd(FrameTime)
        +onShutdown()
    }
    class PokemonGame {
        -config_ GameConfig
        -assetRoot_ path
        -content_ ContentManifest
        -random_ Random
        -components_ ComponentRegistry
        -sessionContent_ optional~SessionContent~
        -events_ EventBus
    }
    class Application {
        +run() int
        -game_ unique_ptr~IGame~
        -assets_ AssetDatabase
        -states_ StateMachine~IGameState~
    }
    class LaunchOptions {
        +assetRoot path
        +logFile path
        +parse(args, envAssets, exeDir)$ Result
    }
    class GameContext {
        +engine EngineServices
        +events EventBus
        +config GameConfig
        +random Random
        +content ContentManifest
        +sessionContent SessionContent
    }
    class GameplayState

    IGame <|.. PokemonGame
    Application "1" *-- "1" IGame : first member
    PokemonGame ..> GameContext : builds, references its own members
    PokemonGame ..> GameplayState : createInitialState, through StateFactory
    LaunchOptions ..> PokemonGame : asset root
```

## 4. Ownership and lifetime

- `Application::game_` is its first member, so `PokemonGame` is destroyed last, after the states (cleared in
  `shutdown`) and every engine subsystem. That is what makes the references in `GameContext` safe.
- Inside `PokemonGame`, `content_` is declared after `assetRoot_` (loaded from it) and `random_` after `config_`
  (seeded from it). `components_` comes after `random_`, which its spawn functions refer to, and
  `sessionContent_` after `components_`, which its prefabs refer to. The prefabs also refer to the `AssetDatabase`, which
  is destroyed before the game, but nothing uses them after `shutdown` has cleared the states.

## 5. Runtime flow: startup and asset load

```mermaid
sequenceDiagram
    participant M as "main"
    participant LO as "LaunchOptions"
    participant PG as "PokemonGame"
    participant CML as "ContentManifestLoader"
    participant App as "Application"
    participant DB as "AssetDatabase"
    participant SC as "SessionContent"
    participant SM as "StateMachine"

    M->>LO: parse(args, POKEMON_ASSETS, exe dir)
    alt "bad argument"
        LO-->>M: Err: message on stderr, exit 2
    end
    M->>M: Logger::addSink(FileSink(logFile))
    M->>PG: PokemonGame(assetRoot)
    PG->>CML: load(FileSystemAssetResolver(root)) (game.json; throws on any problem)
    M->>App: Application(game)
    App->>PG: config()
    App->>DB: AssetDatabase(config)
    App->>PG: registerAssets(db): GameAssets::registerAndLoad (asset files by folder)
    App->>DB: finalize() (parse, validate and link, build repositories)
    App->>App: ResourceCache, RenderSystem (opens the window)
    App->>PG: createInitialState(services)
    PG->>SC: load(assetRoot, manifest, components, db) (prefabs, then scenes)
    PG-->>App: StateFactory::makeGameplay(GameContext)
    App->>SM: push(gameplay)
    M->>App: run()
```

Any exception before `run` returns (`AssetLoadException`, `EngineException`) is caught in `main`, logged as FATAL,
and the process exits with 1.

During `run`, each frame calls `states_.update`, then `PokemonGame::onFrameEnd` (which dispatches the event bus), then
`states_.render` ([engine-core](engine-core.md)).

## 6. Source references

| Topic | File |
|---|---|
| Entry point | `games/pokemon_rpg/app/main.cpp` |
| Arguments | `games/pokemon_rpg/src/app/LaunchOptions.cpp` |
| IGame hooks | `games/pokemon_rpg/src/app/PokemonGame.cpp` |
| Engine side | `engine/src/core/Application.cpp` |
