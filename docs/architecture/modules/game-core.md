# game-core

Folder: `include/game/core` (header-only). Layer `core`: may include no other game layer.

## 1. Overview

The game's shared vocabulary: tuning values (`GameConfig`), the seeded random source (`Random`), the list of content
files (`ContentManifest`), and the bundle every state receives (`GameContext`). Nothing here owns a subsystem; the
objects live in `PokemonGame` ([game-app](game-app.md)).

## 2. Important types

| Type | Role |
|---|---|
| `GameConfig` | Window title and resolution (1024×576), frame cap, `tileSize` (128 world px), player and creature speeds, sprint multiplier, RNG `seed`; derives the camera view (`cameraViewWidth/Height`). |
| `Random` | `std::mt19937` with its own uniform draw (`range(lo, hi)`, `chance(in)`), so the same seed gives the same results on every compiler. |
| `ContentManifest`, `MapRef` | Resolved file paths from `assets/manifest.json`: metadata files in load order, `maps` (`{id, path}`), UI font. |
| `TerrainType` | `Ground`, `Wall` or `Water`: used by tilesets (`content`) and map tiles (`world`). |
| `GameContext` | `EngineServices engine` plus references to the game's `EventBus`, `const GameConfig`, `Random` and `const ContentManifest`. Passed by value to every state. |

## 3. Class relationships

```mermaid
classDiagram
    class GameContext {
        +engine EngineServices
        +events EventBus
        +config GameConfig
        +random Random
        +content ContentManifest
    }
    class EngineServices
    class EventBus
    class GameConfig {
        +tileSize float
        +playerSpeed float
        +wildPokemonSpeed float
        +seed uint32_t
        +cameraViewWidth() float
    }
    class Random {
        +range(int, int) int
        +chance(int) bool
        -engine_ mt19937
    }
    class ContentManifest {
        +metadata vector~path~
        +maps vector~MapRef~
        +uiFont path
    }
    class MapRef {
        +id int
        +path path
    }
    class PokemonGame

    GameContext "1" *-- "1" EngineServices : by value
    GameContext --> EventBus : reference
    GameContext --> GameConfig : const reference
    GameContext --> Random : reference
    GameContext --> ContentManifest : const reference
    ContentManifest "1" *-- "1..*" MapRef
    PokemonGame "1" *-- "1" GameConfig
    PokemonGame "1" *-- "1" Random
    PokemonGame "1" *-- "1" ContentManifest
    PokemonGame "1" *-- "1" EventBus
```

## 4. Ownership and lifetime

`GameContext` holds references (and `EngineServices`, a bundle of references, by value). Everything it refers to is owned by `PokemonGame`, which `Application` declares
first and destroys last, so a context copied into any state stays valid for that state's life. `EngineServices` is
held by value (it is only references), so a context built from a temporary `EngineServices` doesn't dangle.

## 5. Runtime flow

```mermaid
flowchart LR
    A["PokemonGame ctor: config_, ContentManifestLoader::load, random_(config_.seed)"] --> B["CreateInitialState(EngineServices)"]
    B --> C["GameContext{engine, events_, config_, random_, content_}"]
    C --> D["StateFactory::MakeGameplay(ctx)"]
    D --> E["GameplayState copies ctx"]
    E --> F["StateFactory::MakePause / MakeInventory / MakeDialogue(ctx, ...)"]
    E --> G["SessionDeps{assets, events, config, random, presenter, content.maps}"]
```

Every random choice in gameplay (creature levels, wander targets, idle times) comes from the one `Random`, seeded
from `GameConfig::seed`; there is no `std::rand`.

## 6. Source references

| Topic | File |
|---|---|
| Tuning values | `include/game/core/GameConfig.h` |
| Deterministic draws | `include/game/core/Random.h` |
| Manifest paths | `include/game/core/ContentManifest.h` |
| State bundle | `include/game/core/GameContext.h` |
