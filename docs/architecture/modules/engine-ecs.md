# Engine ECS

## 1. Overview

The engine's entity-component-system layer. It provides:

- **Entity handles** (`EntityID`) with generation counters, so stale handles can't alias new entities.
- **Type-erased component storage** (`Registry` → `ComponentPool<T>`) for components of any type, with no registration step.
- **Archetype-driven construction** (`EntityFactory`). It turns an `ArchetypeDefinition` from the asset database into components and lets the game attach handlers for extra archetype fields.
- **Engine-level components and systems:** position, velocity, direction, sprite, animation, collision shape, camera. These are generic enough that any 2D game on this engine needs them.

| Directory | Contents |
|---|---|
| `engine/include/engine/ecs/` | `EntityID`, `Component`, `ComponentPool`, `Registry`, `EntityFactory` |
| `engine/include/engine/ecs/components/` | 8 engine component structs |
| `engine/include/engine/ecs/systems/` | `AnimationSystem`, `CameraSystem`, `DirectionSystem`, `VelocityIntegrationSystem` |
| `engine/include/engine/math/` | `AABB` |
| `engine/src/ecs/` | `EntityFactory.cpp`, `systems/AnimationSystem.cpp`, `systems/CameraSystem.cpp` |

The engine owns the ECS **machinery**. The game owns the **instances**: the only `Registry` lives in the game's `World`, and the only `EntityFactory` in `GameController` (see [Ownership](#5-ownership-model)). *Changed in S10:* both now live in `GameSession`, which also owns the `AnimationSystem`.

## 2. Build Structure

- **CMake project:** `PokemonProject` (root). This module is part of the `engine` static library (`engine/CMakeLists.txt:15-17`).
- **Translation units:** `EntityFactory.cpp`, `AnimationSystem.cpp`, `CameraSystem.cpp`. Everything else is header-only, including `Registry` and `ComponentPool`.
- **Depends on (engine):**
  - engine-assets: `EntityFactory` and `AnimationSystem` read `AssetDatabase`, and `ArchetypeDefinition` is an asset type.
  - engine-render: `RenderLayer` enum only (`SpriteAssetComponent.h:3`, `EntityFactory.h:9`).
  - engine-support: `Logger`, `Result`, `AssetError`.
- **External:** SFML, for `sf::IntRect` in `SpriteFrameComponent` and `sf::FloatRect` in `CameraSystem`.
- **Used by (game):**
  - `World` (owns the `Registry`)
  - `GameController` (owns the `EntityFactory`)
  - `GameplayState` (owns `AnimationSystem`, calls the stateless systems)
  - every game component and system
  - `makeGameEntityFactory`, `PmdClipResolver`

## 3. Important Classes

