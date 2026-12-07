# ECS Architecture

The custom ECS in `engine/include/engine/ecs/` (sources in `engine/src/ecs/`). Verified against the source on 2026-12-07.
Header-only except `EntityFactory.cpp`.

## 1. Entities — `EntityID.h`, `Registry.h`

```cpp
struct EntityID { uint32_t index; uint32_t generation; };
inline constexpr EntityID NullEntity{0xFFFFFFFF, 0};
```

- `Registry::create()` reuses an index from `freeList_` (LIFO) with its current generation, or
  appends a new slot at generation 0.
- `Registry::destroy(id)` is a no-op if `!alive(id)`. Otherwise it bumps `generations_[index]`, pushes the
  index to the free list, and calls `remove(id)` on **every** pool.
- `alive(id)` checks `index < generations_.size() && generations_[index] == generation`.
  `NullEntity` is never alive (its index is out of range).
- `Registry::clear()` (used by `World::loadMap` between maps) bumps every generation, refills
  the free list with all indices, and **drops all pools**. Every previously held `EntityID` reads as dead.

There is no entity object. An entity is only an ID plus whatever pools contain it.

## 2. Components — `ComponentPool.h`

- One `ComponentPool<T>` per component type, created lazily on first `add<T>` (via the private
  `pool<T>()`). Pools are stored in `unordered_map<type_index, unique_ptr<IComponentPoolBase>>`.
- Storage is `std::unordered_map<EntityID, T, EntityIDHash>`: node-based, not packed.
- `add<T>(id, args...)` uses `insert_or_assign(id, T(args...))`. Adding an existing type
  **overwrites** in place (no error). It does not check `alive(id)`.
- `get<T>(id)` → `T*` or `nullptr`. `has<T>`, `remove<T>`. A missing pool returns null/false and isn't created.
- Component types are plain structs. Most inherit an empty polymorphic base `Component`
  (`engine/ecs/Component.h`), which the registry does not need.
- No registration step, no signatures/bitmasks, and no compile-time component list.

### Reference validity
- `T*` and `T&` returned by `get`/`add` remain valid across other insertions (unordered_map node
  stability, including rehash). This also holds for `add` on an existing key (assignment).
- They are invalidated by `remove<T>(id)` and `destroy(id)` for that entity, and by `clear()` for **all** entities.
- Holding a component pointer across `World::loadMap` / `Registry::clear()` is a dangling pointer.

## 3. Queries — `Registry::view<First, Rest...>()`

- Iterates `pool<First>()` (creating it if absent) and keeps IDs where `has<Rest>()` for all of
  `Rest`. Returns a **copied `std::vector<EntityID>`**.
- Because it's a snapshot, adding/removing components or destroying entities while looping over
  the returned vector is safe. Systems must still re-`get` and null-check, because an entity may have been
  destroyed earlier in the same loop.
- Cost is O(|First pool|) plus a hash lookup per `Rest` per entity, plus one allocation per call. Put the
  rarest component first.
- `view`, `has` and `get` are non-const. There is no const query API.

## 4. Systems

There is no system base class or scheduler. Systems are free functions in namespaces
(`MovementSystem::update`, `DirectionSystem::update`, ...) or small classes holding
dependencies (`AnimationSystem` holds `const AssetDatabase&` and an optional `ClipResolver`; the game passes
`PmdClipResolver::make(assets)`). They take `Registry&` explicitly.

Execution order is hand-written, per frame, in `GameplayState::Update`:

