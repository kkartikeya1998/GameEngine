# Engine Assets

> *Changed in S18:* each accumulated entry records its source file. `finalize()` parses every entry, runs the
> section validators (`registerSection<T>(name, parser, validator)`, `ValidationContext`), and throws one
> `AssetLoadException` listing every `<file>:<id>: <Section>: <message>` before building any repository (D28).
> The engine validates Render, Collision and Animation.
>
> *Changed in S20:* the database owns a `FileSystemAssetResolver(EngineConfig::assetRoot)` (`resolver()`, engine
> `IAssetResolver`), and Render/Animation texture paths are resolved when parsed. Game registration reads the manifest,
> not `AssetPaths.h` (deleted).
>
> *Changed in S19:* repositories store a `std::vector<T>` in id order plus `id → index`; `handle<T>(id)` and
> `get<T>(handle)` sit next to `find<T>(id)` (`AssetHandle.h`). `finalize()` parses every section before validating
> any, so validators can check references with `ValidationContext::require<T>(id, field)` (link phase). Archetypes
> check `render`/`collision`/`animation` and each field registered with `registerArchetypeField`; other fields fail
> the load. `InteractionManager::active_` (below) is now `InteractionDirector::active_`, an `AssetHandle` (D29).

## 1. Overview

The engine's **metadata** database: everything that describes assets, as opposed to the binary assets themselves. The game loads JSON files at startup, and the database turns them into typed, immutable lookup tables keyed by string id:

- sprite rectangles and scales (`Render`)
- collision boxes (`Collision`)
- packed-strip animations (`Animation`)
- entity archetypes (`archetypes`)
- any section the game registers (`Item`, `Interaction`, `PmdAnimation`)

It does **not** load textures, fonts or maps:

- Textures are loaded lazily by the renderer and by the tile atlas ([engine-render](engine-render.md)).
- Fonts are loaded by the game states.
- Map files are loaded by `MapLoader` ([game-world](game-world.md)).

| Directory | Contents |
|---|---|
| `engine/include/engine/assets/` | `AssetDatabase`, `AssetError` |
| `engine/include/engine/assets/repositories/` | `IAssetRepository`, `ComponentAssetRepository<T>` |
| `engine/include/engine/assets/source/` | `IMetadataSource`, `JsonMetadataSource` |
| `engine/include/engine/assets/metadata/` | `RenderAssetMetadata` (+ `RenderData`), `CollisionAssetMetadata` (+ `CollisionData`), `AnimationAssetMetadata`, `ArchetypeDefinition`, `AssetMetadataName`, `DirectionNaming` |
| `engine/src/assets/` | `AssetDatabase.cpp`, the four `fromJson` implementations, `JsonMetadataSource.cpp` |

The core design idea is that **the database is generic over metadata types.** A section is registered as "JSON key → C++ type + parser", and lookup is by C++ type (`find<T>(id)`). The engine registers its four sections. The game adds its own sections without touching engine code.

## 2. Build Structure

- **CMake project:** `PokemonProject` (root). This module is part of the `engine` static library (`engine/CMakeLists.txt:26-31`).
- **Translation units:** `AssetDatabase.cpp`, `AnimationAssetMetadata.cpp`, `ArchetypeDefinition.cpp`, `CollisionAssetMetadata.cpp`, `RenderAssetMetadata.cpp`, `JsonMetadataSource.cpp`. The repositories are header-only templates.
- **Depends on (engine):**
  - engine-core: `EngineConfig`, for the world tile size used by `Render` parsing (`AssetDatabase.h:8`)
  - engine-support: `Logger`, `Result`, `ENGINE_ASSERT`, `AssetLoadException`
  - engine-ecs: `Direction`, but only through `DirectionNaming.h:4`
- **External:**
  - nlohmann::json (`external/json.hpp`), part of the public API: `fromJson` signatures and `IMetadataSource::load` return JSON
  - SFML, for `sf::IntRect` in `RenderData` and `AnimationAssetMetadata`
