# Architecture

C++20 / SFML 3.1 2D engine (`engine/`, static library) plus an open-world creature-collecting RPG built on it
(`games/pokemon_rpg/`).

This document describes the architecture that the refactor plan (S01–S30) worked toward. The plan is complete and the
code now follows this design, except where a line is marked *Not implemented*. Signatures shown are the current
ones. For how the code works in detail, see [docs/architecture/](docs/architecture/README.md).

| Document | Describes |
|---|---|
| **This file** | Design, layering rules, ownership rules, old code → current design mapping |
| [docs/refactor/PLAN.md](docs/refactor/PLAN.md) | The step-by-step migration (one session per step) |
| [docs/refactor/PROGRESS.md](docs/refactor/PROGRESS.md) | The finished refactor: its steps and session log |
| [docs/battle/](docs/battle/README.md) | The battle system (finished): its design, plan (B01–B12) and progress |
| [docs/assets/PROGRESS.md](docs/assets/PROGRESS.md) | The finished asset format plan (A01–A12): steps done, session log |
| [docs/refactor/DECISIONS.md](docs/refactor/DECISIONS.md) | Design decisions, open questions for the owner |
| [docs/architecture/](docs/architecture/README.md) | The code **as it is**, module by module, with diagrams (rewritten in S30) |

The previous version of this file (engine/game split, steps 1–8) is in git history at `1c2d215`. Those steps are
complete: the engine is a separate static library, and the build fails if the engine depends on the game.

---

## 1. Design principles

1. **The engine owns mechanisms. The game owns policy.** The engine never names a game concept. *(Already enforced.)*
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

## 2. Build

| Target | Kind | Contents |
|---|---|---|
| `engine` | static lib | `engine/src/**`. PUBLIC `engine/include`, `engine/third_party/include`, SFML, `ENGINE_DEBUG` (Debug) |
| `pokemon_rpg` | static lib *(S02; `game` until R03)* | `games/pokemon_rpg/src/**`. PUBLIC `games/pokemon_rpg/include/` (`"pokemon_rpg/..."`); no `PROJECT_ROOT` from S20 (D30) |
| `PokemonRPG` | executable *(`PokemonProject` until R03)* | `games/pokemon_rpg/app/main.cpp` only. Links `pokemon_rpg` |
| `engine_tests` | executable + CTest *(S01)* | `engine/tests/**` (R02), doctest |
| `pokemon_rpg_tests` | executable + CTest *(S02)* | `games/pokemon_rpg/tests/**`, doctest, fixture JSON under `games/pokemon_rpg/tests/fixtures/` |
| `check_engine_boundary` | custom, `ALL` | Engine must not reference the game (exists) |
| `check_layers` | custom, `ALL` *(S17)* | Game layer include rules (§3.2; table in `games/pokemon_rpg/layers.cmake` from R03) |

Build dirs: `build-debug/`, `build-release/` (Ninja). Source files are listed explicitly in CMake (no globbing).

---

## 3. Layers

### 3.1 Overview