```
GameplayState::Update
 ├─ input → PlayerControlComponent (KeyBindings::poll)
 ├─ GameController::update
 │   ├─ MovementSystem::update(player, map, collision predicate, input)
 │   ├─ checkItemPickups()
 │   ├─ InteractionSystem::Update(... events)
 │   ├─ CreatureAISystem::update
 │   ├─ DirectionSystem::update          (after all velocities are final)
 │   ├─ MovementSystem::update  × each WanderAI entity
 │   ├─ MovementAnimationSystem::update
 │   ├─ FloatingTextSystem::update
 │   └─ LifetimeSystem::update
 ├─ VelocityIntegrationSystem::update<MovementStateComponent>   (skips MovementSystem-driven entities)
 ├─ AnimationSystem::update                (playback only; clip choice ran in MovementAnimationSystem)
 ├─ CameraSystem::update(player pos, map bounds rect, camera)
 ├─ GameplayEventHandler::Process        (drains EventQueue<GameEvent>)
 └─ InteractionManager::Update
```

Rendering reads the registry in `GameplayState::Render` and submits to `RenderSystem`.
Ordering is a correctness dependency (see the comment on `DirectionSystem`). Any change must preserve it.

## 5. Entity creation — `EntityFactory`

`EntityFactory` (engine) is a class built on a `const AssetDatabase&`, which must outlive it.
`addFieldBuilder(field, build)` is called during setup; `populate(registry, id, archetypeId, x, y, layer) const`
afterwards. The caller creates `id` first.

- Unknown archetype → `Result::Err`, before anything is added. The caller still owns `id` and must `destroy` it.
- Engine fields, in order:
  - always `PositionComponent`;
  - `renderId` → `SpriteAssetComponent` + `SpriteFrameComponent`;
  - `collisionId` → `CollisionComponent`, scaled by the render scale;
  - `animationId` → `AnimationComponent`.
- Then each `FieldBuilder`, in the order it was added, for every field present in `ArchetypeDefinition::fields`.
  `FieldBuilder` is `bool(Registry&, EntityID, const std::string& value)`; returning `false` means the id didn't resolve.
  A field without a builder is ignored (TRACE log).
- An unresolved referenced id logs a warning and that one component is skipped. The entity survives.

The game's factory comes from `makeGameEntityFactory(assets)` (`game/ecs/factories/GameEntityFactory`):
- `interaction` → `InteractableComponent` (the id must exist in the `Interaction` section);
- `pmdAnimation` → `AnimationComponent` if the entity has none yet. The PMD set id isn't stored, because
  `PmdClipResolver` looks clips up by the sprite's asset id.

`GameController` owns the factory (declared before `World`) and passes it to `World` → `MapLoader`,
`makePlayer` and `makeWildPokemon`. No global state.

## 6. Lifetime summary

| Event | Entities | Components | Held `EntityID`s | Held component ptrs |
|---|---|---|---|---|
| `destroy(id)` | slot recycled, gen+1 | removed from all pools | that id → dead | that entity's → dangling |
| `remove<T>(id)` | unchanged | that one | valid | that one → dangling |
| `clear()` | all slots recycled, gen+1 | all pools dropped | all → dead | all → dangling |
| `World` destroyed | registry destroyed | — | meaningless | dangling |

Entity destruction never touches assets. Components hold asset **ids/paths** (strings), not
owning handles (see RESOURCE_MANAGEMENT.md).

## 7. Known issues and risks

- **Performance:** node-based storage, `type_index` hash lookup on every `get/has`, and a vector
  allocation per `view`. That's fine at current entity counts. Measure before changing it.
- `add<T>` on a dead/invalid `EntityID` succeeds silently and orphans the component until the index is reused,
  when the new entity would *not* inherit it (different generation → different key). The data leaks until `clear()`.
- `Component` base adds a vtable pointer per component for no current benefit.

## 8. Target (per ARCHITECTURE.md §5)

The ECS core (`Registry`, `ComponentPool`, `EntityID`) is already game-agnostic and stays as-is.
Changes are limited to:
- ✅ moving generic components and systems into the engine (step 3: `engine/ecs/components/`,
  `engine/ecs/systems/`; `AnimationSystem` moved in step 4);
- ✅ making `EntityFactory` extensible, so the game registers builders for RPG archetype fields (step 5).