- **Used by:**
  - engine: `Application` (owns it), `EntityFactory`, `AnimationSystem`, `RenderSystem`/`TileAtlas`
  - game: `GameAssets` (registration and loading), and lookups in `MapLoader`, `InventorySystem`, `InventoryState`, `InteractionManager`, `PmdClipResolver`, `GameEntityFactory`

## 3. Important Classes

| Type | Kind | Role |
|---|---|---|
| `AssetDatabase` | class | Registry of sections and their repositories. It has two phases: setup (`registerSection`, `loadFile`, `finalize`) and read-only use (`find<T>`, `repository<T>`). `engine/include/engine/assets/AssetDatabase.h:35-118` |
| `AssetDatabase::Section` | private struct | One registered section: scope (`components.<name>` or root `<name>`), `type_index`, defaults policy, a `RepositoryBuilder` closure, and JSON entries accumulated until `finalize()`. `AssetDatabase.h:102-109` |
| `IAssetRepository` | empty polymorphic base | Lets the database hold heterogeneous repositories behind `unique_ptr<IAssetRepository>`. `engine/include/engine/assets/repositories/IAssetRepository.h:15-18` |
| `ComponentAssetRepository<T>` | class template | Immutable `unordered_map<string, T>` built in its constructor by applying a parser to each JSON entry. `find(id) → const T*`. `engine/include/engine/assets/repositories/ComponentAssetRepository.h:11-48` |
| `IMetadataSource` | interface | `load(path) → Result<json, AssetError>`. The only format-aware surface, and it never throws. `engine/include/engine/assets/source/IMetadataSource.h:9-14` |
| `JsonMetadataSource` | class | Reads a JSON file and converts `parse_error` into `AssetError{ParseFailure}`. `engine/src/assets/source/JsonMetadataSource.cpp:4-27` |
| `AssetError` | value struct | `{code, assetId, context}` for recoverable failures. `engine/include/engine/assets/AssetError.h:11-33` |
| `RenderAssetMetadata` | metadata | Texture path, source rect, source tile size, render scale (auto-derived from the world tile size). `engine/include/engine/assets/metadata/RenderAssetMetadata.h:6-34` |
| `CollisionAssetMetadata` | metadata | Offset, size and `solid` flag. `CollisionAssetMetadata.h:6-10`, `CollisionData.h:3-9` |
| `AnimationAssetMetadata` | metadata | A packed-strip sheet: frame size, columns, frame duration, loop, and a start index plus frame count per direction. `frameRect(direction, i)`. `AnimationAssetMetadata.h:14-26` |
| `ArchetypeDefinition` | metadata | Entity recipe: optional `render`/`collision`/`animation` ids plus a map of every other string field for game builders. `ArchetypeDefinition.h:14-29` |

### Sections registered at startup

| JSON location | Metadata type | Registered by | Defaults policy | Parser |
|---|---|---|---|---|
| `components.Render` | `RenderAssetMetadata` | engine (`AssetDatabase.cpp:42-46`) | `Apply` | custom lambda capturing `config.tileSize` |
| `components.Collision` | `CollisionAssetMetadata` | engine (`:47`) | `Ignore` | `fromJson` |
| `components.Animation` | `AnimationAssetMetadata` | engine (`:48`) | `Apply` | `fromJson` |
| `archetypes` (root) | `ArchetypeDefinition` | engine (`:49-51`) | `Ignore` | `fromJson` |
| `components.PmdAnimation` | `PmdAnimationSetMetadata` | game (`src/game/assets/GameAssets.cpp:14`) | `Ignore` | `fromJson` |
| `components.Interaction` | `InteractionAssetMetadata` | game (`:15`) | `Ignore` | `fromJson` |
| `components.Item` | `ItemMetadata` | game (`:16`) | `Ignore` | `fromJson` |

### Files loaded at startup (by the game)

These counts are from the `assets/` content at `8c8e9d2`. They are entries per section, after the JSON is parsed but before duplicates are filtered.

