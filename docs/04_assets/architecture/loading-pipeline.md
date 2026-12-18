# Loading pipeline

[← Asset docs](../README.md)

## 1. Overview

All content is loaded and checked **at startup, in three stages**. Each stage reports every error it finds, and the
next stage starts only if there were none:

| Stage | Loads | Done by | Error list |
|---|---|---|---|
| 1. Resources | Sheets, animation sets, tilesets, items, interactions | `AssetDatabase::finalize()` | `AssetDatabase: N content errors:` |
| 2. Prefabs | `prefabs/**/*.prefab.json` | `PrefabLibrary::load` | `Prefabs: N content errors:` |
| 3. Scenes and manifest | `scenes/**/*.scene.json`, warp targets, `game.json`'s `startScene` and `player` | `SceneLibrary::load`, `SessionContent::load` | `Scenes: N content errors:` |

A later stage can't be checked while an earlier one is broken: a prefab's references are checked against the finalized
database, and a scene compiles its placements from the prefab library. After stage 3 nothing reads a content file again.

## 2. Build structure

- CMake project: `PokemonProject` (one project; `engine/` and `games/pokemon_rpg/` are added as subdirectories).
- Targets: `engine` (`AssetDatabase`, `JsonReader`, `Sheet`, `AnimationSet`, `ComponentRegistry`, `PrefabLibrary`),
  `pokemon_rpg` (`GameAssets`, `Tileset`, `SessionContent`, `SceneLibrary`, `PokemonGame`), `PokemonRPG` (the
  executable).
- The engine registers its own kinds (`Sheet`, `AnimationSet`) and calls the game through `IGame::RegisterAssets` and
  `IGame::CreateInitialState`, so the engine never includes a game header.

## 3. Important classes

| Class | Library | Role |
|---|---|---|
| `Application` | engine | Builds the `AssetDatabase` from the game's registrations, finalizes it, then asks the game for the first state |
| `PokemonGame` | game | Implements `IGame`. Owns the `ComponentRegistry` and, from `CreateInitialState` on, the `SessionContent` |
| `AssetDatabase` | engine | One read-only repository per metadata type. `registerFiles<T>` describes a kind (folder, suffix, reader, validator), `loadFolder` collects the files, and `finalize` parses, validates, links and builds the repositories |
| `GameAssets` | game | A namespace. `registerSections` adds the game's kinds (`Interaction`, `Item`, `Tileset`), and `registerAndLoad` also calls `loadFolder` |
| `ComponentAssetRepository<T>` | engine | The entries of one kind, in id order, by value. `AssetHandle<T>` is an index into it |
| `ValidationContext` | engine | Given to validators during `finalize`. `require<T>(id, field)` is the link check between kinds |
| `SessionContent` | game | A plain struct of `PrefabLibrary`, `SceneLibrary` and the player's `ComponentDefs`. `load` runs stages 2 and 3 |

## 4. Class relationships

```mermaid
classDiagram
    namespace engine {
        class Application
        class IGame {
            <<interface>>
            +RegisterAssets(AssetDatabase&)
            +CreateInitialState(EngineServices)
        }
        class AssetDatabase {
            +registerFiles~T~(section, folder, suffix, read, validate)
            +loadFolder(root, source)
            +finalize()
            +find~T~(id) const T*
            +handle~T~(id) AssetHandle~T~
        }
        class IAssetRepository {
            <<interface>>
        }
        class ComponentAssetRepository~T~
        class IAssetResolver {
            <<interface>>
        }
        class ComponentRegistry
        class PrefabLibrary
    }
    namespace pokemon_rpg {
        class PokemonGame
        class GameAssets {
            <<namespace>>
            +registerSections(AssetDatabase&, steps, effects)
            +registerAndLoad(AssetDatabase&, root)
        }
        class SessionContent {
            +PrefabLibrary prefabs
            +SceneLibrary scenes
            +ComponentDefs player
            +load(root, manifest, source, components, assets)$
        }
        class SceneLibrary
        class StepRegistry
    }

    Application "1" *-- "1" IGame : unique_ptr game_
    Application "1" *-- "1" AssetDatabase : value assets_
    PokemonGame ..|> IGame
    AssetDatabase "1" *-- "1" IAssetResolver : unique_ptr resolver_
    AssetDatabase "1" *-- "0..*" IAssetRepository : unique_ptr per type
    ComponentAssetRepository~T~ ..|> IAssetRepository
    PokemonGame "1" *-- "1" ComponentRegistry : value
    PokemonGame "1" *-- "0..1" SessionContent : optional, set in CreateInitialState
    SessionContent "1" *-- "1" PrefabLibrary
    SessionContent "1" *-- "1" SceneLibrary
    PokemonGame ..> GameAssets : RegisterAssets calls
    GameAssets ..> AssetDatabase : registers kinds, loads folder
    AssetDatabase "1" o-- "1" StepRegistry : shared_ptr in parser closures
    PrefabLibrary --> ComponentRegistry : const reference
    PrefabLibrary --> AssetDatabase : const reference
```

