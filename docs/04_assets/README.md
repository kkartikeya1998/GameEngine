# Asset pipeline: architecture

This folder documents the asset format work (steps A01–A12, December 2026). It replaced the old archetypes, metadata
sections and map files with **resources, prefabs and scenes**. The pages listed here describe the **code** that loads and
runs that content: its classes, who owns what, and when each object is created and destroyed. The file format itself is
in [FORMAT.md](FORMAT.md).

| Page | What it covers |
|---|---|
| [architecture/loading-pipeline.md](architecture/loading-pipeline.md) | Startup: `Application`, `PokemonGame`, `AssetDatabase`, `GameAssets`, `SessionContent`. The three error stages |
| [architecture/prefabs-and-components.md](architecture/prefabs-and-components.md) | `JsonReader`, `ComponentRegistry`, `ComponentDefs`, `SpawnContext`, `PrefabLibrary`: from a prefab file to an entity |
| [architecture/scenes-and-warps.md](architecture/scenes-and-warps.md) | `Scene`, `SceneParser`, `SceneLibrary`, `SceneSpawner`, scene entry in `GameSession`, warps, touch triggers and the Tiled importer |
| [architecture/interactions.md](architecture/interactions.md) | `TypeRegistry` / `StepRegistry`, step data, `StepHandlers`, the `InteractionDirector` step stack, `choice` and `if` |

Related documents:

| Document | Role |
|---|---|
| [FORMAT.md](FORMAT.md) | The content format: files, ids, components, interactions. The reference for content authors |
| [PLAN.md](PLAN.md), [PROGRESS.md](PROGRESS.md) | The plan for A01–A12 and the record of each step |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D41–D49: the decisions behind this design |
| [docs/01_architecture](../01_architecture/README.md) | The whole codebase, module by module. [engine-assets](../01_architecture/modules/engine-assets.md), [engine-ecs](../01_architecture/modules/engine-ecs.md), [game-session](../01_architecture/modules/game-session.md) and [game-domain](../01_architecture/modules/game-domain.md) overlap with these pages |

## 1. What changed

| Step | Commit | What the code gained |
|---|---|---|
| A01 | 8eedd89 | `JsonReader` (strict, collects every error), `ComponentRegistry` with `ComponentCheck`, `ComponentDefs`, `SpawnContext` |
| A02 | 91689b1 | `PrefabLibrary` (`extends`, `template`, JSON Merge Patch), `findAssetFiles` (id = path, `_` skips) |
| A03 | 85cc590 | `Sheet`, `AssetDatabase::registerFiles` and `loadFolder`, the engine components `sprite` and `collider` |
| A04 | fa64e75 | `AnimationSet` (`rows8`, `strips`, `copy`), the `animation` component |
| A05 | 77e2a76 | `Tileset`, several tile layers per map, `MapRenderer` |
| A06 | 2dd9109 | Items and interactions as one file each (`registerFiles`) |
| A07 | 7369447 | The game's components (`registerGameComponents`), owned by `PokemonGame` |
| A08a | f471c45, 7717dec | `Scene`, `SceneParser`, `SceneLibrary`, `SceneSpawner` |
| A08b | 8b59a97 | `SessionContent`. The game plays prefabs and scenes. `GameSession` enters scenes by id and spawn name |
| A09 | fcbfeb1 | The old path deleted: archetypes, `EntityFactory`, `Atlas`, `MapParser`, `MapSpawner`, the old metadata files |
| A10 | cf9bfd3 | `warp` (`WarpComponent`, `WarpSystem`), `interactable.trigger: "touch"`, the `TriggerContact` enter rule, warp target checks |
| A11 | 87c4b78 | Branching steps `choice` and `if`, `take_item`, `TypeRegistry::addNested`, the director's step stack, `ChoiceState` |
| A12 | 0cffe1d | `games/pokemon_rpg/scripts/import_tiled.py`: Tiled maps (`games/pokemon_rpg/maps/*.tmj`) generate the scene files |

## 2. The big picture