| Type | Kind | Role |
|---|---|---|
| `EntityID` | value struct `{index, generation}` | Entity handle. Equality compares both fields. `EntityIDHash` packs them into 64 bits. `NullEntity = {0xFFFFFFFF, 0}`. *Changed in S03:* a default `EntityID{}` is `NullEntity`. `engine/include/engine/ecs/EntityID.h:5-21` |
| `Registry` | header-only class | Allocates IDs (free list plus generations), owns one pool per component type keyed by `std::type_index`, and provides `add`/`get`/`has`/`remove`/`view`/`destroy`/`clear`. `engine/include/engine/ecs/Registry.h:11-110`. *Changed in S27:* `view` is replaced by `each` (no allocation) and `collect` (snapshot); `get`/`has`/`each`/`collect` have const overloads; `add` asserts `alive(id)` (D37) |
| `IComponentPoolBase` | abstract class | Type-erased `remove(EntityID)`, so `Registry::destroy` can sweep every pool. `engine/include/engine/ecs/ComponentPool.h:8-12` |
| `ComponentPool<T>` | class template | `std::unordered_map<EntityID, T>` storage for a single component type. `engine/include/engine/ecs/ComponentPool.h:14-37`. *Changed in S28:* a sparse set (dense `T` + dense `EntityID` arrays, 4096-entry sparse pages, swap-and-pop, generation check); pointers are invalidated by add/remove in the same pool; add/remove during `each` asserts in Debug (D38) |
| `Component` | empty base with virtual destructor | Optional base that some components derive from. Never used polymorphically (see §7). `engine/include/engine/ecs/Component.h:4-6`. *Changed in S27:* deleted; components are plain structs and `ComponentPool` rejects polymorphic types |
| `EntityFactory` | class | Builds components from an `ArchetypeDefinition`. Handles the engine fields (`render`, `collision`, `animation`) plus game-registered `FieldBuilder`s. `engine/include/engine/ecs/EntityFactory.h:20-54` |
| `AnimationSystem` | class (stateful) | Advances `AnimationComponent` and writes `SpriteFrameComponent`. Clips come from a game-supplied `ClipResolver` first, then from the engine's packed-strip metadata. `engine/include/engine/ecs/systems/AnimationSystem.h:45-63` |
| `CameraSystem` | free function | Centres a `CameraComponent` on a target position, clamped to world bounds. `engine/include/engine/ecs/systems/CameraSystem.h:8-15` |
| `DirectionSystem` | free function (inline) | Sets `DirectionComponent::facing` to one of 8 octants from the velocity. `engine/include/engine/ecs/systems/DirectionSystem.h:11-43` |
| `VelocityIntegrationSystem` | function template | `pos += vel * dt` for Position+Velocity entities, skipping entities that have any `Exclude...` component. `engine/include/engine/ecs/systems/VelocityIntegrationSystem.h:15-32` |

### Engine components

| Component | Data | Written by | Read by |
|---|---|---|---|
| `PositionComponent` | `x, y` (world px, anchor = bottom centre) | `EntityFactory`, game movement, `VelocityIntegrationSystem` | almost everything |
| `VelocityComponent` | `vx, vy` (px/s) | game movement and AI | `DirectionSystem`, `VelocityIntegrationSystem` |
| `DirectionComponent` | `Direction facing` (8-way + `NONE`) | `DirectionSystem`, game factories | `AnimationSystem` |
| `SpriteAssetComponent` | `assetId, renderScale, layer, z` | `EntityFactory` (once) | `AnimationSystem` (asset id), game render submission |
| `SpriteFrameComponent` | `name, texturePath, textureRect, sourceTileSize` | `EntityFactory` (initial), `AnimationSystem` (every frame) | game render submission |
| `AnimationComponent` | `currentAnimation, currentFrame, elapsed, playing, finished` | game (`play()`), `AnimationSystem` | `AnimationSystem` |
| `CollisionComponent` | `offsetX/Y, width, height, solid`; `resolve(x, y) → AABB` | `EntityFactory` (scaled by `renderScale`) | game collision and pickups, debug rendering |
| `CameraComponent` | `centerX/Y, viewWidth/Height, followTarget, active` | `CameraSystem`, `GameplayState` | `GameplayState` (builds a `CameraView`) |

## 4. Class Relationships

### 4.1 Storage core

