# game-core

Folder: `games/pokemon_rpg/include/pokemon_rpg/core` (header-only). Layer `core`: may include no other game layer.

## 1. Overview

The game's shared vocabulary: tuning values (`GameConfig`), the seeded random source (`Random`), what `game.json` says
(`ContentManifest`), and the bundle of the game's services for its states (`GameContext`). Nothing here owns a subsystem; the
objects live in `PokemonGame` ([game-app](game-app.md)).

## 2. Important types

| Type | Role |
|---|---|
| `GameConfig` | Window title and resolution (1024×576), frame cap, `tileSize` (128 world px), RNG `seed`, `capture` (`CaptureConfig`, from `game.json`, wild_pokemon WP08: the `item` one throws, none by default, and its `range`, `speed`, `arc`, `spin` and `flash`, how long who is caught is red, 0.5 s, D228), `battle` (`BattleConfig`: `fleeDistance`, 6 tiles; `attackBuffer`, 0.25 s, and `hurtTime`, 0.2 s, set from `game.json` `battle` (actor_state M04, D99; M05b, D101): how long a refused attack press is kept and how long a hit stops its target; `faintBlink` 0.12 s (D176): how long a beaten opponent is hidden, and then shown, at each blink; `hitFlash` 0.08 s (D190): how long whoever is hit is white; `attackers` 1, `circle` 1.25 (between the bodies) and `reserveCircle` 2 tiles (between the middles), set from the same section (group_battle G03, D129; D209): how several opponents share the fight; `rest` 1 to 1.5 s (D173): how long one rests after its move; `slotWeights` 40, 30, 20, 10 (D175): how often it goes for the move in each slot; `fade` 0.3 s and `sendOut` 1 s (trainer_battle T01, from the same section since T06b): the phases of a battle with a venue; `healthBar`, a `HealthBarConfig`, set from `game.json` (its defaults are the fallback): bar size 64×4 world px in a 1 px `border`, `margin` (2) above the bar's anchor, `easeRate` in bars per second, the colour thresholds `highAbove` 0.5 and `midAbove` 0.2, and the border, background, high, mid and low colours; `aimMarker`, an `AimMarkerConfig` set from `game.json` the same way: a 10×10 world px rect, white at alpha 200, B10); `jump`, a `JumpConfig` set from `game.json` the same way (H03, D82: `height` 0.5 and `low` 0.25 tiles, `airTime` 0.55, `buffer` 0.1 and `recovery` 0.15 s); `shadow`, a `ShadowConfig` (`sheet`, `frame`; empty: no shadow) set from `game.json` (H04, D87); `flight`, a `FlightConfig` set from `game.json` the same way (actor_state M07a, D111: `height` 0.75 and `battleHeight` 0.1 tiles, `ease` 6 /s, `bob` 0.04 tiles, `bobPeriod` 1.2 s); `cameraShake`, a `CameraShakeConfig` set from `game.json` the same way (D191: `strength` 2 to 10 world px, `fullAt` 0.5 of the health, `duration` 0.3 s); `dropBounce`, a `DropBounceConfig` set from `game.json` the same way (D195: `height` 0.4 tiles, `airTime` 0.4 s, `bounces` 2, `speedKept` 0.6); derives the camera view (`cameraViewWidth/Height`). Speeds and health are in the prefabs. |
| `Random` | `engine::Random` ([engine-support](engine-support.md), R11): `range(lo, hi)`, `chance(in)` (and `uniform`, which the RPG doesn't use). `PokemonGame` owns it and seeds it from `GameConfig::seed`. |
| `ContentManifest` | `games/pokemon_rpg/assets/game.json`: the start scene's id, the player prefab's id, the resolved path of the UI font `healthBar` (a `HealthBarConfig`) and `aimMarker` (an `AimMarkerConfig`), each with the built-in values where `game.json` leaves a key out. `PokemonGame` copies both into `GameConfig::battle` at construction (D58, D59), its `jump` into `GameConfig::jump` (H03) and its `shadow` into `GameConfig::shadow` (H04). |
| `TerrainType` | `Ground`, `Wall` or `Water`: used by tilesets (`content`) and map tiles (`world`). |
| `GameContext` | `EngineServices engine` plus references to the game's `EventBus`, `const GameConfig`, `Random`, `const ContentManifest` and `const SessionContent` (declared here, defined in [game-session](game-session.md)). Passed by value to `GameplayState`; `ExplorationState`, `BattleState` and the overlays get a `UiContext` made from it and what else they use ([game-state-ui](game-state-ui.md), D196). |

## 3. Class relationships

```mermaid
classDiagram
    class GameContext {
        +engine EngineServices
        +events EventBus
        +config GameConfig
        +random Random
        +content ContentManifest
        +sessionContent SessionContent
    }
    class EngineServices
    class EventBus
    class GameConfig {
        +tileSize float
        +seed uint32_t
        +cameraViewWidth() float
    }
    class Random {
        <<engine>>
        +range(int, int) int
        +chance(int) bool
        -engine_ mt19937
    }
    class ContentManifest {
        +startScene string
        +player string
        +uiFont path
    }
    class SessionContent
    class PokemonGame

    GameContext "1" *-- "1" EngineServices : by value
    GameContext --> EventBus : reference
    GameContext --> GameConfig : const reference
    GameContext --> Random : reference
    GameContext --> ContentManifest : const reference
    GameContext --> SessionContent : const reference
    PokemonGame "1" *-- "0..1" SessionContent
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
    A["PokemonGame ctor: config_, ContentManifestLoader::load, random_(config_.seed)"] --> B["createInitialState(EngineServices)"]
    B --> S["SessionContent::load (prefabs, scenes)"]
    S --> C["GameContext{engine, events_, config_, random_, content_, sessionContent_}"]
    C --> D["StateFactory::makeGameplay(ctx)"]
    D --> E["GameplayState copies ctx"]
    E --> F["StateFactory::makePause / makeInventory / makeDialogue(uiContextOf(ctx), ...)"]
    E --> G["SessionDeps{assets, events, config, random, presenter, sessionContent}"]
```

Every random choice in gameplay (creature levels, wander targets, idle times) comes from the one `Random`, seeded
from `GameConfig::seed`; there is no `std::rand`.

## 6. Source references

| Topic | File |
|---|---|
| Tuning values | `games/pokemon_rpg/include/pokemon_rpg/core/GameConfig.h` |
| Deterministic draws | `engine/include/engine/utility/Random.h` |
| game.json | `games/pokemon_rpg/include/pokemon_rpg/core/ContentManifest.h` |
| State bundle | `games/pokemon_rpg/include/pokemon_rpg/core/GameContext.h` |
