# Game ECS

## 1. Overview

`game/ecs` holds the RPG's components, the systems that act on them, the entity factories, and `InteractionManager`, which runs interaction scripts. It builds on the engine ECS ([engine-ecs](engine-ecs.md)), which provides `Registry`, `EntityFactory`, the generic components (`Position`, `Velocity`, `Direction`, `Collision`, `SpriteAsset`, `SpriteFrame`, `Animation`, `Camera`) and the generic systems.

| Folder | Components | Logic |
|---|---|---|
| `movement/` | `FreeMovementComponent`, `MovementStateComponent`, `MovementCapabilityComponent`, `MovementMode` (bitmask) | `MovementSystem` (input → velocity, per-axis collision-checked moves) *Changed in S15:* `MovementMode` is `Traversal` in `world/Traversal.h`; `MovementSystem` asks an `INavigationQuery` |
| `collision/` | none (uses the engine's `CollisionComponent`) | `CollisionSystem::isAreaBlocked` |
| `interaction/` | `InteractableComponent`, `WorldItemComponent` | `InteractionSystem` (E → `InteractionRequested`), `ItemPickupSystem`, `InteractionManager` (script runner) |
| `inventory/` | `InventoryComponent` (`vector<ItemStack>`) | `InventorySystem` (stacking, removal, `ItemConsumed` handling) |
| `npc/` | `WanderAIComponent`, `TileRestrictionComponent`, `WildSpawnComponent` | `CreatureAISystem` (Idle/Moving/Jumping wander) |
| `player/` | `PlayerControlComponent` (per-frame input intent) | none |
| `animation/` | `FloatingTextComponent` | `MovementAnimationSystem` (state → clip), `FloatingTextSystem` (popup follow, rise, fade), `PmdClipResolver` (PMD sheets → engine `AnimationClip`) |
| `graphics/` | `TextRenderComponent` | none (drawn by `GameplayState::Render`) |
| `tbd/` | `HealthComponent`, `LifetimeComponent` | `LifetimeSystem` (countdown → destroy) |
| `factories/` | none | `makeGameEntityFactory`, `makePlayer`, `makeWildPokemon` |

The style is the same throughout. **Components are plain structs. Systems are free functions in a namespace that take `Registry&` and keep no state.** The exceptions:
- `InteractionManager`, a stateful class that is really a session-level orchestrator (§3). *Changed in S14:* `InteractionManager` is replaced by `InteractionDirector` (`include/game/domain/interaction/`), owned by `GameSession` and run in the schedule's Update stage; it shows dialogue through the `IInteractionPresenter` port (`StateStackPresenter` in `state/`) and grants through `InventoryService`. *Changed in S21:* steps run through `StepHandlers`; `InteractableComponent::targetKey` (set by `MapSpawner`) is carried by `InteractionRequested`, and one-shot completion is kept in the session's `InteractionFlags` (D31).
- `PmdClipResolver::make`, which returns a closure for the engine's `AnimationSystem`.

All gameplay systems are called from one place, `GameController::update`, in a fixed order. That order and how it interleaves with engine systems are documented in [game-core §7](game-core.md#per-frame-execution-order).

## 2. Build Structure

- **CMake project:** `PokemonProject` (root), part of the `PokemonProject` executable. *Changed in S02:* `src/game/**` is now the `game` static library; the `PokemonProject` exe is only `src/main.cpp`.
- **Translation units (5):**
  - `src/game/ecs/movement/MovementSystem.cpp`
  - `src/game/ecs/collision/CollisionSystem.cpp`
  - `src/game/ecs/interaction/ItemPickupSystem.cpp`
  - `src/game/ecs/inventory/InventorySystem.cpp`
  - `src/game/ecs/factories/GameEntityFactory.cpp`

  Everything else is header-only, including `InteractionManager`, `InteractionSystem`, `CreatureAISystem`, both factories `makePlayer` and `makeWildPokemon`, and all animation code.
- **Depends on (engine):**
  - [engine-ecs](engine-ecs.md): `Registry`, `EntityFactory`, components, `AnimationSystem`'s `ClipResolver` / `AnimationClip`
  - [engine-support](engine-support.md): `EventQueue`, `Logger`, `Result`
  - [engine-assets](engine-assets.md): `AssetDatabase`
  - [engine-render](engine-render.md): `RenderLayer`
  - [engine-core](engine-core.md): `GameClock` via `GameContext`
- **Depends on (game):**
  - [game-world](game-world.md): `MovementSystem.h` includes `Map.h` (`include/game/ecs/movement/MovementSystem.h:6`)
  - [game-states-ui](game-states-ui.md): `InteractionManager.h` includes `StateFactory.h`, `DialogueState.h` and `UIFont.h` (`include/game/ecs/interaction/InteractionManager.h:5-9`)
  - [game-core](game-core.md): `GameContext`, `GameEvents`, `GameConstants` (*Changed in S05:* `GameConfig`, `Random` instead of `GameConstants`)
  - [game-assets](game-assets.md): `InteractionAssetMetadata`, `ItemMetadata`, `PmdAnimationSetMetadata`, `PmdDirectionOrder`
- **Used by:**
  - `GameController`: all per-frame systems and `makePlayer`
  - `GameplayState`: owns `InteractionManager`, calls `PmdClipResolver::make`, renders `TextRenderComponent`
  - `GameplayEventHandler`: `InventorySystem`, `InteractionManager`
  - `MapLoader`: `makeWildPokemon`, `InteractableComponent`, `WorldItemComponent`
  - `Tile`: `MovementMode`
- **Include cycles:**
  - `game-ecs ⇄ game-world`
  - `game-ecs ⇄ game-states-ui`

  See [project-overview §4](../project-overview.md#4-module-dependencies).

## 3. Important Classes

### Systems and other logic

| Name | Kind | What it does | Called from |
|---|---|---|---|
| `MovementSystem::update` | free function | Clamps `dt` to 1/20 s (*Changed in S11:* no clamp; it gets the session's `fixedDt`). If given input, sets velocity from `PlayerControlComponent` (normalized, ×sprint), and sets `MovementState`. Moves X then Y separately, each only if not blocked, inside the map and passable for the entity's `MovementMode`. `src/game/ecs/movement/MovementSystem.cpp:8-86` | `GameController.cpp:35`, `51` |
| `CollisionSystem::isAreaBlocked` | free function | Linear scan of every `Collision`+`Position` entity except `self`. Non-solid boxes never block. `src/game/ecs/collision/CollisionSystem.cpp:7-24` | `GameController.cpp:30` (as the `isBlocked` callback). *Changed in S29:* takes the session's `SpatialIndex`; checks only its candidates, against their live components, and stops at the first block (D39) |
| `InteractionSystem::Update` | inline function | On `interactRequested`, inflates the player's box by 8 px and pushes `InteractionRequested` for the first `Interactable`+`Collision` overlap. `include/game/ecs/interaction/InteractionSystem.h:18-64` | `GameController.cpp:39`. *Changed in S29:* candidates come from the `SpatialIndex`; the nearest overlap wins (box centres, ties to the lower id, D39) |
| `ItemPickupSystem::pickup` | free function | Adds a world item to the inventory, pushes `ItemPickedUp`, destroys the item. *Changed in S04:* calls an injected `ItemGrantFn` (`InventoryService::grant`, D14) and destroys the item only if the grant succeeds. `src/game/ecs/interaction/ItemPickupSystem.cpp:7-16` | `GameController.cpp:83` |
| `InteractionManager` | class, header-only | Runs one `InteractionAssetMetadata` script at a time: Dialogue (push state, wait), Animation (skipped), Battle (stub), Wait (timer), GrantItem (push `ItemPickedUp`). `InteractionManager.h:13-105` | Owned by `GameplayState`. Driven by `GameplayEventHandler` and `GameplayState::Update`. *Changed in S14:* `InteractionManager` is replaced by `InteractionDirector` (`include/game/domain/interaction/`), owned by `GameSession` and run in the schedule's Update stage; it shows dialogue through the `IInteractionPresenter` port (`StateStackPresenter` in `state/`) and grants through `InventoryService`. |
| `InventorySystem` | free functions | `addItem` (fills stacks up to `maxStack`, then appends new stacks), `removeItem`, *(changed in S04: moved to `InventoryService::use`, `domain/inventory/`)* `handleItemConsumed` (remove 1, heal, spawn a "+N HP" popup). `src/game/ecs/inventory/InventorySystem.cpp:13-92` | `ItemPickupSystem`, `GameplayEventHandler` |
| `CreatureAISystem::update` | inline functions | Idle → (1 in 5 Jumping, else Moving to a random tile within 2 tiles that `TileRestriction` allows). Moving gives up after 2 s. `include/game/ecs/npc/CreatureAISystem.h:14-157` | `GameController.cpp:41` | *Changed in S05:* `update(registry, const GameConfig&, Random&, dt)`: tile size from config, every random choice from `Random`.
| `MovementAnimationSystem::update` | inline function | `MovementState` → `AnimationComponent::play("idle"/"walk"/"run")`. `include/game/ecs/animation/MovementAnimationSystem.h:14-37` | `GameController.cpp:55` |
| `FloatingTextSystem::update` | inline function | Positions a popup at owner + offset − rise, and fades alpha by remaining lifetime. `include/game/ecs/animation/FloatingTextSystem.h:13-38` | `GameController.cpp:56` |
| `LifetimeSystem::update` | inline function | Decrements `remainingSeconds`, and destroys the entity at ≤ 0. `include/game/ecs/tbd/LifetimeSystem.h:10-25` | `GameController.cpp:57` |
| `PmdClipResolver::make` | inline function returning `ClipResolver` | Looks up `PmdAnimationSetMetadata` by sprite asset id and adapts a `PmdClipMetadata` into the engine's `AnimationClip` with closures. `include/game/ecs/animation/PmdClipResolver.h:12-40` | `GameplayState.cpp:36` |
| `makeGameEntityFactory` | free function | Builds the engine `EntityFactory` and adds the `"interaction"` and `"pmdAnimation"` field builders. `src/game/ecs/factories/GameEntityFactory.cpp:7-29` | `GameController.cpp:22` |
| `makePlayer` | inline function | `populate("player")` plus Velocity, Direction, FreeMovement, MovementState, Inventory, PlayerControl and Health. `include/game/ecs/factories/PlayerFactory.h:18-39` | `GameController.cpp:25`, `63` (the latter dead) | *Changed in S05:* speed and sprint multiplier are required arguments (`GameConfig::playerSpeed`, `playerSprintMultiplier`); `makeWildPokemon` takes `wanderSpeed` (`GameConfig::wildPokemonSpeed`).
| `makeWildPokemon` | inline function | `populate("species<N>")` (on failure, adds `Position` only) plus Velocity, Direction, MovementState, WanderAI, WildSpawn, and optionally TileRestriction. `include/game/ecs/factories/WildPokemonFactory.h:17-53` | `src/game/world/MapLoader.cpp:214` | *Changed in S17:* both factories are declared in their headers and defined in `src/game/ecs/factories/PlayerFactory.cpp` / `WildPokemonFactory.cpp` (no longer `inline`) |

### Components: who writes and who reads

"Written" means added or mutated after spawn.

| Component | Added by | Written by | Read by |
|---|---|---|---|
| `PlayerControlComponent` | `makePlayer` | nothing | nothing. The polled value is a local in `GameplayState::Update`, see [game-core](game-core.md#design-decisions-and-tradeoffs) |
| `FreeMovementComponent` | `makePlayer` | none | `MovementSystem` (input path only) |
| `MovementStateComponent` | `makePlayer`, `makeWildPokemon` | `MovementSystem` (player), `CreatureAISystem` (wild) | `MovementAnimationSystem`. `VelocityIntegrationSystem` uses it as an exclusion |
| `MovementCapabilityComponent` | **nothing** | none | `MovementSystem.cpp:18`, so every entity is Walking-only |
| `InteractableComponent` | `"interaction"` field builder; `MapLoader` `giftInteraction` override (`MapLoader.cpp:219-220`) | none | `InteractionSystem` |
| `WorldItemComponent` | `MapLoader` `item_pickups` (`MapLoader.cpp:243`) | none | `GameController::checkItemPickups`, `ItemPickupSystem` |
| `InventoryComponent` | `makePlayer` | `InventorySystem` | `InventoryState`, `GameplayEventHandler` |
| `WanderAIComponent` | `makeWildPokemon` | `CreatureAISystem` | `CreatureAISystem`, and `GameController` (as the view key for AI movement) |
| `TileRestrictionComponent` | `makeWildPokemon` (if `allowedTiles` non-empty) | none | `CreatureAISystem::pickNewTarget` |
| `WildSpawnComponent` | `makeWildPokemon` | none | **nothing** |
| `HealthComponent` | `makePlayer` (100/100) | `InventorySystem::handleItemConsumed` (`Heal`) | nothing else. `Damage` has no caller |
| `FloatingTextComponent`, `TextRenderComponent`, `LifetimeComponent` | `handleItemConsumed` popup (`InventorySystem.cpp:85-91`) | `FloatingTextSystem` (position, alpha), `LifetimeSystem` | `GameplayState::Render` (text), `LifetimeSystem` |

## 4. Class Relationships

### 4.1 Systems, components and the engine

```mermaid
classDiagram
    namespace Engine {
        class Registry {
            +create() EntityID
            +destroy(EntityID)
            +add(EntityID, args) T&
            +get(EntityID) T_ptr
            +view() vector~EntityID~
        }
        class EventQueue~T~ {
            +Push(T)
        }
        class AssetDatabase {
            +find(id) T_ptr
        }
        class PositionComponent
        class VelocityComponent
        class DirectionComponent
        class CollisionComponent
        class AnimationComponent {
            +play(string)
        }
    }
    namespace Game {
        class MovementSystem {
            <<namespace>>
            +update(Registry&, EntityID, Map, dt, isBlocked, input_ptr)
        }
        class CollisionSystem {
            <<namespace>>
            +isAreaBlocked(Registry&, AABB, self) bool
        }
        class CreatureAISystem {
            <<namespace>>
            +update(Registry&, dt)
        }
        class InteractionSystem {
            <<namespace>>
            +Update(Registry&, player, EventQueue&, control)
        }
        class ItemPickupSystem {
            <<namespace>>
            +pickup(Registry&, AssetDatabase, EventQueue&, player, item)
        }
        class InventorySystem {
            <<namespace>>
            +addItem(InventoryComponent&, AssetDatabase, id, qty) int
            +removeItem(InventoryComponent&, id, qty) int
            +handleItemConsumed(Registry&, AssetDatabase, ItemConsumed)
        }
        class MovementAnimationSystem {
            <<namespace>>
            +update(Registry&)
        }
        class FloatingTextSystem {
            <<namespace>>
            +update(Registry&)
        }
        class LifetimeSystem {
            <<namespace>>
            +update(Registry&, dt)
        }
        class Map {
            +isPassable(AABB, MovementMode) bool
        }
        class MovementStateComponent
        class FreeMovementComponent
        class MovementCapabilityComponent
        class PlayerControlComponent
        class WanderAIComponent
        class TileRestrictionComponent
        class InteractableComponent
        class WorldItemComponent
        class InventoryComponent {
            +vector~ItemStack~ items
        }
        class HealthComponent
        class FloatingTextComponent {
            +EntityID owner
        }
        class LifetimeComponent
        class TextRenderComponent
    }

    MovementSystem ..> Registry
    MovementSystem ..> Map : bounds + passability
    MovementSystem ..> PlayerControlComponent : optional input
    MovementSystem ..> FreeMovementComponent
    MovementSystem ..> MovementStateComponent : writes (player)
    MovementSystem ..> MovementCapabilityComponent : reads (never present)
    CollisionSystem ..> CollisionComponent
    CreatureAISystem ..> WanderAIComponent
    CreatureAISystem ..> TileRestrictionComponent
    CreatureAISystem ..> VelocityComponent : writes
    CreatureAISystem ..> MovementStateComponent : writes
    InteractionSystem ..> InteractableComponent
    InteractionSystem ..> EventQueue : InteractionRequested
    ItemPickupSystem ..> WorldItemComponent
    ItemPickupSystem ..> InventorySystem : addItem
    ItemPickupSystem ..> EventQueue : ItemPickedUp
    InventorySystem ..> InventoryComponent
    InventorySystem ..> HealthComponent : Heal
    InventorySystem ..> AssetDatabase : ItemMetadata
    InventorySystem ..> FloatingTextComponent : spawns popup
    MovementAnimationSystem ..> MovementStateComponent
    MovementAnimationSystem ..> AnimationComponent : play
    FloatingTextSystem ..> FloatingTextComponent
    FloatingTextSystem ..> TextRenderComponent : alpha
    FloatingTextSystem ..> LifetimeComponent : reads
    LifetimeSystem ..> LifetimeComponent
    FloatingTextComponent --> PositionComponent : owner's, by EntityID
```

Notes:
- **`MovementSystem` never calls `CollisionSystem` directly.** `GameController` passes `isAreaBlocked` in as the `isBlocked` callback (`GameController.cpp:28-31`, `36`), so the diagram draws no edge between them. *Changed in S15:* it takes `const INavigationQuery&`; `SessionNavigation` (`session/`) calls `isAreaBlocked`, and `mapBoundsCheck` became `Map::inBounds`.
- **Every system edge is a dependency (`..>`).** Systems are namespaces with no members, so they hold nothing between calls. Components are stored by value in `Registry` pools ([engine-ecs](engine-ecs.md)). They are not owned by systems.
- **`FloatingTextComponent::owner` is a handle, not ownership.** It is an `EntityID`. The popup reads the owner's `PositionComponent` each frame, and stops following if the owner disappears (`FloatingTextSystem.h:24-26`).
- **Component base classes are inconsistent.** Most game components derive from the engine's empty `Component` (virtual destructor only, `engine/include/engine/ecs/Component.h:4-6`). `TextRenderComponent` and `LifetimeComponent` don't, and neither does the engine's `AnimationComponent`. `Registry` doesn't require the base, so this only makes a difference in object size (a vtable pointer).

### 4.2 Factories, engine hooks and `InteractionManager`

```mermaid
classDiagram
    namespace Engine {
        class EntityFactory {
            +addFieldBuilder(field, FieldBuilder)
            +populate(Registry&, EntityID, archetypeId, x, y, layer) Result
        }
        class AnimationSystem {
            +AnimationSystem(AssetDatabase, ClipResolver)
            +update(Registry&, dt)
        }
        class ClipResolver {
            <<function>>
        }
        class AnimationClip {
            <<struct>>
            +string texturePath
            +frameCountAt(Direction) int
            +frameDurationAt(int) float
            +frameRectAt(Direction, int) IntRect
        }
        class AssetDatabase
        class StateMachine~State~
        class GameClock
        class EventQueue~T~
    }
    namespace Game {
        class GameEntityFactory {
            <<function>>
            +makeGameEntityFactory(AssetDatabase) EntityFactory
        }
        class PlayerFactory {
            <<function>>
            +makePlayer(Registry&, EntityFactory, x, y) EntityID
        }
        class WildPokemonFactory {
            <<function>>
            +makeWildPokemon(Registry&, species, level, x, y, EntityFactory, tiles) EntityID
        }
        class PmdClipResolver {
            <<namespace>>
            +make(AssetDatabase) ClipResolver
        }
        class PmdAnimationSetMetadata
        class InteractionAssetMetadata
        class InteractionManager {
            -GameContext ctx_
            -EntityID actor_
            -InteractionAssetMetadata_ptr active_
            -size_t stepIndex_
            -double waitStart_
            -bool waitingOnState_
            +HandleRequested(InteractionRequested)
            +HandleDialogueFinished(DialogueFinished)
            +HandleBattleFinished(BattleFinished)
            +Update()
            -RunStep(step)
            -Advance()
        }
        class GameContext
        class StateFactory {
            <<namespace>>
        }
        class GameController
        class GameplayState
        class MapLoader
    }

    GameEntityFactory ..> EntityFactory : creates, adds 2 builders
    GameEntityFactory ..> InteractionAssetMetadata : validates id
    PlayerFactory ..> EntityFactory : populate("player")
    WildPokemonFactory ..> EntityFactory : populate("speciesN")
    PmdClipResolver ..> ClipResolver : returns
    PmdClipResolver ..> PmdAnimationSetMetadata : captures by ref
    PmdClipResolver ..> AnimationClip : builds
    AnimationSystem "1" *-- "1" ClipResolver : customResolver_
    GameController "1" *-- "1" EntityFactory
    GameController ..> GameEntityFactory
    GameController ..> PlayerFactory
    MapLoader ..> WildPokemonFactory
    MapLoader --> EntityFactory : const ref
    GameplayState "1" *-- "1" AnimationSystem
    GameplayState "1" *-- "1" InteractionManager
    GameplayState ..> PmdClipResolver : make
    InteractionManager "1" *-- "1" GameContext : ctx_ (copy)
    InteractionManager --> "0..1" InteractionAssetMetadata : active_
    InteractionManager ..> StateFactory : MakeDialogue
    InteractionManager ..> StateMachine : Push via ctx_
    InteractionManager ..> EventQueue : BattleFinished, ItemPickedUp
    InteractionManager ..> GameClock : TotalTime via ctx_
```

Notes:
- **`ClipResolver` is a `std::function`.** It is a `std::function<optional<AnimationClip>(assetId, animationName)>` (`engine/include/engine/ecs/systems/AnimationSystem.h:32-33`). `AnimationSystem` tries it before its own packed-strip lookup.
- **Factories are free functions, not classes.** `GameEntityFactory`, `PlayerFactory` and `WildPokemonFactory` are drawn as `<<function>>` boxes named after their headers.
- **`InteractionManager` lives in `game/ecs/` but is not ECS.** It holds no components and isn't driven by a registry view. It is session orchestration: it pushes states and reads the clock. Its location is what creates the `game-ecs → game-states-ui` include cycle.

## 5. Ownership Model

```mermaid
flowchart TD
    CTRL[GameController]
    WORLD[World]
    REG[Registry]
    POOLS["ComponentPool#lt;T#gt; × N<br/>(game + engine components)"]
    EF[EntityFactory]
    FB["field builders<br/>(std::function)"]
    GPS[GameplayState]
    ANIM[AnimationSystem]
    RES["ClipResolver closure"]
    CLIPCL["AnimationClip closures<br/>(per resolve, temporary)"]
    IM[InteractionManager]
    ADB[AssetDatabase]
    INTMETA[InteractionAssetMetadata]
    PMDMETA["PmdAnimationSetMetadata / PmdClipMetadata"]
    EVQ["EventQueue#lt;GameEvent#gt;"]

    CTRL -->|value: owns| WORLD
    WORLD -->|value: owns| REG
    REG -->|"unique_ptr per type: owns"| POOLS
    CTRL -->|value: owns| EF
    EF -->|"value (vector): owns"| FB
    GPS -->|value: owns| ANIM
    ANIM -->|"value: owns (customResolver_)"| RES
    ANIM -->|"value: owns while resolving"| CLIPCL
    GPS -->|value: owns| IM
    ADB -->|"repositories: own"| INTMETA
    ADB -->|"repositories: own"| PMDMETA

    FB -.->|"ref capture: non-owning (&assets)"| ADB
    RES -.->|"ref capture: non-owning (&assets)"| ADB
    CLIPCL -.->|"ref capture: non-owning (&pmd)"| PMDMETA
    IM -.->|"ptr: non-owning (active_)"| INTMETA
    IM -.->|"ref via GameContext"| EVQ
```

### Ownership decisions

- **The `Registry` owns every component, and entities are just ids.** Systems receive `Registry&` per call and keep nothing. Cross-entity links are `EntityID` values, validated by generation (`FloatingTextComponent::owner`, `InteractionRequested::target`, `InteractionManager::actor_`). That makes stale links detectable, but each system has to check for them. `FloatingTextSystem` does (`FloatingTextSystem.h:24-26`).
- **Pointers from `Registry::get` are only good until the entity is erased.** Pools are `std::unordered_map<EntityID, T>` (`engine/include/engine/ecs/ComponentPool.h:36`). Element pointers survive a rehash, but not erasure of that element. No system holds one across a `destroy` of the same entity. `checkItemPickups` keeps `playerPos` while destroying *other* entities, which is safe.
- **Closures capture references into the asset database:**
  - The two field builders capture `&assets` (`GameEntityFactory.cpp:11`).
  - The PMD resolver captures `&assets` (`PmdClipResolver.h:16`).
  - Each `AnimationClip` it builds captures `&pmd`, a reference to a `PmdClipMetadata` inside a repository (`PmdClipResolver.h:31-36`).

  All of these depend on the database being immutable after `finalize()` and outliving `GameplayState` ([project-overview §7](../project-overview.md#7-ownership-across-the-whole-program), rules 2–3). The header comments state this requirement (`GameEntityFactory.h:11`, `PmdClipResolver.h:9-11`).
- **`InteractionManager` owns only script progress:** an index, a timer and a wait flag. The script itself (`active_`) belongs to the asset database, and the states it pushes are owned by the `StateMachine` once queued.

## 6. Lifecycle

### 6.1 Entity kinds

```mermaid
flowchart TD
    subgraph Load["World::loadMap (registry cleared first)"]
        T["tiles → Map (not entities)"]
        MO["map_objects: populate(type)<br/>destroyed on failure"]
        WP["wild_pokemon: makeWildPokemon<br/>+ optional giftInteraction override"]
        IT["item_pickups: populate(archetype) + WorldItemComponent<br/>destroyed on failure"]
    end
    P["GameController ctor: makePlayer (after loadMap)"]
    CAM["GameplayState::OnEnter: camera entity"]
    POP["ItemConsumed with healAmount: popup entity<br/>Position + TextRender + Lifetime + FloatingText"]
    D1["ItemPickupSystem::pickup → registry.destroy(item)"]
    D2["LifetimeSystem → registry.destroy(popup)"]
    D3["next loadMap → registry.clear() (all)"]
    D4["~World with GameController (session end / shutdown)"]

    IT --> D1
    POP --> D2
    MO --> D3
    WP --> D3
    P --> D3
    CAM --> D3
    D3 --> D4
```

- **Only two kinds of entity are destroyed one at a time:** picked-up items and expired popups. Everything else lives until the registry is cleared or destroyed. No current code path does either during a session, because `changeMap` has no caller (see [game-core §6.2](game-core.md#62-gameplay-session-gamecontroller-and-gameplayeventhandler)).
- **Partial entities are tolerated in two different ways:**
  - `makeWildPokemon` keeps an entity whose archetype failed and gives it just a `Position`, so the AI and movement systems still work on it (`WildPokemonFactory.h:28-36`).
  - `makePlayer` ignores the `Result` entirely (`PlayerFactory.h:28`).

  `MapLoader` destroys failed map objects and items instead (see [game-world](game-world.md)).
- **What the shipped map spawns.** The only map loaded at `8c8e9d2` is map 1 (`simple_summer.json`). It has `map_objects` and one `wild_pokemon` entry, but no `item_pickups`, so `WorldItemComponent` / `ItemPickupSystem` are wired up but never exercised by current content.

### 6.2 Interaction script (`InteractionManager`)

```mermaid
flowchart TD
    I0["idle (active_ == nullptr)"]
    I1["HandleRequested(e): find InteractionAssetMetadata<br/>missing or empty → stay idle"]
    I2["RunStep(steps[i])"]
    DLG["Dialogue: Push DialogueState,<br/>waitingOnState_ = true"]
    BAT["Battle (stub): Push BattleFinished,<br/>waitingOnState_ = true"]
    ANI["Animation: TODO → Advance()"]
    WAIT["Wait: waitStart_ = clock.TotalTime()"]
    GRANT["GrantItem: Push ItemPickedUp(actor_) → Advance()"]
    W1["DialogueFinished / BattleFinished<br/>drained next gameplay frame → Advance()"]
    W2["Update(): TotalTime − waitStart_ ≥ waitSeconds → Advance()"]
    ADV{"++i #lt; steps.size()?"}

    I0 --> I1 --> I2
    I2 --> DLG --> W1 --> ADV
    I2 --> BAT --> W1
    I2 --> ANI --> ADV
    I2 --> WAIT --> W2 --> ADV
    I2 --> GRANT --> ADV
    ADV -->|yes| I2
    ADV -->|no| I0
```

- **One script at a time.** `HandleRequested` returns early if a script is active (`InteractionManager.h:21-22`). Since interaction requests aren't queued, pressing E during a running script is simply dropped.
- **Non-waiting steps chain recursively.** `RunStep` calls `Advance`, which calls `RunStep` again, all in the same call. Waiting steps hand control back to the event queue or to `Update`.
- **Scripts can repeat.** No per-target or per-script "already done" state exists. The shipped gift script `route1_wild_gift` (dialogue → `grant_item potion` → dialogue, `assets/characters/species_metadatav2.json:122-137`) grants another potion every time the player interacts with the creature.
- **The `Wait` step uses wall-clock game time.** `GameClock::TotalTime()` keeps running while an overlay is open, so a wait can expire behind a Pause menu (see [game-states-ui §7](game-states-ui.md#design-decisions-and-tradeoffs)).

### 6.3 Wild creature AI (`CreatureAISystem`)

```mermaid
flowchart LR
    IDLE["Idle<br/>vel = 0, state Idle, timer −= dt"]
    MOVE["Moving<br/>vel toward target × wanderSpeed,<br/>state Walking"]
    JUMP["Jumping<br/>vel = 0, state Jumping, 0.6 s"]
    IDLE -->|"timer ≤ 0, 1 in 5"| JUMP
    IDLE -->|"timer ≤ 0, else: pickNewTarget"| MOVE
    MOVE -->|"dist #lt; 2 px: timer 2–4 s"| IDLE
    MOVE -->|"elapsed #gt; 2 s: timer 0.5 s"| IDLE
    JUMP -->|"timer ≤ 0: timer 2 s"| IDLE
```

Constants are at `CreatureAISystem.h:16-23` and transitions at `82-148`. The system only sets velocity. The position changes later in the frame, when `GameController` runs `MovementSystem` for each `WanderAIComponent` entity without input (`GameController.cpp:49-53`).

## 7. Other Architectural Considerations

### Design patterns

- **Stateless free-function systems.** Most are header-only `inline` functions. Ordering lives entirely in `GameController::update` ([game-core §7](game-core.md#per-frame-execution-order)).
- **Strategy through closures:**
  - `MovementSystem` takes `isBlocked` as a `std::function`, so collision policy is injected per entity (`GameController.cpp:36`, `52`).
  - `PmdClipResolver` plugs a sheet format into the engine.
  - Field builders extend archetype parsing.
- **Policy vs mechanism.** `MovementAnimationSystem` is the *only* place that maps movement state to a clip name (`MovementAnimationSystem.h:8-12`). The engine's `AnimationSystem` stays format- and game-agnostic.
- **Events as the bridge between systems.** Systems that discover something (an interaction, a pickup) push a `GameEvent` instead of calling the consumer. `InteractionManager` and `InventorySystem` react when the queue drains.

### Design decisions and tradeoffs

| Decision | Benefit | Cost / tradeoff |
|---|---|---|
| Player and AI share `MovementSystem`, with "has input" meaning "is the player" | One collision and passability path for every mover | Behaviour diverges on a nullable pointer. Blocked axes zero velocity and update `MovementState` only for the player (`MovementSystem.cpp:63-64`, `81-85`). A blocked creature keeps `Walking` and keeps playing the walk animation in place until the 2 s timeout |
| Per-axis movement with a `dt` cap of 1/20 s (*Changed in S11:* fixed 1/60 s steps instead) | Sliding along walls, and no tunnelling on hitches | Positions advance less than other systems' timers on slow frames ([game-core §7](game-core.md#per-frame-execution-order)) |
| `CollisionSystem` is a linear scan per query | Simple, with no spatial structure to maintain | O(movers × colliders) per frame. It is called twice per mover per frame (X and Y) |
| `InteractionManager` scripts are data (`InteractionAssetMetadata`) | New interactions need no code | Step types `Animation` and `Battle` are stubs, and there is no persistence or "once only" flag |
| `PmdClipResolver` resolves by the **sprite asset id**, not the `pmdAnimation` field value | No extra component state | The `pmdAnimation` value is ignored (`GameEntityFactory.cpp:19-21`). An archetype whose sprite id differs from its PMD set id silently gets no PMD clips |
| Inventory changes go through events (`ItemConsumed`) but also happen directly (`ItemPickupSystem`) | n/a | Mixed contract. It causes the double add documented in [game-core §7](game-core.md#potential-risks) |
| `tbd/` folder for components without a settled home | Marks provisional code | `HealthComponent` and `LifetimeComponent` are live and used every frame despite the folder name |

### Threading

Single-threaded. `CreatureAISystem` and `MapLoader` use `std::rand()`, which is global state. `srand` is never called, so wander paths and spawn levels are the same on every run. *Changed in S05:* both use the injected `Random` (seeded `std::mt19937`, owned by `PokemonGame`). The default seed is fixed (D15), so runs are still repeatable.

### Observed behaviour

- **The jump animation never plays.** `CreatureAISystem` sets `MovementState::Jumping` (`CreatureAISystem.h:139`). `MovementAnimationSystem::clipNameFor` has no `Jumping` case and falls through to `"idle"` (`MovementAnimationSystem.h:16-25`). `toString(MovementState)` does map it to `"jump"` (`MovementStateComponent.h:21`), but nothing calls `toString`.
- **Facing has 8 directions, but PMD rows are partly unused.** `DirectionSystem` produces 8-way facing, and `PmdDirectionOrder::rowFor` maps all 8 directions to rows 0–7 (`include/game/assets/metadata/PmdDirectionOrder.h:8-20`). Its header comment says "using only the 4 cardinal rows… until the engine supports diagonal movement", which is stale.
- **The interaction target is order-dependent.** "First overlap wins" (`InteractionSystem.h:61`) iterates `Registry::view`, which walks an `unordered_map` (`engine/include/engine/ecs/Registry.h:88-95`). With two interactables in reach, which one fires is unspecified. *Changed in S29:* the nearest wins, deterministically (D39).
- *Changed in S22:* the popup is spawned by the heal effect handler (`domain/items/ItemEffectHandlers.cpp`), showing the effect's `amount`; the rest of this item still holds.
- **The heal popup always shows the item's full `healAmount`,** even when `Heal` is clamped at `maxHP`. Nothing damages the player (`HealthComponent::Damage` has no caller), so in current play every heal is a no-op on a full 100/100 bar that still shows "+N HP".
- **Unused code:**
  - `MovementCapabilityComponent` is never added, so the Surf/Fly bits of `MovementMode` only matter for tile data.
  - `WildSpawnComponent` is never read. Its comment refers to `WildPokemonFactory::create()` and `PokemonSpeciesRepository`, neither of which exists (`WildSpawnComponent.h:4-9`).
  - `WanderAIComponent::wanderSpeed` is documented as "lets EntityFactory vary by species", but no builder sets it (`WanderAIComponent.h:21`).
  - `InventorySystem::hasItem` and `countItem` have no external callers.
  - `PlayerControlComponent::jumpRequested` is never read.
  - A 50-line commented-out older `InteractionSystem` remains at `InteractionSystem.h:67-119`.
  - `WildPokemonFactory.h:9-15` includes two headers twice.
- **Contract mismatches in `InventorySystem`:**
  - `addItem` is documented to return the amount that didn't fit (`InventorySystem.h:10-13`). It always returns 0 and has no capacity limit; it appends stacks without bound (`InventorySystem.cpp:26-33`).
  - The header says `handleItemConsumed` is "Wired into Game's EventQueue::Drain" (`InventorySystem.h:21`). That refers to the deleted `Game` class. *Changed in S04:* `handleItemConsumed` and that comment are gone.
  - The header comment says item behaviour goes "via ItemMetadata::interactionId" through `InteractionManager` (`InventorySystem.h:6-8`). `interactionId` is parsed (`src/game/assets/metadata/ItemMetadata.cpp:24`) but never read.
- **Data on the shipped map is ignored.** `simple_summer.json:61` gives a `map_objects` entry a `giftInteraction`, but `MapLoader` reads that key only for `wild_pokemon` (`MapLoader.cpp:219-220`). The banner's interaction is dropped without a warning. Details are in [game-world](game-world.md). *Changed in S16:* `MapSpawner` applies `interaction`/`giftInteraction` to objects, creatures and items alike.

### Potential risks

- *Changed in S04:* both bugs below are fixed by `InventoryService` (`use` removes first and fails if none; `grant` adds once).
- **Bug: heals without consuming items.** `handleItemConsumed` ignores `removeItem`'s result and applies the heal anyway (`InventorySystem.cpp:61-76`). Combined with deferred event handling, this allows unbounded heals ([game-states-ui §7](game-states-ui.md#potential-risks)).
- **Bug: double inventory credit** on ground-item pickup (`ItemPickupSystem.cpp:13` plus `GameplayEventHandler.cpp:35`). It is latent with current content, because no map has `item_pickups`.
- **Pickups can depend on data.** Pickup needs the player's box to *overlap* the item's (`AABB::intersects` is strict, `engine/include/engine/math/AABB.h:8-11`). Collision boxes default to `solid: true` when the JSON omits the key (`engine/src/assets/metadata/CollisionAssetMetadata.cpp:11`). A solid item would stop the player before any overlap, so the item would be unreachable. Item archetypes must declare `"solid": false`.
- **`PmdClipResolver` doesn't bounds-check.** `frameDurationAt(frame)` indexes `frameDurations[frame]` (`PmdClipResolver.h:33-34`), and `frameCountAt` returns `pmd.frameCount` for every direction. If `frameCount` exceeds `frameDurations.size()` in metadata, the lookup reads out of bounds. Whether the parser enforces this is covered in [game-assets](game-assets.md). *Changed in S03:* the index is bounds-checked; a missing duration reads as 0 (see [engine-ecs](engine-ecs.md)).
- **Unvalidated interaction ids:**
  - `MapLoader`'s `giftInteraction` override isn't checked against the asset database, unlike the `"interaction"` field builder (`GameEntityFactory.cpp:13-14`). *Changed in S16:* `MapSpawner` checks it (unknown id → ERROR, archetype's kept).
  - A typo only shows up as a trace-level "NULLPTR" log when the player presses E (`InteractionManager.h:24`).
- **`toTile` truncates instead of flooring.** It casts to `int`, then divides by the `float` `TILE_SIZE` and converts back (`CreatureAISystem.h:25-28`). That rounds toward zero, which is only correct for non-negative coordinates. Positions are kept inside the map by `MovementSystem`, so this is latent.

## 8. Source References

| Topic | Location |
|---|---|
| Movement | `include/game/ecs/movement/MovementSystem.h:16-24`, `src/game/ecs/movement/MovementSystem.cpp:8-93` |
| Movement modes and capability | `include/game/ecs/movement/MovementMode.h:6-19`, `include/game/ecs/movement/MovementCapabilityComponent.h:7-12` |
| Collision query | `src/game/ecs/collision/CollisionSystem.cpp:7-24` |
| Interaction detection | `include/game/ecs/interaction/InteractionSystem.h:18-64` |
| Interaction scripts | `include/game/ecs/interaction/InteractionManager.h:13-105` |
| Pickup | `src/game/ecs/interaction/ItemPickupSystem.cpp:7-16` |
| Inventory | `include/game/ecs/inventory/InventorySystem.h:9-26`, `src/game/ecs/inventory/InventorySystem.cpp:13-92` |
| Wander AI | `include/game/ecs/npc/CreatureAISystem.h:14-157`, `include/game/ecs/npc/WanderAIComponent.h:6-24` |
| Clip selection | `include/game/ecs/animation/MovementAnimationSystem.h:14-37` |
| PMD adapter | `include/game/ecs/animation/PmdClipResolver.h:12-40` |
| Popups and lifetime | `include/game/ecs/animation/FloatingTextSystem.h:13-38`, `include/game/ecs/tbd/LifetimeSystem.h:10-25`, `src/game/ecs/inventory/InventorySystem.cpp:78-91` |
| Factories | `src/game/ecs/factories/GameEntityFactory.cpp:7-29`, `include/game/ecs/factories/PlayerFactory.h:18-39`, `include/game/ecs/factories/WildPokemonFactory.h:17-53` |
| Spawn call sites | `src/game/world/MapLoader.cpp:190-245` |
| Engine hooks used | `engine/include/engine/ecs/systems/AnimationSystem.h:32-33`, `engine/src/ecs/EntityFactory.cpp:62-74` |

## 9. Unknowns and Limitations

- **Intended inventory contract.** It is unclear whether `ItemPickedUp` is a notification or a command, and whether `addItem` should enforce capacity. See [game-core §9](game-core.md#9-unknowns-and-limitations).
- **Whether interactions should be once-only.** Nothing in the code or data marks scripts as repeatable or not. The repeatable potion gift may be a placeholder.
- **Future of `tbd/`, `WildSpawnComponent`, `MovementCapabilityComponent`.** These components exist ahead of the features that would use them (battles, surfing and flying). Their intended producers aren't in the code.
- **Content coverage.** Only `simple_summer.json` (map 1) is reachable. The other two maps (`viridian_forest_small.json`, `steam_caves.json`) were not checked for the spawn features above.
- **Performance** of the linear collision scan and per-frame `view` vector allocation was not measured.