```mermaid
flowchart TB
    subgraph EXE["PokemonRPG (exe)"]
        MAIN["main.cpp: log sinks, exception boundary,<br/>Application(make_unique&lt;PokemonGame&gt;(assetRoot))"]
    end
    subgraph GAME["game (static lib)"]
        APP["app/ — PokemonGame (IGame), bootstrap"]
        PRES["state/ + ui/ — screens, menus, adapters (StateStackPresenter)"]
        SESS["session/ — GameSession, schedule, scenes"]
        DOM["domain/ — InventoryService, InteractionDirector + steps, ItemEffects, ports"]
        ECS["ecs/ — RPG components + pure systems"]
        WORLD["world/ — World, Map, Tile, Traversal, SpatialIndex, navigation"]
        CONTENT["content/ — metadata types, parsers, validators, registration"]
        EVENTS["events/ — fact structs"]
        CORE["core/ — GameConfig, Random, GameContext"]
    end
    subgraph ENGINE["engine (static lib)"]
        E["core · ecs · scheduler · events · assets · render · resources · input · logging · utility"]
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

### 3.2 Game include rules (enforced by `check_layers`, S17)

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
| `state`, `ui` | everything except `app` |
| `app` | everything |

Rules of thumb:
- **`ecs` systems are pure.** They take `Registry&` plus explicit inputs, and they don't push states or open files.
- **`domain` talks to the outside through ports**, which are interfaces declared in `domain` (`IInteractionPresenter`). The
  `state` layer implements them (adapters).
- **`world` knows nothing about entities.** Spawning is done by `session/SceneSpawner`.

### 3.3 Engine module rules

Unchanged from today: `engine/**` may include only `engine/**`, `external/**`, SFML and the standard library.
SFML is **private to the engine's implementation** for render and input (S24, S25). Public engine headers expose
engine value types (`Color`, `IntRect`, `Vec2f`, `TextureHandle`, `FontHandle`, `Key`, `WindowEvent`).

---

## 4. Engine

### 4.1 Application and the game hooks

```cpp
struct FrameTime {                 // engine/time/FrameTime.h  (S06)
    double   dt;                   // variable, clamped (0.25 s), scaled
    double   fixedDt;              // 1/60 s (EngineConfig::fixedHz)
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
    virtual void onFrameEnd(const FrameTime&) {}   // S07: after states update, before render
    virtual void onShutdown() {}                    // S07: after the stack is drained
};

class Application {
public:
    explicit Application(std::unique_ptr<IGame> game);   // S07: owns the game
    int run();                                            // returns exit code; orderly shutdown
};
```

Frame loop:

```mermaid
flowchart LR
    A["clock.beginFrame → FrameTime"] --> B["pump platform events → Input"]
    B --> C{quit?}
    C -->|no| D["states.update(ft)<br/>top-down until blocksUpdateBelow;<br/>apply pending ops"]
    D --> E["game.onFrameEnd(ft)<br/>(game dispatches its EventBus)"]
    E --> F["states.render(render, ft)"]
    F --> A
    C -->|yes| S["Shutdown: states.clear() → onExit on each (top→bottom)<br/>→ game.onShutdown() → subsystems destroyed"]
```

Ownership: `Application` owns, in declaration order: `game_` (`unique_ptr<IGame>`), `config_`, `assets_`,
`resources_` (S23), `input_`, `states_`, `window_` (the backend, owned by the render system), `renderSystem_`,
`clock_`. The game is declared first, so it outlives every
state. That guarantee comes from the type, not from `main`.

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

The engine also provides its generic systems as free functions (`DirectionSystem`, `VelocityIntegrationSystem`,
`AnimationSystem`, `CameraSystem`). The game registers them in the stage where they belong.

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
```

- Type-erased queue per event type. No central `std::variant`, so a new event recompiles only the files that use it.
- `EventQueue<T>` is removed once the game has migrated (S12). ✔ Deleted in S12.

### 4.4 ECS

| Aspect | Target |
|---|---|
| Storage (S28) | Sparse set per component type: dense `std::vector<T>` + dense entity list + sparse index. Pointers are stable only until the next structural change of that pool (documented). *S28:* done (D38): 4096-entry sparse pages, swap-and-pop, generation checked against the dense id. A `T*`/`T&` is invalidated by `add`/`remove` in the same pool (and `destroy` of an entity that has a `T`, and `clear`); add/remove on a pool that `each` is walking asserts in Debug |
| Queries (S27) | `registry.each<A, B>([](EntityID, A&, B&) {...})` and `view<A,B>()` returning a lightweight range. The snapshot `std::vector<EntityID>` stays available as `registry.collect<A,B>()` for loops that destroy entities. *S27:* `each` + `collect` (+ const overloads) done; `view` deleted, the range comes with S28's dense pools (D37). *S28:* `each` walks the driver pool's dense id array; no `view` range was added (not needed by any caller, D38) |
| Components (S27) | Plain aggregates. No `Component` base class, no vtable |
| Handles (S03, S27) | `EntityID{}` == `NullEntity`. `add<T>` asserts `alive(id)` |
| Entity definitions | Prefabs (D41): `PrefabLibrary` (files, `extends`, overrides) over a `ComponentRegistry`, where a component's name, parser, check and spawn function are registered together (D45). The engine registers `sprite`, `animation` and `collider`, the game its own in `ecs/GameComponents`. There is no other way to define an entity in content |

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
- **Files (D42).** The format is [docs/assets/FORMAT.md](docs/assets/FORMAT.md). `games/pokemon_rpg/assets/game.json` names the start
  scene, the player's prefab and the font (`ContentManifest` in `core/`, read by `content/ContentManifestLoader`). Every
  other file is found by folder and suffix, its path is its id, and names starting with `_` are skipped.
- **Stages.** `AssetDatabase` loads the resources (sheets, tilesets, animation sets, items, interactions). Prefabs and
  scenes need the finalized database, so `SessionContent::load` loads them after it: prefabs, then scenes. Each stage
  throws one exception with all of its errors.

### 4.6 Render and resources (S23–S26)

- **`ResourceCache`** (engine, owned by `Application`, exposed via `EngineServices::resources`). It loads
  textures and fonts once and returns `TextureHandle` and `FontHandle`, with a placeholder on failure. It replaces `UIFont`'s static
  cache, `GameplayState::font_` and the atlas's duplicate texture.
- **`RenderSystem`** accepts plain-data draw commands that use engine types and handles. Each command carries a 64-bit
  sort key `(pass | layer | z | texture)`, so draws sort without moving strings or `sf::Text`. `SFMLRenderer` is
  the only file that turns them into SFML calls.
- **Culling.** World-space sprites outside the camera rectangle (plus one tile) are dropped. Tiles are
  submitted only for the visible tile range (`Culling::visibleTiles`, ± 1 tile). Debug builds log the
  submitted/culled counts every 5 s (D36).

### 4.7 Input (S25)

- `InputManager` builds key state from **window events** (`KeyPressed`/`KeyReleased`, `FocusLost` clears
  state), so it is focus-aware and doesn't miss taps. Engine `Key` enum and `WindowEvent` (`engine/input/`);
  the backend translates SFML's events (`IRenderer::pollEvent`), and `Application` pumps them each frame
  (`beginFrame`, then `handleEvent` per event). A tap within one frame is pressed and down for that frame (D35).
- `KeyBindings<Ctx>` stays. All keys, including Pause and Inventory, are bindings, so every key can be rebound.
- `sf::Event` doesn't appear in any public engine header.

### 4.8 Unchanged engine pieces

`StateMachine` (deferred ops; S07 adds `clear()` and fixes re-entrant `applyPendingOperations`), `Logger` and sinks,
`Result<T,E>` (`[[nodiscard]]` from S03), `ENGINE_ASSERT` (active in release), `EngineException` hierarchy.

---

## 5. Game

### 5.1 Bootstrap and context

```cpp
// pokemon_rpg/core/GameContext.h
struct GameContext {
    EngineServices     engine;     // input, const assets, states, clock, resources (S23)
    EventBus&          events;     // owned by PokemonGame (S12)
    const GameConfig&  config;     // tile size, resolution, tuning (S05)
    Random&            random;     // seeded (S05)
    const ContentManifest& content; // start scene, UI font (S20)
    const SessionContent& sessionContent; // prefabs, scenes, player (A08b)
};
```

`PokemonGame` (`pokemon_rpg/app/`) owns `GameConfig`, `Random`, `EventBus`, the `ContentManifest` and the `SessionContent`. `Application` owns `PokemonGame`. The
game dispatches its bus in `onFrameEnd`, so events are delivered **every frame, even while an overlay is open**.

### 5.2 Gameplay session

```mermaid
flowchart TD
    GPS["GameplayState (presentation)<br/>bindings, overlays, rendering,<br/>implements IInteractionPresenter"]
    GS["GameSession (session/)<br/>constructed ⇒ playable"]
    SC["SessionContent (owned by PokemonGame)<br/>prefabs, scenes, player"]
    W["World: Registry, Map<br/>(S29: SpatialIndex is a GameSession member, D39)"]
    SCH["SystemScheduler&lt;SessionContext&gt;"]
    INV["InventoryService (domain)"]
    DIR["InteractionDirector (domain)"]
    SUBS["vector&lt;Subscription&gt; (in the director)"]
    IDS["player_, camera_ (EntityID)"]

    GPS -->|"unique_ptr: owns"| GS
    GS -.->|"const&"| SC
    GS -->|value| W
    GS -->|value| SCH
    GS -->|value| INV
    GS -->|value| DIR
    DIR -->|value| SUBS
    GS -->|value| IDS
    DIR -.->|"IInteractionPresenter& (port)"| GPS
```

- `GameSession(const SessionDeps&, sceneId, spawn = "default")` enters the scene at one of its named spawns, spawns the
  player and camera, and builds the schedule. If construction throws, nothing is half-built. Scene ids are strings (D44).
- `GameSession::tick(const FrameTime&, const PlayerControlComponent&)` runs the scheduler (the control part of
  `GameplayIntent`).
- `requestMapChange(sceneId, spawn = "default")` is deferred to the end of the tick. It reloads, respawns, then publishes
  `MapLoaded{sceneId, player, camera}`. Anything that holds entity ids subscribes and rebinds.
- `GameplayState` owns `unique_ptr<GameSession>`, creates it in `onEnter` and destroys it in `onExit`. Overlays get
  **services** (`InventoryService&`, `EvolutionService&`), never `Registry&`.
- The session also owns `HealthService`, `BattleDirector`, `EvolutionService` and `ProgressionService` (battle and
  exp_evo plans), and binds the evolution's `FormApplyFn` to its forms (`SessionContent::forms`). A map change carries
  the player's inventory, health, creature, exp and stats over (`PlayerCarryOver`).

### 5.3 Frame schedule (S11) ✔

Registered in `buildSessionSchedule` (`session/SessionSchedule.cpp`), the only place the order is written down.

| Stage | Systems (in order) |
|---|---|
| Input | — (intent is polled by `GameplayState` and stored in `SessionContext::intent` by `GameSession::tick`) |
| FixedUpdate | `SpatialIndex` (S29) → `PlayerMovement` → `CreatureAI` (skips combatants, battle B06) → `BattleAI` (battle B11: `BattleAISystem::update`, the opponent walks into its move's reach and sets its attack intent on cooldown + jitter, D61) → `AIMovement` (B11: also a battle AI without `WanderAIComponent`) → `BattleCommands` (battle B06: `BattleDirector::update`, cooldowns and the end checks; B10: the player's attack press → its `CombatIntent`, used once by `update` after the end checks) → `MoveMotion` (battle B09: `MoveMotionSystem::update`, dashes advance, re-index, append hits) → `BattleResolve` (battle B08: `BattleDirector::resolveHits(ctx.hits)`, damage, faint, the end) → `Direction` [E] → `VelocityIntegration` [E] → `ItemPickup` → `Warp` → `InteractionDetect` → `TouchDetect` → `ProximityDetect` (battle B05) → `Lifetime` → `ConsumeInputPresses` (presses act in the first fixed step after them, once). *S29:* `SpatialIndex` rebuilds the grid first; `PlayerMovement` and `AIMovement` re-index each entity right after moving it (D39). *A10:* `Warp` asks for a map change when the player walks into a warp (applied at the end of the tick); `TouchDetect` starts a `touch` interactable the player walks into, after the press of the same step (D48) |
| Update | `InteractionDirector` (timed steps, frame `dt`) |
| PostUpdate | `EvolutionCheck` (exp_evo E08: `ProgressionService::update`, a pending evolution is shown when no battle and no script runs, D69) → `MovementAnimation` (state → clip) → `HealthBar` (battle B07: eases `HealthBarComponent::shown` towards `currentHP / maxHP` at `battle.healthBar.easeRate`, frame `dt`) → `FloatingText` |
| Presentation | `Animation` [E] (playback) → `Camera` [E] |

Then `PokemonGame::onFrameEnd` dispatches the event bus. All simulation uses `fixedDt`. Presentation uses the
frame `dt`. `MovementSystem`'s private 1/20 s clamp is removed.

### 5.4 Domain services and ports

| Type | Layer | Responsibility |
|---|---|---|
| `InventoryService` (S04) | domain | `grant(owner, item, qty) → Result<int, InventoryError>`, `use(owner, item) → Result<UseOutcome, InventoryError>`. Publishes facts `ItemGranted`, `ItemUsed`. The only code that mutates `InventoryComponent` |
| `ItemEffectRegistry` (S22) | content + domain | `"effects": [{"type":"heal","amount":20}, {"type":"interaction","interaction":"..."}]` parsed by `ItemEffectRegistry` (content, keyed by `"type"`), applied by `ItemEffectHandlers` (domain, keyed by type) in `InventoryService::use` (D32) |
| `InteractionDirector` (S14, S21) | domain | Runs one script at a time. Steps are types (`DialogueStep`, `WaitStep`, `GrantItemStep`, `BattleStep`, `AnimationStep`) created by a `StepRegistry` (content) keyed by `"type"` and run by `StepHandlers` (domain) keyed by type (D31). Interactions run once per target (map placement) by default; `"repeatable": true` opts in (D6). *A11:* `choice` and `if` hold step lists; the director runs a stack of them (D46) |
| `BattleDirector` (battle B06–B11) | domain | The only code that starts or ends a battle and that changes HP in one (D50, D51): `start(setup, onDone)`, `useMove(user, slot, aim)`, `update(dt)` (cooldowns, the end checks, then each combatant's `CombatIntent`), `resolveHits(hits)` (`DamageCalc`). Publishes `BattleStarted`, `CombatantDamaged`, `CombatantFainted`, `BattleEnded`. Owned by `GameSession`; started only by a script's `battle` step. Moves start through `MoveRunner` (motion handlers keyed by C++ type, D52). See [game-battle](docs/architecture/modules/game-battle.md) |
| `IInteractionPresenter` (S14) | domain (port) | `showDialogue(text, onDone)`, `showChoice(text, labels, onChosen)` (A11; also the pick menu when several interactions are in reach, battle B04, D53); `startBattle` was removed in battle B06 (a battle is not UI and has no port method). Implemented by `StateStackPresenter` in `state/` |
| `HealthService` (exp_evo E04) | domain | The only code that changes `HealthComponent` after spawn (D66): `damage`, `heal`, `restore`, `setMax` (keeps the damage). Held by `BattleDirector`, `InventoryService` (heal effect), `ProgressionService` and `EvolutionService` |
| `ProgressionService` (exp_evo E05, E08) | domain | The only code that changes exp and level (D65): exp for a `Won` against a wild opponent (`BattleEnded`), `grant(entity, n)` (levels, stats, max HP), publishes `ExperienceGained`, `LeveledUp`; marks a creature that can evolve and shows it through `IEvolutionPresenter` from `update(busy)` (stage `EvolutionCheck`), one at a time (D69). See [game-progression](docs/architecture/modules/game-progression.md) |
| `EvolutionService` (exp_evo E08) | domain | The only code that changes a creature's species: `prepare`, `setWhite`, `showForm`, `commit` (species, stats, max HP, the form, publishes `Evolved`), `cancel`. Forms (`prefabs/forms/<id>`, D64) through `FormApplyFn`, bound by `GameSession` (apply, then `FreeSpot::settle`) |
| `IEvolutionPresenter` (exp_evo E08) | domain (port) | `showEvolution(evolution, view, onDone(evolved))`. Implemented by `StateStackPresenter`: two dialogue lines around `EvolutionState` (E09) |
| `INavigationQuery` (S15) | world (port) | `inBounds(AABB)`, `isPassable(AABB, Traversal)`, `isBlocked(AABB, EntityID self)`. Implemented by `SessionNavigation` in `session/` (D25: `World` stays entity-free; `Map` answers the tile part). Used by movement; AI takes it when it first needs the map |

### 5.5 World

- `Scene` (`session/`, A08a): one scene file, compiled: the `Map`, named spawns, and one list of entities, each a prefab
  with its overrides merged. `SceneParser` builds it, and `SceneLibrary` compiles every scene at startup, so entering one
  parses nothing and can't fail (D44).
- `SceneSpawner` (`session/`): creates a scene's entities in file order. An interactable gets the target key
  `<scene>/<entity id>`. `World::replaceMap(Map)` clears the registry and assigns the map in place (D26).
- `Map` keeps tiles as values (not entities): `Tile` is terrain and traversal, and the art is in layers of tile numbers,
  each with its own `Tileset` (A05, D43). `Traversal` (formerly `MovementMode`) lives in
  `world/Traversal.h`.

### 5.6 Presentation

- States: `GameplayState` (bottom), overlays `PauseState`, `InventoryState`, `DialogueState`, `ChoiceState`, created
  through `StateFactory`. In a battle `GameplayState` also draws the health bars (`HealthBarRenderer`), the aim marker
  (`AimMarkerRenderer`) and damage numbers (`DamagePopup`, from `CombatantDamaged`), and keys 1–4 attack towards the
  mouse (`AttackCommand`, D55). Always: the player HUD (`PlayerHudRenderer`: name, level, exp bar), the "+N Exp" and
  "Lv. N!" popups, and a sprite's white flash during an evolution (`SpriteFlashComponent` → `SpriteDraw::flash`, a
  shader in `SFMLRenderer`, D67). `EvolutionState` is the evolution screen (exp_evo E09); dialogue text wraps to its
  box (`TextWrap`, `RenderSystem::textWidth`).
- UI lays out against the **current viewport** (`RenderSystem::viewportSize()`), not compile-time constants.
- `InventoryState` calls `InventoryService::use` synchronously and refreshes from the result.

---

## 6. Events and commands

| | Event (fact) | Command (request) |
|---|---|---|
| Naming | Past tense: `ItemUsed`, `ItemGranted`, `MapLoaded` | Imperative method on a service: `inventory.use(...)`, `session.requestMapChange(...)` |
| Delivery | `EventBus::publish`, dispatched in `onFrameEnd` | Synchronous call that returns `Result` |
| Handlers | 0..n subscribers, **must not repeat the state change** the fact reports | Exactly one owner |
| Example rule | `ItemGranted` drives popups and sounds. It never adds to the inventory | `InventoryService::grant` adds, then publishes `ItemGranted` |

Each event alternative must have at least one producer when it is added (no speculative events).

---

## 7. Ownership and lifetime rules

1. `Application` owns the game, and the game owns everything session-independent (bus, config, RNG).
2. `GameSession` owns everything that refers to the registry. Nothing outside the session holds `Registry&`.
3. Overlays receive services owned by the session. They stay valid because the session can't be destroyed while
   an overlay is above `GameplayState` (map changes are deferred to the end of `tick`, which doesn't run while an
   overlay blocks updates).
4. Long-lived references to content use `AssetHandle<T>` (S19). `const T*` from `find` is for transient use.
5. Entity ids are weak. Code that caches one either subscribes to `MapLoaded` or re-resolves it each frame.
6. Event subscriptions are kept in a `SubscriptionSet` member (declared last) of the object whose `this` they capture.
   Callbacks handed elsewhere that capture `this` are guarded by its `LifetimeToken` (R11).
7. `Result` is `[[nodiscard]]`. Ignoring one needs an explicit `(void)` with a comment.

## 8. Error policy (unchanged, now applied consistently)

| Channel | Use for |
|---|---|
| `Result<T,E>` | Expected, recoverable failures (lookups, commands) |
| `ENGINE_ASSERT` | Broken invariants (programmer error). Active in release |
| `EngineException` | Cannot start: missing files, invalid content (collected list), window failure |
| Log once + placeholder | Missing texture/tile at runtime (should be impossible after S18–S19) |

Content files are read through `JsonReader`, which reports unknown keys. Other JSON access uses `at()` (required) or
`value()` (optional), never `operator[]` on a `const json`.

---

## 9. Old code → current design

Every row is done. The *Not implemented* items elsewhere in this file are: interpolation with
`FrameTime::alpha` (§4.1), and script animations (`AnimationStep` is a stub, §10).

| Old code | Now | Step |
|---|---|---|
| no tests | `engine_tests` ✔ (S01), `pokemon_rpg_tests` ✔ (S02) (doctest + CTest) | S01, S02 |
| `ItemPickupSystem` + `GameplayEventHandler` both add items | `InventoryService::grant` ✔ (S04), fact `ItemGranted` ✔ (S12) | S04 |
| `InventoryState` pushes `ItemConsumed` | `InventoryService::use` (sync) ✔ (S04) | S04 |
| `GameConstants::TILE_SIZE`, `GAME_RESOLUTION_*` read everywhere | `GameConfig` in `GameContext` ✔; UI uses viewport ✔ (S05) | S05 |
| `std::rand()` | `Random` (seeded, injected) ✔ (S05) | S05 |
| `IGameState::Update(float)` | `update(const FrameTime&)` ✔, fixed step consumed ✔ (S06) | S06 |
| `Application(IGame&)`, `main` declaration order | `Application(unique_ptr<IGame>)` ✔, `onFrameEnd` ✔, `onShutdown` ✔, `onExit` at shutdown ✔ (S07) | S07 |
| system order split across `GameController::update` + `GameplayState::Update` | `SystemScheduler` ✔ (S08), stages in `GameSession` ✔ (S11) | S08, S11 |
| `EventQueue<GameEvent>` drained only in `GameplayState::Update` | `EventBus` ✔ (S09) dispatched in `onFrameEnd` ✔ (S12; `InteractionManager` holds the subscriptions until S14) | S09, S12 |
| `GameController`, nullable `controller_`/`eventHandler_` | `GameSession` ✔ (S10; `interactions_`/`eventHandler_` stay in `GameplayState` until S14/S12) | S10 |
| `changeMap` (no caller, desyncs camera/interaction) | `requestMapChange` + `MapLoaded` ✔ (S13; `InteractionManager` aborts on `MapLoaded`, Debug F5 cycles maps 1 ⇄ 2) | S13 |
| `pokemon_rpg/ecs/interaction/InteractionManager` pushes states | `domain/interaction/InteractionDirector` + `IInteractionPresenter` ✔ (S14; owned by `GameSession`, `StateStackPresenter` in `state/`) | S14 |
| `MovementSystem` → `Map`, `Tile` → `MovementMode` | `INavigationQuery` ✔ (S15; `SessionNavigation` in `session/`, D25), `world/Traversal.h` ✔ (S15) | S15 |
| `MapLoader` parses and spawns | parsing and spawning split ✔ (S16, D26), links checked at startup ✔ (S30b, D40); now `SceneParser`, `SceneLibrary` and `SceneSpawner` ✔ (A08, D44) | S16, S30b, A08 |
| include cycles allowed | `check_layers` ✔ (S17; `assets/` → `content/`, `PokemonGame` in `app/`, header-only factories moved to `.cpp`) | S17 |
| lenient parsers, runtime hangs on bad data | validate phase, `file:id` errors ✔ (S18, D28; runtime guards kept as cheap checks) | S18 |
| string ids + raw `const T*` held across frames | `AssetHandle<T>`, link phase ✔ (S19, D29; `InteractionDirector` holds a handle) | S19 |
| hard-coded file list, map folder scan, `PROJECT_ROOT` + cwd paths | `IAssetResolver` ✔ (S20, D10, D30; `LaunchOptions`, build-time `copy_assets`, `/assets/` tracked); references must stay in the root and name a file ✔ (S30b, D40); `game.json` and files found by folder ✔ (A06, A08b, D42) | S20, S30b, A08 |
| archetypes + `Render`/`Collision`/`Animation`/`PmdAnimation` sections + factories in C++ | prefabs and scenes ✔ (D41, D45; the old path was deleted in A09) | A01–A09 |
| `InteractionStepData` union + `switch` | step types + `StepRegistry`, once-by-default / `repeatable` ✔ (S21, D31; `StepHandlers` in domain run them, completion keyed by map placement in `InteractionFlags`) | S21 |
| `healAmount` branch, unused `interactionId` | `ItemEffectRegistry` ✔ (S22, D32; `ItemEffectHandlers` apply them, legacy fields removed in S30 (a parse error, D40), shared `TypeRegistry` with steps) | S22 |
| `UIFont` static cache, `GameplayState::font_`, atlas double load | engine `ResourceCache` ✔ (S23, D33; index handles, one INFO line per file read, placeholder + one ERROR on failure) | S23 |
| SFML types in engine render API | engine value types + handles ✔ (S24, D34; `Vec2`/`Rect`/`Color`, text as `ResolvedText`, backend in `engine/src`, boundary rule; `sf::Event` exception removed in S25) | S24 |
| polled global keyboard, hard-coded Esc/I | event-driven input, all keys bound ✔ (S25, D35; engine `Key`/`WindowEvent`, `GameplayIntent` + `GameplayBindings`, boundary rule covers `input/`) | S25 |
| `stable_sort` of fat renderables, no culling | sort keys, culling ✔ (S26, D36; POD commands + `SortKey`, `SpriteDraw` backend type, sprite and tile culling, draw stats) | S26 |
| `Component` base, `EntityID{}` valid, `view` → vector + rehash `get` | `EntityID{}` == `NullEntity` ✔ (S03); aggregates, `each`, alive asserts ✔ (S27, D37; `Component.h` deleted, `each`/`collect`, const `get`/`has`/`each`/`collect`, `add` death test) | S03, S27 |
| `unordered_map` pools | sparse sets ✔ (S28, D38; paged sparse index, swap-and-pop, Debug-only guard on add/remove during `each`, `each<A,B,C>` over 10k entities about 4× faster) | S28 |
| O(n²) collision scan, "first overlap wins" | uniform-grid `SpatialIndex`, nearest interactable ✔ (S29, D39; `world/SpatialIndex` broad phase, `session/SessionSpatial` rebuild per fixed step + re-index after each move, `isBlocked`/pickups/interaction query it, nearest by centre distance, ties to the lower id) | S29 |
| `BattleStep` stub, `IInteractionPresenter::startBattle`, `WildSpawnComponent` | real-time battles in the world ✔ (battle B01–B12, D50–D62; types, species and moves as content, `CreatureComponent` + stats, `BattleDirector`, the dash, `BattleAISystem`, health bars; shipped in `route_1` and `viridian_forest`) | B01–B12 |
| one interaction per entity | `InteractableComponent::options` and the pick menu ✔ (battle B04, D53), the `proximity` trigger ✔ (B05) | B04, B05 |
| `HealthComponent::Heal`/`Damage` called from anywhere | `HealthService`, the one writer ✔ (exp_evo E04, D66) | E04 |
| fixed level, no exp, a sheet sprite for the player | the player is a level 5 Squirtle (forms from `import_pokemon.py`, D64) ✔, exp and levels (`ProgressionService`, `Experience` curves, D65, D68) ✔, the HUD ✔, evolution with its screen (`EvolutionService`, `EvolutionState`, D67, D69) ✔, wild Pokemon for it on both maps ✔ (exp_evo E01–E10) | E01–E10 |

## 10. Non-goals (for this plan)

- Multithreading, hot reload, save/load format (the `onExit`/`onShutdown` hooks make room for them).
- Replacing SFML or the custom ECS with a third-party library.
- A general tilemap module in the engine (only one game uses it).
- Gameplay features beyond battles (surfing, trainer battles, saving). Stubs stay stubs, but they plug in through the
  registries. Battles were added by the battle plan (B01–B12): [docs/battle/ARCHITECTURE.md](docs/battle/ARCHITECTURE.md)
  is their design, [game-battle](docs/architecture/modules/game-battle.md) how the code does it.