```mermaid
classDiagram
    class EntityID {
        <<struct>>
        +uint32 index
        +uint32 generation
        +operator==(EntityID) bool
    }
    class Registry {
        -vector~uint32~ generations_
        -vector~uint32~ freeList_
        -unordered_map~type_index, PoolPtr~ pools_
        +create() EntityID
        +destroy(EntityID)
        +clear()
        +alive(EntityID) bool
        +add~T~(EntityID, args) T&
        +get~T~(EntityID) T_ptr
        +has~T~(EntityID) bool
        +remove~T~(EntityID)
        +view~First, Rest~() vector~EntityID~
        -pool~T~() ComponentPool~T~&
    }
    class IComponentPoolBase {
        <<abstract>>
        +remove(EntityID)*
    }
    class ComponentPool~T~ {
        -unordered_map~EntityID, T~ data_
        +add(EntityID, args) T&
        +get(EntityID) T_ptr
        +has(EntityID) bool
        +remove(EntityID)
        +begin()
        +end()
    }
    class Component {
        <<base>>
        +virtual destructor
    }
    class PositionComponent
    class VelocityComponent
    class DirectionComponent
    class CollisionComponent
    class SpriteAssetComponent
    class SpriteFrameComponent
    class AnimationComponent
    class CameraComponent

    Registry "1" *-- "0..*" IComponentPoolBase : pools_ via unique_ptr, one per type, lazy
    IComponentPoolBase <|-- ComponentPool
    ComponentPool "1" *-- "0..*" PositionComponent : data_ (T by value)
    Registry ..> EntityID : issues
    ComponentPool ..> EntityID : key
    Component <|-- PositionComponent
    Component <|-- VelocityComponent
    Component <|-- DirectionComponent
    Component <|-- CollisionComponent
    CameraComponent --> EntityID : followTarget
```

The `ComponentPool → PositionComponent` edge stands for every component type `T`. Each instantiated pool owns its `T` values directly. `SpriteAssetComponent`, `SpriteFrameComponent`, `AnimationComponent` and `CameraComponent` don't derive from `Component`. Either style works, because pools store `T` by value.

### 4.2 Factory and systems, with the game hooked in

```mermaid
classDiagram
    namespace EngineECS {
        class EntityFactory {
            -const AssetDatabase& db_
            -vector~FieldEntry~ fieldBuilders_
            +addFieldBuilder(string, FieldBuilder)
            +populate(Registry&, EntityID, archetypeId, x, y, RenderLayer) Result
        }
        class FieldEntry {
            <<struct>>
            +string field
            +FieldBuilder build
        }
        class AnimationSystem {
            -const AssetDatabase& assets_
            -ClipResolver customResolver_
            -unordered_set~string~ warnedMissingClips_
            +update(Registry&, float)
        }
        class AnimationClip {
            <<struct>>
            +string texturePath
            +int frameWidth
            +bool loop
            +function frameCountAt
            +function frameDurationAt
            +function frameRectAt
        }
        class DirectionSystem {
            <<namespace>>
            +update(Registry&)
        }
        class VelocityIntegrationSystem {
            <<namespace>>
            +update~Exclude~(Registry&, float)
        }
        class CameraSystem {
            <<namespace>>
            +update(const PositionComponent&, FloatRect, CameraComponent&)
        }
        class Registry
    }
    namespace EngineAssets {
        class AssetDatabase
        class ArchetypeDefinition {
            +optional~string~ renderId
            +optional~string~ collisionId
            +optional~string~ animationId
            +map fields
        }
        class AnimationAssetMetadata
    }
    namespace Game {
        class makeGameEntityFactory {
            <<function>>
        }
        class PmdClipResolver {
            <<namespace>>
            +make(AssetDatabase&) ClipResolver
        }
        class GameController
        class World
        class GameplayState
    }

    EntityFactory "1" *-- "0..*" FieldEntry : fieldBuilders_
    EntityFactory --> AssetDatabase : db_
    EntityFactory ..> ArchetypeDefinition : reads
    EntityFactory ..> Registry : populates
    AnimationSystem --> AssetDatabase : assets_
    AnimationSystem ..> AnimationClip : resolves per entity per frame
    AnimationSystem ..> AnimationAssetMetadata : packed-strip fallback
    AnimationSystem ..> Registry : update
    DirectionSystem ..> Registry
    VelocityIntegrationSystem ..> Registry
    makeGameEntityFactory ..> EntityFactory : creates + adds "interaction", "pmdAnimation"
    PmdClipResolver ..> AnimationClip : produces
    GameController "1" *-- "1" EntityFactory : entityFactory_
    World "1" *-- "1" Registry : registry_
    GameplayState "1" *-- "1" AnimationSystem : animationSystem_
    GameplayState ..> CameraSystem : calls
    GameplayState ..> VelocityIntegrationSystem : calls with Exclude=MovementStateComponent
    GameController ..> DirectionSystem : calls
```