```mermaid
flowchart LR
    subgraph disk["Content on disk"]
        direction TB
        Res["resources: sheets, animations,<br/>tilesets, items, interactions"]
        Pre["prefabs/*.prefab.json"]
        Sce["scenes/*.scene.json"]
        Man["game.json"]
        Tmj["games/pokemon_rpg/maps/*.tmj (Tiled)"]
    end

    subgraph engine["engine library"]
        direction TB
        DB["AssetDatabase"]
        CR["ComponentRegistry"]
        PL["PrefabLibrary"]
    end

    subgraph game["pokemon_rpg library"]
        direction TB
        SL["SceneLibrary"]
        SC["SessionContent"]
        GS["GameSession"]
        ID["InteractionDirector"]
    end

    Tmj -->|"import_tiled.py"| Sce
    Res -->|"stage 1: finalize()"| DB
    Pre -->|"stage 2: load()"| PL
    Sce -->|"stage 3: load()"| SL
    Man --> SC
    CR -->|"parses components for"| PL
    DB -->|"references checked against"| PL
    PL -->|"compiles placements for"| SL
    PL --> SC
    SL --> SC
    SC -->|"enterScene: spawn"| GS
    DB -->|"scripts"| ID
    GS -->|"owns"| ID
```

Each stage only starts when the one before it has no errors. Every stage lists **all** of its errors in one
`AssetLoadException`, so one run shows everything wrong with that stage. After startup, all content is immutable, and
entering a scene reads no file and cannot fail on content.

## 3. Module boundaries

| Library | Asset-related folders | What lives there |
|---|---|---|
| `engine` | `engine/include/engine/assets`, `engine/include/engine/ecs` | Generic machinery: `AssetDatabase`, `JsonReader`, `Sheet`, `AnimationSet`, `ComponentRegistry`, `PrefabLibrary`, and the components `sprite`, `animation` and `collider`. Knows nothing of scenes, items or interactions |
| `pokemon_rpg` | `games/pokemon_rpg/include/pokemon_rpg/content`, `games/pokemon_rpg/include/pokemon_rpg/session`, `games/pokemon_rpg/include/pokemon_rpg/ecs`, `games/pokemon_rpg/include/pokemon_rpg/domain/interaction`, `games/pokemon_rpg/include/pokemon_rpg/state` | Game kinds (`Tileset`, `ItemMetadata`, `InteractionAssetMetadata`), game components, scenes, the session, the interaction runtime and its UI |
| (tooling) | `games/pokemon_rpg/scripts/import_tiled.py`, `games/pokemon_rpg/scripts/import_pokemon.py` | Python. They write content files and are not part of the build |

`flappy` links `engine` and shares `AssetDatabase`, but it loads no prefabs or scenes.

## 4. Diagram conventions

- **Class diagrams** (`classDiagram`): `*--` is composition (the owner controls the lifetime: a value member or
  `unique_ptr`), `o--` is aggregation (held without exclusive ownership, e.g. `shared_ptr`), `-->` is a non-owning
  association (a reference or raw pointer), and `..>` is a temporary dependency (a parameter, a call). Multiplicity is
  shown where the code fixes it.
- **Ownership diagrams** (`flowchart`): solid arrows own, and dotted arrows don't. Each label names the C++ mechanism
  (`value member`, `unique_ptr`, `shared_ptr`, `reference`, `raw pointer`, `weak_ptr`).
- **Lifecycle diagrams** (`flowchart`): only transitions found in the code.
- Namespaces in class diagrams are the CMake libraries (`engine`, `pokemon_rpg`), not C++ namespaces.

## 5. Limitations

- These pages cover the asset pipeline and the code A01–A12 changed. They don't describe rendering, input or the
  rest of the session schedule: see [docs/01_architecture](../01_architecture/README.md).
- `ItemEffectRegistry` follows the same `TypeRegistry` pattern as `StepRegistry`. It isn't drawn separately.
- `Registry`'s storage (component pools) is treated as the owner of every ECS component. Its internals are in
  [engine-ecs](../01_architecture/modules/engine-ecs.md).
- Nothing in these pages was confirmed by running the game or the tests. They were written from the source at commit
  `8595712`.
