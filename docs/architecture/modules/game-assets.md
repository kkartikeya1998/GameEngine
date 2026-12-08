# Game Assets

> *Changed in S17:* the folder is `game/content` (`include/game/content/`, `src/game/content/`); paths below that
> say `game/assets` mean it. `GameAssets::registerSections` registers the sections and `registerAndLoad` calls it;
> the tests' `TestAssets` uses `registerSections` instead of a copy of the registrations.
>
> *Changed in S20:* `AssetPaths.h` is deleted. The metadata files come from `assets/manifest.json`
> (`ContentManifestLoader`, `ContentManifest` in `core/`), and `registerAndLoad(assets, manifest)` loads them in order.
> Texture paths are `assets://...` references resolved under the asset root at parse time (PMD clips in the game's
> parser). The folder was restructured (`metadata/`, `maps/`, `textures/`, `fonts/`, `_archive/`, D30). Paths and
> `PROJECT_ROOT` notes below describe the old layout.
>
> *Changed in S19:* `registerSections` also registers the archetype fields `interaction` and `pmdAnimation`
> (`content/ArchetypeFields.h`) with their load-time checks; `Item::validate` checks `interactionId` and
> `Interaction::validate` each `grant_item` `itemId` (`unknown <type> '<id>' in field '<f>'`, D29). The `pmdAnimation`
> value now chooses the PMD set (`AnimationComponent::clipSet`).

> *Changed in S21:* `InteractionStepData` and `InteractionStepType` are gone. Steps are structs derived from
> `InteractionStep` (`content/metadata/InteractionSteps.h`), parsed and validated through a `StepRegistry` keyed by the
> `"type"` string (`registerSections(assets, steps)`); `InteractionAssetMetadata` also has `repeatable` (default false).
> An unknown step type is still a parse error with the same message (D31).
>
> *Changed in S22:* `ItemMetadata::healAmount` and `interactionId` are replaced by `effects` (`ItemEffects.h`: heal,
> interaction), parsed through an `ItemEffectRegistry`; the old keys are still read, with a deprecation WARN (D32).
> `StepRegistry` and `ItemEffectRegistry` share `TypeRegistry.h`. Item `interaction` effects are now used at runtime.

## 1. Overview

`game/assets` is the game's side of asset loading. It does three things:

1. **Defines the RPG metadata types:**
   - `ItemMetadata`
   - `InteractionAssetMetadata` (scripted interactions)
   - `PmdAnimationSetMetadata`/`PmdClipMetadata` (PMD-style sprite-sheet animations)
   - `PmdDirectionOrder`, a helper that maps a `Direction` to a sheet row
2. **Registers those types with the engine's type-keyed `AssetDatabase`** and loads the game's five metadata files (`GameAssets::registerAndLoad`).
3. **Names every on-disk path in one place** (`AssetPaths.h`, namespace `Assets`).

| Location | Contents |
|---|---|
| `include/game/assets/GameAssets.h`, `src/game/assets/GameAssets.cpp` | `GameAssets::registerAndLoad(AssetDatabase&)` |
| `include/game/assets/AssetPaths.h` | `Assets::ROOT`, `MAPS`, `OBJECTS`, `CHARACTERS`, `FONTS`, `ITEMS` and per-file constants, all rooted at `PROJECT_ROOT` |
| `include/game/assets/metadata/`, `src/game/assets/metadata/` | `ItemMetadata`, `InteractionAssetMetadata` (+ `InteractionStepData`), `PmdAnimationSetMetadata`, `PmdClipMetadata`, `PmdDirectionOrder` |

The database mechanism itself (sections, `loadFile`, `finalize`, repositories, engine metadata types) is documented in [engine-assets](engine-assets.md). This page covers what the game puts into it and who reads it back.

## 2. Build Structure

- **CMake project:** `PokemonProject` (root), part of the `PokemonProject` executable. *Changed in S02:* `src/game/**` is now the `game` static library; the `PokemonProject` exe is only `src/main.cpp`.
- **Translation units:**
  - `src/game/assets/GameAssets.cpp`
  - `src/game/assets/metadata/ItemMetadata.cpp`
  - `src/game/assets/metadata/InteractionAssetMetadata.cpp`

  `PmdAnimationSetMetadata`, `PmdDirectionOrder` and `AssetPaths` are header-only.