## 5. Ownership model

```mermaid
flowchart TD
    main["main()"] -->|"constructs, owns"| App["Application"]
    App -->|"unique_ptr game_ (first member)"| Game["PokemonGame"]
    App -->|"value member assets_"| DB["AssetDatabase"]
    App -->|"value member resources_"| RC["ResourceCache"]
    RC -.->|"reference: resolver"| Res
    DB -->|"unique_ptr resolver_"| Res["FileSystemAssetResolver"]
    DB -->|"unique_ptr per type"| Repo["ComponentAssetRepository&lt;T&gt;"]
    Repo -->|"contains by value"| Meta["Sheet, AnimationSet, Tileset,<br/>ItemMetadata, InteractionAssetMetadata"]
    DB -->|"std::function in Section"| Parsers["reader / validator closures"]
    Parsers -->|"shared_ptr&lt;const&gt;: shares ownership"| Steps["StepRegistry, ItemEffectRegistry"]
    Parsers -.->|"raw pointer / reference"| Res

    Game -->|"value member"| CR["ComponentRegistry"]
    Game -->|"value member"| Rand["Random"]
    Game -->|"value member"| Man["ContentManifest"]
    Game -->|"std::optional"| SC["SessionContent"]
    CR -.->|"reference captured by creature spawn"| Rand
    SC -->|"value"| PL["PrefabLibrary"]
    SC -->|"value"| SL["SceneLibrary"]
    SC -->|"value"| Player["ComponentDefs player"]
    PL -.->|"const reference"| CR
    PL -.->|"const reference"| DB
```

Key points, with evidence:

- **The resolver lives on the heap** because parser closures capture a pointer to it, and `LoadAssets` returns the
  database by value (a move) ([AssetDatabase.h:296-297](../../../engine/include/engine/assets/AssetDatabase.h#L296-L297),
  [AssetDatabase.cpp:33-44](../../../engine/src/assets/AssetDatabase.cpp#L33-L44)). For the same reason
  `GameAssets` hands each closure a `shared_ptr<const StepRegistry>` and not a pointer to anything on the stack
  ([GameAssets.cpp:12-36](../../../games/pokemon_rpg/src/content/GameAssets.cpp#L12-L36)).
- **`finalize()` drops the raw JSON**: each section's `entries` and `files` are cleared once the repositories are
  built ([AssetDatabase.cpp:212-219](../../../engine/src/assets/AssetDatabase.cpp#L212-L219)). The closures stay,
  and with them the shared step and effect registries.
- **`PrefabLibrary` borrows `ComponentRegistry` and `AssetDatabase`** by `const&` and requires them to outlive it
  ([PrefabLibrary.h:43-46, 81-84](../../../engine/include/engine/ecs/PrefabLibrary.h#L43-L46)). That holds because
  `Application` destroys its `game_` member last ([Application.h:39](../../../engine/include/engine/core/Application.h#L39)),
  while `assets_` is declared after it, so the database is destroyed **before** `PokemonGame` and its
  `SessionContent`. Nothing uses the library during destruction, so the order is safe. Still, the library's references
  briefly dangle. *Inference from member order; not exercised by a test.*
- **`PokemonGame` member order is deliberate**: `random_` before `components_` (spawn closures capture `Random&`),
  `components_` before `sessionContent_` (the libraries reference it)
  ([PokemonGame.h:45-53](../../../games/pokemon_rpg/include/pokemon_rpg/app/PokemonGame.h#L45-L53)).

## 6. Lifecycle

```mermaid
flowchart TD
    A["PokemonGame ctor: reads game.json (ContentManifest),<br/>registerEngineComponents + registerGameComponents"]
    B["Application ctor: LoadAssets"]
    C["AssetDatabase ctor: resolver,<br/>registerFiles Sheet, AnimationSet"]
    D["PokemonGame::RegisterAssets → GameAssets::registerAndLoad:<br/>registerFiles Interaction, Item, Tileset, loadFolder"]
    E{"finalize(): parse every entry,<br/>validate + link"}
    F["AssetLoadException<br/>(stage 1 errors)"]
    G["repositories built, raw JSON released,<br/>database read-only"]
    H["PokemonGame::CreateInitialState → SessionContent::load"]
    I{"PrefabLibrary::load"}
    J["AssetLoadException 'Prefabs'"]
    K{"SceneLibrary::load + checkWarps<br/>+ startScene + player prefab"}
    L["AssetLoadException 'Scenes'"]
    M["sessionContent_ emplaced, <br/>StateFactory::MakeGameplay"]
    N["GameplayState::OnEnter: GameSession(startScene)"]
    O["Play: content read-only"]
    P["Shutdown: states popped, then Application members<br/>in reverse order, game_ last"]

    A --> B --> C --> D --> E
    E -->|"any error"| F
    E -->|"ok"| G --> H --> I
    I -->|"any error"| J
    I -->|"ok"| K
    K -->|"any error"| L
    K -->|"ok"| M --> N --> O --> P
```

- `PokemonGame` registers the components in its constructor, **before** the database exists. Component checks only
  look up assets when called (`ComponentCheck::require`), and the first call comes in stage 2
  ([PokemonGame.cpp:16-24](../../../games/pokemon_rpg/src/app/PokemonGame.cpp#L16-L24)).
- `SessionContent` is loaded in `CreateInitialState` because it is the first hook that receives the **finalized**
  database ([PokemonGame.cpp:48-54](../../../games/pokemon_rpg/src/app/PokemonGame.cpp#L48-L54)).
- Stage 3 collects scene errors, unknown warp targets, an unknown `startScene` and a broken `player` prefab into
  **one** list. The player is compiled with `compile()` rather than looked up, so a template named as the player is
  reported too ([SessionContent.cpp:187-191](../../../games/pokemon_rpg/src/session/SessionContent.cpp#L187-L191)).

## 7. Other architectural considerations

- **One error format everywhere**: `<file>: <path>: <message>`, e.g.
  `scenes/route_1.scene.json: entities[2].components.collider.size: required key is missing`. `JsonReader` makes the
  path, `ComponentCheck` and `TypeCheck` extend it, and the loaders prepend the file.
- **Ids come from paths** (`findAssetFiles`, D42): a file can't declare a duplicate or mismatching id. Files and folders
  whose names start with `_` are skipped as drafts
  ([AssetFiles.h](../../../engine/include/engine/assets/AssetFiles.h)).
- **Registration closures are the extension point**: a new kind is one `registerFiles<T>` call with a reader and a
  validator. `registerSection<T>` (many entries in one file) still exists for tuning-style data.
- **Threading**: none. Loading runs on the main thread inside `Application`'s constructor.
- **Risk (observed)**: an `AssetHandle<T>` is just an index, and nothing ties it to the database that issued it. A
  handle from another database (in tests) would read the wrong entry. The header documents this
  ([AssetHandle.h](../../../engine/include/engine/assets/AssetHandle.h)).

## 8. Source references

| What | Where |
|---|---|
| Database lifecycle comment, members | [AssetDatabase.h:22-53, 296-302](../../../engine/include/engine/assets/AssetDatabase.h#L22-L53) |
| `registerFiles`, file parser | [AssetDatabase.h:93-115, 267-288](../../../engine/include/engine/assets/AssetDatabase.h#L93-L115) |
| `finalize` | [AssetDatabase.cpp:174-220](../../../engine/src/assets/AssetDatabase.cpp#L174-L220) |
| `LoadAssets`, `Application` ctor | [Application.cpp:18-47](../../../engine/src/core/Application.cpp#L18-L47) |
| Game kinds | [GameAssets.cpp](../../../games/pokemon_rpg/src/content/GameAssets.cpp) |
| `PokemonGame` members, hooks | [PokemonGame.h](../../../games/pokemon_rpg/include/pokemon_rpg/app/PokemonGame.h), [PokemonGame.cpp](../../../games/pokemon_rpg/src/app/PokemonGame.cpp) |
| Stages 2 and 3, warp checks | [SessionContent.cpp](../../../games/pokemon_rpg/src/session/SessionContent.cpp) |

## 9. Unknowns and limitations

- `ResourceCache` (textures, fonts) is separate from `AssetDatabase` and not covered here: see
  [engine-render](../../01_architecture/modules/engine-render.md).
- The database is moved once (out of `LoadAssets`). Code that captured `this` of the database would break on that
  move, so the code avoids it (the heap resolver, shared registries). No test moves a database after registering a
  kind that captures `this`.
