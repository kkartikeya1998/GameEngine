# Restructure: target design

Status: **accepted** (owner, 2026-12-16): decisions D71–D77 in [DECISIONS.md](../02_refactor/DECISIONS.md).
Scope (owner, 2026-12-17): §2 (systems, D74) is not carried out; §3.2 only as a game `GameplayRenderer` (no engine pass
interface); §5.1 only `FeedbackPopups` (with §3.2's renderer); §5.2 not carried out (R14 rejected); §7 only the comment format. The rest is. Plan: [PLAN.md](PLAN.md) · Progress: [PROGRESS.md](PROGRESS.md).

The codebase is already in good shape after S01–S30, A01–A12, B01–B12 and E01–E10. It has layers that the build
enforces, ports for UI, a staged scheduler, a typed event bus and registries for content types. This plan doesn't
redesign it. It goes after what is still uneven:

1. **Layout.** The engine is a self-contained folder, but the two games are spread over `include/game`,
   `include/flappy`, `src/game`, `src/flappy`, `src/main.cpp`, `src/flappy_main.cpp`, `tests/game`, `assets/`,
   `flappy_assets/`, `maps/` and `scripts/`.
2. **No namespaces.** Every type is global. The RPG and Flappy each define a global `class Random`, and only
   separate executables keep that from being an ODR violation.
3. **Systems.** They are already run uniformly by `SystemScheduler<Ctx>::runFrame`, but each is registered through
   a hand-written lambda, signatures and names vary (`InteractionSystem::Update`, `MovementSystem::update`), and some
   things called systems are really queries (`CollisionSystem`, `InventorySystem`, `ItemPickupSystem`).
4. **Repeated patterns, written out each time**: three type-keyed handler maps, four "alive token" callbacks, five
   `std::vector<Subscription>` members, two `Random`s, six render helpers with the same shape.
5. **Big classes**: `GameplayState` (input, overlays, debug keys, event popups and the whole render pass) and
   `GameSession` (construction order of ten services).
6. **Engine seams**: `Application` hard-wires `SFMLRenderer`, so the main loop can't run headless in a test.
7. **API documentation**: there are good prose comments, but no uniform format and no generated reference.

---

## 1. Layout and naming

### 1.1 Old

```mermaid
flowchart LR
    subgraph root["repo root"]
        E["engine/<br/>include/engine/** · src/** · third_party/"]
        IG["include/game/**"]
        IF["include/flappy/**"]
        SG["src/game/** · src/main.cpp"]
        SF["src/flappy/** · src/flappy_main.cpp"]
        T["tests/engine · tests/game · tests/flappy"]
        A["assets/ · maps/ · scripts/"]
        FA["flappy_assets/"]
        D["docs/ · pokemon_docs/ · archive/"]
        TL["tools/check_*.cmake"]
        R["CMakeLists.txt (engine + game + flappy targets inline)"]
    end
```

### 1.2 New (D71)

Each project has the same shape: `include/<name>/<layer>/`, `src/<layer>/`, `app/main.cpp` (games only),
`tests/`, `CMakeLists.txt`, and its own content.

```mermaid
flowchart LR
    subgraph root["repo root"]
        R["CMakeLists.txt: options, FetchContent, add_subdirectory × 3"]
        CM["cmake/: project_warnings, add_project_tests, copy_assets"]
        subgraph engine["engine/"]
            E1["include/engine/&lt;module&gt;/ · src/&lt;module&gt;/ · tests/ · third_party/"]
        end
        subgraph games["games/"]
            subgraph rpg["pokemon_rpg/"]
                P1["include/pokemon_rpg/&lt;layer&gt;/ · src/&lt;layer&gt;/ · app/main.cpp"]
                P2["tests/ (+ fixtures/) · assets/ · maps/ · scripts/ · layers.cmake"]
            end
            subgraph fl["flappy/"]
                F1["include/flappy/&lt;layer&gt;/ · src/&lt;layer&gt;/ · app/main.cpp"]
                F2["tests/ · assets/ · layers.cmake"]
            end
        end
        TL["tools/: check_engine_boundary, check_layers (reads games/&lt;g&gt;/layers.cmake)"]
        D["docs/: engine/ · pokemon_rpg/ (incl. design/ from pokemon_docs) · flappy/ · plans"]
    end
```

| Old | New |
|---|---|
| CMake target `game`, exe `PokemonProject`, `game_tests` | `pokemon_rpg` (lib), `PokemonRPG` (exe), `pokemon_rpg_tests` |
| `flappy`, `Flappy`, `flappy_tests` | unchanged names, new folder |
| `#include "game/session/GameSession.h"` | `#include "pokemon_rpg/session/GameSession.h"` |
| layer table hard-coded in `tools/check_layers.cmake` | `games/<g>/layers.cmake`, one table per game; the tool is generic |
| `scripts/import_pokemon.py`, `import_tiled.py` | `games/pokemon_rpg/scripts/` (paths in the scripts follow) |

### 1.3 Namespaces (D72)

`engine::`, `pokemon_rpg::`, `flappy::`, plus `detail` for internals. No namespace per layer: the folder already
says the layer, and a second level only makes names longer. The existing "namespace as module" systems
(`MovementSystem::update`) stay, nested inside the project namespace.

### 1.4 Naming (D73)

D7 says "don't mass-rename existing APIs". This plan touches every file anyway, so it's the one cheap moment
to make the names uniform. Proposed:

| Kind | Rule | Examples that change |
|---|---|---|
| Functions and methods | `camelCase` | `IGameState::OnEnter/Update/Render` → `onEnter/update/render`, `StateMachine::Push/Pop`, `IGame::Config/RegisterAssets/CreateInitialState`, `InputManager::WasKeyPressed`, `GameClock::BeginFrame`, `InteractionSystem::Update/UpdateTouch` |
| Something that runs every frame on the registry | `XSystem` | unchanged |
| Something that answers questions or applies rules, with no per-frame run | `XQuery` / `XRules` | `CollisionSystem` → `CollisionQuery`, `InventorySystem` → `InventoryRules`, `ItemPickupSystem` → `ItemPickup` |
| Factory functions | `makeX` | `StateFactory::MakePause` → `makePause` |

---

## 2. Systems: one interface for updating (task 2)

### 2.1 What exists

`SystemScheduler<Ctx>` already runs every system the same way: `runFrame(ctx, frameTime)` goes through the stages,
and each entry is a `std::function<void(Ctx&, float)>`. So the "call update for each of them separately" step is
already gone. What is still uneven is **registration**: `buildSessionSchedule` holds 25 lambdas, each unpacking
`SessionContext` differently, and names, stages and comments are written there and not next to the system.

```mermaid
classDiagram
    direction LR
    class SystemScheduler~Ctx~ {
        +add(Stage, string name, function~void(Ctx&,float)~)
        +runFrame(Ctx&, FrameTime)
        +order(Stage) vector~string_view~
    }
    class SessionContext {
        <<struct, 17 references>>
        registry, map, navigation, spatial, intent
        player, camera, events, config, random
        animation, grantItem, changeMap, hits
        battles, interactions, progression
    }
    class buildSessionSchedule {
        <<free function, 25 lambdas>>
    }
    class MovementSystem { <<namespace>> +update(Registry&, EntityID, INavigationQuery&, float, PlayerControlComponent*) }
    class WarpSystem { <<namespace>> +update(Registry&, EntityID, bool, MapChangeFn&) }
    class InteractionSystem { <<namespace>> +Update(...) +UpdateTouch(...) +UpdateProximity(...) }
    class CollisionSystem { <<namespace, a query>> +isAreaBlocked(...) }
    class AnimationSystem { <<class, holds assets>> +update(Registry&, float) }
    class BattleDirector { +update(float) +resolveHits(hits) +start() +useMove() }
    class ProgressionService { +update(bool busy) +grant() }
    buildSessionSchedule ..> SystemScheduler~Ctx~ : add × 25
    buildSessionSchedule ..> MovementSystem : lambda
    buildSessionSchedule ..> WarpSystem : lambda
    buildSessionSchedule ..> InteractionSystem : 3 lambdas
    buildSessionSchedule ..> AnimationSystem : lambda
    buildSessionSchedule ..> BattleDirector : lambda
    buildSessionSchedule ..> ProgressionService : lambda (computes busy)
    SystemScheduler~Ctx~ ..> SessionContext : passes
```

### 2.2 Proposal (D74): a static interface (C++20 concept) and a descriptor per system

*Not carried out: R08 and R09 were rejected (owner, 2026-12-17). Kept as the record.*

Two levels, so that systems stay pure and testable (rule 4.3 of the skill):

- **Kernel**: the pure free function with explicit arguments, as now. Unit tests call it directly.
- **Descriptor**: a small struct that names the system, gives its stage, and binds the context to the kernel.
  It satisfies the `engine::System<Ctx>` concept, so the scheduler registers it without a lambda.

```cpp
namespace engine {
template <class S, class Ctx>
concept System = requires(Ctx &ctx, float dt) {
    { S::kName }  -> std::convertible_to<std::string_view>;
    { S::kStage } -> std::convertible_to<Stage>;
    { S::run(ctx, dt) } -> std::same_as<void>;
};

// Optional: a system that only runs while a condition holds (battle systems, scripted pauses).
template <class S, class Ctx>
concept ConditionalSystem = System<S, Ctx> && requires(const Ctx &ctx) { { S::shouldRun(ctx) } -> std::same_as<bool>; };

template <class Ctx> class SystemScheduler {
public:
    template <System<Ctx> S> void add();                                // the new, uniform path
    template <class T> void add(Stage, std::string name, T &owner, void (T::*tick)(float)); // a stateful owner
    void add(Stage, std::string name, Fn fn);                           // kept: the escape hatch
    void runFrame(Ctx &, const FrameTime &);
};
}

// pokemon_rpg/session/systems/WarpSystems.h
struct WarpStep {
    static constexpr std::string_view kName = "Warp";
    static constexpr engine::Stage kStage = engine::Stage::FixedUpdate;
    static void run(SessionContext &c, float) { WarpSystem::update(c.registry, c.player, c.interactions.isRunning(), c.changeMap); }
};
// buildSessionSchedule: s.add<SpatialIndexStep>(); s.add<PlayerMovementStep>(); ... s.add<WarpStep>(); ...
```

Why a concept and not a virtual `ISystem<Ctx>` base: the descriptors have no state, so a virtual base would add
heap objects and a vtable only to call a static function. The concept is checked at compile time and gives
clear errors, and the scheduler still type-erases into its `std::function` table, so nothing about the run order
or `order()` changes. The trade-off: a concept can't load systems from a plugin at runtime. **If you prefer an
`ISystem` base anyway** (it is more familiar and works for runtime registration), the plan is the same, except
that descriptors become `final` classes and the scheduler owns `unique_ptr<ISystem<Ctx>>`. That is the
alternative in D74.

```mermaid
classDiagram
    direction LR
    class System~S, Ctx~ {
        <<concept>>
        S::kName : string_view
        S::kStage : Stage
        S::run(Ctx&, float)
    }
    class ConditionalSystem~S, Ctx~ {
        <<concept>>
        S::shouldRun(const Ctx&) bool
    }
    class SystemScheduler~Ctx~ {
        +add~S~()
        +add(Stage, name, T& owner, tick)
        +add(Stage, name, Fn)
        +runFrame(Ctx&, FrameTime)
        +order(Stage)
    }
    class WarpStep { <<descriptor>> kName = "Warp" · kStage = FixedUpdate · run() }
    class PlayerMovementStep { <<descriptor>> }
    class BattleCommandsStep { <<descriptor, ConditionalSystem>> shouldRun = battles.isRunning() }
    class WarpSystem { <<kernel, pure>> +update(Registry&, EntityID, bool, MapChangeFn&) }
    class MovementSystem { <<kernel, pure>> +update(...) }
    class CollisionQuery { <<query, not a system>> +isAreaBlocked(...) }
    ConditionalSystem~S, Ctx~ --|> System~S, Ctx~
    WarpStep ..|> System~S, Ctx~
    PlayerMovementStep ..|> System~S, Ctx~
    BattleCommandsStep ..|> ConditionalSystem~S, Ctx~
    WarpStep ..> WarpSystem : calls
    PlayerMovementStep ..> MovementSystem : calls
    MovementSystem ..> CollisionQuery : asks
    SystemScheduler~Ctx~ ..> System~S, Ctx~ : add~S~() requires
```

### 2.3 Which kinds of system need a different interface

| Kind | Examples now | Interface | Why it differs |
|---|---|---|---|
| **Simulation** (fixed step) | Movement, CreatureAI, BattleAI, MoveMotion, Direction, VelocityIntegration, Warp, Lifetime; Flappy: Flap, Gravity, Scroll, PipeSpawn, Score, Crash | `System<Ctx>`, stage `FixedUpdate` | — the common case |
| **Presentation update** (frame dt) | MovementAnimation, HealthBar, FloatingText, Animation, Camera | `System<Ctx>`, stage `PostUpdate`/`Presentation` | Same interface, different stage. The stage is part of the descriptor, so a fixed-step system can't run at frame rate by accident |
| **Stateful service with a tick** | `BattleDirector::update`, `InteractionDirector::update`, `ProgressionService::update(busy)`, `AnimationSystem` (holds assets) | The scheduler's `add(stage, name, owner, &T::tick)`, or a descriptor that calls the member | It owns state and has a **command API** too (`start`, `useMove`, `grant`). Putting the tick into `ISystem` would mix two roles. The tick is one entry in the schedule; the commands stay methods (ARCHITECTURE §6). `update(bool busy)` needs an adapter that computes `busy` |
| **Conditional** | BattleCommands / BattleResolve / MoveMotion only matter in a battle; Flappy's PipeSpawn only while the bird lives | `ConditionalSystem<Ctx>` (`shouldRun`) | The check moves out of the kernel into the schedule, where it can be seen and tested |
| **Render pass** | `MapRenderer`, `HealthBarRenderer`, `AimMarkerRenderer`, `PlayerHudRenderer`, the sprite and text loops in `GameplayState::Render`, Flappy's `ShapeRenderSystem` | `IRenderPass<View>` (§3) | Runs in `render`, not `update`; once per frame however many fixed steps ran; sees a **const** registry; writes only into the `RenderSystem`. Mixing it into `System` would let a render pass mutate the world |
| **Event reactor** | Popups in `GameplayState` (`CombatantDamaged`, `ExperienceGained`, `LeveledUp`), `FlappySession` (score), directors' `MapLoaded` | No update at all: subscribes in its constructor and owns a `SubscriptionSet` | It runs when the bus is dispatched (`OnFrameEnd`), not on a stage. Giving it an empty `update` would break LSP |
| **Query / rules** | `CollisionSystem::isAreaBlocked`, `InventorySystem::addItem/hasItem`, `ItemPickupSystem::pickup`, `CrashSystem::detect`, `FreeSpot::settle`, `SessionSpatial::boxOf` | Plain functions, renamed `XQuery`/`XRules` (D73) | They are called by systems and services and answer questions. They never run on their own |
| **Input sampling** | `KeyBindings::poll` in `GameplayState::Update`, then `GameSession::tick(ft, intent)` | Stays in the state | It reads the engine's `InputManager`, which the session doesn't see. `Stage::Input` stays empty |
| **Housekeeping at a boundary** | `SpatialIndex` (first in the step), `ConsumeInputPresses` (last in the step), the pending map change (after `runFrame`) | `System<Ctx>`, plus an optional `kOrder` hint (`First`/`Last`) that the scheduler checks | Their position is a correctness rule. Today only a comment protects it |
| **Startup / load** | `SceneSpawner`, content validators, `SessionContent::load` | Not systems | They run once, can fail (`Result`/exception), and run before a session exists |

---

## 3. Render passes (task 3)

### 3.1 Old

```mermaid
classDiagram
    direction LR
    class GameplayState {
        +Render(RenderSystem&, FrameTime)
        -culling, tile pass, sprite loop, debug boxes
        -health bars, aim marker, text loop, HUD
    }
    class MapRenderer { <<namespace>> +submitTiles(RenderSystem&, ResourceCache&, Map&, TileRange) }
    class HealthBarRenderer { <<namespace>> +submit(RenderSystem&, const Registry&, HealthBarConfig&) }
    class AimMarkerRenderer { <<namespace>> +submit(RenderSystem&, const Registry&, EntityID, Vec2f, AimMarkerConfig&) }
    class PlayerHudRenderer { <<namespace>> +submit(RenderSystem&, const Registry&, AssetDatabase&, EntityID, FontHandle, PlayerHudConfig&) }
    class ShapeRenderSystem { <<namespace, flappy>> +submit(const Registry&, RenderSystem&) }
    GameplayState ..> MapRenderer
    GameplayState ..> HealthBarRenderer
    GameplayState ..> AimMarkerRenderer
    GameplayState ..> PlayerHudRenderer
```

### 3.2 New

*Reduced (owner, 2026-12-17) (R12): `GameplayRenderer` is a game class that calls the existing renderers in today's order.
There is no `IRenderPass`/`RenderPipeline`, no class per pass, and Flappy is unchanged. The design below is the record.*

*Done in R12:* `pokemon_rpg::GameplayRenderer` (`state/GameplayRenderer.h`) holds four references (`ResourceCache&`,
`const AssetDatabase&`, `const InputManager&`, `const GameConfig&`, from `GameContext`) and no state.
`render(RenderSystem&, const GameSession&, FontHandle) const` submits the frame and **returns** the camera view;
`GameplayState` keeps it in `lastView_` for the next update's aim. No `WorldView`: the session is the only input.
`GameplayRendererTests` pins the order that reaches the backend.

```mermaid
classDiagram
    direction LR
    class IRenderPass~View~ {
        <<interface, engine>>
        +name() string_view
        +submit(const View&, RenderSystem&)*
    }
    class RenderPipeline~View~ {
        <<engine>>
        +add(unique_ptr~IRenderPass~)
        +render(const View&, RenderSystem&)
        +order() vector~string_view~
    }
    class WorldView {
        <<struct, pokemon_rpg>>
        const Registry& registry
        const Map& map
        CameraView camera
        Vec2f aim
        EntityID player
        FontHandle font
        const GameConfig& config
    }
    class TilePass
    class SpritePass
    class DebugColliderPass { <<Debug only>> }
    class HealthBarPass
    class AimMarkerPass
    class TextPass
    class PlayerHudPass
    class GameplayRenderer {
        -RenderPipeline~WorldView~ pipeline_
        +render(const GameSession&, RenderSystem&)
    }
    RenderPipeline~View~ o-- IRenderPass~View~ : owns, in order
    TilePass ..|> IRenderPass~View~
    SpritePass ..|> IRenderPass~View~
    DebugColliderPass ..|> IRenderPass~View~
    HealthBarPass ..|> IRenderPass~View~
    AimMarkerPass ..|> IRenderPass~View~
    TextPass ..|> IRenderPass~View~
    PlayerHudPass ..|> IRenderPass~View~
    GameplayRenderer *-- RenderPipeline~View~
    GameplayRenderer ..> WorldView : builds each frame
```

A virtual interface fits here, unlike for systems: passes have state (a font, cached config) and differ by build
(the debug pass), and there are few of them, called once per frame. The existing pure helpers (`barRects`,
`markerRect`, `layout`) stay as they are and are still tested directly. A pass is a thin class over them. Flappy
gets one pass (`ShapePass`) in the same pipeline.

---

## 4. Other shared abstractions (task 3)

### 4.1 Type-keyed handler maps

`StepHandlers`, `ItemEffectHandlers` and `MoveRunner` are three copies of "a `std::type_index` → handler map
over a polymorphic data base (`InteractionStep`, `ItemEffect`, `MoveMotion`), with `add<T>(handler)`
(`requires std::derived_from<T, Base>`) and a dispatch on `typeid(data)`". The content side already shares one
`TypeRegistry<TBase>` for the parsing. The domain side gets the matching `engine::TypeDispatcher<TBase, R, Args...>`.

```mermaid
classDiagram
    direction LR
    class StepHandlers { +add~TStep~(Handler) +run(step, StepContext&) StepStatus -map~type_index, AnyHandler~ }
    class ItemEffectHandlers { +add~TEffect~(Handler) +apply(effect, ItemUseContext&) -map~type_index, AnyHandler~ }
    class MoveRunner { +add~TMotion~(Handler) +start(motion, MoveStart, Registry&) bool -map~type_index, AnyHandler~ }
    note for StepHandlers "old: three copies of the same mechanism"
```

```mermaid
classDiagram
    direction LR
    class TypeDispatcher~TBase, R, Args~ {
        <<engine/utility>>
        +add~T~(function~R(const T&, Args...)~)
        +dispatch(const TBase&, Args...) R
        +handles~T~() bool
        +missing() vector~string_view~
    }
    class StepHandlers { <<using>> TypeDispatcher~InteractionStep, StepStatus, StepContext&~ }
    class ItemEffectHandlers { <<using>> TypeDispatcher~ItemEffect, void, ItemUseContext&~ }
    class MoveRunner { <<using>> TypeDispatcher~MoveMotion, bool, const MoveStart&, Registry&~ }
    StepHandlers --|> TypeDispatcher~TBase, R, Args~
    ItemEffectHandlers --|> TypeDispatcher~TBase, R, Args~
    MoveRunner --|> TypeDispatcher~TBase, R, Args~
```

`missing(registry)` lets a test assert that every type the content `TypeRegistry` can parse has a handler (today each class has its own
check, or none).

Done in R10, smaller: `add<T>`, `find(value)` (kept: every user must tell a missing handler from a result, so there is
no `dispatch`) and `missing(types)`, which takes the (name, `type_index`) pairs of the content registry's new
`TypeRegistry::types()`. No `handles<T>` (no user). The three classes derive from it and keep their factories.

### 4.2 Lifetime tokens and subscriptions

| Repeated now | Becomes (engine) |
|---|---|
| `std::shared_ptr<int> alive_ = make_shared<int>(0)` + `[alive = weak_ptr<int>(alive_), this]` in `BattleDirector`, `InteractionDirector`, `ProgressionService`, `EvolutionService`/`EvolutionState` | `engine::LifetimeToken`: `token_.guard(fn)` returns a callable that does nothing once its owner is gone. A non-copyable member, declared last |
| `std::vector<Subscription> subs_` in 5 classes, each with the same "declared last" comment | `engine::SubscriptionSet` (`add`, `clear`; RAII). The ordering comment is written once, in the type |

Done in R11. `EvolutionService::token()` is checked by others, who act when it has expired (the driver's `commit`
returns false, the presenter calls `onDone(false)`), so the token also gives a copyable `LifetimeToken::Watch` (`expired()`).

### 4.3 One `Random`

`engine::Random` holds the merged API (`range(int,int)`, `uniform(float,float)`, `chance(int)`). Each game keeps
its seed policy (`GameConfig::seed`). Two files are deleted.

### 4.4 Event headers

`GameEvents.h` (12 facts) is split by area: `events/BattleEvents.h`, `ProgressionEvents.h`, `InteractionEvents.h`,
`InventoryEvents.h`, `WorldEvents.h`. A subscriber includes only what it hears.

---

## 5. Decoupling the two big classes

### 5.1 `GameplayState`

*Reduced (owner, 2026-12-17): the renderer leaves in R12 and `FeedbackPopups` in R13; `GameplayInput`,
`IGameplayCommands` and `DebugCommands` are not made.*

*Done in R13:* `pokemon_rpg::FeedbackPopups` (`state/FeedbackPopups.h`) subscribes in its constructor
`(EventBus&, GameSession&, const GameConfig&)` to `CombatantDamaged`, `ExperienceGained` and `LeveledUp`, in an
`engine::SubscriptionSet`. `GameplayState` holds it as `std::optional<FeedbackPopups> popups_` (its last member, in
place of `subs_`), made in `onEnter` after the session and reset in `onExit` before it. The handlers lost their
`if (session_)` guards: the popups never outlive the session. Input and the debug keys stay in `GameplayState`.

```mermaid
classDiagram
    direction LR
    class GameplayState_old["GameplayState (old)"] {
        -GameContext ctx_
        -KeyBindings bindings_
        -CameraView lastView_
        -StateStackPresenter presenter_
        -unique_ptr~GameSession~ session_
        -vector~Subscription~ subs_
        +OnEnter() builds session, 3 subscriptions, font
        +Update() poll, aim, pause, inventory, F5, F7, tick
        +Render() 120 lines of passes
    }
```

```mermaid
classDiagram
    direction LR
    class GameplayState {
        -GameContext ctx_
        -StateStackPresenter presenter_
        -unique_ptr~GameSession~ session_
        -GameplayInput input_
        -GameplayRenderer renderer_
        -FeedbackPopups popups_
        +onEnter() / onExit()
        +update(ft) : input_.sample → commands → session_.tick
        +render(rs) : renderer_.render
    }
    class GameplayInput {
        -KeyBindings~GameplayIntent~ bindings_
        +sample(InputManager&, CameraView) GameplayIntent
    }
    class IGameplayCommands {
        <<port, state layer>>
        +openPause()
        +openInventory()
    }
    class DebugCommands { <<ENGINE_DEBUG>> +apply(GameplayIntent, GameSession&) F5, F7 }
    class FeedbackPopups {
        <<event reactor>>
        -SubscriptionSet subs_
        +FeedbackPopups(EventBus&, GameSession&, GameConfig&)
    }
    class GameplayRenderer
    class GameSession
    GameplayState *-- GameplayInput
    GameplayState *-- GameplayRenderer
    GameplayState *-- FeedbackPopups
    GameplayState ..|> IGameplayCommands
    GameplayState ..> DebugCommands
    FeedbackPopups ..> GameSession : popUp()
```

Each part can be tested without a window: `GameplayInput` with a fed `InputManager`, `FeedbackPopups` with a bus
and a `TestSession`, `GameplayRenderer` with the existing recording renderer in the render tests.

### 5.2 `GameSession`

*Not carried out (owner, 2026-12-17): R14 is rejected. Each proposed struct would have one user and the order would
still rest on member order; see *Scope* in the plan. The design below is the record.*

The session builds ten services whose construction order is guarded only by comments ("after world_ and health_:
holds references to them"). Proposed: one aggregate, `SessionServices`, owns the services in dependency order and
is built in one function, so the order is written in one place. Its ordering is then tested by construction: a
member that refers to another is constructed from it. `GameSession` keeps the world, the scheduler, the ids and
the map change.

```mermaid
classDiagram
    direction LR
    class GameSession_old["GameSession (old)"] {
        World world_
        SpatialIndex spatial_
        SessionNavigation navigation_
        HealthService health_
        InventoryService inventory_
        InteractionFlags flags_
        BattleDirector battles_
        EvolutionService evolution_
        ProgressionService progression_
        InteractionDirector interactions_
        AnimationSystem animation_
        ids, intent, pending change, fns, hits
        SessionScheduler scheduler_
        SessionContext ctx_
    }
```

```mermaid
classDiagram
    direction LR
    class GameSession {
        -World world_
        -SessionWorldIndex index_
        -SessionServices services_
        -SessionScheduler scheduler_
        -SessionState state_
        -SessionContext ctx_
        +tick(FrameTime, PlayerControlComponent)
        +requestMapChange(scene, spawn)
        +services() SessionServices&
    }
    class SessionWorldIndex { SpatialIndex spatial · SessionNavigation navigation }
    class SessionServices {
        <<aggregate, dependency order>>
        HealthService health
        InventoryService inventory
        BattleDirector battles
        EvolutionService evolution
        ProgressionService progression
        InteractionDirector interactions
        AnimationSystem animation
    }
    class SessionState { player, camera, intent, hits, pendingMapChange, flags }
    class SessionDeps { <<built from GameContext + presenters>> }
    GameSession *-- SessionWorldIndex
    GameSession *-- SessionServices
    GameSession *-- SessionState
    GameSession ..> SessionDeps
```

Not proposed: an interface in front of every service just so tests can mock it. The tests run the real services on
a real `Registry`, which is cheaper and checks more. Interfaces stay where a second implementation exists or is
needed: presenters, navigation, asset resolver, best-score store, and the new platform (§6).

---

## 6. Engine seam: the platform

`Application` constructs `SFMLRenderer` itself, so the main loop (`Run`) has no test. Proposed: inject the
backend through a factory, with SFML as the default.

*Done in R15:* `engine::RendererFactory` (`std::function<unique_ptr<IRenderer>(const EngineConfig&, ResourceCache&)>`,
named for what it returns) and `makeSfmlRenderer`, the default argument of `Application(unique_ptr<IGame>, RendererFactory)`;
neither game's `main` changed. No `runFrames(n)`: `HeadlessRenderer` (`engine/tests/support/`, header-only in
`engine_test_support`) reports itself closed after `HeadlessRun::frames` frames, so tests use `run()` itself. It also
returns scripted `WindowEvent`s per frame and counts each frame's draws. Tests: `ApplicationTests` (engine, 4), and
one headless run each in `PokemonGameTests` and `FlappyAppTests`.

```mermaid
classDiagram
    direction LR
    class Application_old["Application (old)"] {
        -unique_ptr~IGame~ game_
        -IRenderer* window_
        -unique_ptr~RenderSystem~ renderSystem_
        +Run() : constructs SFMLRenderer inside
    }
```

```mermaid
classDiagram
    direction LR
    class Application {
        +Application(unique_ptr~IGame~, PlatformFactory = makeSfmlPlatform)
        +run() int
        +runFrames(int n) : for tests
    }
    class IRenderer { <<interface, exists>> +pollEvent() +draw...() +isOpen() }
    class PlatformFactory { <<function>> unique_ptr~IRenderer~(EngineConfig, ResourceCache&) }
    class SFMLRenderer { <<engine private>> }
    class HeadlessRenderer { <<tests>> scripted WindowEvents, records draws }
    Application ..> PlatformFactory
    SFMLRenderer ..|> IRenderer
    HeadlessRenderer ..|> IRenderer
```

This makes `PokemonGameTests` and `FlappyAppTests` able to run real frames: start, N updates, quit, `OnExit`
order, no window.

---

## 7. API documentation (task 4)

*Only the format is used (owner, 2026-12-17), for headers that a step rewrites; the `docs` target and the reference
pass (R16–R18) were rejected.*

- Format: `///` Doxygen-compatible comments on **public** headers (`include/**`). A one-line summary (no `@brief`:
  `JAVADOC_AUTOBRIEF` takes the first sentence),
  then the contract: preconditions, what is returned or published, ownership and lifetime of references,
  invalidation (e.g. "invalidated by any add/remove in the same pool"), and the error channel (`Result`,
  assert, exception). `@param`/`@return` only where the name doesn't already say it.
- File header blocks (the current `// ---- X — ...` banners) become `/// @file` blocks with the same text.
- Private headers (`engine/src/**`) and `.cpp` files keep plain `//` comments.
- `doxygen` is not installed here. Proposed (D75): a `docs` target that exists only if `find_package(Doxygen)`
  succeeds, never part of `ALL`. The comments are useful in the IDE without it.
- `docs/01_architecture/**` stays the narrative "how it works" and links to the reference.

---

## 8. What stays as it is

- The custom ECS, sparse sets, `each`/`collect`, SFML behind the engine boundary.
- Systems as pure free functions (the descriptors only wrap them).
- Events vs commands, ports for UI, `Result`/assert/exception policy.
- The content pipeline (`registerFiles`, `TypeRegistry`, `ComponentRegistry`, generated scenes and forms).
- No singletons, no service locator: dependencies stay injected through constructors and context structs.