- **`PROJECT_ROOT`:** `AssetPaths.h` refuses to compile without it (`#error`, `include/game/assets/AssetPaths.h:3-5`). Only the executable defines it, as the absolute source directory (`CMakeLists.txt:71-73`). *Changed in S02:* the `game` library defines it PUBLIC, so the exe and `game_tests` inherit it (D12). This, plus the `check_engine_boundary` grep for `AssetPaths` (see [project-overview §2](../project-overview.md#2-build-structure)), keeps game paths out of the engine.
- **Depends on (engine):**
  - [engine-assets](engine-assets.md): `AssetDatabase`, `JsonMetadataSource`, `AssetMetadataName`
  - [engine-ecs](engine-ecs.md): `Direction`, for `PmdDirectionOrder`
  - vendored `nlohmann::json`
  - SFML (`sf::IntRect` in `PmdClipMetadata`)
- **Used by:**
  - [game-core](game-core.md): `PokemonGame::Config` uses `Assets::Objects::SIMPLE_SUMMER_TILES`, and `RegisterAssets` calls `registerAndLoad`
  - [game-ecs](game-ecs.md): `PmdClipResolver`, `GameEntityFactory`, `InteractionManager`, `InventorySystem`
  - [game-states-ui](game-states-ui.md): `InventoryState`, and the font path `Assets::Fonts::PIXFAY`
  - [game-world](game-world.md): `MapLoader` scans `Assets::MAPS`

## 3. Important Classes

| Class | Kind | Role |
|---|---|---|
| `GameAssets::registerAndLoad` | free function | Registers sections `"PmdAnimation"`, `"Interaction"`, `"Item"`, then `loadFile`s five JSON files with one `JsonMetadataSource`. `finalize()` is left to `Application`. `src/game/assets/GameAssets.cpp:12-25` |
| `Assets` (`AssetPaths.h`) | namespace of `inline const std::filesystem::path` | Every hard-coded path: five metadata files, the tile and object sheets, the font. `include/game/assets/AssetPaths.h:9-67` |
| `ItemMetadata` | struct, `AssetMetadataName` | Display name, description, category, icon, `maxStack` (default 99), `healAmount`, `interactionId`. `include/game/assets/metadata/ItemMetadata.h:11-19`, parser `src/game/assets/metadata/ItemMetadata.cpp:16-25` |
| `InteractionAssetMetadata` | struct, `AssetMetadataName` | An ordered `vector<InteractionStepData>`. Each step has a `type` (Dialogue, Animation, Battle, Wait, GrantItem) and the union of all step fields. `include/game/assets/metadata/InteractionAssetMetadata.h:7-23`, parser `src/game/assets/metadata/InteractionAssetMetadata.cpp:21-43` |
| `PmdAnimationSetMetadata` | struct, `AssetMetadataName` | Clip name → `PmdClipMetadata` for one creature or character. `include/game/assets/metadata/PmdAnimationSetMetadata.h:43-55` |
| `PmdClipMetadata` | struct | Texture, frame size, `frameCount`, per-frame durations (seconds, converted from 1/60 s ticks), `loop`, and `frameRect(row, frame)`. `PmdAnimationSetMetadata.h:11-40` |
| `PmdDirectionOrder::rowFor` | free function | `Direction` → PMD sheet row (8 rows, DOWN = 0, clockwise). `include/game/assets/metadata/PmdDirectionOrder.h:7-21` |

### What is loaded, from where

Measured from the JSON files at `8c8e9d2`. Only sections registered with the database are kept; others are skipped with a debug log (`engine/src/assets/AssetDatabase.cpp:104-109`).

| File (`AssetPaths` constant) | Sections present (entries) |
|---|---|
| `assets/maps/object_metadatav2.json` (`Maps::OBJECT_METADATA`) | Render 33, Collision 30, archetypes 33 |
| `assets/maps/tileset_metadatav21.json` (`Maps::TILESET_METADATA`) | Render 63 |
| `assets/items/item_metadatav2.json` (`Items::ITEM_METADATA`) | **Item 2** (`potion`, `pokeball`) |
| `assets/characters/characters_metadatav2.json` (`Characters::CHARACTERS_METADATA`) | Render 2, Animation 2, Collision 3, **PmdAnimation 1** (`player`), archetypes 2 |
| `assets/characters/species_metadatav2.json` (`Characters::SPECIES_METADATA`) | Render 2, Collision 2, **PmdAnimation 1** (`species1`), **Interaction 4**, archetypes 2 |

Game sections are in bold. The other sections are engine-owned ([engine-assets](engine-assets.md)). No file has a top-level `"defaults"` object, so the `FileDefaults` setting has no effect on game sections. All three are registered with the default `Ignore` anyway (`GameAssets.cpp:14-16`).

Map files are **not** loaded through `AssetDatabase`. `MapLoader` reads them directly, scanning `Assets::MAPS` (`src/game/world/MapLoader.cpp:39`). See [game-world](game-world.md).

## 4. Class Relationships

```mermaid
classDiagram
    namespace Engine {
        class IGame {
            <<interface>>
            +RegisterAssets(AssetDatabase&)*
        }
        class AssetDatabase {
            +registerSection(section, FileDefaults)
            +loadFile(path, IMetadataSource)
            +finalize()
            +find(id) T_ptr
        }
        class IAssetRepository {
            <<interface>>
        }
        class ComponentAssetRepository~T~ {
            -MetadataMap metadata_
            +find(id) T_ptr
        }
        class IMetadataSource {
            <<interface>>
            +load(path) Result
        }
        class JsonMetadataSource
        class AssetMetadataName {
            <<struct>>
            +string name
        }
        class Direction {
            <<enumeration>>
        }
    }
    namespace Game {
        class PokemonGame
        class GameAssets {
            <<namespace>>
            +registerAndLoad(AssetDatabase&)
        }
        class Assets {
            <<namespace>>
            +path ROOT
            +path MAPS
            +path OBJECT_METADATA
            +path TILESET_METADATA
            +path ITEM_METADATA
            +path CHARACTERS_METADATA
            +path SPECIES_METADATA
            +path SIMPLE_SUMMER_TILES
            +path PIXFAY
        }
        class ItemMetadata {
            +string description
            +ItemCategory category
            +string icon
            +int maxStack
            +int healAmount
            +string interactionId
            +fromJson(id, json) ItemMetadata$
        }
        class InteractionAssetMetadata {
            +vector~InteractionStepData~ steps
            +fromJson(id, json) InteractionAssetMetadata$
        }
        class InteractionStepData {
            <<struct>>
            +InteractionStepType type
            +string text
            +string animationId
            +string targetEntity
            +string trainerId
            +float waitSeconds
            +string itemId
            +int quantity
        }
        class PmdAnimationSetMetadata {
            +ClipMap clips
            +fromJson(id, json) PmdAnimationSetMetadata$
        }
        class PmdClipMetadata {
            +string entity
            +string texturePath
            +int frameWidth
            +int frameHeight
            +int frameCount
            +vector~float~ frameDurations
            +bool loop
            +frameRect(row, frame) IntRect
            +fromJson(json) PmdClipMetadata$
        }
        class PmdDirectionOrder {
            <<namespace>>
            +rowFor(Direction) int
        }
    }

    IGame <|.. PokemonGame
    PokemonGame ..> GameAssets : RegisterAssets
    GameAssets ..> AssetDatabase : registerSection x3, loadFile x5
    GameAssets ..> JsonMetadataSource : local
    GameAssets ..> Assets : file paths
    IMetadataSource <|.. JsonMetadataSource
    IAssetRepository <|.. ComponentAssetRepository
    AssetDatabase "1" *-- "0..*" IAssetRepository : unique_ptr per section
    ComponentAssetRepository "1" *-- "0..*" ItemMetadata : T = ItemMetadata
    ComponentAssetRepository "1" *-- "0..*" InteractionAssetMetadata : T = InteractionAssetMetadata
    ComponentAssetRepository "1" *-- "0..*" PmdAnimationSetMetadata : T = PmdAnimationSetMetadata
    AssetMetadataName <|-- ItemMetadata
    AssetMetadataName <|-- InteractionAssetMetadata
    AssetMetadataName <|-- PmdAnimationSetMetadata
    InteractionAssetMetadata "1" *-- "1..*" InteractionStepData : steps
    PmdAnimationSetMetadata "1" *-- "1..*" PmdClipMetadata : clips
    PmdDirectionOrder ..> Direction
```

Notes:
- **Aliases used in the diagram:**
  - `MetadataMap` = `std::unordered_map<std::string, T>` (`ComponentAssetRepository.h:47`).
  - `ClipMap` = `std::unordered_map<std::string, PmdClipMetadata>` (`PmdAnimationSetMetadata.h:45`).
  - `$` marks a static function.
- **One repository per metadata type.** `ComponentAssetRepository<T>` is a template. The three composition edges stand for three separate instantiations, one per game metadata type. `AssetDatabase` forbids two sections from sharing a type (`engine/src/assets/AssetDatabase.cpp:59-61`).
- **`AssetMetadataName::name` means different things per type.** For `PmdAnimationSetMetadata` and `InteractionAssetMetadata` it is the id (`PmdAnimationSetMetadata.h:50`, `InteractionAssetMetadata.cpp:24`). For `ItemMetadata` it is the **display name** (`"displayName"`, falling back to the id, `ItemMetadata.cpp:18`). `InventoryState` relies on the latter for labels (`src/game/state/InventoryState.cpp:82-83`). Lookups always use the repository's map key, never `name`.
- **Multiplicities are what the parsers allow.** `1..*` for steps and clips is what the shipped data contains. The parsers would accept an empty `steps` array or an empty clip set (`0..*`). `InteractionManager` treats empty steps as "no interaction" (`include/game/ecs/interaction/InteractionManager.h:25-28`).
- **`PmdDirectionOrder` lives in `game/assets/metadata/`** but is used only by `PmdClipResolver` in [game-ecs](game-ecs.md).

## 5. Ownership Model

```mermaid
flowchart TD
    APP[Application]
    ADB[AssetDatabase]
    SECT["sections_: raw JSON per section<br/>(until finalize)"]
    REPO["ComponentAssetRepository#lt;T#gt;<br/>Item / Interaction / PmdAnimation"]
    META["T values in unordered_map#lt;id, T#gt;"]
    STEPS["vector#lt;InteractionStepData#gt;"]
    CLIPS["unordered_map#lt;name, PmdClipMetadata#gt;"]
    SRC["JsonMetadataSource<br/>(stack local in registerAndLoad)"]

    IM["InteractionManager::active_"]
    RES["PmdClipResolver closure<br/>+ AnimationClip closures"]
    INV["InventorySystem / InventoryState<br/>(per call)"]
    GEF["'interaction' field builder"]

    APP -->|value: owns| ADB
    ADB -->|"value: owns, cleared in finalize"| SECT
    ADB -->|"unique_ptr: owns"| REPO
    REPO -->|value: owns| META
    META -->|value: owns| STEPS
    META -->|value: owns| CLIPS

    IM -.->|"const ptr: non-owning, across frames"| META
    RES -.->|"const ref: non-owning (&assets, &pmd)"| CLIPS
    INV -.->|"const ptr: non-owning, transient"| META
    GEF -.->|"lookup only, at spawn"| META
```

### Ownership decisions

- **`Application` owns all metadata.** Ownership runs `Application::assets_` → `unique_ptr<IAssetRepository>` → `unordered_map<string, T>` by value. The game creates no metadata objects of its own. It only provides `fromJson` parsers, which the database calls during `finalize()` (`engine/include/engine/assets/repositories/ComponentAssetRepository.h:24-28`).
- **Raw pointers and references into the database are long-lived:**
  - `InteractionManager::active_` holds a `const InteractionAssetMetadata*` across many frames.
  - Each `AnimationClip` built by `PmdClipResolver` captures `const PmdClipMetadata&` (see [game-ecs §5](game-ecs.md#5-ownership-model)).

  These are safe because nothing is inserted into or erased from a repository after `finalize()`, and the database outlives every state ([project-overview §7](../project-overview.md#7-ownership-across-the-whole-program), rules 2–3). The `AssetDatabase` itself is *moved* out of `LoadAssets` (`engine/src/core/Application.cpp:8-14`). Repositories sit behind `unique_ptr`, so element addresses survive the move.
- **The JSON source is a stack local.** `GameAssets.cpp:18` creates it and it is discarded when `registerAndLoad` returns. `loadFile` copies what it needs into `sections_`.
- **The `Assets::*` paths are namespace-scope `inline const` globals.** They are built from `PROJECT_ROOT` during static initialization. Each path is derived from `ROOT` in the same header, and `inline` variables in one translation unit are initialized in definition order, so the derived paths don't hit an initialization-order problem.

## 6. Lifecycle

```mermaid
flowchart TD
    A["Application ctor → LoadAssets(config, game)"]
    B["AssetDatabase(config): engine sections<br/>Render, Collision, Animation, archetypes"]
    C["PokemonGame::RegisterAssets → GameAssets::registerAndLoad"]
    D["registerSection: PmdAnimation, Interaction, Item<br/>(asserts: not finalized, unique name, unique type)"]
    E["loadFile × 5 (fixed order):<br/>object_metadatav2 → tileset_metadatav21 → item_metadatav2<br/>→ characters_metadatav2 → species_metadatav2"]
    E1["per file: JSON → accumulate each registered section<br/>(duplicate id: first wins, LOG_WARNING)"]
    F["finalize(): per section build repository<br/>→ T::fromJson(id, entry) for every entry"]
    G["read-only for the rest of the process:<br/>find#lt;T#gt;(id) → const T* or nullptr"]
    H["~Application: assets_ destroyed last but one<br/>(after states and RenderSystem)"]
    X1["file missing / malformed JSON<br/>→ AssetLoadException"]
    X2["fromJson throws (unknown step type,<br/>missing required key, wrong type)<br/>→ std::runtime_error / nlohmann::json exception"]
    M["main: catch std::exception → LOG_FATAL, exit 1"]

    A --> B --> C --> D --> E --> E1 --> F --> G --> H
    E -.-> X1 --> M
    F -.-> X2 --> M
```

- **Files are loaded in a fixed order, and the first id wins.** `accumulate` skips any id already present in a section, with a warning (`engine/src/assets/AssetDatabase.cpp:23-34`). So a file earlier in `GameAssets.cpp:19-23` takes precedence on id collisions.
- **Parsing happens in `finalize`, not `loadFile`.** `loadFile` only validates that the file opens and parses as JSON. Wrong types and missing required keys therefore surface later, from `finalize()`. Those include `PmdClipMetadata::fromJson`'s `at("texturePath")` etc. (`PmdAnimationSetMetadata.h:31-37`), `InteractionAssetMetadata`'s `at("steps")` / `at("type")`, and `parseType`'s `std::runtime_error` (`InteractionAssetMetadata.cpp:17`). None of these is an `AssetLoadException`, so the fatal log names only the JSON key or step type, not the file or entry id.
- **The game parsers handle bad data in three ways:**
  - **Lenient:** `ItemMetadata` uses `value()` with defaults for every field, and an unknown category becomes `Misc` (`ItemMetadata.cpp:5-13`).
  - **Strict:** `PmdClipMetadata` requires texture path, frame size, frame count and durations.
  - **Mixed:** `InteractionAssetMetadata` requires `steps` and `type`, and defaults the rest.
- **Destruction is implicit.** The repositories are destroyed with `Application::assets_`, after `states_` and `renderSystem_` (reverse member order, [engine-core §6.1](engine-core.md#61-application)). So `InteractionManager::active_` and the resolver closures never outlive the data.

## 7. Other Architectural Considerations

### Who reads the game metadata

| Metadata | Read by | Fields actually used |
|---|---|---|
| `PmdAnimationSetMetadata` | `PmdClipResolver::make` (`include/game/ecs/animation/PmdClipResolver.h:18`) | `clips[name]` → `texturePath`, `frameWidth`, `frameHeight`, `frameCount`, `frameDurations`, `loop` |
| `InteractionAssetMetadata` | `GameEntityFactory` `"interaction"` builder, existence check only (`GameEntityFactory.cpp:13`); `InteractionManager::HandleRequested` (`InteractionManager.h:23`) | `steps[].type`, `text`, `waitSeconds`, `itemId`, `quantity` |
| `ItemMetadata` | `InventorySystem::addItem` (`InventorySystem.cpp:17`), `handleItemConsumed` (`:65`; *changed in S04:* now `InventoryService::use`), `InventoryState::RefreshOptions` (`InventoryState.cpp:82`) | `maxStack`, `healAmount`, `name` |

Parsed but never read anywhere in the code base:
- `ItemMetadata::description`, `category`, `icon` and `interactionId`.
- `InteractionStepData::animationId`, `targetEntity` and `trainerId`. Their step types, Animation and Battle, are stubs in `InteractionManager`.
- `PmdClipMetadata::entity`. It is never even assigned by `fromJson`, and is printed only by `operator<<`.

### Path resolution: two roots

- **Metadata files** are opened by **absolute** path: `PROJECT_ROOT`/`assets/...`, the source tree (`AssetPaths.h:11-12`). So are maps (`MapLoader.cpp:39`) and the font.
- **Texture paths inside the JSON** are **relative** strings handed straight to SFML:
  - `"assets/characters/pokemon.jpeg"` in Render entries.
  - `"assets\characters\politoed\Walk-Anim.png"` in PMD clips, with Windows backslashes.

  `SFMLRenderer` calls `loadFromFile(path)` with no root (`engine/src/render/SFMLRenderer.cpp:91`), so they resolve against the **process working directory**.
- **The build copies `assets/`** into the build directory at configure time (`CMakeLists.txt:78-79`).

The result: when run from the build directory, metadata comes from the source tree but textures come from the configure-time copy. Editing an image without re-running CMake leaves the two out of sync. Running from any other directory loads metadata fine but no textures. The backslash paths in PMD clips only work on Windows.

### Design decisions and tradeoffs

| Decision | Benefit | Cost / tradeoff |
|---|---|---|
| The game registers its own sections in a type-keyed database | The engine never names `Item`, `Interaction` or `PMD`, and a new asset kind is one `registerSection` call | Section names are strings that must match the JSON keys. A typo yields an empty repository, and `find` silently returns `nullptr` |
| One JSON schema for every file (`components.<Section>`, `archetypes`) | Any file can contribute any section. `species_metadatav2.json` mixes Render, Collision, PMD and Interaction | It is unclear which file "owns" an id. Precedence depends on load order (§6) |
| The file list is hard-coded in `registerAndLoad` | Deterministic, with no directory scanning for metadata | New content files need a code change. Unreferenced versions sit beside the loaded ones (`object_metadatav3.json`, `tileset_metadatav2.json`) |
| PMD frame durations are stored in seconds, converted from 1/60 s ticks at parse time (`PmdAnimationSetMetadata.h:36-37`) | `AnimationSystem` works only in seconds | The JSON unit (ticks) is documented nowhere but this conversion |
| Paths are compile-time globals rooted at the source directory | Works from an IDE with no install step | The binary isn't relocatable, and two roots are in play (see above) |

### Threading

Single-threaded. Loading happens once inside `Application`'s constructor, and the database is immutable afterwards, so concurrent reads would be safe if they were ever introduced.

### Observed behaviour

- **The shipped data is internally consistent today:**
  - Every PMD clip has `frameCount == frameDurations.size()`: player walk/run/attack/sleep/hurt/idle, and species1 walk/attack/sleep/hurt/idle/faint.
  - Each archetype's `pmdAnimation` value equals its `render` id (`player`/`player`, `species1`/`species1`), so the resolve-by-sprite-id rule in [game-ecs §7](game-ecs.md#design-decisions-and-tradeoffs) holds.
  - species1 has no `run` clip. Wild creatures never reach `Sprinting`, so it is never requested.
- **Three of the four interactions are never referenced.** `item_pickup`, `oak_intro` and `cat_meow` in `species_metadatav2.json` aren't named by any archetype, map or code. Only `route1_wild_gift` is reachable, through `simple_summer.json`'s `giftInteraction` on the wild creature. No archetype has an `"interaction"` field at all.
- **Unused or dead code:**
  - `Assets::Objects::SIMPLE_SUMMER_OBJECTS` (`AssetPaths.h:59-60`) has no user. Object textures come from JSON.
  - `InteractionAssetMetadata.cpp:36` reassigns `step.type = GrantItem` inside the branch that already checked it.
- **A stale comment.** `PmdDirectionOrder.h:4-6` says only the 4 cardinal rows are used. `rowFor` maps all 8 directions (`:10-17`), and the engine produces 8-way facing.
- **`operator<<` overloads exist only for debug printing** (`PmdAnimationSetMetadata.h:57-93`), for `ComponentAssetRepository::debugString`. `debugString` has no caller.

### Potential risks

- **No cross-field validation in the PMD parser.** `frameDurations.size()` is never checked against `frameCount` (`PmdAnimationSetMetadata.h:34-37`). `PmdClipResolver` reports `frameCount` frames and indexes `frameDurations[frame]` unchecked (`PmdClipResolver.h:31-34`). So a clip with fewer durations than frames reads out of bounds. That is undefined behaviour, and it is a data error that only shows up at runtime. *Changed in S03:* `PmdClipResolver` bounds-checks the index; a frame without a duration reads as 0, which `AnimationSystem` treats as one frame per update (logged once). Zero or negative frame sizes aren't checked either. *Changed in S18:* `PmdAnimationSetMetadata::validate` rejects all of these at load; the resolver guard stays (D28).
- **`maxStack <= 0` hangs the game.** `ItemMetadata` accepts any `maxStack` (`ItemMetadata.cpp:22`). `InventorySystem::addItem` then runs `while (quantity > 0) { take = min(maxStack, quantity); ... quantity -= take; }` (`src/game/ecs/inventory/InventorySystem.cpp:28-32`). With `maxStack == 0`, `take` is 0 and the loop never ends. *Changed in S03:* `addItem` treats `maxStack <= 0` as 1 and logs a warning. *Changed in S18:* `ItemMetadata::validate` rejects `maxStack < 1` at load; the guard stays (D28).
- **Startup parse errors lack context** (§6). An unknown interaction step type in one entry aborts startup with "unknown step type: X" and no file or id.
- **Item category strings are unchecked.** A typo like `"medecine"` is silently filed as `Misc` (`ItemMetadata.cpp:12`). That is harmless today, because nothing reads `category`.
- **Content and code drift.** `ItemMetadata::interactionId` is parsed, and `InventorySystem.h:6-8` describes item use going through it, but no code reads it. An item authored with `interactionId` and no `healAmount` does nothing when used.

## 8. Source References

| Topic | Location |
|---|---|
| Registration and file list | `src/game/assets/GameAssets.cpp:12-25`, `include/game/assets/GameAssets.h:11-16` |
| Paths | `include/game/assets/AssetPaths.h:3-67`, `CMakeLists.txt:71-73`, `78-79` |
| Item metadata | `include/game/assets/metadata/ItemMetadata.h:6-19`, `src/game/assets/metadata/ItemMetadata.cpp:5-25` |
| Interaction metadata | `include/game/assets/metadata/InteractionAssetMetadata.h:7-23`, `src/game/assets/metadata/InteractionAssetMetadata.cpp:5-43` |
| PMD metadata | `include/game/assets/metadata/PmdAnimationSetMetadata.h:11-55` |
| Direction rows | `include/game/assets/metadata/PmdDirectionOrder.h:7-21` |
| Database mechanics used | `engine/include/engine/assets/AssetDatabase.h:49-63`, `82-83`; `engine/src/assets/AssetDatabase.cpp:23-34`, `66-124`; `engine/include/engine/assets/repositories/ComponentAssetRepository.h:24-34` |
| Load call site | `engine/src/core/Application.cpp:8-14`, `src/game/core/PokemonGame.cpp:22-25` |
| Texture loading (relative paths) | `engine/src/render/SFMLRenderer.cpp:91` |

## 9. Unknowns and Limitations

- **Intended working directory.** The code doesn't say whether the game is meant to run from the build directory (using the copied `assets/`) or the source root. The two-root behaviour above holds either way.
- **Whether `object_metadatav3.json` / `tileset_metadatav2.json` are drafts or leftovers.** They aren't loaded, so they weren't audited.
- **Planned use of the unread item and step fields.** `description`, `icon`, `category`, `interactionId`, `animationId`, `targetEntity` and `trainerId` suggest future item use, inventory UI and battle features. Nothing in the code shows the design.
- **Data audit is partial.** The PMD, item, interaction and archetype sections listed above were checked against the parsers. The engine-owned Render, Collision and Animation entries were not (see [engine-assets](engine-assets.md)).
