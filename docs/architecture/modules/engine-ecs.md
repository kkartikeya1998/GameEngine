# engine-ecs

Folders: `engine/include/engine/ecs` (with `components/`, `systems/`), `engine/src/ecs`.

## 1. Overview

A small custom ECS. An entity is an `EntityID` (index + generation). Components are plain structs stored in one
sparse-set `ComponentPool<T>` per type, owned by a `Registry`. Systems are free functions (or small classes such as
`AnimationSystem`) that take the registry and their inputs explicitly. `EntityFactory` builds entities from content
archetypes. `ComponentRegistry` and `PrefabLibrary` are its planned replacement (asset format
plan, D41, D45); no game uses them yet.
`SystemScheduler<Ctx>` runs registered systems in fixed stages.

## 2. Important types

| Type | Role |
|---|---|
| `EntityID` | `{index, generation}`. `EntityID{}` is `NullEntity` (index `0xFFFFFFFF`), never alive. |
| `Registry` | Creates and destroys ids (free list + generations), owns the pools, answers `add/get/has/remove`, `each<Ts...>`, `collect<Ts...>`, `clear`. |
| `ComponentPool<T>` | Sparse set: dense `data_` + dense `ids_`, plus a paged sparse index (4096 indices a page). Rejects polymorphic `T` at compile time. |
| `IComponentPoolBase` | Type-erased base with a virtual `remove(EntityID)`, so `destroy` can clear every pool. |
| `EntityFactory` | `populate(registry, id, archetypeId, x, y, layer)`: engine fields first, then the game's registered field builders. |
| `ComponentRegistry` | `add<TDef>(name, parse, check, spawn)` per component; `parse(json, path, assets)` gives `ComponentDefs` or every error; `spawn(defs, registry, id, assets)` adds the components. |
| `PrefabLibrary` | Every prefab file, loaded once: `load(folder, ...)`, `spawn(registry, id, position)`, `compile(id, overrides, path)` for one placement. |
| `ComponentDefs` | The parsed definitions of one entity kind, at most one per `TDef`. Immutable and reusable for any number of spawns. |
| `SpawnContext` | Given to spawn functions: the entity, its registry, the asset database, `add<T>`, `ensure<T>` (adds only if absent), `def<TDef>` (another component's definition). |
| `ComponentCheck` | Given to check functions: `error`, `errorAt(key, message)`, `expect(condition, message)`, `require<T>(key, id)` (a reference to an asset), `requireComponent(name, message)`. |
| `registerEngineComponents` | Registers `sprite` (a frame of a `Sheet`, or what the animation plays), `animation` (clips of an `AnimationSet`) and `collider`. |
| `SystemScheduler<Ctx>` | Named systems per `Stage`: `Input`, `FixedUpdate`, `Update`, `PostUpdate`, `Presentation`. |
| Engine components | `PositionComponent`, `VelocityComponent`, `DirectionComponent`, `CollisionComponent`, `SpriteAssetComponent`, `SpriteFrameComponent`, `AnimationComponent`, `CameraComponent`. |
| Engine systems | `VelocityIntegrationSystem`, `DirectionSystem`, `CameraSystem`, `AnimationSystem` (with an optional `ClipResolver`). |

## 3. Class relationships

```mermaid
classDiagram
    class EntityID {
        +uint32_t index
        +uint32_t generation
    }
    class Registry {
        +create() EntityID
        +destroy(EntityID)
        +clear()
        +alive(EntityID) bool
        +add~T~(EntityID, args) T
        +get~T~(EntityID) T_ptr
        +has~T~(EntityID) bool
        +remove~T~(EntityID)
        +each~Ts~(fn)
        +collect~Ts~() vector~EntityID~
        -generations_ vector~uint32_t~
        -freeList_ vector~uint32_t~
        -pools_ unordered_map~type_index, unique_ptr~
    }
    class IComponentPoolBase {
        <<interface>>
        +remove(EntityID)*
    }
    class ComponentPool~T~ {
        -pages_ vector~Page~
        -ids_ vector~EntityID~
        -data_ vector~T~
        -iterating_ int
        +add(EntityID, args) T
        +get(EntityID) T_ptr
        +has(EntityID) bool
        +forEachId(fn)
    }
    class EntityFactory {
        +addFieldBuilder(string, FieldBuilder)
        +populate(Registry, EntityID, string, float, float, RenderLayer) Result
        -db_ AssetDatabase
        -fieldBuilders_ vector~FieldEntry~
    }
    class ComponentRegistry {
        +add~TDef~(string, parse, check, spawn)
        +parse(json, string, AssetDatabase) Result~ComponentDefs, errors~
        +spawn(ComponentDefs, Registry, EntityID, AssetDatabase)
        -entries_ vector~Entry~
    }
    class PrefabLibrary {
        +load(path, IMetadataSource, ComponentRegistry, AssetDatabase)$ Result~PrefabLibrary, errors~
        +spawn(Registry, string_view, Vec2f) Result~EntityID, AssetError~
        +spawn(Registry, ComponentDefs, Vec2f) EntityID
        +compile(string_view, json, string) Result~ComponentDefs, errors~
        -prefabs_ map~string, Prefab~
    }
    class ComponentDefs {
        +find~TDef~() TDef_ptr
        -slots_ vector~Slot~
    }
    class SpawnContext {
        +add~T~(args) T
        +ensure~T~() T
        +def~TDef~() TDef_ptr
    }
    class SystemScheduler~Ctx~ {
        +add(Stage, string, Fn)
        +runFrame(Ctx, FrameTime)
        +order(Stage) vector~string_view~
        -stages_ array~vector~Entry~~
    }
    class AnimationSystem {
        +update(Registry, float)
        -assets_ AssetDatabase
        -customResolver_ ClipResolver
    }
    class AssetDatabase

    IComponentPoolBase <|-- ComponentPool~T~
    Registry "1" *-- "0..*" IComponentPoolBase : unique_ptr per component type
    ComponentPool~T~ ..> EntityID : keyed by
    EntityFactory --> AssetDatabase : const reference
    EntityFactory ..> Registry : populate(registry, ...)
    PrefabLibrary --> ComponentRegistry : const reference
    PrefabLibrary --> AssetDatabase : const reference
    PrefabLibrary "1" *-- "0..*" ComponentDefs : one per prefab
    ComponentRegistry ..> ComponentDefs : parse returns
    ComponentRegistry ..> SpawnContext : one per spawn call
    SpawnContext --> ComponentDefs : const reference
    SpawnContext --> Registry : reference
    AnimationSystem --> AssetDatabase : const reference
```

`T_ptr` means `T*` (Mermaid reads a trailing `*` as "abstract").

## 4. Ownership and validity

- The `Registry` owns every component; an entity is only an id plus whatever pools hold it. Pools are created on
  the first `add<T>` and dropped by `clear()`.
- `destroy(id)` is a no-op on a dead id. Otherwise it bumps the slot's generation, pushes the index to the free list
  and removes the id from every pool. `clear()` bumps every generation and drops all pools, so every held id reads as
  dead afterwards. `add` on a dead or null id asserts (in every build).
- A stale id never reaches a new occupant: each pool checks the generation stored in its dense `ids_`.
- `T*`/`T&` from `add`/`get` stay valid until the next `add` or `remove` **in the same pool** (vector growth,
  swap-and-pop), `destroy` of an entity that has a `T`, or `clear()`. Other pools don't affect them.
- `EntityFactory` keeps a `const AssetDatabase&`; the database must outlive it (it does: the game's session holds
  the factory and the application owns the database).
- `PrefabLibrary` keeps a `const ComponentRegistry&` and a `const AssetDatabase&`, which must outlive it. It never
  changes after `load`.

## 5. Runtime flow

### 5.1 `each<A, B>(fn)`

```mermaid
flowchart TD
    A["each#lt;A, B#gt;(fn)"] --> B{"every queried pool exists?"}
    B -- "no" --> Z["return: no entity matches"]
    B -- "yes" --> C["open an IterationScope on every queried pool (Debug: add/remove there asserts)"]
    C --> D["driver = the smallest queried pool"]
    D --> E["for each id in the driver's dense ids"]
    E --> F["get(id) from every queried pool"]
    F --> G{"all present?"}
    G -- "yes" --> H["fn(id, a, b)"]
    G -- "no" --> E
    H --> E
    E -- "done" --> I["scopes close"]
```

`each` passes references, so the callback must not add or remove the queried components or destroy entities; the
Debug build asserts if it does (`iterating_ == 0`). Release doesn't check. For loops that destroy, `collect<Ts...>()`
returns a snapshot vector of ids first.

### 5.2 Entity creation

`EntityFactory::populate` looks the archetype up first and returns `Err` (adding nothing) if it is unknown; the
caller still owns the id and destroys it. Otherwise it adds, in order: `PositionComponent`; `SpriteAssetComponent` +
`SpriteFrameComponent` for `render`; `CollisionComponent` for `collision`; `AnimationComponent` for `animation`; then
each field builder whose field the archetype has, in registration order. An id that doesn't resolve logs a warning
and skips that one component.

`ComponentRegistry` splits this in two. `parse` reads each registered component the JSON names with a `JsonReader`,
then runs its check if it parsed; unknown component names are errors. All problems come back in one list, and only an
error-free parse gives `ComponentDefs`. `spawn` then calls the spawn functions in registration order, without JSON.
Every definition exists before the first spawn function runs, so `def<TDef>()` doesn't depend on that order. `add`
replaces a component the entity already has and `ensure` keeps it.

`PrefabLibrary::load` reads every `*.prefab.json` file, then resolves each one parents first: the file's components are
merged onto the parent's merged JSON (`merge_patch`) and the result is parsed once into `ComponentDefs`. An unknown
parent or a cycle is an error, and whatever extends a file that can't be resolved is skipped. A template is checked
with `templateErrors`, which allows missing required keys, and gets no definitions. `load` returns the library, or every
error of every file as `<file>: <path>: <message>`. `spawn` creates the entity, adds its `PositionComponent` and then the
components. `compile` merges a placement's overrides onto the kept JSON and parses again, so it belongs in loading code.

### 5.3 Animation clips

`AnimationSystem` updates entities with an `AnimationComponent` and both sprite components. One without a
`DirectionComponent` (an animated prop) faces down. The system looks
`currentAnimation` up in the `AnimationSet` named by `clipSet`. Only when there is no such set (entities made from an
archetype) does it ask the optional `ClipResolver`, then the packed strips `<clipSet>_<animation>`. A clip that isn't found
is logged once and leaves the sprite as it is.

### 5.4 Scheduler

`runFrame(ctx, frameTime)` runs `Input` once with `dt`, `FixedUpdate` `frameTime.fixedSteps` times with `fixedDt`,
then `Update`, `PostUpdate` and `Presentation` once with `dt`. Within a stage, systems run in the order they were
added. `add` asserts on an empty or duplicate name and while a frame runs; `runFrame` is not re-entrant. The game's
table is in [game-session](game-session.md).

## 6. Notes and risks

- `each` has no early exit; the game's "first match" queries use the `SpatialIndex` instead.
- Pool lookup is an `unordered_map<type_index, ...>` find per `get`/`has` call.
- `ecs_benchmark` measures `each<A,B,C>` over 10k entities (built only as a tool, not run by ctest).

## 7. Source references

| Topic | File |
|---|---|
| Ids, free list, `each` walk, `collect` | `engine/include/engine/ecs/Registry.h` |
| Sparse set, pages, iteration guard | `engine/include/engine/ecs/ComponentPool.h` |
| Archetype population | `engine/src/ecs/EntityFactory.cpp` |
| Component registration, parse, spawn | `engine/include/engine/ecs/ComponentRegistry.h`, `engine/include/engine/ecs/SpawnContext.h` |
| `sprite`, `animation`, `collider` | `engine/src/ecs/EngineComponents.cpp` |
| Prefab loading, merging, overrides | `engine/src/ecs/PrefabLibrary.cpp` |
| Stages | `engine/include/engine/ecs/SystemScheduler.h` |
| Death tests for the asserts | `tests/engine/RegistryDeathTest.cpp`, `tests/engine/RegistryEachGuardDeathTest.cpp` |
