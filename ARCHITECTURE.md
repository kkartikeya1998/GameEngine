# Architecture

C++20 / SFML 3.1 2D engine (`engine/`, static library, `namespace engine`) plus two games built on it: an open-world
creature-collecting RPG (`games/pokemon_rpg/`, `namespace pokemon_rpg`) and a one-button flapper
(`games/flappy/`, `namespace flappy`).

This document describes the design the code follows: the refactor (S01–S30), then the asset format (A01–A12), battle
(B01–B12) and experience-and-evolution (E01–E10) plans, then the restructure (R01–R15: layout, namespaces, names and a
few shared abstractions), then height and jumping (H01–H09) and actor state (M01–M07d: action, intent, rules,
locomotion and flying). Then came swarms (W01–W05) and group battles (G01–G09), and trainer battles (T01–T08:
a Pokemon that leads a team). Where a line is marked *Not implemented*, the code doesn't do it. Signatures shown are the current ones. For how the code works in detail, see [docs/01_architecture/](docs/01_architecture/README.md).

| Document | Describes |
|---|---|
| **This file** | Design, layering rules, ownership rules, old code → current design mapping |
| [docs/02_refactor/PLAN.md](docs/02_refactor/PLAN.md) | The step-by-step migration (one session per step) and the general step rules |
| [docs/02_refactor/PROGRESS.md](docs/02_refactor/PROGRESS.md) | The finished refactor: its steps and session log |
| [docs/07_restructure/](docs/07_restructure/README.md) | The finished restructure (R01–R15, R19): its design, plan, progress, and the steps rejected |
| [docs/05_battle/](docs/05_battle/README.md) | The battle system (finished): its design, plan (B01–B12) and progress |
| [docs/06_exp_evo/PROGRESS.md](docs/06_exp_evo/PROGRESS.md) | The finished experience-and-evolution plan (E01–E10) |
| [docs/10_height/](docs/10_height/README.md) | Height and jumping (finished): z, the floor, the jump, shadows, the dodge (H01–H09) |
| [docs/11_actor_state/](docs/11_actor_state/README.md) | Actor state (finished): action, intent, rules, hurt, locomotion and flying (M01–M07d); merging the branch |
| [docs/12_swarm/](docs/12_swarm/README.md) | Swarms (finished): wild Pokemon that stay together, with or without a leader (W01–W05) |
| [docs/13_group_battle/](docs/13_group_battle/README.md) | Group battles (finished): a swarm fights the player together, and the HUD shows everyone's HP, and a circle the battle's area (G01–G09) |
| [docs/14_trainer_battle/](docs/14_trainer_battle/README.md) | Trainer battles: a Pokemon leads a team and fights with it in a closed field on the map, in phases inside the session, open to a separate battlefield later (T01–T08) |
| [docs/15_move_effects/](docs/15_move_effects/README.md) | Art for the moves: how the PVFX Foundry pack is built, how it fits the animation format, what each kind of effect needs; Surf has its art (step 1) |
| [docs/16_battle_state/](docs/16_battle_state/README.md) | Battle state (finished): a battle gets a state of its own above `GameplayState`, which goes on running the world (BS01–BS07) |
| [docs/17_effect_improvements/](docs/17_effect_improvements/README.md) | Effect improvements (finished): the splash on the target, a flash, a camera shake, popups, Surf as a thin wave, drops that bounce (EI01–EI08) |
| [docs/18_state_cleanup/](docs/18_state_cleanup/README.md) | State cleanup (finished): each state gets only what it uses, one table says when a system runs, exploration gets a state of its own (SC01–SC05) |
| [docs/21_physics/](docs/21_physics/README.md) | Physics toolkit (finished): why the engine gets a toolkit and not a physics engine, and the plan for `engine/physics` (PH01–PH07), with Mover as the likely next change |
| [docs/22_mover/](docs/22_mover/README.md) | Mover (running): one function in the engine that slides a step along what blocks it, one place for "is this step free?", and knockback (MV01–MV04) |
| [docs/04_assets/PROGRESS.md](docs/04_assets/PROGRESS.md) | The finished asset format plan (A01–A12): steps done, session log |
| [docs/02_refactor/DECISIONS.md](docs/02_refactor/DECISIONS.md) | Design decisions (D1–D195), open questions for the owner |
| [docs/01_architecture/](docs/01_architecture/README.md) | The code **as it is**, module by module, with diagrams |

The version of this file before the restructure is in git history at `ec76273`; the one before the refactor
(engine/game split, steps 1–8) at `1c2d215`.

---

## 1. Design principles

1. **The engine owns mechanisms. The game owns policy.** The engine never names a game concept (`check_engine_boundary`).
2. **Lifetimes follow from ownership, not from declaration order.** If A holds a reference to B, then A's owner
   also owns B, or B's owner is strictly longer-lived *by type* (for example `Application` owns the game).
3. **An object that exists is usable.** No two-phase "construct, then `onEnter` makes it valid". Nullable session
   members are replaced by objects that are complete once constructed (RAII).
4. **Dependencies point one way.** Each game layer may include only the layers below it (§3). Include
   cycles fail the build.
5. **Facts and commands are different things.** Events report something that already happened and can have any
   number of subscribers. Commands ask for something to happen, have exactly one handler, and can fail (§6).
6. **Content is validated once, at load time.** Bad data stops startup with a `file:id: message` list. It never
   hangs or crashes mid-frame.
7. **One source of truth for every number.** Tile size, resolution, fixed step and RNG seed are each defined in
   exactly one place and injected.
8. **Open for extension.** New interaction steps, item effects, asset kinds, systems and events are added by
   registering them, without editing a central `switch`/`visit`.

---

## 2. Repository and build

### 2.1 Layout (R01–R04, D71)

Every project has the same shape: public headers under `include/<name>/<module or layer>/`, sources under
`src/<module or layer>/`, its tests, its own `CMakeLists.txt`, and (games) `app/main.cpp`, its content and a layer table.

```mermaid
flowchart LR
    subgraph root["repo root"]
        R["CMakeLists.txt: options, FetchContent (SFML 3.1, doctest), the checks, add_subdirectory × 3"]
        CM["cmake/: ProjectHelpers.cmake, doctest_main.cpp"]
        TL["tools/: check_engine_boundary.cmake, check_layers.cmake"]
        subgraph engine["engine/"]
            E1["include/engine/&lt;module&gt;/ · src/&lt;module&gt;/ · third_party/"]
            E2["tests/ (+ support/: TempFolder.h, HeadlessRenderer.h)"]
        end
        subgraph games["games/"]
            subgraph rpg["pokemon_rpg/"]
                P1["include/pokemon_rpg/&lt;layer&gt;/ · src/&lt;layer&gt;/ · app/main.cpp · layers.cmake"]
                P2["tests/ (+ fixtures/) · assets/ · maps/ (Tiled) · scripts/ (importers)"]
            end
            subgraph fl["flappy/"]
                F1["include/flappy/&lt;layer&gt;/ · src/&lt;layer&gt;/ · app/main.cpp · layers.cmake"]
                F2["tests/ · assets/"]
            end
        end
        D["docs/: architecture/ (as it is), plans, assets/FORMAT.md, pokemon_rpg/design/, archive/"]
    end
```

### 2.2 Targets

