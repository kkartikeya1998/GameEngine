# Prefabs and components

[← Asset docs](../README.md)

## 1. Overview

A **prefab** is a named set of **components**. Each component name is registered once in a `ComponentRegistry`
with three functions:

| Function | Signature | When it runs |
|---|---|---|
| `parse` | `TDef(JsonReader &)` | At load: JSON → the authored data `TDef` |
| `check` | `void(const TDef &, ComponentCheck &)` | At load: values, asset references, other components |
| `spawn` | `void(const TDef &, SpawnContext &)` | Each spawn: `TDef` → ECS component(s) |

`TDef` is the data a file can say. Runtime state (velocity, timers, the `TriggerContact` flag) lives only in the ECS
component that `spawn` creates. JSON is parsed **once**, at load. Spawning reads no JSON and cannot fail on content
(D45).

Introduced in A01 (`JsonReader`, `ComponentRegistry`), A02 (`PrefabLibrary`), A03/A04 (engine components) and A07
(game components). A10 let a check see the other components of the same entity (`ComponentCheck::def<TDef>()`).

## 2. Build structure

- `engine`: `JsonReader`, `ComponentRegistry`, `ComponentCheck`, `ComponentDefs`, `SpawnContext`, `PrefabLibrary`,
  and `registerEngineComponents` (`sprite`, `animation`, `collider`).
- `pokemon_rpg`: `registerGameComponents` (`movement`, `traversal`, `wander`, `creature`, `health`, `inventory`,
  `playerControl`, `interactable`, `worldItem`, `warp`).

## 3. Important classes

| Class | Role |
|---|---|
| `JsonReader` | Strict reader for one JSON object. Collects every error as `<path>: <message>` and keeps reading. `finish()` reports unread keys, so a misspelt key is an error. `MissingKeys::Allow` tolerates missing required keys (for templates) but leaves `ok()` false |
| `ComponentRegistry` | Ordered list of `Entry{name, typeid(TDef), parse, check, spawn}`, type-erased through `std::any`. Setup only, then `const` |
| `ComponentCheck` | Passed to `check`. Reports at the component's path, resolves asset ids (`require<T>`), and can require a sibling component or read its `TDef` (`def<TDef>()`) |
| `ComponentDefs` | The parsed, checked definitions of one entity kind: a `vector<Slot{entry index, std::any def}>` in registration order. Immutable and copyable. Only valid with the registry that made it |
| `SpawnContext` | Passed to `spawn`: the registry, the new entity, the asset database and the entity's other definitions. `add<T>`, `ensure<T>`, `def<TDef>` |
| `PrefabLibrary` | Every prefab, resolved (`extends` chains merged) and compiled once. `compile(id, overrides, path)` gives the `ComponentDefs` of one placement, and `spawn` makes an entity from them |

## 4. Class relationships

```mermaid
classDiagram
    namespace engine {
        class JsonReader {
            +required~T~(key) T
            +optional~T~(key, default) T
            +child(key) JsonReader
            +finish()
            +ok() bool
        }
        class ComponentRegistry {
            -vector~Entry~ entries_
            +add~TDef~(name, parse, check, spawn)
            +parse(json, path, assets) Result~ComponentDefs~
            +templateErrors(json, path, assets) errors
            +spawn(defs, registry, entity, assets)
        }
        class Entry {
            name
            type_index def
            function parse
            function check
            function spawn
        }
        class ComponentCheck {
            +errorAt(key, message)
            +require~T~(key, id) const T*
            +requireComponent(name, message)
            +def~TDef~() const TDef*
        }
        class ComponentDefs {
            -vector~Slot~ slots_
            +find~TDef~() const TDef*
        }
        class SpawnContext {
            +add~T~(args) T&
            +ensure~T~() T&
            +def~TDef~() const TDef*
        }
        class PrefabLibrary {
            -map~string, Prefab~ prefabs_
            +load(folder, source, components, assets)$ Result
            +compile(id, overrides, path) Result~ComponentDefs~
            +spawn(registry, defs, position) EntityID
            +spawn(registry, id, position) Result~EntityID~
        }
        class Prefab {
            bool isTemplate
            json components
            ComponentDefs defs
        }
        class AssetDatabase
        class Registry
    }

    ComponentRegistry "1" *-- "0..*" Entry : value
    PrefabLibrary "1" *-- "0..*" Prefab : value, by id
    Prefab "1" *-- "1" ComponentDefs : empty for a template
    PrefabLibrary "0..*" --> "1" ComponentRegistry : const reference
    PrefabLibrary "0..*" --> "1" AssetDatabase : const reference
    ComponentDefs ..> Entry : Slot.entry indexes entries_
    ComponentRegistry ..> JsonReader : creates one per component in parse
    ComponentRegistry ..> ComponentCheck : creates one per check call
    ComponentRegistry ..> SpawnContext : creates one per spawn call
    ComponentCheck --> AssetDatabase : const reference
    ComponentCheck --> ComponentDefs : const reference
    SpawnContext --> Registry : reference
    SpawnContext --> ComponentDefs : const reference
```

