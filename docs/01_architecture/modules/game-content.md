# game-content

Folders: `games/pokemon_rpg/include/pokemon_rpg/content` (with `metadata/`), `games/pokemon_rpg/src/content`. Layer `content`: may include `core`.

## 1. Overview

What the game adds to the engine's asset database: its metadata types (interactions, items, types, moves, species,
tilesets), their
readers and validators, and the loader of `game.json`. Interaction steps,
item effects and move motions are open sets: each type is a C++ struct registered in a `TypeRegistry` with a parser and a validator,
so a new step, effect or motion doesn't touch a `switch`.

## 2. Important types

| Type | Role |
|---|---|
| `GameAssets` | `registerSections(assets, steps, effects, motions)`: the `Interaction`, `Item`, `Type`, `Move`, `Species` and `Tileset` kinds (one file per asset; a null registry means the built-in one); `registerAndLoad(assets, assetRoot)`: that plus `loadFolder(assetRoot)`. |
| `ContentManifestLoader` | `load(resolver)`: reads `game.json` (strict), resolves and checks the font, reads the optional `healthBar` look (sizes, thresholds, `[r, g, b(, a)]` colours, each key optional) into `ContentManifest::healthBar` and the optional `aimMarker` (`size`, `color`) into `ContentManifest::aimMarker`, the optional `jump` (every value > 0, `low` below `height`; H03) into `ContentManifest::jump`, the optional `shadow` (`sheet` and `frame`, both required there and non-empty; H04) into `ContentManifest::shadow`, and throws one `AssetLoadException` listing every problem. The start scene, the player and the shadow's sheet and frame are checked by `SessionContent` ([game-session](game-session.md)). |
| `InteractionAssetMetadata` | `interactions/<id>.interaction.json`, a script: `steps` (shared, immutable `InteractionStep`s) and `repeatable` (default: once per placement). |
| `InteractionStep` and subtypes | `DialogueStep` (text), `WaitStep` (seconds), `AlertStep` (seconds, 1 by default), `GrantItemStep` (item id, quantity), `BattleStep` (`won`, `lost`, `fled` step lists, each optional; a nested step like `choice` and `if`), `AnimationStep` (animation id, target). |
| `StepRegistry` | `TypeRegistry<InteractionStep>` with `withBuiltinSteps()`: `dialogue`, `animation`, `battle`, `wait`, `alert`, `grant_item`, `take_item`, `choice` and `if`. A `StepList` is the steps of a script or of a branch. |
| `ItemMetadata` | `items/<id>.item.json`: display data, `category`, `maxStack`, and `effects` (shared, immutable `ItemEffect`s). |
| `ItemEffect` and subtypes | `HealEffect` (amount), `InteractionEffect` (interaction id). |
| `ItemEffectRegistry` | `TypeRegistry<ItemEffect>` with `withBuiltinEffects()`. |
| `TypeInfo` | `types/<id>.type.json`: name and the `strong`/`weak`/`immune` lists; `multiplierAgainst(typeId)` is the chart's lookup. |
| `MoveMetadata` | `moves/<id>.move.json`: name, `type` (type id), `category` (`MoveCategory::Physical`/`Special`), `power`, `cooldown`, `knockback` (tiles, 0 if left out, D240), `motion` (a shared, immutable `MoveMotion`) and `effects` (`MoveEffects`: the animation sets `cast`, `travel`, `hit`, `impact` and `burst`). |
| `MoveMotion` and subtypes | `DashMotion` (range in tiles, speed in tiles/s), `WaveMotion` (an area move: range, speed, width, depth, height, windup), `ProjectileMotion` (range, speed, size, height, windup), `BurstMotion` (radius, radiusY, height, range, groundOnly, delay, grow, windup), `ConeMotion` (range, width, speed, duration, height, windup). |
| `MotionRegistry` | `TypeRegistry<MoveMotion>` with `withBuiltinMotions()`: `dash`, `wave`, `projectile`, `burst`, `cone`. |
| `Species` | `species/<id>.species.json`: name, 1–2 type ids, `height` in metres (its size, through `import_pokemon.py`; D208), `BaseStats` and 1–4 move ids. |
| `TypeRegistry<TBase>`, `TypeCheck` | `add<T>(type, parser, validator)`, `parseList(reader)` by each entry's `"type"`, `validateList(list, ctx)`; `parseEntry(reader, key)` and `validateEntry(entry, ctx, path)` for a single typed object (a move's `motion`); `TypeCheck` (`expect`, `require<T>`) reports at `steps[i].field`. `types()` lists each type's name and C++ type (R10), for the domain's handler tables (`TypeDispatcher::missing`). `addNested<T>` for an entry that holds lists of entries (`choice`, `if`): its parser and validator get the registry, read lists with `parseList(reader, key)` and check them with `validateList(list, check.at(key))`, so errors read `steps[0].options[1].steps[0].item`. |
| `Tileset` | `tilesets/<id>.tileset.json`: one image cut into a grid, its scale, and the rectangle and terrain of each tile. Each layer of a scene names one. |