Evidence:
- Factory hooks: `src/game/ecs/factories/GameEntityFactory.cpp:7-29`.
- Ownership: `include/game/gameplay/GameController.h:33`, `include/game/world/World.h:22`, `include/game/state/GameplayState.h:30`.
- System call sites: `src/game/state/GameplayState.cpp:97, 129, 131, 136` and `src/game/gameplay/GameController.cpp:47`.

## 5. Ownership Model

```mermaid
flowchart TD
    WORLD["World (game)"]
    REG[Registry]
    GENS["generations_ / freeList_<br/>vector#lt;uint32#gt;"]
    POOLS["IComponentPoolBase × (component types)"]
    DATA["T values<br/>unordered_map#lt;EntityID, T#gt;"]
    CTRL["GameController (game)"]
    EF[EntityFactory]
    FB["FieldBuilder lambdas"]
    ADB["AssetDatabase (engine-assets)"]
    GS["GameplayState (game)"]
    AS[AnimationSystem]
    RES["ClipResolver (PmdClipResolver lambda)"]
    CLIP["AnimationClip (temporary)"]
    CAM["CameraComponent"]
    EID["EntityID (any holder)"]

    WORLD -->|value: owns| REG
    REG -->|value: owns| GENS
    REG -->|"unique_ptr: owns (lazy)"| POOLS
    POOLS -->|value: owns| DATA
    CTRL -->|value: owns| EF
    EF -->|"value: owns (vector)"| FB
    EF -.->|const ref: non-owning| ADB
    FB -.->|"captured ref: non-owning"| ADB
    GS -->|value: owns| AS
    AS -->|"value: owns (std::function)"| RES
    AS -.->|const ref: non-owning| ADB
    RES -.->|"captured ref: non-owning"| ADB
    AS -->|"value, per entity per frame"| CLIP
    CLIP -.->|"captured const ptr: non-owning"| ADB
    CAM -.->|"EntityID: weak handle"| EID
```

### Ownership decisions

- **A `Registry` owns everything about its entities.** It holds generations, the free list and every pool. Pools are `unique_ptr<IComponentPoolBase>` so heterogeneous types can share one map. Components are stored **by value** inside the pool's `unordered_map`. Nothing outside the registry owns a component.
- **`EntityID` is a weak handle.** It owns nothing. `alive(id)` checks the stored generation against the slot's current generation (`Registry.h:52-54`). `get`/`has` don't check `alive`, but pool keys include the generation, so a stale handle simply misses (returns `nullptr` / `false`) and never reaches the new occupant of the slot.
- **Component pointers are stable until the component is removed.** `get<T>()` returns `T*` into `std::unordered_map` storage. That container never moves its elements on insert or rehash, so the pointer stays valid until that component is removed or overwritten, the entity is destroyed, or the registry is `clear()`ed. Caching a `T*` across those events dangles. *Changed in S28:* sparse-set pools move elements: any `add`/`remove` in the same pool also invalidates the pointer (D38).
- **`EntityFactory` and `AnimationSystem` only borrow the asset database.** Both hold `const AssetDatabase&`. The game's field builders and `PmdClipResolver` lambdas capture the same database by reference. `AnimationClip` lambdas capture `const AnimationAssetMetadata*` (`AnimationSystem.cpp:62-70`). All of this is safe only because the database is finalized and read-only for the rest of the program ([engine-assets](engine-assets.md)), and because it outlives every state ([engine-core](engine-core.md#5-ownership-model)).
- **`CameraComponent::followTarget` is a handle, not a reference.** `GameplayState` re-resolves it each frame with `registry.get<PositionComponent>`.

## 6. Lifecycle

### 6.1 Entity