| Target | Kind | Contents |
|---|---|---|
| `engine` | static lib | `engine/src/**`. PUBLIC `engine/include`, `engine/third_party/include`, SFML, `ENGINE_DEBUG` (Debug) |
| `pokemon_rpg` | static lib | `games/pokemon_rpg/src/**`. PUBLIC `games/pokemon_rpg/include/` (`"pokemon_rpg/..."`). Links `engine` |
| `PokemonRPG` | executable | `games/pokemon_rpg/app/main.cpp`. Links `pokemon_rpg`; built into the build root |
| `flappy`, `Flappy` | static lib, executable | The same for `games/flappy/` (`"flappy/..."`) |
| `engine_tests` | doctest + CTest | `engine/tests/*.cpp` (defined in `engine/tests/CMakeLists.txt`) |
| `pokemon_rpg_tests`, `flappy_tests` | doctest + CTest | `games/<game>/tests/*.cpp`; the RPG's fixtures under `games/pokemon_rpg/tests/fixtures/` |
| `engine_test_support` | interface lib | `engine/tests/support/`: `TempFolder.h`, `HeadlessRenderer.h` (R15). Linked by all three test executables |
| `registry_death_test`, `registry_each_guard_death_test` (Debug), `ecs_benchmark` | executables | `engine/tests/` |
| `check_engine_boundary` | custom, `ALL` | `tools/check_engine_boundary.cmake` (§3.3) |
| `check_layers`, `check_flappy_layers` | custom, `ALL` | `tools/check_layers.cmake -DGAME=<game>`, table in `games/<game>/layers.cmake` (§3.2) |
| `copy_assets`, `copy_flappy_assets` | build steps | `games/pokemon_rpg/assets/` → `<exe dir>/assets`; `games/flappy/assets/` → `<exe dir>/flappy_assets` (plus the RPG's UI font) |

`cmake/ProjectHelpers.cmake` holds what the targets share: `project_warnings` (`-Wall -Wextra`, used by the test,
death-test and benchmark executables), `project_static_runtime`, `add_project_tests` (a doctest executable with the
shared `cmake/doctest_main.cpp`, registered with CTest as `<target>: <case>`) and `copy_assets_next_to`.
Build dirs: `build-debug/`, `build-release/` (Ninja). Source files are listed explicitly in CMake (no globbing).

---

## 3. Layers and names

### 3.1 Overview

```mermaid
flowchart TB
    subgraph EXE["PokemonRPG (exe)"]
        MAIN["app/main.cpp: LaunchOptions, log sink, exception boundary,<br/>Application(make_unique&lt;PokemonGame&gt;(assetRoot))"]
    end
    subgraph GAME["pokemon_rpg (static lib)"]
        APP["app/ — PokemonGame (IGame), LaunchOptions"]
        PRES["state/ + ui/ — screens, GameplayRenderer, BattleHudRenderer, FeedbackPopups, menus, adapters (StateStackPresenter)"]
        SESS["session/ — GameSession, schedule, scenes"]
        DOM["domain/ — services, directors, handler tables, ports"]
        ECS["ecs/ — RPG components + pure systems"]
        WORLD["world/ — World, Map, Tile, Traversal, navigation port"]
        CONTENT["content/ — metadata types, parsers, validators, registration"]
        EVENTS["events/ — fact structs, one header per area"]
        CORE["core/ — GameConfig, ContentManifest, GameContext"]
    end
    subgraph ENGINE["engine (static lib)"]
        E["core · state · time · services · ecs · events · physics · assets · render · resources · input · logging · math · utility"]
    end
    MAIN --> APP
    APP --> PRES --> SESS --> DOM --> ECS --> WORLD --> CONTENT
    DOM --> EVENTS
    SESS --> EVENTS
    ECS --> EVENTS
    CONTENT --> CORE
    EVENTS --> CORE
    GAME ==> ENGINE
```

Flappy has the same shape without `world` and `ui`: `core ← events ← content ← ecs ← domain ← session ← state ← app`
([flappy](docs/01_architecture/modules/flappy.md)). Neither game includes the other; the engine is their only shared code.

### 3.2 Game include rules (enforced by `check_layers`)

A directory may include **only** the listed game directories, plus `engine/**`, SFML, `external/**` and the
standard library.

| Layer (`games/pokemon_rpg/include/pokemon_rpg/<dir>`, `games/pokemon_rpg/src/<dir>`) | May include |
|---|---|
| `core` | none |
| `events` | `core` |
| `content` | `core` |
| `world` | `core`, `content` |
| `ecs` | `core`, `content`, `world`, `events` |
| `domain` | `core`, `content`, `world`, `ecs`, `events` |
| `session` | `core`, `content`, `world`, `ecs`, `events`, `domain` |
| `state`, `ui` | everything except `app` (and each other) |
| `app` | everything |

`check_layers` also fails a file in a folder the table doesn't list, a `../` include, an include of the other game,
and a header that doesn't open the game's namespace or has a `using namespace`.

Rules of thumb:
- **`ecs` systems are pure.** They take `Registry&` plus explicit inputs, and they don't push states or open files.
  Their bodies are in `.cpp` files; only templates and small kernels stay inline (R07).
- **`domain` talks to the outside through ports**, which are interfaces declared in `domain` (`IInteractionPresenter`,
  `IEvolutionPresenter`). The `state` layer implements them (adapters).
- **`world` knows nothing about entities.** Spawning is done by `session/SceneSpawner`.

### 3.3 Engine module rules

`engine/**` may include only `engine/**`, `external/**`, SFML and the standard library. SFML is **private to the
engine's implementation** for render and input (S24, S25). Public engine headers expose engine value types (`Color`,
`IntRect`, `Vec2f`, `TextureHandle`, `FontHandle`, `Key`, `WindowEvent`). `check_engine_boundary` fails the build on
a `pokemon_rpg/` or `flappy/` include, a `../` include, a game name (even in a comment), SFML in a public render,
ecs, assets, resources, math, input or physics header, and an engine header that doesn't open `namespace engine` or has a
`using namespace`. The engine's tests are checked too.

`engine/physics` (D234) is a toolkit of functions, value types and the `SpatialIndex` (D238): no world and no rules of a game, and it moves nothing by itself (D236). `Slide::move` works out one step from the caller's own "is it free?" (D239). It includes
only `engine/ecs`, `engine/math` and `engine/utility`, and nothing else in the engine includes it. How high somebody is
is always handed in (D235). Its page: [engine-physics](docs/01_architecture/modules/engine-physics.md).

### 3.4 Namespaces and names (R05, R06; D72, D73)

- **Namespaces.** `engine`, `pokemon_rpg`, `flappy`; internals a header has to show in `engine::detail` (the assert's
  `fail`, the event bus's channels). No namespace per layer: the folder says the layer. The "namespace as module"
  systems (`MovementSystem::update`) are nested inside the project namespace.
- **How a game uses engine names.** Headers qualify them (`engine::Registry&`) and forward-declare as
  `namespace engine { class Registry; }` before the game's namespace; a `.cpp` file lists what it uses as
  `using engine::X;` inside the game's namespace (`namespace SortKey = engine::SortKey;` for a namespace). Never
  `using namespace` in a header. `main()` is global (`using pokemon_rpg::PokemonGame;`).
- **Names.** Types `PascalCase`; functions and methods `camelCase` (one exception: `Result::Ok`/`Err`); members `name_`.
  `XSystem` only for what runs each frame on the registry; `XQuery`/`XRules` or a plain noun for the rest
  (`CollisionQuery`, `InventoryRules`, `ItemPickup`); factories `makeX`. File names follow their types.

---

## 4. Engine

### 4.1 Application and the game hooks

```cpp
struct FrameTime {                 // engine/time/FrameTime.h
    double   dt;                   // variable, clamped (0.25 s), scaled
    double   fixedDt;              // 1/60 s for the RPG (EngineConfig::fixedHz)
    int      fixedSteps;           // steps to run this frame, capped (EngineConfig::maxFixedSteps)
    double   alpha;                // leftover fraction of a fixed step, in [0,1). Not implemented: nothing interpolates with it
    double   total;                // scaled total time
    uint64_t frame;
};

class IGame {                      // engine/core/IGame.h
public:
    virtual ~IGame() = default;
    virtual EngineConfig config() const = 0;
    virtual void registerAssets(AssetDatabase&) = 0;
    virtual std::unique_ptr<IGameState> createInitialState(EngineServices) = 0;
    virtual void onFrameEnd(const FrameTime&) {}   // after the states update, before they render
    virtual void onShutdown() {}                    // after the stack is drained
};

// engine/core/Application.h (R15)
using RendererFactory = std::function<std::unique_ptr<IRenderer>(const EngineConfig&, ResourceCache&)>;
std::unique_ptr<IRenderer> makeSfmlRenderer(const EngineConfig&, ResourceCache&);   // opens the window

class Application {
public:
    explicit Application(std::unique_ptr<IGame> game, RendererFactory makeRenderer = makeSfmlRenderer);
    int run();                     // returns the exit code; orderly shutdown
};
```

Frame loop:

```mermaid
flowchart LR
    A["clock.beginFrame → FrameTime"] --> B["pump the backend's window events → Input"]
    B --> C{"quit or closed?"}
    C -->|no| D["states.update(ft)<br/>top-down until blocksUpdateBelow;<br/>apply pending ops"]
    D --> E["game.onFrameEnd(ft)<br/>(game dispatches its EventBus)"]
    E --> F["states.render(render, ft)"]
    F --> A
    C -->|yes| S["Shutdown: states.clear() → onExit on each (top→bottom)<br/>→ game.onShutdown() → subsystems destroyed"]
```

Ownership: `Application` owns, in declaration order: `game_` (`unique_ptr<IGame>`), `config_`, `assets_`,
`resources_`, `input_`, `states_`, `window_` (a raw pointer to the backend, owned by the render system),
`renderSystem_`, the wall clock and `clock_`. The game is declared first, so it outlives every state. That guarantee
comes from the type, not from `main`.

The backend comes from the `RendererFactory`, called once in the constructor after the `ResourceCache` exists; a null
backend is an `EngineException`. Neither game's `main` passes one, so both get `makeSfmlRenderer`. Tests pass
`engine::headless(run)` (`engine/tests/support/HeadlessRenderer.h`): a `HeadlessRenderer` draws nothing, counts each
frame's draws, returns scripted `WindowEvent`s per frame and reports itself closed after `HeadlessRun::frames`
frames, so `run()` ends as it does when the window closes (no separate `runFrames`).

### 4.2 System scheduler (S08)

```cpp
enum class Stage : uint8_t { Input, FixedUpdate, Update, PostUpdate, Presentation };

template <class Ctx>
class SystemScheduler {            // engine/ecs/SystemScheduler.h
public:
    using Fn = std::function<void(Ctx&, float dt)>;
    void add(Stage, std::string name, Fn fn);          // runs in insertion order within its stage
    void runFrame(Ctx&, const FrameTime&);             // Input, FixedUpdate × fixedSteps (dt = fixedDt),
                                                       // Update, PostUpdate, Presentation (dt = ft.dt)
    std::vector<std::string_view> order(Stage) const;  // for logging/docs/tests
};
```

Systems are registered through lambdas, one `add` line each, in the session's schedule (no `System` concept and no
descriptors: R08 and R09 were rejected). The engine also provides its generic systems as free functions
(`DirectionSystem`, `VelocityIntegrationSystem`, `AnimationSystem`, `CameraSystem`). A game registers them in the
stage where they belong.

### 4.3 Event bus (S09)

