# game-content

Folders: `include/game/content` (with `metadata/`), `src/game/content`. Layer `content`: may include `core`.

## 1. Overview

What the game adds to the engine's asset database: its metadata types (interactions, items, PMD sprite sets), their
readers and validators, the archetype fields it understands, and the loader of `game.json`. Interaction steps and
item effects are open sets: each type is a C++ struct registered in a `TypeRegistry` with a parser and a validator,
so a new step or effect doesn't touch a `switch`.

## 2. Important types

| Type | Role |
|---|---|
| `GameAssets` | `registerSections(assets, steps, effects)`: the `PmdAnimation` section, the `Interaction`, `Item` and `Tileset` files (one per asset) and the `interaction`/`pmdAnimation` archetype fields; `registerAndLoad(assets, assetRoot)`: that plus `loadFolder(assetRoot)`. |
| `ContentManifestLoader` | `load(resolver)`: reads `game.json` (strict), resolves and checks the font, and throws one `AssetLoadException` listing every problem. The start scene and the player are checked by `SessionContent` ([game-session](game-session.md)). |
| `ArchetypeFields` | The field names `kInteraction` and `kPmdAnimation` (shared by the link checks and the entity factory). |
| `InteractionAssetMetadata` | `interactions/<id>.interaction.json`, a script: `steps` (shared, immutable `InteractionStep`s) and `repeatable` (default: once per placement). |
| `InteractionStep` and subtypes | `DialogueStep` (text), `WaitStep` (seconds), `GrantItemStep` (item id, quantity), `BattleStep` (trainer id), `AnimationStep` (animation id, target). |
| `StepRegistry` | `TypeRegistry<InteractionStep>` with `withBuiltinSteps()`. |
| `ItemMetadata` | `items/<id>.item.json`: display data, `category`, `maxStack`, and `effects` (shared, immutable `ItemEffect`s). |
| `ItemEffect` and subtypes | `HealEffect` (amount), `InteractionEffect` (interaction id). |
| `ItemEffectRegistry` | `TypeRegistry<ItemEffect>` with `withBuiltinEffects()`. |
| `TypeRegistry<TBase>`, `TypeCheck` | `add<T>(type, parser, validator)`, `parseList(reader)` by each entry's `"type"`, `validateList(list, ctx)`; `TypeCheck` (`expect`, `require<T>`) reports at `steps[i].field`. |
| `Tileset` | `tilesets/<id>.tileset.json`: one image cut into a grid, its scale, and the rectangle and terrain of each tile. Each layer of a scene names one. |
| `PmdAnimationSetMetadata`, `PmdClipMetadata` | PMD sprite sheets: one clip per animation name, 8 direction rows (the engine's `Rows8` order), per-frame durations. No shipped asset file uses it; the engine's `AnimationSet` replaced it. |

## 3. Class relationships

```mermaid
classDiagram
    class TypeRegistry~TBase~ {
        +add~T~(string, Parser, Validator)
        +parseList(JsonReader) List
        +validateList(List, ValidationContext)
    }
    class StepRegistry {
        +withBuiltinSteps()$ StepRegistry
    }
    class ItemEffectRegistry {
        +withBuiltinEffects()$ ItemEffectRegistry
    }
    class InteractionAssetMetadata {
        +repeatable bool
        +steps vector~shared_ptr~InteractionStep~~
    }
    class InteractionStep {
        +type string
    }
    class DialogueStep
    class WaitStep
    class GrantItemStep
    class BattleStep
    class AnimationStep
    class ItemMetadata {
        +maxStack int
        +effects vector~shared_ptr~ItemEffect~~
    }
    class ItemEffect {
        +type string
    }
    class HealEffect
    class InteractionEffect
    class PmdAnimationSetMetadata {
        +clips unordered_map~string, PmdClipMetadata~
    }
    class PmdClipMetadata
    class AssetMetadataName

    TypeRegistry~TBase~ <|-- StepRegistry
    TypeRegistry~TBase~ <|-- ItemEffectRegistry
    AssetMetadataName <|-- InteractionAssetMetadata
    AssetMetadataName <|-- ItemMetadata
    AssetMetadataName <|-- PmdAnimationSetMetadata
    InteractionStep <|-- DialogueStep
    InteractionStep <|-- WaitStep
    InteractionStep <|-- GrantItemStep
    InteractionStep <|-- BattleStep
    InteractionStep <|-- AnimationStep
    ItemEffect <|-- HealEffect
    ItemEffect <|-- InteractionEffect
    InteractionAssetMetadata "1" o-- "1..*" InteractionStep : shared_ptr const
    ItemMetadata "1" o-- "0..*" ItemEffect : shared_ptr const
    PmdAnimationSetMetadata "1" *-- "1..*" PmdClipMetadata
    StepRegistry ..> InteractionStep : parses
    ItemEffectRegistry ..> ItemEffect : parses
```

## 4. Ownership and lifetime

- Parsed metadata lives in the engine's repositories for the database's lifetime. Steps and effects are
  `shared_ptr<const ...>` because entries are copied while loading; once loaded they are never modified.
- The parsers and validators registered by `registerSections` capture the step and effect registries by
  `shared_ptr`, not `this`, because the database is moved after loading.
- The `PmdAnimation` parser captures a reference to the database's resolver, which lives inside the database.

## 5. Runtime flow: parsing and checking an interaction

```mermaid
flowchart TD
    A["finalize: interactions/route1/wild_gift.interaction.json"] --> B["InteractionAssetMetadata::read(reader, id, steps)"]
    B --> C["StepRegistry::parseList: each object of 'steps'"]
    C --> D{"its 'type' registered?"}
    D -- "no" --> E["error: file: steps[i].type: unknown step type 'x'"]
    D -- "yes" --> F["that type's parser builds GrantItemStep, type set; keys it didn't read are errors"]
    F --> G["if the file had no error: InteractionAssetMetadata::validate(meta, ctx, steps)"]
    G --> H["StepRegistry::validateList: each type's validator"]
    H --> I["TypeCheck::require#lt;ItemMetadata#gt;(itemId, 'item'): link check"]
    I --> J["unknown id: file: steps[i].item: unknown Item 'x'"]
```

Items work the same way through `ItemEffectRegistry` (`"effects": [{"type": "heal", "amount": 10}]`). Every
key of an item is optional, but an unknown key or category is an error. Textures in PMD clips are resolved
with `IAssetResolver::resolveChecked`, so a clip texture outside the root or missing fails the load.

## 6. Notes and risks

- `AnimationStep` and `BattleStep` ids (`animationId`, `trainerId`) aren't linked: no asset kind holds script
  animations or trainers yet. Their handlers are stubs ([game-domain](game-domain.md)).
- Prefabs and scenes are not database kinds. They need the finalized database and are loaded after it
  ([game-session](game-session.md)).
- The `PmdAnimation` section and the archetype fields are only used by tests: the game loads no metadata file.

## 7. Source references

| Topic | File |
|---|---|
| Registration | `src/game/content/GameAssets.cpp` |
| Manifest | `src/game/content/ContentManifestLoader.cpp` |
| Registry template | `include/game/content/metadata/TypeRegistry.h` |
| Built-in steps and effects | `src/game/content/metadata/StepRegistry.cpp`, `src/game/content/metadata/ItemEffects.cpp` |
| Tilesets | `src/game/content/metadata/Tileset.cpp` |
| Item parsing | `src/game/content/metadata/ItemMetadata.cpp` |