## 5. Ownership model

```mermaid
flowchart TD
    Game["PokemonGame"] -->|"value member"| CR["ComponentRegistry"]
    CR -->|"vector&lt;Entry&gt; by value"| E["Entry: std::function parse / check / spawn"]
    E -.->|"reference captured: creature spawn"| Rand["Random (PokemonGame member)"]

    SC["SessionContent"] -->|"value"| PL["PrefabLibrary"]
    PL -->|"map&lt;string, Prefab&gt; by value"| P["Prefab"]
    P -->|"value: merged JSON"| J["nlohmann::json components"]
    P -->|"value"| D1["ComponentDefs"]
    D1 -->|"std::any: contains TDef by value"| Def["SpriteDef, ColliderDef, WarpDef, ..."]
    PL -.->|"const reference"| CR
    PL -.->|"const reference"| DB["AssetDatabase"]

    Scene["Scene::Entity"] -->|"value: copy from compile()"| D2["ComponentDefs"]

    Reg["Registry (GameSession's World)"] -->|"component pools own"| ECS["ECS components:<br/>SpriteAssetComponent, CollisionComponent,<br/>WarpComponent, InteractableComponent, ..."]
    D2 -.->|"spawn() copies data into"| ECS
```

- **Definitions are copied, never shared.** `ComponentDefs` stores each `TDef` in a `std::any`, by value. `compile()`
  returns a fresh `ComponentDefs`. Each scene placement stores its own copy, and so does `SessionContent::player`.