| File (`GameAssets.cpp:19-23`) | Render | Collision | Animation | PmdAnimation | Interaction | Item | archetypes |
|---|---|---|---|---|---|---|---|
| `assets/maps/object_metadatav2.json` | 33 | 30 | | | | | 33 |
| `assets/maps/tileset_metadatav21.json` | 63 | | | | | | |
| `assets/items/item_metadatav2.json` | | | | | | 2 | |
| `assets/characters/characters_metadatav2.json` | 2 | 3 | 2 | 1 | | | 2 |
| `assets/characters/species_metadatav2.json` | 2 | 2 | | 1 | 4 | | 2 |

None of the files has a top-level `defaults` object, so the `FileDefaults::Apply` path is supported but not used by current content.

## 4. Class Relationships

```mermaid
classDiagram
    namespace EngineAssets {
        class AssetDatabase {
            -unordered_map~string, Section~ sections_
            -unordered_map~type_index, RepoPtr~ repositories_
            -bool finalized_
            +AssetDatabase(EngineConfig)
            +registerSection~T~(name, FileDefaults)
            +registerSection~T, Parser~(name, parse, FileDefaults)
            +loadFile(path, IMetadataSource)
            +finalize()
            +repository~T~() ComponentAssetRepository
            +find~T~(id) T_ptr
            +renderRepository()
            +findRender(id)
            +findCollision(id)
            +findAnimation(id)
            +findArchetype(id)
        }
        class Section {
            <<struct>>
            +SectionScope scope
            +type_index type
            +FileDefaults defaults
            +RepositoryBuilder build
            +json entries
        }
        class IAssetRepository {
            <<interface>>
        }
        class ComponentAssetRepository~T~ {
            -unordered_map~string, T~ metadata_
            +find(id) T_ptr
        }
        class IMetadataSource {
            <<interface>>
            +load(path) Result*
        }
        class JsonMetadataSource
        class AssetError {
            <<struct>>
            +AssetErrorCode code
            +string assetId
            +string context
        }
        class AssetMetadataName {
            <<struct>>
            +string name
        }
        class RenderAssetMetadata {
            +RenderData RenderData
        }
        class CollisionAssetMetadata {
            +CollisionData data
        }
        class AnimationAssetMetadata {
            +texturePath
            +frameWidth, frameHeight, columns
            +frameDuration, loop
            +map directions
            +frameRect(direction, i) IntRect
        }
        class ArchetypeDefinition {
            +optional renderId
            +optional collisionId
            +optional animationId
            +map fields
            +field(name) string_ptr
        }
    }
    namespace EngineConsumers {
        class Application
        class EntityFactory
        class AnimationSystem
        class TileAtlas
    }
    namespace Game {
        class GameAssets {
            <<namespace>>
            +registerAndLoad(AssetDatabase&)
        }
        class ItemMetadata
        class InteractionAssetMetadata
        class PmdAnimationSetMetadata
    }

    AssetDatabase "1" *-- "0..*" Section : sections_
    AssetDatabase "1" *-- "0..*" IAssetRepository : repositories_ (unique_ptr, one per section after finalize)
    IAssetRepository <|-- ComponentAssetRepository
    ComponentAssetRepository "1" *-- "0..*" RenderAssetMetadata : metadata_ (T by value)
    IMetadataSource <|.. JsonMetadataSource
    AssetDatabase ..> IMetadataSource : loadFile() param
    IMetadataSource ..> AssetError : Err
    AssetMetadataName <|-- RenderAssetMetadata
    AssetMetadataName <|-- CollisionAssetMetadata
    AssetMetadataName <|-- AnimationAssetMetadata
    AssetMetadataName <|-- ArchetypeDefinition
    Application "1" *-- "1" AssetDatabase : assets_
    EntityFactory --> AssetDatabase : const ref
    AnimationSystem --> AssetDatabase : const ref
    TileAtlas --> ComponentAssetRepository : const ref to Render repo
    GameAssets ..> AssetDatabase : registerSection + loadFile
    GameAssets ..> JsonMetadataSource : creates (local)
    AssetDatabase ..> ItemMetadata : find~T~
    AssetDatabase ..> InteractionAssetMetadata : find~T~
    AssetDatabase ..> PmdAnimationSetMetadata : find~T~
```

Notes:

- **`ComponentAssetRepository → RenderAssetMetadata` stands for every `T`.** Each instantiation owns its metadata values. There is exactly one repository per registered section: seven at runtime.
- **The game metadata types are drawn as standalone classes.** Whether they also derive from `AssetMetadataName` is covered in [game-assets](game-assets.md).
- **`RepoPtr` is shorthand** for `std::unique_ptr<IAssetRepository>` (`AssetDatabase.h:116`).

## 5. Ownership Model

```mermaid
flowchart TD
    APP[Application]
    ADB[AssetDatabase]
    SEC["Section × 7<br/>(name → scope, type, policy)"]
    BUILD["RepositoryBuilder closure<br/>(captures parser by value)"]
    RAW["accumulated json entries<br/>(freed in finalize)"]
    REPO["ComponentAssetRepository#lt;T#gt; × 7"]
    META["T metadata values"]
    SRC["JsonMetadataSource<br/>(stack local in GameAssets)"]
    TA["TileAtlas (engine-render)"]
    EF["EntityFactory / AnimationSystem / game code"]
    PTR["const T* from find()"]
    CLIP["AnimationClip lambdas,<br/>PmdClipResolver lambdas"]

    APP -->|value: owns| ADB
    ADB -->|value: owns| SEC
    SEC -->|value: owns| BUILD
    SEC -->|"value: owns (until finalize)"| RAW
    ADB -->|unique_ptr: owns| REPO
    REPO -->|value: owns| META
    ADB -.->|"loadFile() param: borrowed for the call"| SRC
    TA -.->|const ref: non-owning| REPO
    EF -.->|const ref: non-owning| ADB
    PTR -.->|raw ptr: non-owning| META
    CLIP -.->|"captured ptr/ref: non-owning"| META
```

### Ownership decisions

- **One owner.** `Application::assets_` holds the database by value (`engine/include/engine/core/Application.h:36`). The database owns sections and repositories, and each repository owns its metadata values. Everything else holds `const AssetDatabase&`, a `const ComponentAssetRepository<T>&`, or a `const T*`.
- **Repositories live on the heap behind `unique_ptr`.** This is what makes the references safe when the database moves. `LoadAssets` builds the database in a local and returns it by value into `Application::assets_` (`engine/src/core/Application.cpp:8-14`). A move transfers the `unique_ptr`s, so the repository objects and their `unordered_map` nodes don't move. Pointers handed out later stay valid.
- **`const T*` from `find()` is stable for the database's lifetime.** Repositories are filled once in their constructor and never modified (`ComponentAssetRepository.h:24-28`). No insert or erase happens after `finalize()`, so element addresses never change. Several consumers rely on this:
  - `InteractionManager::active_` keeps a `const InteractionAssetMetadata*` across frames (`include/game/ecs/interaction/InteractionManager.h:60`).
  - `AnimationClip` lambdas capture `const AnimationAssetMetadata*` (`engine/src/ecs/systems/AnimationSystem.cpp:62-70`).
- **Metadata sources are borrowed per call.** `loadFile` takes `const IMetadataSource&` and doesn't store it. `GameAssets` creates a `JsonMetadataSource` on the stack for the duration of loading (`src/game/assets/GameAssets.cpp:18`).
- **Raw JSON is released in `finalize()`.** Each section's accumulated `entries` are reset to an empty `json` after its repository is built (`AssetDatabase.cpp:121`). The per-section closures, which hold the parser lambdas, stay alive until the database is destroyed, though they are never called again.

## 6. Lifecycle

### 6.1 Database phases

```mermaid
flowchart TD
    A["AssetDatabase(config)<br/>registers Render (tile-size parser), Collision, Animation, archetypes"]
    B["game: registerSection#lt;T#gt;(name, policy) × N<br/>asserts: not finalized, unique name, unique type"]
    C["game: loadFile(path, source) × M<br/>source.load → Result#lt;json, AssetError#gt;"]
    C1{"Ok?"}
    CX["throw AssetLoadException<br/>→ Application ctor → main: LOG_FATAL, exit 1"]
    D["per registered section present in file:<br/>apply file defaults if policy = Apply,<br/>accumulate entries (first id wins, duplicates warned)"]
    E["unregistered components.* sections: skipped (debug log)"]
    F["Application: finalize()<br/>build one repository per section via its parser,<br/>free raw JSON, finalized_ = true"]
    G["read-only: find#lt;T#gt;(id), repository#lt;T#gt;()<br/>for the rest of the program"]
    H["~Application → ~AssetDatabase<br/>(after states_ and renderSystem_)"]

    A --> B --> C --> C1
    C1 -->|no| CX
    C1 -->|yes| D --> E --> C
    E --> F --> G --> H
```

