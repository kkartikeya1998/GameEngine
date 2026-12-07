# Architecture

C++20 / SFML 3.1 2D engine plus an open-world creature-collecting RPG built on it.
This document describes the **current** layout (verified against the source on 2026-12-07)
and the **target** engine/game split, followed by the migration plan.

Companion docs: [ECS_ARCHITECTURE.md](ECS_ARCHITECTURE.md), [RESOURCE_MANAGEMENT.md](RESOURCE_MANAGEMENT.md).

---

## 1. Build

SFML 3.1.0 via `FetchContent` (root `CMakeLists.txt`). Two targets:

| Target | Sources | Include dirs | Definitions | Links |
|---|---|---|---|---|
| `engine` (static lib, `engine/CMakeLists.txt`) | `engine/src/**` | PUBLIC `engine/include` (`"engine/..."`), `engine/third_party/include` (`"external/json.hpp"`, vendored nlohmann::json) | PUBLIC `ENGINE_DEBUG` (Debug), because `Logger.h` tests it | PUBLIC SFML Graphics/Window/System; PUBLIC `cxx_std_20` |
| `PokemonProject` (exe, root) | `src/main.cpp`, `src/game/**` | PRIVATE `include` (`"game/..."`) | PRIVATE `PROJECT_ROOT` (`AssetPaths.h`, `main.cpp`'s log path) | `engine`, SFML |

```
engine/{CMakeLists.txt, include/engine/…, src/…, third_party/include/external/json.hpp}
include/game/…   src/game/…   src/main.cpp   tools/check_engine_boundary.cmake
```

- The engine's include path doesn't contain `game/`, so an engine→game include fails to compile.
- `check_engine_boundary` (custom target, `ALL`; `PokemonProject` depends on it) runs
  `tools/check_engine_boundary.cmake`. It scans `engine/include` and `engine/src` for `#include "game/`,
  `#include "../`, `GameConstants` and `AssetPaths`, prints `file:line` for each hit, and fails the build.
  To run it standalone (CI): `cmake -P tools/check_engine_boundary.cmake`.
- `assets/` is copied into the build dir at configure time. It is not an include directory.
- Build dirs: `build-debug/`, `build-release/` (Ninja). No test target exists.

## 2. Application lifecycle

```
main()                               src/main.cpp
 └─ Logger::AddSink(FileSink)       → game.log
 └─ try {
      PokemonGame game;              src/game/core/PokemonGame.cpp   (IGame; owns EventQueue<GameEvent>)
      Application app(game);         engine/src/core/Application.cpp
      app.Run();
    } catch → LOG_FATAL, return 1
```

`game` is declared before `app`, so it outlives `app` and every state (states hold a `GameContext`
that references `game.events_`). `Application` uses `IGame` only during construction:

1. `config_ = game.Config()`: window, frame cap, tile size and `tileSheetPath` (from `GameConstants`/`AssetPaths`).
2. `assets_`: engine sections (ctor), then `game.RegisterAssets` (→ `GameAssets::registerAndLoad`), then `finalize()`.
3. `renderSystem_`: `SFMLRenderer` (opens the window) + `TileAtlas` on `config_.tileSheetPath`.
4. `states_.Push(game.CreateInitialState(EngineServices{input_, assets_, states_, clock_}))`. `PokemonGame` wraps
   the services in a `GameContext` with its event queue and returns `StateFactory::MakeGameplay`.

`Application` owns, in declaration order (so destruction is reverse):

| Member | Type |
|---|---|
| `config_` | `EngineConfig` |
| `assets_` | `AssetDatabase` |
| `input_` | `InputManager` |
| `states_` | `StateMachine<IGameState>` |
| `renderSystem_` | `unique_ptr<RenderSystem>` → `SFMLRenderer` |
| `wallClock_`, `clock_` | `sf::Clock`, `GameClock` |

Frame loop (`Application::Run`):

1. `clock_.BeginFrame(dt)`; `Logger::SetFrameNumber`.
2. Pump `RenderSystem::pollEvent()` → `InputManager::ProcessEvent`; exit on `ShouldQuit()`.
3. `input_.PollEvents()` (key edge state).
4. `states_.Update(dt)`. Top-down until a state `BlocksUpdateBelow()`, then pending
   push/pop/replace ops are applied.
5. `states_.Render(renderSystem, dt)`. Collects states top-down until
   `BlocksRenderBelow()`, renders them bottom-up between `beginFrame()`/`endFrame()`.
6. `clock_.EndFrame()`.

Variable timestep only. `GameClock` has a fixed-step accumulator, but nothing consumes it (see §6, item 1).

## 3. Subsystems (current)

### Engine (`engine/include/engine`, `engine/src`)

| Area | Key types | Notes |
|---|---|---|
| ECS | `Registry`, `ComponentPool<T>`, `EntityID`, `EntityFactory` (core archetype fields + game-added `FieldBuilder`s) | See ECS doc. |
| Core components | `ecs/components/`: Position, Velocity, Direction, SpriteAsset, SpriteFrame, Animation, Collision, Camera | Moved from the game in step 3. `math/AABB.h` holds `AABB`. |
| Core systems | `ecs/systems/`: `VelocityIntegrationSystem::update<Exclude...>`, `DirectionSystem`, `CameraSystem` (clamps to a world-bounds `sf::FloatRect`), `AnimationSystem` (clip playback + packed strips, pluggable `ClipResolver`) | Moved in steps 3–4. |
| State | `IGameState`, `StateMachine<State>` | Deferred stack ops. Depends on `RenderSystem`. |
| Events | `EventQueue<T>` | Generic; `T` is a `std::variant`, drained with `std::visit`. |
| Services | `EngineServices` (`services/EngineServices.h`) | Non-templated reference bundle: `input`, `const assets`, `states`, `clock`. The game wraps it in `GameContext`. |
| Input | `InputManager`, `KeyBindings<Ctx>`, `ICommand<Ctx>` | Raw key state + per-state command binding. |
| Render | `RenderSystem`, `IRenderer`, `SFMLRenderer`, `TileAtlas`, `CameraView`, `RenderLayer` | Queue sorted by (layer, z). `RenderSystem` doesn't know about the camera; it receives a `CameraView`. |
| Assets | `AssetDatabase` (`registerSection<T>`, `find<T>`), `ComponentAssetRepository<T>`, `IMetadataSource`/`JsonMetadataSource`, Render/Collision/Animation/Archetype metadata | See resource doc. |
| Core | `Application`, `IGame`, `EngineConfig` (`core/`) | `Application` owns the subsystems and the loop; the game plugs in through `IGame` (config, asset registration, first state). See §2. |
| Infra | `Logger` + sinks, `GameClock`, `Result<T,E>`, `Assert`, exceptions | Generic. |

### Game (`include/game`, `src/game`)

| Area | Key types |
|---|---|
| Core | `PokemonGame` (`IGame`: engine config, `GameAssets` registration, first state; owns `EventQueue<GameEvent>`). `GameContext`: `EngineServices engine` (by value) + `EventQueue<GameEvent>& events`; passed by value to states, `StateFactory::Make*` and `InteractionManager` |
| States | `GameplayState`, `PauseState`, `InventoryState`, `DialogueState`, `StateFactory`, `GameplayCommands`, `MenuInput` |
| Gameplay | `GameController` (owns the game `EntityFactory`, `World` + player id; runs per-frame system order) |
| World | `World` (owns `Registry` + active `Map`), `Map`, `Tile`, `MapLoader` |
| Factories | `makeGameEntityFactory` (registers the `interaction` and `pmdAnimation` field builders), `makePlayer`, `makeWildPokemon` |
| ECS components/systems | movement rules (`MovementSystem`, `MovementState`, `MovementMode`, ...), collision queries, `MovementAnimationSystem` (clip choice), `PmdClipResolver`, text/floating text, interaction, inventory, npc AI, player, `tbd/` (health, lifetime) |
| Events | `GameEvent` variant, `GameplayEventHandler` |
| UI | `UISystem`, `Panel`, `UILayout*`, `UIFont`, `DialogueBoxData` |
| Assets | `GameAssets::registerAndLoad` (Item/PMD/Interaction sections + file list), `AssetPaths`, `game/assets/metadata` |
| Config | `GameConstants` (tile size, resolution, FPS, speeds) |

## 4. Engine → game dependency violations (verified)

Since step 5 no engine file includes a game header. Since step 8 this is enforced: the `engine` target can't see
`include/game`, and `check_engine_boundary` fails the build on game includes, `../` includes or game names (§1).
The engine files below used to include game headers or encode RPG concepts:

| Engine file | Depends on |
|---|---|
| ~~`render/SFMLRenderer`, `render/RenderSystem`, `render/atlases/Atlas.h`, `assets/metadata/RenderAssetMetadata`~~ | ~~`GameConstants`~~ (resolved in step 2: `EngineConfig`) |
| ~~`assets/metadata/CollisionData.h`~~ | ~~`MovementMode`~~ (resolved in step 3: `movementFlags` removed; it was never parsed) |
| ~~`assets/metadata/DirectionNaming.h`, `PmdDirectionOrder.h`~~ | ~~game `Direction`, `MovementState`~~ (resolved in step 3: `Direction` is engine; `toString(MovementState)` moved to the game) |
| ~~`ecs/EntityFactory.cpp`, `assets/metadata/ArchetypeDefinition`~~ | ~~`InteractableComponent`, `InteractionAssetMetadata`, `interaction`/`pmdAnimation` fields~~ (resolved in step 5: game-registered field builders) |
| ~~`assets/AssetDatabase.*`, `AssetPaths.h`, `ItemMetadata`, `PmdAnimationSetMetadata`, `InteractionAssetMetadata`~~ | ~~game files and RPG metadata~~ (resolved in step 4: generic `AssetDatabase`; the rest moved to `game/assets`) |

~~`Game` (`include/Game.h`, `src/Game.cpp`) mixed the application shell with game bootstrap
(`GameEvent`, `StateFactory`, tile sheet path).~~ (resolved in step 7: engine `Application` + game `PokemonGame`)

## 5. Target architecture

Decisions (agreed):
1. The engine becomes a **separate static library** CMake target. Only its own headers
   (`engine/include`) and vendored json (`engine/third_party/include`) are public, so an engine→game include
   fails to compile. ✅ (step 8)
2. **Generic components and systems move into the engine.** RPG ones stay in the game.
3. **The game registers its own asset repositories and files.** The engine's `AssetDatabase`
   becomes a generic, type-keyed container.

### 5.1 Layering

```
┌──────────────────────────────────────────────┐
│ PokemonProject (exe)                         │
│  main.cpp, game bootstrap, RPG states,       │
│  RPG components/systems, World/Map, UI,      │
│  GameEvent, game asset registration          │
└───────────────────────┬──────────────────────┘
                        │ links (PUBLIC headers only)
┌───────────────────────▼──────────────────────┐
│ engine (static lib)                          │
│  core: Application, EngineConfig, GameClock  │
│  ecs, state, events, input, render, assets,  │
│  logging, utility, core components/systems   │
└───────────────────────┬──────────────────────┘
                        │
                  SFML 3.1, nlohmann::json
```

Rule: `engine/**` may include only `engine/**`, `external/**`, SFML, and the standard library.
Enforced by the compiler (include paths) and by `tools/check_engine_boundary.cmake` (§1).

### 5.2 Ownership by layer

| Concern | Engine | Game |
|---|---|---|
| App shell / main loop | `Application` (window, loop, clock, input, state stack, render) ✅ | `PokemonGame : IGame` bootstrap: config, registers assets, creates first state ✅; `main.cpp`: log sinks, exception boundary |
| Config | `EngineConfig { title, width, height, frameRate, pixelsPerUnit }` passed at startup | `GameConstants` (gameplay tuning only: speeds, tiles visible) |
| ECS | `Registry`, pools, `EntityID`, `EntityFactory` (generic archetype→component wiring) | registers RPG field builders (`interaction`, `pmdAnimation`) ✅ |
| Core components | Position, Velocity, Direction, SpriteAsset, SpriteFrame, Animation, Collision/AABB, Camera | Inventory, WorldItem, Interactable, WanderAI, WildSpawn, TileRestriction, PlayerControl, FreeMovement, MovementCapability, MovementState, Health, FloatingText |
| Core systems | VelocityIntegration, Direction, Animation (clip playback), Camera (follow + clamp to bounds) | Movement rules, CreatureAI, Interaction, ItemPickup, Inventory, MovementAnimation, FloatingText, Lifetime |
| Assets | generic `AssetDatabase` (register section→repository), Render/Collision/Animation/Archetype metadata, `IMetadataSource` | Item, PMD animation, Interaction metadata; file list; `AssetPaths` |
| Events | `EventQueue<T>` | `GameEvent` variant + handlers |
| Services | `EngineServices` (non-templated: input, const assets, states, clock) ✅ | `GameContext` = `EngineServices` + game event queue, injected into its states ✅ |
| World/Map | none (no tilemap abstraction yet) | `World`, `Map`, `Tile`, `MapLoader` |
| UI | text/rect submission in `RenderSystem` | panels, layouts, dialogue, menus |

Classification notes:
- `MovementMode` (Walking/Surf/etc.) and `MovementState` (Idle/Walking/Sprinting/Jumping) are
  RPG movement rules. They stay in the game. Engine `CollisionData` drops `movementFlags`, and the
  game keeps traversal rules in its own collision metadata or a component.
- `Direction` (8-way enum) is generic and moves to the engine. `DirectionNaming`'s
  `toString(MovementState)` stays in the game.
- `Camera` needs a world-bounds rectangle in place of `const Map&`, so the engine system
  has no map dependency.
- A tilemap layer is **not** promoted to the engine yet: only one game uses it.
  `RenderSystem::submitTile` stays, but takes the tile size from `EngineConfig`.

### 5.3 Services without templating on game events

*(Done in step 6.)* The old `GameServices<TEvent>` forced every state API to know the game's event
type. Now the engine's `EngineServices` holds only engine services, and the game wraps it:

```cpp
struct GameContext {            // game layer: include/game/core/GameContext.h
    EngineServices engine;      // by value: it is only references, so a context built from a temporary can't dangle
    EventQueue<GameEvent>& events;
};
```

States are constructed by the game, so the engine never sees `GameEvent`. `assets` is
`const AssetDatabase&`: only the bootstrap (`GameAssets::registerAndLoad`) mutates the database.

## 6. Prioritized findings

### Verified defects / correctness issues
0. ~~**`.gitignore` hides engine source.**~~ *(fixed: rule is now `/assets/`)* The `assets/` rule also matches `include/engine/assets/` and
   `src/engine/assets/`: none of those 28 files are tracked by git. Root-anchoring it (`/assets/`) would
   fix it, but it changes what's ignored, so it needs the owner's decision.
1. **Fixed-step accumulator is never consumed.** `GameClock::accumulator_` grows every frame
   because `Application::Run` never calls `ShouldRunFixedUpdate/ConsumeFixedStep`, so
   `InterpolationAlpha` is meaningless. Harmless today because nothing reads it.
2. ~~**Per-frame INFO log spam.**~~ *(fixed in step 1; `TileAtlas::getTileSprite` was also logging per tile per frame)* `GameplayState::Update` logs `"Updating State"` at INFO every frame
   to `game.log`, and `Registry::create/destroy` log at INFO per entity.
3. **Tile spritesheet loaded twice.** `Atlas` loads it into its own `sf::Texture`
   (`getTileTexture()` has no callers), and `SFMLRenderer` loads it again into its path cache when tiles draw.
4. ~~**Duplicate source in CMake.**~~ *(fixed in step 1)* `AnimationAssetMetadata.cpp` is listed twice.

### Architectural debt
5. ~~Engine→game includes (§4), the blocker for reuse.~~ *(fixed in step 5)*
6. `StateMachine` depends on concrete `RenderSystem` (fine within the engine, but `Render` and
   `beginFrame/endFrame` are coupled into the state stack).
7. ~~`AssetDatabase` ctor hardcodes game files.~~ *(fixed in step 4: the game registers sections and loads files)*
8. ~~`CameraSystem` header is in `game/ecs/tbd/`, but its `.cpp` is in `game/gameplay/`.~~ *(fixed in step 3: both are in
   `engine/ecs/systems/`)*
9. ~~Dead code: `TileRepository`.~~ *(deleted after the `.gitignore` fix)*
   *`Entity.h`, duplicate `CameraComponent.h` and `Atlas::loadRegion/findRegion` removed in step 1.*
10. Components inherit `Component` (virtual dtor), which adds a vtable pointer to every component even though
    `Registry` stores them by value in typed pools.

### Risks
11. `UIFont::GetShared` caches fonts in a function-local static. They're destroyed after `main` returns,
    and failures are cached as empty fonts.
12. No automated tests. Refactors are verified only by building and playing.
13. `RenderSystem` always builds a `TileAtlas` from `EngineConfig::tileSheetPath`. A game without grid tiles
    would have to pass an empty path, and that would log a texture load error. Tiles aren't optional yet (see also #3).

## 7. Migration plan

Each step builds and runs on its own. Steps marked ⚑ change public APIs; confirm before starting.

1. ✅ **Hygiene (no behavior change).** Remove the duplicate CMake entry. Delete dead `Entity.h` / `TileRepository` /
   duplicate `CameraComponent.h`. Downgrade per-frame/per-entity logs to TRACE.
2. ✅ **EngineConfig.** Introduce `engine/core/EngineConfig.h`. Pass it to `SFMLRenderer`,
   `RenderSystem`, `TileAtlas`/`Atlas`, and the render metadata parser in place of `GameConstants`. Window title
   comes from config. `GameConstants` keeps only gameplay tuning.
3. ✅ **Move core components/systems to the engine** (Position, Velocity, Direction, SpriteAsset,
   SpriteFrame, Animation, Collision, `math/AABB`, Camera + `CameraSystem` with a bounds rect, VelocityIntegration
   with an `Exclude...` list, Direction). Split `DirectionNaming`. Stripped `movementFlags` from engine `CollisionData`;
   when the game needs traversal rules (Water/Surfing), it registers its own tile metadata (step 4) and sets
   `Tile::movementFlags_`. `SpriteFrameComponent::sourceTileSize` defaults to 0 and `CameraComponent`'s view size
   to 0×0; creators set them. **`AnimationSystem` deferred** to step 4: it resolves PMD clips (game content).
4. ✅ ⚑ **Generic AssetDatabase.** `registerSection<TMetadata>(name[, parser][, FileDefaults])`, `loadFile`,
   `finalize`, `find<TMetadata>(id)` / `repository<TMetadata>()`; repositories keyed by `type_index`, raw JSON
   released after `finalize`. The engine registers Render/Collision/Animation/archetypes;
   `GameAssets::registerAndLoad` registers Item/PMD/Interaction and loads the file list. Item/PMD/Interaction
   metadata, `PmdDirectionOrder` and `AssetPaths` moved to `game/assets`. `findRender/Collision/Animation/Archetype`
   stay as wrappers; the game-type `findX` helpers became `find<T>`. `AnimationSystem` split: engine playback +
   packed strips, game `PmdClipResolver`.
5. ✅ ⚑ **Extensible EntityFactory.** `EntityFactory` is a class built on an `AssetDatabase`; the engine wires
   Position/Sprite/Collision/Animation and the game adds `FieldBuilder`s with `addFieldBuilder(field, build)`.
   `ArchetypeDefinition` keeps `render`/`collision`/`animation` typed and every other string field in `fields`.
   `makeGameEntityFactory` registers `interaction` and `pmdAnimation`; `GameController` owns the factory and
   passes it to `World`/`MapLoader`, `makePlayer` and `makeWildPokemon`.
6. ✅ ⚑ **Services.** `GameServices<T>` deleted. Engine `EngineServices {input, const assets, states, clock}`;
   game `GameContext {EngineServices engine; EventQueue<GameEvent>& events}` in `game/core`, passed by value to
   the states, `StateFactory::Make*` and `InteractionManager`. `GameplayEventHandler` now takes `const AssetDatabase&`.
7. ✅ ⚑ **Application split.** `Game` deleted. Engine `Application(IGame&)` (`engine/core`) owns config, assets,
   input, state stack, render system and clocks, and runs the loop. It calls `IGame::Config()`, `RegisterAssets()`
   (then `finalize()`, which moved out of `GameAssets`) and `CreateInitialState(EngineServices)`. The tile sheet path
   is `EngineConfig::tileSheetPath`. Game `PokemonGame : IGame` (`game/core`) owns `EventQueue<GameEvent>`. `main.cpp`
   keeps the log sink and exception boundary and declares `PokemonGame` before `Application` so it outlives the states.
8. ✅ **CMake split.** Engine moved with `git mv` into a self-contained `engine/` folder (`include/engine` →
   `engine/include/engine`, `src/engine` → `engine/src`, `include/external/json.hpp` →
   `engine/third_party/include/external/json.hpp`). `#include` spellings are unchanged. `engine` static lib (PUBLIC
   includes, PUBLIC `ENGINE_DEBUG`, PUBLIC SFML); the exe keeps `include/` (game only) and PRIVATE `PROJECT_ROOT`.
   The unused `assets/` include dir was dropped. Boundary check: `tools/check_engine_boundary.cmake` + the
   `check_engine_boundary` target (§1).
9. (Optional) Add a small `engine_tests` target for `Registry`, `StateMachine`, `EventQueue`, `GameClock`.