- **`ComponentDefs` depends on its registry**: a `Slot` stores an index into `entries_`, not a function. Spawning with
  defs from another registry is undefined. The header says so
  ([SpawnContext.h:15-40](../../../engine/include/engine/ecs/SpawnContext.h#L15-L40)).
- **`ComponentCheck` and `SpawnContext` are short-lived views**: they hold references to their caller's data and live
  for one call ([ComponentRegistry.h:76-84](../../../engine/include/engine/ecs/ComponentRegistry.h#L76-L84),
  [SpawnContext.h:83-90](../../../engine/include/engine/ecs/SpawnContext.h#L83-L90)).
- **The prefab library keeps the merged JSON** of every prefab, because `compile()` has to merge a scene's overrides
  onto it later ([PrefabLibrary.h:69-74](../../../engine/include/engine/ecs/PrefabLibrary.h#L69-L74)).
- **ECS components belong to the `Registry`**. A spawned entity holds no link back to its prefab. Two exceptions
  are copied in by other code: `InteractableComponent::targetKey` (set by `SceneSpawner`) and the
  `PositionComponent` (set by `PrefabLibrary::spawn`).

## 6. Lifecycle

### 6.1 Resolving one prefab (`PrefabLibrary::Loader`)

```mermaid
flowchart TD
    R["readFile: JsonReader reads extends, template, components"]
    U["Unvisited"]
    B["Broken: reported, children skipped"]
    V["Visiting"]
    PC{"has a parent?"}
    PF{"parent found,<br/>not Visiting?"}
    PR["resolve(parent) first"]
    PO{"parent Resolved?"}
    M["merge: parent JSON, then own<br/>(JSON Merge Patch, unknown names reported)"]
    T{"template?"}
    TE["templateErrors: MissingKeys::Allow, defs stay empty"]
    PA["ComponentRegistry::parse → defs"]
    RS["Resolved: errors not already reported by the parent are listed"]

    R -->|"read ok"| U
    R -->|"read error"| B
    U --> V --> PC
    PC -->|"no"| M
    PC -->|"yes"| PF
    PF -->|"unknown or cycle"| B
    PF -->|"yes"| PR --> PO
    PO -->|"no"| B
    PO -->|"yes"| M
    M --> T
    T -->|"yes"| TE --> RS
    T -->|"no"| PA --> RS
```

`load()` returns the library only if no file produced an error. Otherwise it returns every error, and the library is
discarded ([PrefabLibrary.cpp:168-180](../../../engine/src/ecs/PrefabLibrary.cpp#L168-L180)).

### 6.2 From placement to entity

```mermaid
flowchart LR
    A["Scene file entity:<br/>prefab + at + components"] -->|"SceneParser, at load"| B["PrefabLibrary::compile:<br/>merge overrides, ComponentRegistry::parse"]
    B --> C["Scene::Entity.components<br/>(ComponentDefs, kept in SceneLibrary)"]
    C -->|"every scene entry"| D["PrefabLibrary::spawn:<br/>registry.create, PositionComponent"]
    D --> E["ComponentRegistry::spawn:<br/>each Slot's spawn fn, registration order"]
    E --> F["ECS entity in the session's Registry"]
    F -->|"World::replaceMap → registry.clear()"| G["destroyed on the next scene change"]
```

Inside `ComponentRegistry::parse`, **every component is parsed before the first check**. That way `check` can look at
a sibling's definition whatever the registration order. Errors are still reported component by component, in
registration order. A component that didn't parse isn't checked, because its placeholder values would produce
nonsense errors ([ComponentRegistry.cpp:41-92](../../../engine/src/ecs/ComponentRegistry.cpp#L41-L92)).

## 7. Other architectural considerations

- **Pattern: registry of type-erased handlers.** Each `add<TDef>` wraps its three typed lambdas in `std::function`s
  over `std::any`. The cast back is safe because each entry only receives its own `TDef`. Duplicate names and duplicate
  `TDef` types are asserted at registration ([ComponentRegistry.cpp:5-12](../../../engine/src/ecs/ComponentRegistry.cpp#L5-L12)).
  One `TDef` type per component is required because `ComponentDefs::find<TDef>` looks components up by type.
- **Cross-component rules** are checks:
  - `animation` requires a `sprite`.
  - `interactable` requires a `collider`, and a `touch` trigger requires a non-solid one.
  - `warp` rejects a solid collider.
  - When there is an `animation`, the `sprite` and `collider` take their scale from the animation set.
- **Shared ECS components between definitions**: `SpawnContext::ensure<T>` lets `movement` and `wander` both rely on
  a velocity and direction without adding them twice.
- **Templates** (`"template": true`) are checked with missing keys allowed and are never spawnable alone
  (`spawn(id)` returns `SchemaMismatch`). A scene can still place one, completing it with overrides: that is how
  `triggers/warp` works.
- **JSON Merge Patch with a guard**: before merging, a `null` for a component name the registry doesn't know is reported.
  Any other unknown name survives the merge and is reported by `ComponentRegistry::parse`. Without the guard,
  a `null` for a misspelt name would silently remove nothing
  ([PrefabLibrary.cpp:15-24](../../../engine/src/ecs/PrefabLibrary.cpp#L15-L24)).
- **Risk (documented in PROGRESS, A02)**: a `null` for a key *inside* a component that the parent doesn't have is
  ignored, as RFC 7396 says. Only component names are guarded.

## 8. Source references

| What | Where |
|---|---|
| `JsonReader` contract | [JsonReader.h:17-80](../../../engine/include/engine/assets/JsonReader.h#L17-L80) |
| `ComponentCheck`, `ComponentRegistry` | [ComponentRegistry.h:22-157](../../../engine/include/engine/ecs/ComponentRegistry.h#L22-L157) |
| `read` (parse-all-then-check) and `spawn` | [ComponentRegistry.cpp:41-100](../../../engine/src/ecs/ComponentRegistry.cpp#L41-L100) |
| `ComponentDefs`, `SpawnContext` | [SpawnContext.h](../../../engine/include/engine/ecs/SpawnContext.h) |
| `PrefabLibrary` API, members | [PrefabLibrary.h](../../../engine/include/engine/ecs/PrefabLibrary.h) |
| Loader: read, resolve, compile | [PrefabLibrary.cpp:30-166](../../../engine/src/ecs/PrefabLibrary.cpp#L30-L166) |
| `compile`, `spawn` | [PrefabLibrary.cpp:182-227](../../../engine/src/ecs/PrefabLibrary.cpp#L182-L227) |
| Engine components | [EngineComponents.h](../../../engine/include/engine/ecs/EngineComponents.h) |
| Game components | [GameComponents.h](../../../games/pokemon_rpg/include/pokemon_rpg/ecs/GameComponents.h), [GameComponents.cpp:223](../../../games/pokemon_rpg/src/ecs/GameComponents.cpp#L223) |

## 9. Unknowns and limitations

- The individual `spawn` functions of the thirteen components are not traced one by one. Which ECS components each
  adds is taken from the header comments and [FORMAT.md §7](../FORMAT.md#7-components).
- `ComponentDefs` copies can be large (every `TDef` of every placement). Memory use was not measured.