```mermaid
flowchart TD
    A["registry.create()<br/>reuse freeList_ slot (LIFO) or append generation 0"]
    B["EntityFactory::populate(registry, id, archetype, x, y, layer)"]
    B1{"archetype found?"}
    B2["Err(UnknownId): caller must destroy(id)"]
    C["engine fields: Position (always),<br/>SpriteAsset + SpriteFrame (render), Collision (collision),<br/>Animation (animation present)"]
    D["game FieldBuilders in registration order<br/>(unresolved id → warning, component skipped)"]
    E["caller adds extra components<br/>(e.g. makePlayer: Velocity, Direction, Movement, Inventory...)"]
    F["live: systems read and write components each frame"]
    G1["registry.destroy(id)<br/>generation++, slot to freeList_, removed from every pool"]
    G2["registry.clear() (World::loadMap)<br/>every generation++, all slots free, all pools dropped"]
    H["old EntityID now reads as dead (alive() == false, get() == nullptr)"]

    A --> B --> B1
    B1 -->|no| B2
    B1 -->|yes| C --> D --> E --> F
    F --> G1 --> H
    F --> G2 --> H
```

- **Creation is two-phase.** `create()` hands out an empty ID, and `populate()` (or direct `add<T>` calls) fills it. The factory never creates or destroys IDs itself. Its contract: on `Err` the caller still owns `id` and must destroy it (`EntityFactory.h:33-41`). `MapLoader` follows this (`src/game/world/MapLoader.cpp:185, 240`). `makePlayer` ignores the returned `Result` (`include/game/ecs/factories/PlayerFactory.h:28`). *Changed in S03:* `makePlayer` checks it and, on failure, adds a `PositionComponent` like `makeWildPokemon`.
- **Failure modes differ:**
  - A missing **archetype** fails the whole call.
  - A missing **render, collision or field id** only logs a warning and skips that component (`EntityFactory.cpp:37-73`).
  - Archetype fields with no matching builder are ignored, logged at trace level (`EntityFactory.cpp:76-82`).
- **Destroyed** entities happen in three places:
  - `ItemPickupSystem.cpp:15` (picked-up items)
  - `LifetimeSystem.h:21` (expiring entities)
  - `MapLoader` (failed populate)
- **Wholesale reset** happens on every map load: `World::loadMap` calls `registry_.clear()` (`src/game/world/World.cpp:10`).

### 6.2 Registry and pools

```mermaid
flowchart LR
    R0["Registry constructed (value member of World)<br/>no pools"]
    R1["first add#lt;T#gt;() or view#lt;T, ...#gt;() with T first<br/>→ pool#lt;T#gt; created lazily"]
    R2["pools grow as components are added"]
    R3["clear(): pools_ cleared<br/>(all pools + components destroyed)"]
    R4["~World → ~Registry<br/>remaining pools + components destroyed"]
    R0 --> R1 --> R2 --> R3 --> R1
    R2 --> R4
```

`get`/`has`/`remove` never create a pool. `add` and `view` (for the first type only) do (`Registry.h:56-60, 87-95, 98-105`). *Changed in S27:* only `add` creates a pool; `each`/`collect` over a missing pool visit nothing.

### 6.3 EntityFactory

1. **Construction:** `makeGameEntityFactory(assets)` constructs the factory, adds the `interaction` and `pmdAnimation` builders, and returns it by value (moved) into `GameController::entityFactory_` (`src/game/gameplay/GameController.cpp:22`).
2. **Read-only use:** after that the factory is used only as `const EntityFactory&` (by `MapLoader`, `makePlayer`, `makeWildPokemon`). `populate` is `const`.
3. **Destruction:** with `GameController`, which means at `GameplayState::OnExit` or application shutdown.

## 7. Other Architectural Considerations

### Execution: who calls the engine systems

The engine doesn't schedule systems. The game calls them in a fixed order (the full order is in [game-core](game-core.md)): *Changed in S08:* `engine/ecs/SystemScheduler.h` exists (stages `Input`, `FixedUpdate` × `fixedSteps`, `Update`, `PostUpdate`, `Presentation`), but nothing uses it until S11, so the order below still holds.

