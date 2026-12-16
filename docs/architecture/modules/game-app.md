# game-app

Folders: `games/pokemon_rpg/include/pokemon_rpg/app`, `games/pokemon_rpg/src/app`, plus `games/pokemon_rpg/app/main.cpp`. Layer `app`: may include every game layer.

## 1. Overview

The top of the game: `main` works out where assets and the log live, adds the file log sink, and runs an engine
`Application` with a `PokemonGame`. `PokemonGame` implements the engine's `IGame` hooks: it reads `game.json`,
supplies the `EngineConfig`, registers and loads the game's assets, then the prefabs and scenes, and creates the first
state. It also owns the game-wide services that every state reaches through `GameContext`.

## 2. Important types

| Type | Role |
|---|---|
| `LaunchOptions` | `parse(args, envAssets, exeDir)` → `Result<LaunchOptions, std::string>`. Asset root: `--assets <dir>`, else `POKEMON_ASSETS`, else `<exe dir>/assets`. Log: `--log <path>`, else `<exe dir>/game.log`. Both made absolute. |
| `PokemonGame` | `IGame`. Owns `GameConfig`, the asset root, the `ContentManifest`, `Random` (seeded from `GameConfig::seed`), the `ComponentRegistry` with the engine's and the game's components, the `SessionContent` (prefabs, scenes, player) and the `EventBus`. |
| `IGame` (engine) | `Config`, `RegisterAssets`, `CreateInitialState`, `OnFrameEnd`, `OnShutdown`. |
| `GameConfig` (core) | Window title and size, frame-rate limit, tile size, seed. |

## 3. Class relationships

```mermaid
classDiagram
    class IGame {
        <<interface>>
        +Config() EngineConfig*
        +RegisterAssets(AssetDatabase)*
        +CreateInitialState(EngineServices) IGameState_ptr*
        +OnFrameEnd(FrameTime)
        +OnShutdown()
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
        +Run() int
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
    PokemonGame ..> GameplayState : CreateInitialState, through StateFactory
    LaunchOptions ..> PokemonGame : asset root
```

## 4. Ownership and lifetime

- `Application::game_` is its first member, so `PokemonGame` is destroyed last, after the states (cleared in
  `Shutdown`) and every engine subsystem. That is what makes the references in `GameContext` safe.
- Inside `PokemonGame`, `content_` is declared after `assetRoot_` (loaded from it) and `random_` after `config_`
  (seeded from it). `components_` comes after `random_`, which its spawn functions refer to, and
  `sessionContent_` after `components_`, which its prefabs refer to. The prefabs also refer to the `AssetDatabase`, which
  is destroyed before the game, but nothing uses them after `Shutdown` has cleared the states.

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
    M->>M: Logger::AddSink(FileSink(logFile))
    M->>PG: PokemonGame(assetRoot)
    PG->>CML: load(FileSystemAssetResolver(root)) (game.json; throws on any problem)
    M->>App: Application(game)
    App->>PG: Config()
    App->>DB: AssetDatabase(config)
    App->>PG: RegisterAssets(db): GameAssets::registerAndLoad (asset files by folder)
    App->>DB: finalize() (parse, validate and link, build repositories)
    App->>App: ResourceCache, RenderSystem (opens the window)
    App->>PG: CreateInitialState(services)
    PG->>SC: load(assetRoot, manifest, components, db) (prefabs, then scenes)
    PG-->>App: StateFactory::MakeGameplay(GameContext)
    App->>SM: Push(gameplay)
    M->>App: Run()
```

Any exception before `Run` returns (`AssetLoadException`, `EngineException`) is caught in `main`, logged as FATAL,
and the process exits with 1.

During `Run`, each frame calls `states_.Update`, then `PokemonGame::OnFrameEnd` (which dispatches the event bus), then
`states_.Render` ([engine-core](engine-core.md)).

## 6. Source references

| Topic | File |
|---|---|
| Entry point | `games/pokemon_rpg/app/main.cpp` |
| Arguments | `games/pokemon_rpg/src/app/LaunchOptions.cpp` |
| IGame hooks | `games/pokemon_rpg/src/app/PokemonGame.cpp` |
| Engine side | `engine/src/core/Application.cpp` |
