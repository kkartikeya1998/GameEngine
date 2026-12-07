# Architecture Documentation

Architecture reference for **PokemonProject**. It covers a reusable C++20/SFML 3.1 2D engine (`engine/`) and the creature-collecting RPG built on it (`include/game`, `src/game`).

These pages describe the code **as it is** at commit `8c8e9d2` (Step 8 of the engine/game refactor). Plans and target designs live in the root documents listed under [Related documents](#related-documents).

## Contents

| Page | Scope |
|---|---|
| [project-overview.md](project-overview.md) | Build targets, module map, dependencies between modules, the engine/game boundary, top-level ownership and application lifecycle |

### Engine modules (`engine/`, static library `engine`)

| Page | Scope |
|---|---|
| [modules/engine-core.md](modules/engine-core.md) | `Application`, `IGame`, `EngineConfig`, `EngineServices`, `StateMachine`/`IGameState`, `GameClock` |
| [modules/engine-ecs.md](modules/engine-ecs.md) | `EntityID`, `Registry`, `ComponentPool`, `EntityFactory`, engine components and systems |
| [modules/engine-assets.md](modules/engine-assets.md) | `AssetDatabase`, repositories, metadata sources, engine metadata types |
| [modules/engine-render.md](modules/engine-render.md) | `RenderSystem`, `IRenderer`/`SFMLRenderer`, atlases, `CameraView` |
| [modules/engine-support.md](modules/engine-support.md) | Input, `EventQueue`, logging, utilities (`Result`, `Assert`, exceptions) |

### Game modules (`include/game`, `src/game`, executable `PokemonProject`)

| Page | Scope |
|---|---|
| [modules/game-core.md](modules/game-core.md) | `main`, `PokemonGame`, `GameContext`, `GameController`, `GameplayEventHandler` |
| [modules/game-states-ui.md](modules/game-states-ui.md) | `StateFactory`, the Gameplay, Pause, Inventory and Dialogue states, `ui/` |
| [modules/game-ecs.md](modules/game-ecs.md) | Game components and systems, `GameEntityFactory`, `PmdClipResolver`, `InteractionManager` |
| [modules/game-assets.md](modules/game-assets.md) | `GameAssets`, Item/Interaction/PMD metadata, `AssetPaths` |
| [modules/game-world.md](modules/game-world.md) | `World`, `Map`, `MapLoader`, `Tile` |

All ten module pages are written. Each follows the same template: overview, build structure, important classes, class relationships, ownership model, lifecycle, other architectural considerations, source references, unknowns and limitations.

## Diagram conventions

All diagrams use Mermaid. Each module page has up to three kinds of diagram:

1. **Class diagram** (`classDiagram`). A UML view of the important classes, grouped into `Engine` / `Game` namespaces where a diagram crosses the boundary.
2. **Ownership diagram** (`flowchart`). Shows who controls whose lifetime.
3. **Lifecycle diagram** (`flowchart`). Shows creation → operation → destruction, as the code actually does it.

### UML relationship notation (class diagrams)

| Mermaid | UML meaning | Used when the code shows… |
|---|---|---|
| `A <\|-- B` | Inheritance (B is-a A) | `class B : public A` |
| `A *-- B` | Composition (A owns B; B dies with A) | B held by value or `std::unique_ptr` in A |
| `A o-- B` | Aggregation (weak whole-part) | A groups Bs whose lifetime A does not fully control |
| `A --> B` | Association (A knows B, non-owning) | a reference or raw pointer member, held for A's lifetime |
| `A ..> B` | Dependency (temporary use) | B used only as a parameter, local or return value |
| `A ..\|> B` | Realization | A implements a pure interface B |

Multiplicities are UML (`1`, `0..1`, `0..*`, `1..*`). They are shown only when the code supports them, for example a value member is `1` and a `unique_ptr` that can be reset is `0..1`.

Class members follow a few Mermaid-specific conventions:
- C++ templates are written with Mermaid's `~T~` syntax.
- Raw-pointer return types are written `T_ptr`, because Mermaid reads a trailing `*` as "abstract method". For example, `find(id) T_ptr` means `const T* find(id)`.
- A trailing `*` after the parentheses, as in `Update(float)*`, does mean pure virtual.

### Ownership notation (ownership diagrams)

| Edge label | Meaning |
|---|---|
| `value: owns` | Contained by value; lifetime tied to the owner |
| `unique_ptr: owns` | Exclusive heap ownership |
| `shared_ptr: shares` | Shared ownership |
| `ref: non-owning` / `ptr: non-owning` | Reference or raw pointer; someone else controls the lifetime |
| `static: owns` | Process-lifetime static storage |

Solid arrows (`-->`) are ownership. Dotted arrows (`-.->`) are non-owning references.

### Source references

References are written as `path:line`, relative to the repository root, and were checked against commit `8c8e9d2`. Line numbers drift as code changes, so treat them as pointers, not anchors.

## Related documents

These root documents are kept as they are and are not replaced by these pages:

- [ARCHITECTURE.md](../../ARCHITECTURE.md): current layout plus the **target** engine/game split, prioritized findings and the migration plan.
- [ECS_ARCHITECTURE.md](../../ECS_ARCHITECTURE.md): ECS internals and known issues.
- [RESOURCE_MANAGEMENT.md](../../RESOURCE_MANAGEMENT.md): metadata, texture, font and map loading.
- [pokemon_docs/](../../pokemon_docs/): early design notes and sketches.

## Known limitations

- Analysis is static. The code was read, not executed or profiled, so runtime behaviour (frame timings, actual entity counts) is not measured.
- `assets/` content (JSON metadata, maps) is mostly described only as far as the loading code shows. The game pages did spot-check the five loaded metadata files and the three map files against their parsers: section and entry counts, PMD frame counts, tile and archetype ids, and which keys are present. Object positions, collision sizes and the engine-owned Render/Collision/Animation entries were not audited.
- The Python tools in `scripts/` are listed but not documented in detail. They are offline content generators that are not part of the build.
- Where ownership or lifecycle couldn't be established from the code, the page says so under *Unknowns and Limitations*.