| Step | Call site | System |
|---|---|---|
| 1 | `GameController::update` (`src/game/gameplay/GameController.cpp:47`) | `DirectionSystem::update`, after player and AI velocities are final |
| 2 | `GameplayState::Update` (`src/game/state/GameplayState.cpp:129`) | `VelocityIntegrationSystem::update<MovementStateComponent>`: drifts everything the game's `MovementSystem` doesn't move |
| 3 | `GameplayState::Update` (`:131`) | `AnimationSystem::update`, after the game's `MovementAnimationSystem` has chosen clips |
| 4 | `GameplayState::Update` (`:136`) and `OnEnter` (`:97`) | `CameraSystem::update` |

### Design decisions and tradeoffs

| Decision | Benefit | Cost / tradeoff |
|---|---|---|
| One `unordered_map<EntityID, T>` per component type | Stable component pointers; any type works as a component with zero registration; simple code | Not cache-friendly: every `get` is a hash lookup, and iteration walks hash buckets. Fine at current entity counts, but it is the main scaling limit *Changed in S28:* sparse sets (D38): iteration walks a dense array and `get` is two array reads, `each<A,B,C>` over 10k entities about 4× faster; the price is pointer stability (invalidated by add/remove in the same pool). |
| `view<First, Rest...>()` iterates `First`'s pool and returns a `std::vector<EntityID>` | Callers can freely add, remove and destroy during iteration, because they iterate a snapshot | Allocates a vector per call per frame. Performance depends on putting the rarest component first (documented at `Registry.h:85-86`). Systems then `get<T>()` each component again (another hash lookup) *Changed in S27:* systems use `each` (no allocation, smallest pool, references passed in); only destroying loops use `collect` (D37). |
| Generational IDs plus generation-keyed pools | Stale handles are always safe misses, even across `clear()` | `add<T>()` doesn't check `alive()`, so adding to a dead ID creates an orphan component that no `view` over live entities can distinguish *Changed in S27:* `add` asserts `alive(id)`. |
| Type erasure through `std::type_index` and `static_cast` | No component registration, no RTTI casts at runtime | Correct only by construction: the map key and the pool type are always derived from the same `T` (`Registry.h:98-105`) |
| `EntityFactory` keeps engine fields typed and game fields as string → builder | The engine stays game-agnostic. Content errors degrade to warnings | Field names and ids are unchecked strings |
| Systems are mostly free functions; `AnimationSystem` is the only stateful one | Stateless systems need no ownership and are trivial to call | No uniform system interface or scheduler, so ordering is implicit in caller code |
| `AnimationSystem` has a pluggable `ClipResolver` with a packed-strip fallback | The game adds its PMD sheet format without the engine knowing it | `std::function` indirection per clip per entity per frame, and an `AnimationClip` with three `std::function`s built every frame per animated entity |

### Behaviour worth knowing