## 3. Class relationships

```mermaid
classDiagram
    class TypeRegistry~TBase~ {
        +add~T~(string, Parser, Validator)
        +parseList(JsonReader) List
        +validateList(List, ValidationContext)
        +types() vector~pair~string, type_index~~
    }
    class StepRegistry {
        +withBuiltinSteps()$ StepRegistry
    }
    class ItemEffectRegistry {
        +withBuiltinEffects()$ ItemEffectRegistry
    }
    class MotionRegistry {
        +withBuiltinMotions()$ MotionRegistry
    }
    class MoveMetadata {
        +type string
        +power int
        +cooldown float
        +motion shared_ptr~MoveMotion~
    }
    class MoveMotion {
        +type string
    }
    class DashMotion
    class Species {
        +types vector~string~
        +moves vector~string~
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
    class AssetMetadataName

    TypeRegistry~TBase~ <|-- StepRegistry
    TypeRegistry~TBase~ <|-- ItemEffectRegistry
    TypeRegistry~TBase~ <|-- MotionRegistry
    AssetMetadataName <|-- MoveMetadata
    AssetMetadataName <|-- Species
    MoveMotion <|-- DashMotion
    MoveMotion <|-- WaveMotion
    MoveMotion <|-- ProjectileMotion
    MoveMotion <|-- BurstMotion
    MoveMotion <|-- ConeMotion
    AssetMetadataName <|-- InteractionAssetMetadata
    AssetMetadataName <|-- ItemMetadata
    InteractionStep <|-- DialogueStep
    InteractionStep <|-- WaitStep
    InteractionStep <|-- GrantItemStep
    InteractionStep <|-- BattleStep
    InteractionStep <|-- AnimationStep
    ItemEffect <|-- HealEffect
    ItemEffect <|-- InteractionEffect
    InteractionAssetMetadata "1" o-- "1..*" InteractionStep : shared_ptr const
    ItemMetadata "1" o-- "0..*" ItemEffect : shared_ptr const
    StepRegistry ..> InteractionStep : parses
    ItemEffectRegistry ..> ItemEffect : parses
```

## 4. Ownership and lifetime

- Parsed metadata lives in the engine's repositories for the database's lifetime. Steps and effects are
  `shared_ptr<const ...>` because entries are copied while loading; once loaded they are never modified.
- The parsers and validators registered by `registerSections` capture the step and effect registries by
  `shared_ptr`, not `this`, because the database is moved after loading.
- The `Tileset` reader captures a reference to the database's resolver, which lives inside the database.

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
key of an item is optional, but an unknown key or category is an error.

## 6. Notes and risks

- `AnimationStep` ids (`animationId`) aren't linked: no asset kind holds script
  animations yet. Its handler is a stub ([game-domain](game-domain.md)).
- Prefabs and scenes are not database kinds. They need the finalized database and are loaded after it
  ([game-session](game-session.md)).

## 7. Source references

| Topic | File |
|---|---|
| Registration | `games/pokemon_rpg/src/content/GameAssets.cpp` |
| Manifest | `games/pokemon_rpg/src/content/ContentManifestLoader.cpp` |
| Registry template | `games/pokemon_rpg/include/pokemon_rpg/content/metadata/TypeRegistry.h` |
| Built-in steps and effects | `games/pokemon_rpg/src/content/metadata/StepRegistry.cpp`, `games/pokemon_rpg/src/content/metadata/ItemEffects.cpp` |
| Tilesets | `games/pokemon_rpg/src/content/metadata/Tileset.cpp` |
| Item parsing | `games/pokemon_rpg/src/content/metadata/ItemMetadata.cpp` |