```cpp
class EventBus {                    // engine/events/EventBus.h
public:
    template <class E> [[nodiscard]] Subscription subscribe(std::function<void(const E&)>);
    template <class E> void publish(E event);              // queued, never delivered re-entrantly
    void dispatch(int maxRounds = 4);                      // events published while dispatching are
                                                           // delivered in the next round; rounds are bounded
};
class Subscription { /* RAII: unsubscribes on destruction; move-only */ };

class SubscriptionSet {             // engine/events/SubscriptionSet.h (R11)
public:
    void add(Subscription);         // kept until clear() or destruction
    void clear();                   // not copyable, not movable
};
```

- Type-erased queue per event type. No central `std::variant`, so a new event recompiles only the files that use it.
- An object whose handlers capture `this` keeps its subscriptions in a `SubscriptionSet subs_`, declared last (§7.6):
  `BattleDirector`, `InteractionDirector`, `ProgressionService`, `FeedbackPopups` and Flappy's `FlappySession`.

### 4.4 ECS

| Aspect | Design |
|---|---|
| Storage (S28) | Sparse set per component type: dense `std::vector<T>` + dense entity list + paged sparse index (4096 entries a page), swap-and-pop, generation checked against the dense id (D38). A `T*`/`T&` is invalidated by `add`/`remove` in the same pool, `destroy` of an entity that has a `T`, and `clear`; add/remove on a pool that `each` is walking asserts in Debug |
| Queries (S27) | `registry.each<A, B>([](EntityID, A&, B&) {...})` walks the driver pool's dense id array (+ const overloads). `registry.collect<A,B>()` returns a snapshot `std::vector<EntityID>` for loops that destroy entities (D37). There is no `view` range (no caller needs one) |
| Components (S27) | Plain aggregates. No `Component` base class, no vtable (`ComponentPool` rejects polymorphic types) |
| Handles (S03, S27) | `EntityID{}` == `NullEntity`. `add<T>` asserts `alive(id)` |
| Entity definitions | Prefabs (D41): `PrefabLibrary` (files, `extends`, overrides) over a `ComponentRegistry`, where a component's name, parser, check and spawn function are registered together (D45). The engine registers `sprite`, `animation` and `collider`, the RPG its own in `ecs/GameComponents`. There is no other way to define an entity in content |

### 4.5 Assets and content (S18–S20, asset plan)

```mermaid
flowchart LR
    M["asset files, found by<br/>folder and suffix"] --> L["loadFolder<br/>(one entry per file)"]
    L --> P["parse: T::read (JsonReader)"]
    P --> V["validate: per-type validator<br/>(ranges, sizes)"]
    V --> K["link: string refs → AssetHandle&lt;T&gt;<br/>(cross-section checks)"]
    K --> R["read-only repositories"]
    R --> F["PrefabLibrary: every prefab"]
    F --> S["SceneLibrary: every scene"]
    P -. errors .-> E["AssetLoadException with<br/>every 'file: path: message'"]
    V -. errors .-> E
    K -. errors .-> E
```

```cpp
template <class T> struct AssetHandle { uint32_t index = UINT32_MAX; bool valid() const; };

db.registerFiles<ItemMetadata>("Item", "items", ".item.json", read, validate);  // one file per asset (A06)
db.registerSection<FlappyTuning>("FlappyTuning", parse, validate);               // entries of a file given to loadFile
db.find<T>(id) -> const T*;   db.handle<T>(id) -> AssetHandle<T>;   db.get<T>(handle) -> const T&;

struct ValidationContext {                     // passed to validators
    void error(std::string message);           // prefixed with the file automatically
    template <class T> AssetHandle<T> require(const std::string &id, std::string_view field);
};
```

- **Asset resolver (S20).** `IAssetResolver::resolve("assets://textures/x.png")` maps to an absolute path under
  a single root (`<exe dir>/assets`, else `--assets <dir>` or `POKEMON_ASSETS`, D10). Separators are normalized.
  `AssetDatabase` owns a `FileSystemAssetResolver(EngineConfig::assetRoot)`; image paths are resolved when a file
  is parsed, the font when `game.json` is read. There are no `PROJECT_ROOT` paths at runtime, and the log goes to
  `<exe dir>/game.log` (or `--log`).
- **Files (D42).** The format is [docs/04_assets/FORMAT.md](docs/04_assets/FORMAT.md). `games/pokemon_rpg/assets/game.json`
  names the start scene, the player's prefab and the font (`ContentManifest` in `core/`, read by
  `content/ContentManifestLoader`). Every other file is found by folder and suffix, its path is its id, and names
  starting with `_` are skipped. Scenes are generated from `games/pokemon_rpg/maps/*.tmj` and Pokemon forms from
  their sprite folders, by the importers in `games/pokemon_rpg/scripts/`.
- **Stages.** `AssetDatabase` loads the resources (sheets, tilesets, animation sets, items, interactions, types,
  species, moves). Prefabs and scenes need the finalized database, so `SessionContent::load` loads them after it:
  prefabs, then scenes. Each stage throws one exception with all of its errors.
- **Typed entries.** Interaction steps, item effects and move motions are read by a content-side
  `TypeRegistry<TBase>` (keyed by `"type"`); `TypeRegistry::types()` lists each entry's name and C++ type, so the
  domain's handler tables can be checked against it (§4.8).

### 4.6 Render and resources (S23–S26)

- **`ResourceCache`** (engine, owned by `Application`, exposed via `EngineServices::resources`). It loads
  textures and fonts once and returns `TextureHandle` and `FontHandle`, with a placeholder on failure. It also
  measures text (`textWidth`).
- **`RenderSystem`** accepts plain-data draw commands that use engine types and handles. Each command carries a 64-bit
  sort key `(pass | layer | z | texture)`, so draws sort without moving strings or `sf::Text`. It draws to an
  `IRenderer`: `SFMLRenderer` (engine-private, the only file that turns commands into SFML calls) or, in tests,
  `HeadlessRenderer`.
- **Culling.** World-space sprites outside the camera rectangle (plus one tile) are dropped. Tiles are
  submitted only for the visible tile range (`Culling::visibleTiles`, ± 1 tile). Debug builds log the
  submitted/culled counts every 5 s (D36).
- There is no engine render-pass interface: each game's state submits its frame itself (the RPG through
  `GameplayRenderer`, §5.6; Flappy in `PlayState::render`).

### 4.7 Input (S25)

- `InputManager` builds key state from **window events** (`KeyPressed`/`KeyReleased`, `FocusLost` clears
  state), so it is focus-aware and doesn't miss taps. Engine `Key` enum and `WindowEvent` (`engine/input/`);
  the backend translates SFML's events (`IRenderer::pollEvent`), and `Application` pumps them each frame
  (`beginFrame`, then `handleEvent` per event). A tap within one frame is pressed and down for that frame (D35).
- `KeyBindings<Ctx>` binds keys to `ICommand<Ctx>`s. All keys, including Pause and Inventory, are bindings, so every
  key can be rebound.
- `sf::Event` doesn't appear in any public engine header.

### 4.8 Shared helpers (R10, R11)

Patterns that each game used to write out several times, now one engine type each (`engine/utility/`):

```cpp
class LifetimeToken {              // a member of the object whose `this` the callbacks capture, declared last
public:
    template <class Fn> auto guard(Fn fn) const;   // a callable that calls fn while the token exists, then nothing
    Watch watch() const;                           // copyable; expired() once the token is gone
};

class Random {                     // seeded std::mt19937; not copyable; each game owns one
public:
    explicit Random(std::uint32_t seed);
    int range(int lo, int hi);     // inclusive
    bool chance(int in);           // 1 in `in`
    float uniform(float lo, float hi);
};

template <class TBase, class R, class... Args>    // handlers keyed by the dynamic type of a TBase
class TypeDispatcher {
public:
    template <class T> void add(Handler<T>);        // requires std::derived_from<T, TBase>
    const AnyHandler* find(const TBase&) const;     // exact type, nullptr if none
    std::vector<std::string> missing(const std::vector<std::pair<std::string, std::type_index>>& types) const;
};
```

- **`LifetimeToken`** guards callbacks handed to code that may call them after their owner is gone (a dialogue's
  done callback outliving the session): `BattleDirector`, `InteractionDirector` and `ProgressionService` wrap theirs
  with `token_.guard(...)`; `EvolutionService::token()` gives a `Watch` that `EvolutionState`'s driver and
  `StateStackPresenter` check before each call.
- **`Random`** replaced the two games' copies with the same sequence. The RPG seeds it from `GameConfig::seed`,
  Flappy from `FlappyConfig::seed`.
- **`TypeDispatcher`** is the base of the RPG's `StepHandlers` (`InteractionStep`), `ItemEffectHandlers`
  (`ItemEffect`) and `MoveRunner` (`MoveMotion`), which keep their `withBuiltin…` factories. A test per table asserts
  `missing(registry.types())` is empty for the built-in types. There is no `dispatch`: every caller has to tell a
  missing handler from a result, so they use `find`.

### 4.9 Unchanged engine pieces

`StateMachine` (deferred ops, `clear()`, re-entrant `applyPendingOperations` bounded at 8 rounds), `Logger` and sinks,
`Result<T,E>` (`[[nodiscard]]`), `ENGINE_ASSERT` (active in release), `EngineException` hierarchy.

---

## 5. Game

### 5.1 Bootstrap and context

```cpp
// pokemon_rpg/core/GameContext.h
struct GameContext {
    engine::EngineServices engine;          // input, const assets, states, clock, resources
    engine::EventBus&      events;          // owned by PokemonGame
    const GameConfig&      config;          // tile size, resolution, tuning
    engine::Random&        random;          // seeded from GameConfig::seed
    const ContentManifest& content;         // start scene, UI font
    const SessionContent&  sessionContent;  // prefabs, scenes, player, forms, teams
};
```