- **The phases are enforced at runtime, not by the type system:**
  - `addSection` and `loadFile` assert `!finalized_`.
  - `finalize` asserts it's called once.
  - `repository<T>()` asserts the type has a repository (`AssetDatabase.cpp:57-60, 68, 114` and `AssetDatabase.h:75-77`).

  `ENGINE_ASSERT_MSG` is **not** compiled out in release builds (`engine/include/engine/utility/Assert.h:12-16`), so these checks are active in shipped builds and abort the process on violation.
- **When parsing happens.** Parsing of individual entries (`fromJson`) is deferred to `finalize()`, not done in `loadFile()`. A malformed entry therefore surfaces at finalize time, after all files are read.
- **Who calls `finalize`.** The game never does. `Application` calls it right after `IGame::RegisterAssets` returns (`engine/src/core/Application.cpp:11-12`), so the game can't forget it or call it early.

### 6.2 One file through `loadFile`

```mermaid
flowchart LR
    F1["file root"] --> F2["root.defaults (or {})"]
    F1 --> F3["root.components (or {})"]
    F1 --> F4["root.archetypes"]
    F3 --> F5{"section registered<br/>with scope Components?"}
    F5 -->|yes| F6["entries (+ defaults merged<br/>if policy = Apply)"]
    F5 -->|no| F7["skipped"]
    F4 --> F8["archetypes section<br/>(scope Root)"]
    F6 --> F9["section.entries<br/>first id wins"]
    F8 --> F9
```

Defaults are merged per entry with JSON merge-patch: the file's `defaults` object first, then the entry on top, so per-entry values win (`AssetDatabase.cpp:11-19`). Defaults apply only within a single file.

## 7. Other Architectural Considerations

### Error model

The module uses all three of the engine's error channels deliberately:

| Situation | Channel | Where |
|---|---|---|
| A startup file is missing or malformed | `Result::Err` from the source, turned into **`AssetLoadException`** by `loadFile` | `JsonMetadataSource.cpp:7-24`, `AssetDatabase.cpp:77-79` |
| An id lookup misses at runtime | **`nullptr`** from `find<T>()`. `EntityFactory` wraps an archetype miss in `Result<void, AssetError>` | `ComponentAssetRepository.h:30-34`, `engine/src/ecs/EntityFactory.cpp:19-25` |
| An API is misused (unregistered type, register after finalize, duplicate section) | **`ENGINE_ASSERT_MSG`**: log, then abort | `AssetDatabase.h:75-77`, `AssetDatabase.cpp:57-60` |
| A duplicate id across files | **Warning log**, first entry kept | `AssetDatabase.cpp:23-34` |

### Design decisions and tradeoffs

| Decision | Benefit | Cost / tradeoff |
|---|---|---|
| Sections keyed by C++ type (`std::type_index`), registered at runtime | Open for extension: the game adds asset kinds with one line each. Lookups are typed at the call site | One type per section (asserted). A missing registration is found only when `repository<T>()` is first called, which aborts |
| Two-phase lifecycle (build, then immutable) | Stable pointers, no locking, no invalidation rules for consumers | No hot reload or runtime loading. `AssetDatabase.cpp:71-76` notes a future reload would need a separate path |
| Parsing deferred to `finalize()` | Duplicates and defaults are resolved before parsing, and each entry is parsed once | The JSON for every section is held in memory until `finalize()`. Error locations no longer say which file an entry came from |
| `IMetadataSource` abstraction, `Result`-returning | Format and IO failures are separate from the database's policy (fatal at startup). A reload path could reuse sources without exceptions | `fromJson` functions still take `nlohmann::json`, so the "only format-aware surface" claim (`IMetadataSource.h:7-8`) covers file reading, not the parsers |
| Lenient `fromJson` (`entry.value(key, default)`) | Partial entries load with defaults. Content can omit fields | Typos in field names silently fall back to defaults. There is no schema validation |
| Archetype engine fields typed, other fields as strings | The engine doesn't know game fields but keeps them for game builders | Non-string archetype fields are dropped: a warning for engine keys, a debug log otherwise (`ArchetypeDefinition.cpp:11-17`) |