- **The archetype's `animation` value is ignored.** `EntityFactory` only checks that the field is present and then adds a default `AnimationComponent` (`currentAnimation = "walk"`, `EntityFactory.cpp:62-63`). Clips are resolved from `SpriteAssetComponent::assetId + "_" + currentAnimation` (`AnimationSystem.cpp:54`). The game's `pmdAnimation` builder works the same way, and says so in a comment (`GameEntityFactory.cpp:19-20`). *Changed in S19:* both values set `AnimationComponent::clipSet`, which `AnimationSystem` resolves clips in (empty: the sprite's asset id), so `PmdClipResolver` gets the archetype's PMD set; both are checked at load (D29).
- **`AnimationSystem` only animates entities that also have a `DirectionComponent`** (`AnimationSystem.cpp:13`). `EntityFactory` never adds one, so an archetype with an animation but no game code adding `DirectionComponent` stays frozen on its initial frame.
- **`DirectionSystem` keeps the last facing when velocity is zero** (`DirectionSystem.h:31-32`). An idle entity keeps looking where it last moved.
- **The collision box anchors at bottom centre.** `CollisionComponent::resolve` places the AABB from a bottom-centre anchor (`CollisionComponent.h:18-25`), which matches `RenderAnchor::CenterBottom` for sprites. The factory scales collision boxes by the render scale (`EntityFactory.cpp:48-52`).

### Potential risks

- **A zero frame duration hangs the frame.** If a clip's `frameDurationAt()` returns `0` (for example a metadata `frameDuration` of 0), the `while` loop in `AnimationSystem::advance` never terminates (`AnimationSystem.cpp:82-101`). Nothing validates this. *Changed in S03:* a duration that is not > 0 advances one frame per update and logs a warning once per clip; a frame count below 1 is treated as 1.
- **The default `EntityID{}` is a valid handle.** `EntityID{}` is `{0, 0}`, which is the first entity ever created, not `NullEntity`. `CameraComponent::followTarget{}` and `GameplayState::cameraEntity_{}` (`include/game/state/GameplayState.h:38`) default to it. Today both are assigned before use. *Changed in S03:* `EntityID{}` is now `NullEntity`, so both defaults are null ids that `alive()` rejects.
- **Systems dereference `get<T>()` without checking for null.** They rely on the view having filtered it, as in `VelocityIntegrationSystem.h:25-26` and `AnimationSystem.cpp:19-21`. This is correct as long as nothing removes a component between `view()` and `get()` in the same loop. *Changed in S27:* systems take the components as `each` parameters instead.
- **The `Component` base is inconsistent and unused.** Four engine components (and most game ones) derive from `Component`, which adds a vtable pointer to each instance and makes them non-trivially-copyable. Four engine components don't. Nothing uses `Component` polymorphically. *Changed in S27:* removed.
- **Unused members:** `CameraComponent::active` has no reader or writer in engine or game code.

## 8. Source References

| Topic | Location |
|---|---|
| Entity handle | `engine/include/engine/ecs/EntityID.h:5-21` |
| Registry: allocation, destroy, clear | `engine/include/engine/ecs/Registry.h:13-50` |
| Registry: component access and views | `engine/include/engine/ecs/Registry.h:56-105` |
| Component storage | `engine/include/engine/ecs/ComponentPool.h:8-37` |
| Factory contract | `engine/include/engine/ecs/EntityFactory.h:11-54` |
| Factory implementation | `engine/src/ecs/EntityFactory.cpp:10-85` |
| Archetype parsing | `engine/src/assets/metadata/ArchetypeDefinition.cpp:4-26` |
| Animation playback | `engine/include/engine/ecs/systems/AnimationSystem.h:17-63`, `engine/src/ecs/systems/AnimationSystem.cpp:11-112` |
| Camera clamp | `engine/src/ecs/systems/CameraSystem.cpp:5-25` |
| Direction octants | `engine/include/engine/ecs/systems/DirectionSystem.h:11-43` |
| Drift integration | `engine/include/engine/ecs/systems/VelocityIntegrationSystem.h:15-32` |
| Game hooks | `src/game/ecs/factories/GameEntityFactory.cpp:7-29`, `include/game/ecs/animation/PmdClipResolver.h:12-14` |

## 9. Unknowns and Limitations

- **Entity counts and per-frame cost** weren't measured. The tradeoffs above are structural and haven't been profiled.
- **Whether `archetype.animation`'s value is meant to be used** (for example as a default clip) isn't stated. Today only its presence matters.
- **Game components and systems** (movement, collision queries, interaction, AI) are covered in [game-ecs](game-ecs.md). This page covers only the engine side and the places where the game hooks in.
- The root [ECS_ARCHITECTURE.md](../../../ECS_ARCHITECTURE.md) covers the same core and is kept as is. Where the two differ, this page reflects `8c8e9d2`.