`PokemonGame` (`pokemon_rpg/app/`) owns `GameConfig`, the asset root, the `ContentManifest`, `engine::Random`, the
`ComponentRegistry`, the `SessionContent` and the `EventBus`. `Application` owns `PokemonGame`. The game dispatches its
bus in `onFrameEnd`, so events are delivered **every frame, even while an overlay is open**.

### 5.2 Gameplay session

```mermaid
flowchart TD
    GPS["GameplayState (state/)<br/>hosts and ticks the session, debug keys"]
    ES["ExplorationState (state/, D199)<br/>exploration's bindings, overlays"]
    BS["BattleState (state/, D179)<br/>a battle's bindings, aim, overlays"]
    BH["BattleHudRenderer (state/, battle_state BS06)<br/>references only"]
    GPS -->|"swaps with BS: one is on the stack"| ES
    GPS -->|"swaps with ES"| BS
    ES -->|"steers"| GS
    BS -->|"steers"| GS
    BS -->|"value"| BH
    BH -.->|"const GameSession&, per render"| GS
    GR["GameplayRenderer (state/, R12)<br/>references only"]
    FP["FeedbackPopups (state/, R13)<br/>SubscriptionSet"]
    PRES["StateStackPresenter (state/)<br/>implements the ports"]
    GS["GameSession (session/)<br/>constructed ⇒ playable"]
    SC["SessionContent (owned by PokemonGame)<br/>prefabs, scenes, player, forms, teams"]
    W["World: Registry, Map"]
    SP["SpatialIndex (D39)"]
    SCH["SystemScheduler&lt;SessionContext&gt;"]
    SVC["HealthService, InventoryService,<br/>EvolutionService, ProgressionService (domain)"]
    BD["BattleDirector (domain)"]
    DIR["InteractionDirector (domain)<br/>LifetimeToken, SubscriptionSet"]
    IDS["player_, camera_ (EntityID)"]

    GPS -->|"value"| GR
    GPS -->|"value"| PRES
    GPS -->|"unique_ptr: owns"| GS
    GPS -->|"optional: owns, after the session"| FP
    GR -.->|"const GameSession&, per render"| GS
    FP -.->|"GameSession&: popUp"| GS
    GS -.->|"const&"| SC
    GS -->|value| W
    GS -->|value| SP
    GS -->|value| SCH
    GS -->|value| SVC
    GS -->|value| BD
    GS -->|value| DIR
    GS -->|value| IDS
    DIR -.->|"IInteractionPresenter& (port)"| PRES
```

- `GameSession(const SessionDeps&, sceneId, spawn = "default")` enters the scene at one of its named spawns, spawns the
  player and camera, and builds the schedule. If construction throws, nothing is half-built. Scene ids are strings (D44).
- `GameSession::steer(const ActorIntentComponent&)` takes the frame's controls (the control part of `GameplayIntent`),
  `tick(const FrameTime&)` runs the scheduler by the last ones; `tick(frameTime, input)` is both. So the controls come
  from another state (`ExplorationState` or `BattleState`, by `GameSession::playerInput()`) than the one that ticks, which is always `GameplayState` (D180). The session keeps the input in its `PlayerInput` (`SessionContext::intent` is its `pending()`),
  the bridge from frames to fixed steps: held state is replaced each frame, presses are kept until a fixed step (D95).
- `requestMapChange(sceneId, spawn = "default")` is deferred to the end of the tick. It reloads, respawns, then publishes
  `MapLoaded{sceneId, player, camera}`. Anything that holds entity ids subscribes and rebinds.
- `GameplayState` owns `unique_ptr<GameSession>`, creates it in `onEnter` and destroys it in `onExit`; its
  `optional<FeedbackPopups>` is made right after the session and reset right before it. Overlays get
  **services** (`InventoryService&`, `EvolutionService&`), never `Registry&`.
- The session binds the evolution's `FormApplyFn` to its forms (`SessionContent::forms`). A map change carries the
  player's inventory, health, creature, exp, stats, moves and team over (`PlayerCarryOver`).
- The session's members are declared in dependency order (each after what it holds a reference to, `ctx_` last).
  Splitting it into smaller structs (R14) was rejected: each would have one user, and the order would still rest on
  member order.

### 5.3 Frame schedule (S11)

Registered in `buildSessionSchedule` (`session/SessionSchedule.cpp`), the only place that says in which order the systems run, and when (*Modes*, below).