### Potential risks

- **`AnimationAssetMetadata::fromJson` reads `entry["directions"]` on a `const json&`** (`AnimationAssetMetadata.cpp:14`). With nlohmann::json, `operator[]` on a const object with a missing key is undefined behaviour, and the library asserts on it in debug builds. Current content always provides `directions`. *Changed in S03:* a missing or non-object `directions` throws `AssetLoadException` naming the animation id.
- **`AnimationAssetMetadata::frameRect` has two failure paths:**
  - It falls back to `directions.at("down")`, which throws `std::out_of_range` if there's no `down` entry.
  - It computes `frameIndex % dir.frameCount`, which divides by zero if a direction declares `frame_count: 0` (`AnimationAssetMetadata.cpp:27-29`).
  *Changed in S03:* neither failure remains. An unknown direction falls back to `down`, then to any strip, then to frame 0; `frame_count` and `columns` below 1 are treated as 1.

  Either would happen mid-frame inside `AnimationSystem`, which isn't covered by the "never thrown mid-frame" exception policy.
- **Unused code:**
  - `ComponentAssetRepository::debugString()` is never called. It would only compile for types with an `operator<<`, which only `AnimationAssetMetadata` has, and it relies on `<sstream>` being included transitively.
  - `AssetErrorCode::DuplicateId` and `SchemaMismatch` are never produced.
- **Naming quirks:**
  - `RenderAssetMetadata` has a member named `RenderData` of type `RenderData` (`RenderAssetMetadata.h:29`), which shadows the type name inside the struct.
  - `RenderData::name` is never assigned by `fromJson`. The id lives in `AssetMetadataName::name`.
- **Stale comments:** `IAssetRepository.h:4-13` still refers to `AssetManager`, and `AssetError.h:7-10` refers to `exceptions/…` paths that are now `utility/…`.

## 8. Source References

| Topic | Location |
|---|---|
| Database API and lifecycle contract | `engine/include/engine/assets/AssetDatabase.h:17-118` |
| Engine section registration | `engine/src/assets/AssetDatabase.cpp:37-52` |
| Section validation | `engine/src/assets/AssetDatabase.cpp:54-64` |
| File loading, defaults, duplicates | `engine/src/assets/AssetDatabase.cpp:5-35`, `66-110` |
| Finalize | `engine/src/assets/AssetDatabase.cpp:112-124` |
| Repository template | `engine/include/engine/assets/repositories/ComponentAssetRepository.h:11-48` |
| Metadata source | `engine/include/engine/assets/source/IMetadataSource.h:9-14`, `engine/src/assets/source/JsonMetadataSource.cpp:4-27` |
| Engine metadata parsers | `engine/src/assets/metadata/{Render,Collision,Animation}AssetMetadata.cpp`, `ArchetypeDefinition.cpp` |
| Error vocabulary | `engine/include/engine/assets/AssetError.h:11-33`, `engine/include/engine/utility/EngineExceptions.h:17-24` |
| Game registration | `src/game/assets/GameAssets.cpp:12-25`, file paths in `include/game/assets/AssetPaths.h:29-52` |
| Construction inside `Application` | `engine/src/core/Application.cpp:8-24` |

## 9. Unknowns and Limitations

- **The content audit was shallow.** Only the five files loaded at startup were summarized (section names and counts). Individual entries weren't validated against the parsers.
- **The purpose of keeping section closures after `finalize()`** isn't documented. They could be cleared, unless a future reload is planned.
- **This page overlaps with the root [RESOURCE_MANAGEMENT.md](../../../RESOURCE_MANAGEMENT.md).** That page also covers textures, fonts and maps and is kept as is. Where they differ, this page reflects `8c8e9d2`.