| Stage | Systems (in order) |
|---|---|
| Input | — (intent is polled by `ExplorationState` or `BattleState` and kept in the session's `PlayerInput`, whose `pending()` is `SessionContext::intent`) |
| FixedUpdate | `SpatialIndex` (S29) → `PlayerIntent` (actor_state M03a: the session's move, sprint and jump press into the player's `ActorIntentComponent`, D95, D96; M03b: the whole intent, with the attack and interact presses; trainer_battle T01: an empty one in a battle's Intro and Outro; battle_state BS02b: and in its Ending) → `PlayerMovement` (height H03: x, y, then z; M03a: by its intent, the same `MovementSystem::update` as every mover) → `Swarm` (swarm W02: `SwarmSystem::update`, the next leader if one is gone and each swarm's focus, D120, D121; W03: a leaderless swarm's focus goes on every 6–10 s, drawn from the session's `Random`; W05: and whether the swarm walks or flies, D124) → `CreatureAI` (skips combatants, battle B06, and reserves, group_battle G03; height H07: a hop in place; M03a: writes intents, a hop presses `jump`; actor_state M07b: a creature that may walk and fly presses `locomotion` to land or take off, D110) → `BattleAI` (battle B11: `BattleAISystem::update`, the opponent walks into its move's reach and sets its attack intent on cooldown + jitter, D61; M03a: its walk is its intent's `move`; group_battle G03: it first decides whose turn it is, the others linger or circle, the reserves too, D129, D137; trainer_battle T01: only in the battle's `Fighting` phase) → `KeepClear` (battle_state BS03: in a battle without a field, `KeepClearSystem::update` turns the move intents of the wanderers outside it, out of its circle and never in, D181) → `AIMovement` (B11: also a battle AI without `WanderAIComponent`; height H03: z steps for every mover; M03a: by each intent at its `FreeMovementComponent` speed, D97; a hop takes off and lands here; a blocked axis is zeroed, D98; actor_state M06: the tiles from the locomotion profile, D109; M07a: a flyer's z by `VerticalMotion::hover` at `game.json` `flight.height`, and no take-off, D111, D113; M07b: the intent's `locomotion` press through `LocomotionRules::request`, a landing touches down here, D110; mover MV04: a hurt one goes by its push instead of its intent, as in `PlayerMovement`, D240; M07c: a combatant flyer hovers at `flight.battleHeight`, D114) → `BattleAftermath` (battle_state BS02: never in a battle; ends its waves, projectiles, bursts, cones and cut-short cast effects; since BS02b only one fled from leaves any, D186) → `BattleCommands` (battle B06: `BattleDirector::update`, cooldowns and the end checks; B10: the player's attack press, used once after the end checks; M03b: no copy of the press, `update` uses each combatant's `ActorIntentComponent::attack`, the player's from `PlayerIntent`, the opponent's from `BattleAI`; group_battle G02: an opponent without HP is defeated and the next reserve joins before the end checks; M04: a press refused for `Busy`, `OnCooldown` or `Airborne` is kept in `ActionComponent::kept` and tried each step for `battle.attackBuffer` s, D99; M05b: Hurt runs down with the cooldowns, and a press refused for `Hurt` is kept too, D105) → `MoveMotion` (battle B09: `MoveMotionSystem::update`, dashes advance, re-index, append hits; height H08: the windup, and a hit only within the dash's reach above its feet; actor_state M02: the dash is the `DashState` of an `ActionComponent`'s `UsingMove`, started by `BattleDirector::useMove` through `ActorAction::start` and finished at the origin) → `Wave` (the area moves) → `Projectile` → `Burst` → `Cone` (move_effects: the moves that shoot, go off in a place, or come out of their user) → `CastEffect` (move_effects: `MoveEffectSystem::updateCasts`, the effect on whoever winds up; before the hits, so a cast that is cut short isn't taken for a release, D163) → `BattleResolve` (battle B08: `BattleDirector::resolveHits(ctx.hits)`, damage, faint, the end; actor_state M05a: the end interrupts each side's move, `ActorAction::interrupt(BattleEnded)`, so a dasher is at its origin in this step, D104; M05b: a hit that leaves HP hurts its target for `battle.hurtTime`, interrupting its move, which gives its cooldown back, D101, D106, D107; after `BattleCommands` and `BattleResolve` the session re-indexes the combatants; group_battle G02: and the reserves, and drops the destroyed ones, as an opponent can be beaten and the next one join while the battle goes on) → `Direction` [E] → `VelocityIntegration` [E] (finds nothing to move today, D200) → `ThrowBall` (wild_pokemon WP08: the player's throw press, by `CaptureService`) → `ThrownBall` (`ThrownBallSystem::update`: its flight and its fall; who it hits goes to `CaptureService::tryCatch` at once, WP09, so no later system of the step sees one that is caught) → `DropBounce` (effect_improvements EI08: a dropped item's jump and bounces, D195) → `ItemPickup` (a drop only once it has landed) → `Warp` → `InteractionDetect` (M03b: the player's intent's `interact`) → `TouchDetect` → `ProximityDetect` (battle B05) → `Lifetime` → `ConsumeInputPresses` (presses act in the first fixed step after them, once; M03a: also every `ActorIntentComponent`'s). *S29:* `SpatialIndex` rebuilds the grid first; `PlayerMovement` and `AIMovement` re-index each entity right after moving it (D39). *Height:* no new stage; z is the third axis of `MovementSystem` (D86), and `BattleCommands` refuses a move in the air (`BattleError::Airborne`, D85; actor_state M07c: in an arc only, a hoverer may start one, D114). *A10:* `Warp` asks for a map change when the player walks into a warp (applied at the end of the tick); `TouchDetect` starts a `touch` interactable the player walks into, after the press of the same step (D48) |
| Update | `InteractionDirector` (timed steps, frame `dt`) |
| PostUpdate | `EvolutionCheck` (exp_evo E08: `ProgressionService::update`, a pending evolution is shown when no battle (its group, BS02) and no script runs, D69) → `MovementAnimation` (state → clip; an airborne creature drives `jump` by its arc, height H05) → `HealthBar` (battle B07: eases `HealthBarComponent::shown` towards `currentHP / maxHP` at `battle.healthBar.easeRate`, frame `dt`) → `FloatingText` → `MoveEffect` (move_effects: `MoveEffectSystem::update`, a new wave gets its move's art, and one that is over its end) |
| Presentation | `Animation` [E] (playback) → `OneShotAnimation` (state_cleanup SC03: in place of `Animation` under an overlay, for the one-shots alone) → `Camera` [E] (holds `ActorAction::homeOf` while the player uses a move, D60; rests on a battle's field that fits the view, trainer_battle T06b) |

**Modes** (battle_state BS02, D184; state_cleanup SC03, D198). Each system is added with the modes it runs in, a set `RunsIn`, and `buildSessionSchedule` returns them with it.
A frame is in one mode: Overlay in `GameSession::tickUnderOverlay`, else Battle while `BattleDirector::isRunning()`, else Exploration.

| Systems | `RunsIn` | Exploration | Battle | Overlay |
|---|---|---|---|---|
| `ThrownBall`, `DropBounce`, `Lifetime`, `FloatingText`, `MoveEffect` | `World \| Overlay` | ✔ | ✔ | ✔ |
| `BattleAI`, `KeepClear`, `BattleCommands`, `MoveMotion`, `Wave`, `Projectile`, `Burst`, `Cone`, `CastEffect`, `BattleResolve`, `HealthBar` | `Battle` | | ✔ | |
| `BattleAftermath` | `Exploration \| Overlay` | ✔ | | ✔ |
| `InteractionDetect`, `EvolutionCheck` | `Exploration` | ✔ | | |
| `OneShotAnimation` | `Overlay` | | | ✔ |
| All others | `World` | ✔ | ✔ | |

`tickUnderOverlay` runs the whole schedule of a frame, with its fixed steps, for a dialogue or the evolution; nothing while a battle runs. The player's presses and a pending map change wait for the next `tick`.

The session asks for the mode at each system, and the director, not the state stack, which may be a frame behind. So when a battle ends in the middle of a step, the rest of
that step is exploration's, and what was in the air ends in the next one, in `BattleAftermath`.

Then `PokemonGame::onFrameEnd` dispatches the event bus. All simulation uses `fixedDt`. Presentation uses the
frame `dt`.

### 5.4 Domain services and ports

| Type | Layer | Responsibility |
|---|---|---|
| `InventoryService` (S04) | domain | `grant(owner, item, qty) → Result<int, InventoryError>`, `use(owner, item) → Result<UseOutcome, InventoryError>`. Publishes facts `ItemGranted`, `ItemUsed`. The only code that mutates `InventoryComponent` (its pure rules are `InventoryRules`) |
| `ItemEffectRegistry` (S22) | content + domain | `"effects": [{"type":"heal","amount":20}, {"type":"interaction","interaction":"..."}]` parsed by `ItemEffectRegistry` (content, keyed by `"type"`), applied by `ItemEffectHandlers` (domain, an `engine::TypeDispatcher` keyed by C++ type) in `InventoryService::use` (D32) |
| `DropService` (battle_state BS07) | domain | On `OpponentDefeated`, leaves items on the ground: a wild one's and a team leader's `Species::drops`, a member's `GameConfig::teamDrops` (D187). Spawned from `prefabs/items/<item>` with a `DroppedComponent`, where the player can walk to; it bounces there (`DropBounceComponent`, D195) |
| `InteractionDirector` (S14, S21) | domain | Runs one script at a time. Steps are types (`DialogueStep`, `WaitStep`, `GrantItemStep`, `BattleStep`, `AnimationStep`, `ChoiceStep`, `IfStep`, ...) created by a `StepRegistry` (content) keyed by `"type"` and run by `StepHandlers` (domain, an `engine::TypeDispatcher`) (D31). Interactions run once per target (map placement) by default; `"repeatable": true` opts in (D6). *A11:* `choice` and `if` hold step lists; the director runs a stack of them (D46) |
| `BattleDirector` (battle B06–B11) | domain | The only code that starts or ends a battle and that changes HP in one (D50, D51): `setupAgainst(player, target)` (the target alone or its swarm, from `SwarmQuery::partyOf`, group_battle G04, D136; or the team it leads, trainer_battle T06a, D157), `start(setup, onDone)`, `opponents()` (the roster in joining order, group_battle G02, D136), `useMove(user, slot, aim)`, `update(dt)` (cooldowns, the end checks, then each combatant's `ActorIntentComponent::attack`, actor_state M03b, or the press it kept, M04), `resolveHits(hits)` (`DamageCalc`). Publishes `BattleStarted`, `CombatantDamaged`, `MoveHadNoEffect` (effect_improvements EI05, D193), `CombatantFainted`, `OpponentDefeated` (group_battle G01, D131), `BattleEnded`. Owned by `GameSession`; started only by a script's `battle` step. Moves start through `MoveRunner` (an `engine::TypeDispatcher` over motions, D52). See [game-battle](docs/01_architecture/modules/game-battle.md) |
| `IInteractionPresenter` (S14) | domain (port) | `showDialogue(text, onDone)`, `showChoice(text, labels, onChosen)` (A11; also the pick menu when several interactions are in reach, battle B04, D53). A battle is not UI and has no port method. Implemented by `StateStackPresenter` in `state/` |
| `HealthService` (exp_evo E04) | domain | The only code that changes `HealthComponent` after spawn (D66): `damage`, `heal`, `restore`, `setMax` (keeps the damage). Held by `BattleDirector`, `InventoryService` (heal effect), `ProgressionService` and `EvolutionService` |
| `ProgressionService` (exp_evo E05, E08) | domain | The only code that changes exp and level (D65): exp for a defeated opponent that is wild or of a led team (`OpponentDefeated`, group_battle G01, trainer_battle T06a), `grant(entity, n)` (levels, stats, max HP), publishes `ExperienceGained`, `LeveledUp`; marks a creature that can evolve and shows it through `IEvolutionPresenter` from `update(busy)` (stage `EvolutionCheck`), one at a time (D69). See [game-progression](docs/01_architecture/modules/game-progression.md) |
| `EvolutionService` (exp_evo E08) | domain | The only code that changes a creature's species: `prepare`, `setWhite`, `showForm`, `commit` (species, stats, max HP, the form, publishes `Evolved`), `cancel`. Forms (`prefabs/forms/<id>`, D64) through `FormApplyFn`, bound by `GameSession` (apply, then `FreeSpot::settle`) |
| `PartyService` (wild_pokemon WP07) | domain | The only code that changes the player's team (D215, D216): `add`, `lead`, `move`, `release`, at most six with the leader. The player's entity is who leads; the others are `CreatureRecord`s in its `PartyComponent`. `lead` swaps the two, puts the form on through a `FormApplyFn` and has `ProgressionService` ask again for an evolution (`checkAgain`). Publishes `PartyChanged`. `GameSession::changeLeader` asks first whether a battle or a script runs (D225); both return a `LeadError` that says why not (WP11). In a battle it is the director's `IPlayerTeam`: who faints changes places with the next one who can fight, and after the battle the places are changed back (WP12, D231) |
| `CaptureService` (wild_pokemon WP08) | domain | `throwBall(thrower, aim)`: takes a ball from the inventory and sends it off as an entity with a `ThrownBallComponent` (D213, D227); without a ball or with a full team it publishes `ThrowRefused`. `tryCatch(ball, target)` (WP09): a wild one that is hit is in the team and out of the world in that step, and out of its battle (`BattleDirector::withdraw`, WP10, D229); what is seen of it is a picture (`CatchEffect`, D228) |
| `IEvolutionPresenter` (exp_evo E08) | domain (port) | `showEvolution(evolution, view, onDone(evolved))`. Implemented by `StateStackPresenter`: two dialogue lines around `EvolutionState` (E09) |
| `INavigationQuery` (S15) | world (port) | `inBounds(AABB)`, `isPassable(AABB, Traversal)`, `isBlocked(Volume, EntityID self)` (H01), `floorUnder(Volume, EntityID self)` → `Floor` (H03). Implemented by `SessionNavigation` in `session/` (D25: `World` stays entity-free; `Map` answers the tile part). Used by movement |

### 5.5 World

- `Scene` (`session/`, A08a): one scene file, compiled: the `Map`, named spawns, named areas (D150), and one list of entities, each a prefab
  with its overrides merged. `SceneParser` builds it, and `SceneLibrary` compiles every scene at startup, so entering one
  parses nothing and can't fail (D44).
- `SceneSpawner` (`session/`): creates a scene's entities in file order. An interactable gets the target key
  `<scene>/<entity id>`. A swarm (an entity that names others of the scene) gets its creatures' ids (swarm W01, D118). A Pokemon that leads a team gets its field (D157). `World::replaceMap(Map)` clears the registry and assigns the map in place (D26).
- `Map` keeps tiles as values (not entities): `Tile` is terrain and traversal, and the art is in layers of tile numbers,
  each with its own `Tileset` (A05, D43). `Traversal` lives in `world/Traversal.h`.
- Who is near a place is `engine::SpatialIndex` (D39; in `engine/physics` since physics PH06, D238). `GameSession` owns it and
  `SessionSpatial` fills it.

### 5.6 Presentation

- States: `GameplayState` (bottom), right above it the state in control, `ExplorationState` or while a battle runs `BattleState` (D199), overlays `PauseState`, `InventoryState`, `TeamState` (T, only outside a battle, wild_pokemon WP11, D230), `DialogueState`, `ChoiceState` and
  `EvolutionState` (exp_evo E09), created only through `StateFactory`. An overlay gets a `UiContext` (input, states, resources, the UI font) and the
  services it uses, not the `GameContext` (state_cleanup SC01, D196). Only `GameplayState` has that.
- `BattleState` (battle_state BS05, D179) has the controls (keys 1–4 attack towards the mouse, `AttackCommand`, D55) and
  the pause and inventory keys in a battle. It doesn't block updates below it, but in a frame in which it opens a menu, and
  never ticks: it steers, then `GameplayState` ticks in the same update (D180). It can't do more: it has a `const GameSession&`, the session's `PlayerInput&` and the `InventoryService&` for the menu (state_cleanup SC02, D197). `GameplayState::followMode` swaps it
  with `ExplorationState` by `BattleDirector::isRunning()`, before and after the tick (D182), so the stack can be a frame behind. It does so where the old one stands (`StateMachine::replace(which, state)`): a loss
  has pushed its dialogue in the same tick, which stays on top.
  It draws the battle through its **`BattleHudRenderer`** (BS06), over the world `GameplayState` has drawn: the area (`BattleAreaRenderer`, group_battle G08, D139, D140), the health
  bars (`HealthBarRenderer`), the aim marker (`AimMarkerRenderer`), the opponents' list (`OpponentListRenderer`, G07), the line at a team's next Pokemon (`SendOutNotice`, which it owns) and the fade
  (`BattleFadeRenderer`, D152); nothing without a battle. `BattleHudRendererTests` pins the whole frame.
- `ExplorationState` (state_cleanup SC05, D199) is `BattleState`'s counterpart outside a battle: exploration's keys (E, no attacks) and the menus, with the same
  parts of the session. It draws nothing. The keymaps are in `GameplayBindings`: one each for exploration, a battle and Debug.
- `GameplayState` keeps the session, the tick, the world's drawing, the shake, the level-up line and the Debug keys (F5 cycles the scenes, F7 levels the player up, F9 adds a Pokemon to the team, F10 changes who leads), which work in both modes. Two parts left it in the
  restructure:
  - **`GameplayRenderer`** (R12) draws the gameplay frame: `render(RenderSystem&, const GameSession&, FontHandle) const`
    submits the camera view, the culled tiles (`MapRenderer`), the shadows (`ShadowRenderer`, height H04, D87), the sprites (drawn at `y − z`, depth at least the floor's + 1, height H04; with a sprite's white flash during an
    evolution, `SpriteFlashComponent` → `SpriteDraw::flash`, a shader in `SFMLRenderer`, D67; a move's effect stretched, turned, mirrored and cut in two by its `EffectPoseComponent`, D160, D165, D167; Debug: collider boxes),
    entity text and the player HUD
    (`PlayerHudRenderer`: name, level, HP bar (group_battle G06, D134), exp bar), and **returns** the camera view. It holds three references from
    `GameContext` and no state. The view is `GameSession::cameraView()`, which `BattleState` also uses to turn the
    next update's mouse into the aim: it doesn't change between two ticks. `GameplayRendererTests` pins the order that reaches the backend.
  - **`FeedbackPopups`** (R13) subscribes to `CombatantDamaged` (damage numbers, `DamagePopup`), `MoveHadNoEffect` ("No effect"), `ExperienceGained`
    ("+N Exp") and `ItemGranted` ("+N Potion") and turns each into `GameSession::popUp`. It holds the session by
    reference, so `GameplayState` makes it after the session and resets it before.
- UI lays out against the **current viewport** (`RenderSystem::viewportSize()`), not compile-time constants; dialogue
  text wraps to its box (`TextWrap`, `RenderSystem::textWidth`).
- `InventoryState` calls `InventoryService::use` synchronously and refreshes from the result.

---

## 6. Events and commands

| | Event (fact) | Command (request) |
|---|---|---|
| Naming | Past tense: `ItemUsed`, `ItemGranted`, `MapLoaded` | Imperative method on a service: `inventory.use(...)`, `session.requestMapChange(...)` |
| Delivery | `EventBus::publish`, dispatched in `onFrameEnd` | Synchronous call that returns `Result` |
| Handlers | 0..n subscribers, **must not repeat the state change** the fact reports | Exactly one owner |
| Example rule | `ItemGranted` drives popups and sounds. It never adds to the inventory | `InventoryService::grant` adds, then publishes `ItemGranted` |

The RPG's events are split by area (R07): `events/BattleEvents.h`, `ProgressionEvents.h`, `InteractionEvents.h`,
`InventoryEvents.h`, `WorldEvents.h`. A file includes the header of each event it names, and no other. Each event
must have at least one producer when it is added (no speculative events).

---

## 7. Ownership and lifetime rules

1. `Application` owns the game, and the game owns everything session-independent (bus, config, RNG, content).
2. `GameSession` owns everything that refers to the registry. Nothing outside the session holds `Registry&`.
3. Overlays receive services owned by the session. They stay valid because the session can't be destroyed while
   an overlay is above `GameplayState` (map changes are deferred to the end of `tick`, which doesn't run while an
   overlay blocks updates). `ExplorationState` and `BattleState` also read the session, through a `const GameSession&`; it is
   `GameplayState`'s, below them on the stack (D180, D197). They keep no entity id, as the session ticks under them.
4. Long-lived references to content use `AssetHandle<T>` (S19). `const T*` from `find` is for transient use.
5. Entity ids are weak. Code that caches one either subscribes to `MapLoaded` or re-resolves it each frame.
6. Event subscriptions are kept in a `SubscriptionSet` member (declared last) of the object whose `this` they capture.
   Callbacks handed elsewhere that capture `this` are guarded by its `LifetimeToken` (R11).
7. A `T&` member is allowed only if its owner is the same object or provably longer-lived by type; the reason is a
   one-line comment beside it.
8. `Result` is `[[nodiscard]]`. Ignoring one needs an explicit `(void)` with a comment.

## 8. Error policy

| Channel | Use for |
|---|---|
| `Result<T,E>` | Expected, recoverable failures (lookups, commands) |
| `ENGINE_ASSERT` | Broken invariants (programmer error). Active in release |
| `EngineException` | Cannot start: missing files, invalid content (collected list), window failure, no backend |
| Log once + placeholder | Missing texture/tile at runtime (should be impossible after S18–S19) |

Content files are read through `JsonReader`, which reports unknown keys. Other JSON access uses `at()` (required) or
`value()` (optional), never `operator[]` on a `const json`.

---

## 9. Old code → current design

Every row is done. The *Not implemented* items elsewhere in this file are: interpolation with
`FrameTime::alpha` (§4.1), and script animations (`AnimationStep` is a stub, §10). The "Old code" column of the
refactor rows uses the names of the time (before R03 and R06).

| Old code | Now | Step |
|---|---|---|
| no tests | `engine_tests` ✔ (S01), `pokemon_rpg_tests` ✔ (S02) (doctest + CTest) | S01, S02 |
| `ItemPickupSystem` + `GameplayEventHandler` both add items | `InventoryService::grant` ✔ (S04), fact `ItemGranted` ✔ (S12) | S04 |
| `InventoryState` pushes `ItemConsumed` | `InventoryService::use` (sync) ✔ (S04) | S04 |
| `GameConstants::TILE_SIZE`, `GAME_RESOLUTION_*` read everywhere | `GameConfig` in `GameContext` ✔; UI uses viewport ✔ (S05) | S05 |
| `std::rand()` | `Random` (seeded, injected) ✔ (S05); one `engine::Random` since R11 | S05 |
| `IGameState::Update(float)` | `update(const FrameTime&)` ✔, fixed step consumed ✔ (S06) | S06 |
| `Application(IGame&)`, `main` declaration order | `Application(unique_ptr<IGame>)` ✔, `onFrameEnd` ✔, `onShutdown` ✔, `onExit` at shutdown ✔ (S07) | S07 |
| system order split across `GameController::update` + `GameplayState::Update` | `SystemScheduler` ✔ (S08), stages in `GameSession` ✔ (S11) | S08, S11 |
| `EventQueue<GameEvent>` drained only in `GameplayState::Update` | `EventBus` ✔ (S09) dispatched in `onFrameEnd` ✔ (S12) | S09, S12 |
| `GameController`, nullable `controller_`/`eventHandler_` | `GameSession` ✔ (S10) | S10 |
| `changeMap` (no caller, desyncs camera/interaction) | `requestMapChange` + `MapLoaded` ✔ (S13; Debug F5 cycles the scenes) | S13 |
| `game/ecs/interaction/InteractionManager` pushes states | `domain/interaction/InteractionDirector` + `IInteractionPresenter` ✔ (S14; owned by `GameSession`, `StateStackPresenter` in `state/`) | S14 |
| `MovementSystem` → `Map`, `Tile` → `MovementMode` | `INavigationQuery` ✔ (S15; `SessionNavigation` in `session/`, D25), `world/Traversal.h` ✔ (S15) | S15 |
| `MapLoader` parses and spawns | parsing and spawning split ✔ (S16, D26), links checked at startup ✔ (S30b, D40); now `SceneParser`, `SceneLibrary` and `SceneSpawner` ✔ (A08, D44) | S16, S30b, A08 |
| include cycles allowed | `check_layers` ✔ (S17; `assets/` → `content/`, `PokemonGame` in `app/`, header-only factories moved to `.cpp`) | S17 |
| lenient parsers, runtime hangs on bad data | validate phase, `file:id` errors ✔ (S18, D28; runtime guards kept as cheap checks) | S18 |
| string ids + raw `const T*` held across frames | `AssetHandle<T>`, link phase ✔ (S19, D29; `InteractionDirector` holds a handle) | S19 |
| hard-coded file list, map folder scan, `PROJECT_ROOT` + cwd paths | `IAssetResolver` ✔ (S20, D10, D30; `LaunchOptions`, build-time `copy_assets`); references must stay in the root and name a file ✔ (S30b, D40); `game.json` and files found by folder ✔ (A06, A08b, D42) | S20, S30b, A08 |
| archetypes + `Render`/`Collision`/`Animation`/`PmdAnimation` sections + factories in C++ | prefabs and scenes ✔ (D41, D45; the old path was deleted in A09) | A01–A09 |
| `InteractionStepData` union + `switch` | step types + `StepRegistry`, once-by-default / `repeatable` ✔ (S21, D31; `StepHandlers` in domain run them, completion keyed by map placement in `InteractionFlags`) | S21 |
| `healAmount` branch, unused `interactionId` | `ItemEffectRegistry` ✔ (S22, D32; `ItemEffectHandlers` apply them, legacy fields removed in S30 (a parse error, D40), shared `TypeRegistry` with steps) | S22 |
| `UIFont` static cache, `GameplayState::font_`, atlas double load | engine `ResourceCache` ✔ (S23, D33; index handles, one INFO line per file read, placeholder + one ERROR on failure) | S23 |
| SFML types in engine render API | engine value types + handles ✔ (S24, D34; `Vec2`/`Rect`/`Color`, text as `ResolvedText`, backend in `engine/src`, boundary rule) | S24 |
| polled global keyboard, hard-coded Esc/I | event-driven input, all keys bound ✔ (S25, D35; engine `Key`/`WindowEvent`, `GameplayIntent` + `GameplayBindings`, boundary rule covers `input/`) | S25 |
| `stable_sort` of fat renderables, no culling | sort keys, culling ✔ (S26, D36; POD commands + `SortKey`, `SpriteDraw` backend type, sprite and tile culling, draw stats) | S26 |
| `Component` base, `EntityID{}` valid, `view` → vector + rehash `get` | `EntityID{}` == `NullEntity` ✔ (S03); aggregates, `each`, alive asserts ✔ (S27, D37; `Component.h` deleted, `each`/`collect`, const `get`/`has`/`each`/`collect`, `add` death test) | S03, S27 |
| `unordered_map` pools | sparse sets ✔ (S28, D38; paged sparse index, swap-and-pop, Debug-only guard on add/remove during `each`, `each<A,B,C>` over 10k entities about 4× faster) | S28 |
| O(n²) collision scan, "first overlap wins" | uniform-grid `SpatialIndex`, nearest interactable ✔ (S29, D39; `engine/physics/SpatialIndex` broad phase, in `world/` until physics PH06, `session/SessionSpatial` rebuild per fixed step + re-index after each move, `isBlocked`/pickups/interaction query it, nearest by centre distance, ties to the lower id) | S29 |
| `BattleStep` stub, `IInteractionPresenter::startBattle`, `WildSpawnComponent` | real-time battles in the world ✔ (battle B01–B12, D50–D62; types, species and moves as content, `CreatureComponent` + stats, `BattleDirector`, the dash, `BattleAISystem`, health bars; shipped in `route_1` and `viridian_forest`) | B01–B12 |
| one interaction per entity | `InteractableComponent::options` and the pick menu ✔ (battle B04, D53), the `proximity` trigger ✔ (B05) | B04, B05 |
| `HealthComponent::Heal`/`Damage` called from anywhere | `HealthService`, the one writer ✔ (exp_evo E04, D66) | E04 |
| fixed level, no exp, a sheet sprite for the player | the player is a level 5 Squirtle (forms from `import_pokemon.py`, D64) ✔, exp and levels (`ProgressionService`, `Experience` curves, D65, D68) ✔, the HUD ✔, evolution with its screen (`EvolutionService`, `EvolutionState`, D67, D69) ✔, wild Pokemon for it on both maps ✔ (exp_evo E01–E10), flying ones in viridian_forest ✔ (actor_state M07d) | E01–E10, M07d |
| in-source CMake leftovers at the root, `pokemon_docs/`, `archive/`, targets written out in the root `CMakeLists.txt` | leftovers deleted, `docs/09_pokemon_rpg/design/`, `docs/08_archive/` (D71); `cmake/ProjectHelpers.cmake` ✔ (R01, 332a030) | R01 |
| `tests/engine/**`, `tests/TestMain.cpp` | `engine/tests/` + `engine_test_support`, `cmake/doctest_main.cpp`; the boundary check scans the engine's tests ✔ (R02, 93099be) | R02 |
| `include/game`, `src/game`, `src/main.cpp`, `tests/game`; `assets/`, `maps/`, `scripts/` at the root; targets `game`, `PokemonProject`, `game_tests` | `games/pokemon_rpg/{include/pokemon_rpg,src,app,tests,assets,maps,scripts}`, `"pokemon_rpg/..."` includes; targets `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`; `games/pokemon_rpg/layers.cmake`, generic `check_layers` ✔ (R03a d4dba36, R03b beee1cc) | R03 |
| `include/flappy`, `src/flappy`, `src/flappy_main.cpp`, `tests/flappy`, `flappy_assets/` | `games/flappy/` (same shape, its own CMake lists and `layers.cmake`; target names unchanged) ✔ (R04, b40069f) | R04 |
| every name global; two global `class Random` | `namespace engine` (+ `engine::detail`), checked by `check_engine_boundary` ✔ (R05a, 3445851); `namespace pokemon_rpg`, `namespace flappy`, checked by `check_layers` ✔ (R05b, f916d5e) | R05 |
| `PascalCase` methods (`OnEnter`, `Update`, `Push`, `WasKeyPressed`, ...); `CollisionSystem`, `InventorySystem`, `ItemPickupSystem` (not run per frame) | D73: `camelCase` methods (`Result::Ok`/`Err` kept), `CollisionQuery`, `InventoryRules`, `ItemPickup`, `StateFactory::makeX` ✔ (R06, 55daa24) | R06 |
| system bodies in headers (`CreatureAISystem.h`, `InteractionSystem.h`, ...); one `GameEvents.h` | bodies in `.cpp` files ✔; five event headers by area ✔ (R07, 75b1d37, e3b536c) | R07 |
| `shared_ptr<int> alive_` + `weak_ptr` captures in four classes; `std::vector<Subscription> subs_` in five; `Random` in each game | `engine::LifetimeToken` (`guard`, `Watch`), `engine::SubscriptionSet`, `engine::Random` ✔ (R11, 79a9d52) | R11 |
| three `type_index` → handler maps (`StepHandlers`, `ItemEffectHandlers`, `MoveRunner`) | `engine::TypeDispatcher` (`add`, `find`, `missing`) as their base, `TypeRegistry::types()`, a `missing` test per table ✔ (R10, 33009c0) | R10 |
| `GameplayState::render`: the whole gameplay frame | `pokemon_rpg::GameplayRenderer` (references only, returns the camera view) ✔ (R12, 11fbcc0, a7e7673) | R12 |
| `GameplayState` subscribes to the damage, exp and level-up events | `pokemon_rpg::FeedbackPopups` (`SubscriptionSet`), `optional` in `GameplayState` ✔ (R13, 2f41ebc) | R13 |
| `Application` builds the `SFMLRenderer` itself; the main loop has no test | `RendererFactory` + `makeSfmlRenderer` (default); `HeadlessRenderer` in `engine_test_support`; `ApplicationTests`, headless runs of both games ✔ (R15, ae7c862) | R15 |
| "is it attacking" = the presence of `DashComponent`, checked in five places; `MoveRunner` handlers add components | `ActorRules::constraintsOf` (pure permissions, D93) ✔ (actor_state M01, 1c4d3eb); `ActionComponent` (`Ready \| UsingMove`, the dash's `DashState` nested, D91) changed only by `ActorAction`, `MoveRunner::prepare` builds state and adds nothing (D92) ✔ (M02) | M01, M02 |
| `PlayerControlComponent` held the player's input; brains wrote velocity and gait; the attack went through `CombatantComponent::intent` (`CombatIntent`) | `ActorIntentComponent` (`move`, `sprint`, the `jump`, `attack` and `interact` presses) for every actor, written by the `PlayerIntent` stage or a brain and read by `MovementSystem`, `BattleDirector` and `InteractionSystem`; the session's frame bridge is one too; `PlayerControlComponent` a marker (D95, D96) ✔ (actor_state M03a, 1f4bc65; M03b) | M03a, M03b |
| an attack press refused mid-dash, on cooldown or in the air was lost | kept in `ActionComponent::kept` (`KeptAttack`, only through `ActorAction`) and tried each step for `game.json` `battle.attackBuffer` (0.25 s) with its press-time aim; a newer press replaces it (D99) ✔ (actor_state M04) | M04 |
| the battle's end mid-dash: `MoveMotionSystem` snapped a dasher with no `CombatantComponent` in the next `MoveMotion` | `ActorAction::interrupt(action, reason)` (each motion says where it leaves its actor, D103), called by `BattleDirector::release` (D104) ✔ (actor_state M05a, 42d548b) | M05a |
| a hit only lowered HP: the target went on with its move | `Hurt {left}` in `ActionState` for `game.json` `battle.hurtTime` (0.2 s): its move interrupted (`ActorAction::hurt`), its cooldown given back, `ActorRules::moveLocked` (no walk or jump, z still falls), `BattleError::Hurt` kept like a press on cooldown, the `hurt` clip (D101, D105–D108), and a push by the move's `knockback` (`Hurt::push`, mover MV04, D240); no interrupt policy on the move yet (D102) ✔ (actor_state M05b) | M05b |
| `MovementCapabilityComponent` from content `"traversal"` (used by no prefab) said what tiles an actor crosses, read in three places | `LocomotionComponent` (`OnFoot`, added by every mover) and `LocomotionRules::profileOf` (passable tiles, jump allowed, vertical model, clips; D109); `traversal` removed ✔ (actor_state M06) | M06 |
| `ElevationMode`'s `Flying`, entered by nothing | `Hovering {base, t}`, written by `VerticalMotion::hover` (eases to `game.json` `flight.height` above the floor, bobs) for a mover whose `locomotion` mode is `flying` (passable ground and water, no jump: `ActorConstraints::jumpAllowed`, the `hover` clip) (D110–D113, D115) ✔ (actor_state M07a) | M07a |
| nothing changed how an actor travels at run time | take-off and landing: the intent's `locomotion` press, `LocomotionRules::request`/`touchDown` (the only writers of the mode), a landing hover without the bob, the wander AI's 1-in-4 roll for a creature with both modes (D110) ✔ (actor_state M07b) | M07b |
| a flyer above every dash's reach could never be hit | in a battle a flyer hovers at `game.json` `flight.battleHeight`, inside the reach, and may start a move while hovering (`ActionRefusal::Airborne` is an arc only) (D114) ✔ (actor_state M07c) | M07c |
| the flock of viridian_forest stayed together only by copied `allowedTiles` (D117) | a swarm (`SwarmComponent`, named by the map, D118) with a focus set by `SwarmSystem`, around which `CreatureAISystem` picks its members' targets (D119) ✔ (swarm W02; W03: without a leader); viridian_forest's Fearow leads its four Spearow (D125) ✔ (W04); they land and take off together (D124) ✔ (W05) | W01–W05 |
| exp came from `BattleEnded`, which carried the one opponent's species, level and wildness | `OpponentDefeated`, published once per beaten opponent by `BattleDirector::defeat`; `BattleEnded` says only who and how (D131) ✔ (group_battle G01) | G01 |
| a battle was 1 vs 1: `BattleSetup {player, opponent}`, and the first faint ended it | `BattleSetup {player, opponents, atOnce}`: a roster in joining order, the first `atOnce` fight, the others wait with a `ReserveComponent` and join as one leaves; `Won` when nobody is left, `Fled` from all who fight (D130, D136, D137) ✔ in the director (group_battle G02); the `battle` step brings the target's swarm if that has a `battle` (`BattleDirector::setupAgainst`, `SwarmQuery::partyOf`, D127, D132) ✔ (G04); the flock of viridian_forest fights so, three at a time ✔ (G05) | G02, G04, G05 |
| every opponent attacked on its own cooldown | turns: `BattleTurn` in `BattleAIComponent`, decided by `BattleAISystem`; `battle.attackers` attack at a time, the others circle, an attacker lingers for `battle.linger` s; one opponent does what it did (D129) ✔ (group_battle G03) | G03 |
| a battle was only fighting, and `BattleSetup::area` (G09) only a drawing | `BattlePhase` (`Intro`, `Fighting`, `SendOut`, `Outro`; `Ending` since battle_state BS02b, with or without a venue, D186) and the port `IBattleStage`, which has the world make room and restores it, for a battle with a `BattleSetup::venue` (replaces `area`); without one nothing changes (D146, D147) ✔ in the director (trainer_battle T01); the session's `BattleStage` does its part: a led team made and brought in one by one, bystanders away, both sides placed, all undone in `leave` ✔ (T06a); what is seen of it, the fade, the camera at rest, the line at the next one (`OpponentSentOut`) ✔ (T06b); viridian_forest's Politoed leads the first team ✔ (T08); a `SendOut` for the player's next one too, in any battle, through the port `IPlayerTeam` (D231) ✔ (wild_pokemon WP12) | T01, T06, T08 |
| an entity was in the world or destroyed | it can be away: `Presence::leave` keeps its `PositionComponent` in an `AwayComponent`, `comeBack` gives it back at its place or the nearest free spot, its triggers unarmed; id, HP, level, AI and swarm stay (D148) ✔ in `ecs/presence` (trainer_battle T02); the `BattleStage` uses it ✔ (T06a) | T02, T06 |
| a wandering Pokemon stopped a fighter and its dash, and stayed where the fight was | it leaves the circle and stays out (`KeepClearSystem`), and until then passes through who fights, both ways (`CollisionQuery::isAreaBlocked`, `BattleQuery::inBattle`) (D181); in a battle `ItemPickup` takes only what has a `DroppedComponent` (D185) ✔ (battle_state BS03) | BS03 |
| `GameSession::tick(frameTime, input)` was the only way in for controls; one keymap (`makeDefault`); `GameplayState::lastView_` | `steer(input)` and `tick(frameTime)` (the old `tick` is both), `makeExploration`/`makeBattle`/`makeDebug`, `GameSession::cameraView()` (D180) ✔ (battle_state BS04) | BS04 |
| `GameplayState` had the controls, the aim and the menus in a battle too (D50) | `BattleState` above it, opened and closed by `GameplayState::followBattle`; the session still ticks in `GameplayState` (D179, D180, D182) ✔ (battle_state BS05); it also draws the battle's HUD and the fade, by its `BattleHudRenderer`, and owns the `SendOutNotice`, all of which `GameplayRenderer` and `GameplayState` had ✔ (BS06) | BS05, BS06 |
| nothing dropped anything, and only the inventory showed that an item was got | `DropService` on `OpponentDefeated`, which now says where and whether it was the leader; `FeedbackPopups` shows `ItemGranted` (D187, D188) ✔ (battle_state BS07) | BS07 |
| every state was given the whole `GameContext`, and each overlay loaded the UI font with its own code | overlays get a `UiContext` and what else they use (D196) ✔ (state_cleanup SC01) | SC01 |
| `BattleState` held the whole `GameContext` and a writable `GameSession&`; it and `GameplayState` each had code to open the menus | it reads the session and steers by the session's `PlayerInput` (D197); both open the menus through `PlayerMenus` ✔ (state_cleanup SC02) | SC02 |
| when a system runs was said twice: by its `SystemGroup`, and by hand in `GameSession::playOutEffects` for a frame under an overlay | `RunsIn`, a set of modes, at each system of the one table; `GameSession::tickUnderOverlay` runs that table (D198) ✔ (state_cleanup SC03) | SC03 |
| `GameplayState::menuOpen_` remembered whether it had opened a menu, to hold the effects under it | the overlay says it: `IGameState::stillsBelow()`, handed to `updateBlocked(frameTime, stilled)` of every state below (D199) ✔ (state_cleanup SC04) | SC04 |
| `GameplayState` hosted the world and had the player's controls and menus outside a battle; `followBattle` pushed and removed `BattleState` | `ExplorationState` has them, right above it; `GameplayState::followMode` swaps it with `BattleState` where it stands, by `StateMachine::replace(which, state)` (D199) ✔ (state_cleanup SC05) | SC05 |
| nothing stopped at a battle's area | `BattleBounds` (area, fighters), asked by `SessionNavigation::isBlocked`: who fights stays inside, everyone else outside (D142, D149) ✔ (trainer_battle T03); the `BattleStage` sets it ✔ (T06a) | T03, T06 |

## 10. Non-goals

- Multithreading, hot reload, save/load format (the `onExit`/`onShutdown` hooks make room for them).
- Replacing SFML or the custom ECS with a third-party library.
- A general tilemap module in the engine (only one game uses it).
- Gameplay features beyond battles and evolution (surfing, saving). Stubs stay stubs, but they plug
  in through the registries. Battles: [docs/05_battle/ARCHITECTURE.md](docs/05_battle/ARCHITECTURE.md) is their design,
  [game-battle](docs/01_architecture/modules/game-battle.md) how the code does it.
- Rejected in the restructure (owner, 2026-12-17; [PLAN *Scope*](docs/07_restructure/PLAN.md#scope-owner-2026-12-17)):
  an `engine::System` concept and schedule descriptors (R08, R09, D74), an engine `IRenderPass`/`RenderPipeline`
  (R12 original), splitting `GameplayState`'s input and debug keys out (R13 original), the `GameSession` split into
  `SessionServices`/`SessionWorldIndex`/`SessionState` (R14), and a reference-documentation pass or `docs` target
  (R16–R18, D75: only headers a step rewrote got `///` comments).
