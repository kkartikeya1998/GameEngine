# Game Core

> *Changed in S20:* `main` parses `LaunchOptions` (`--assets`, `--log`, `POKEMON_ASSETS`) and logs to
> `<exe dir>/game.log` by default, not `PROJECT_ROOT/game.log`. `PokemonGame(assetRoot)` reads the content manifest;
> the tile sheet and asset root in `EngineConfig` come from it. `GameContext` carries `const ContentManifest&`.

## 1. Overview

Game core is the top of the game executable. It connects the RPG to the engine and runs a gameplay session frame by frame.

| Location | Contents |
|---|---|
| `src/main.cpp` | Process entry point: logger sink, `PokemonGame`, `Application`, exception boundary |
| `include/game/core/`, `src/game/core/` | `PokemonGame` (the game's `IGame`), `GameContext` (engine services plus game services). *Changed in S17:* `PokemonGame` is in `include/game/app/`, `src/game/app/` (the only layer that may include `state/` and `content/` together); `GameContext` stays in `core/` |
| `include/game/gameplay/`, `src/game/gameplay/` | `GameController`: owns the `World` and the player, and runs the game's ECS systems in a fixed order. *Changed in S10:* replaced by `include/game/session/`, `src/game/session/` (`GameSession`) |
| `include/game/events/`, `src/game/events/` | `GameEvent` (a `std::variant` of event structs), `GameplayEventHandler` (drains the queue each gameplay frame) |
| `include/game/GameConstants.h` | Tile size, visible tiles, resolution, speeds, frame rate | *Changed in S05:* deleted; replaced by `include/game/core/GameConfig.h` and `Random.h` |

**How it fits together.** `PokemonGame` hands the engine three things: a config, the asset registrations and the first state. The first state, `GameplayState` (documented in [game-states-ui](game-states-ui.md)), owns a `GameController` and a `GameplayEventHandler` for the length of a session. Each frame, `GameplayState::Update` calls `GameController::update` for the game's systems. It then runs the engine's velocity integration, animation and camera systems, drains the game event queue, and advances the interaction script.

## 2. Build Structure

- **CMake project:** `PokemonProject` (root). This module is part of the `PokemonProject` executable target (`CMakeLists.txt:37`). It is not a separate library. *Changed in S02:* `src/game/**` is now the `game` static library; the `PokemonProject` exe is only `src/main.cpp`.
- **Translation units:**
  - `src/main.cpp`
  - `src/game/core/PokemonGame.cpp` (*Changed in S17:* `src/game/app/PokemonGame.cpp`)
  - `src/game/gameplay/GameController.cpp`
  - `src/game/events/GameplayEventHandler.cpp`

  `GameContext`, `GameEvents` and `GameConstants` are header-only. *Changed in S05:* `GameConstants` is gone; `GameConfig` and `Random` are header-only.
- **Depends on (engine):**
  - [engine-core](engine-core.md): `IGame`, `Application`, `EngineServices`, `IGameState`
  - [engine-support](engine-support.md): `EventQueue`, `Logger`, `FileSink`
  - [engine-ecs](engine-ecs.md): `Registry`, `EntityFactory`, `DirectionSystem`
  - [engine-assets](engine-assets.md): `AssetDatabase`
- **Depends on (game):**
  - [game-states-ui](game-states-ui.md): `StateFactory`, from `PokemonGame.cpp:8`
  - [game-world](game-world.md): `World`
  - [game-ecs](game-ecs.md): systems, components, `GameEntityFactory`, `PlayerFactory`, `InteractionManager`
  - [game-assets](game-assets.md): `GameAssets`, `AssetPaths`
- **Used by:**
  - `GameplayState`, which owns `GameController` and `GameplayEventHandler`
  - every state and `InteractionManager`, which take `GameContext`
  - most ECS systems, which read `GameConstants` (*Changed in S05:* they receive `GameConfig`/`Random` as arguments)
- **Include cycle:** `game-core ⇄ game-states-ui`. `PokemonGame.cpp` includes `StateFactory.h`, and `GameplayState.h` includes `GameController.h`, `GameplayEventHandler.h` and `GameContext.h` (`include/game/state/GameplayState.h:5-11`). See [project-overview §4](../project-overview.md#4-module-dependencies).

## 3. Important Classes

| Class | Kind | Role |
|---|---|---|
| `PokemonGame` | `final` class, implements `IGame` | Builds `EngineConfig` from `GameConstants`, registers game asset sections through `GameAssets`, and creates the first state. Owns the `EventQueue<GameEvent>`. `include/game/core/PokemonGame.h:15-24` | *Changed in S05:* owns `GameConfig` and `Random` (seeded from `GameConfig::seed`, logged at startup), derives `EngineConfig` from `GameConfig`, and passes both through `GameContext{engine, events, config, random}` |
| `GameContext` | aggregate struct | `EngineServices` by value plus `EventQueue<GameEvent>&`. Passed by value to every state and to `InteractionManager`. `include/game/core/GameContext.h:12-16` |
| `GameController` | concrete class | Owns the game's `EntityFactory` and the `World`. Spawns the player and runs the per-frame game systems in `update`. `include/game/gameplay/GameController.h:18-39`. *Changed in S04:* also owns `InventoryService` (`inventory()`, `itemGrant()`) | *Changed in S05:* also takes `const GameConfig&` and `Random&` (PokemonGame's) and passes them to `World::loadMap`, `CreatureAISystem::update` and `makePlayer` |
| `GameEvent` | `std::variant` of 9 structs | The game's event vocabulary. `include/game/events/GameEvents.h:10-24` |
| `GameplayEventHandler` | concrete class | Drains the queue with one `Handle` overload per alternative. It routes events to `InventorySystem` and `InteractionManager`. `include/game/events/GameplayEventHandler.h:14-37`. *Changed in S04:* constructed from `(events, InteractionManager&)`; `ItemPickedUp`/`ItemConsumed` handlers are empty (facts, D1) |
| `GameConstants` | namespace of `constexpr` | Single source for tile size, resolution, speeds and frame rate. `include/game/GameConstants.h:8-26` | *Changed in S05:* deleted. `GameConfig` (`include/game/core/GameConfig.h`) holds these values |

`GameplayState` and `InteractionManager` appear in the diagrams below because they own or call into this module. Their own pages are [game-states-ui](game-states-ui.md) and [game-ecs](game-ecs.md).

## 4. Class Relationships

```mermaid
classDiagram
    namespace Engine {
        class IGame {
            <<interface>>
            +Config() EngineConfig*
            +RegisterAssets(AssetDatabase&)*
            +CreateInitialState(EngineServices) unique_ptr~IGameState~*
        }
        class Application {
            +Application(unique_ptr~IGame~)
            +Run()
        }
        class EngineServices {
            <<struct>>
            +InputManager& input
            +const AssetDatabase& assets
            +StateMachine& states
            +const GameClock& clock
        }
        class EventQueue~T~ {
            -vector~T~ pending_
            +Push(T)
            +Drain(Handler)
        }
        class IGameState {
            <<abstract>>
        }
        class AssetDatabase
        class EntityFactory
        class Registry
        class AnimationSystem
    }
    namespace Game {
        class PokemonGame {
            -EventQueue~GameEvent~ events_
            +Config() EngineConfig
            +RegisterAssets(AssetDatabase&)
            +CreateInitialState(EngineServices) unique_ptr~IGameState~
        }
        class GameContext {
            <<struct>>
            +EngineServices engine
            +EventQueue~GameEvent~& events
        }
        class GameEvent {
            <<variant>>
            PlayerJumped
            InventoryOpened
            GamePaused
            GameResumed
            InteractionRequested
            DialogueFinished
            BattleFinished
            ItemConsumed
            ItemPickedUp
        }
        class StateFactory {
            <<namespace>>
            +MakeGameplay(GameContext) unique_ptr~IGameState~
        }
        class GameplayState {
            -GameContext ctx_
            -InteractionManager interactions_
            -AnimationSystem animationSystem_
            -unique_ptr~GameplayEventHandler~ eventHandler_
            -unique_ptr~GameController~ controller_
            -EntityID cameraEntity_
        }
        class GameController {
            -const AssetDatabase& assets_
            -EventQueue~GameEvent~& events_
            -EntityFactory entityFactory_
            -World world_
            -EntityID playerId_
            +update(float, PlayerControlComponent)
            +changeMap(int, float, float)
            +getWorld() World_ptr
            +getPlayer() EntityID
            -checkItemPickups()
        }
        class World {
            +registry() Registry&
            +getActiveMap() Map
            +loadMap(int)
        }
        class GameplayEventHandler {
            -EventQueue~GameEvent~& events_
            -const AssetDatabase& assets_
            -Registry& registry_
            -InteractionManager& interactions_
            +Process()
        }
        class InteractionManager {
            -GameContext ctx_
            +HandleRequested(InteractionRequested)
            +HandleDialogueFinished(DialogueFinished)
            +HandleBattleFinished(BattleFinished)
            +Update()
        }
    }

    IGame <|.. PokemonGame
    Application ..> IGame : ctor calls hooks
    PokemonGame "1" *-- "1" EventQueue : events_
    EventQueue "1" *-- "0..*" GameEvent : pending_
    PokemonGame ..> StateFactory : CreateInitialState
    StateFactory ..> GameplayState : creates
    IGameState <|-- GameplayState
    GameContext "1" *-- "1" EngineServices : engine (by value)
    GameContext --> EventQueue : events (ref)
    GameplayState "1" *-- "1" GameContext : ctx_
    GameplayState "1" *-- "1" InteractionManager : interactions_
    GameplayState "1" *-- "1" AnimationSystem : animationSystem_
    GameplayState "1" *-- "0..1" GameplayEventHandler : unique_ptr, OnEnter
    GameplayState "1" *-- "0..1" GameController : unique_ptr, OnEnter
    InteractionManager "1" *-- "1" GameContext : ctx_ (copy)
    GameController "1" *-- "1" EntityFactory : entityFactory_
    GameController "1" *-- "1" World : world_
    GameController --> AssetDatabase : assets_
    GameController --> EventQueue : events_
    World "1" *-- "1" Registry
    GameplayEventHandler --> EventQueue : drains
    GameplayEventHandler --> Registry : world's registry
    GameplayEventHandler --> InteractionManager : forwards events
    GameplayEventHandler --> AssetDatabase
```

Notes on the diagram:

- **`EventQueue` has one instantiation.** The only instantiation is `EventQueue<GameEvent>`. In the diagram it is written as the template `EventQueue~T~`, with `GameEvent` as the element type.
- **`GameEvent` is not a class.** It is `using GameEvent = std::variant<...>` (`GameEvents.h:20-24`). Its alternatives are listed inside the box. Each alternative is a plain struct. `InteractionRequested`, `ItemConsumed` and `ItemPickedUp` carry `EntityID`s and string ids. The others are empty, except `PlayerJumped`, which holds a position.
- **`getWorld()` never returns null.** It returns a raw pointer to the `world_` member (`GameController.h:23`). The pointer is non-owning. So the `if (!world)` check in `GameplayState::Render` (`src/game/state/GameplayState.cpp:147-149`) can never fire.
- **`EntityFactory` is declared before `World`.** `World` passes a `const EntityFactory&` to `MapLoader`, so the factory has to be constructed first (`GameController.h:33-34`). See [game-world](game-world.md).
- **`GameController` and `GameplayEventHandler` are `0..1`.** Both pointers are null between construction and `OnEnter`. They would be null again after `OnExit`, but at `8c8e9d2` that never happens (see §6.2).

## 5. Ownership Model

*Changed in S10:* `GameController` is gone. `GameSession` (`include/game/session/GameSession.h`) owns the `EntityFactory`, `World`, `InventoryService`, `AnimationSystem` and the player and camera ids; `GameplayState` owns `unique_ptr<GameSession> session_` (created in `OnEnter`, reset in `OnExit`).

```mermaid
flowchart TD
    MAIN["main() stack frame"]
    GAME[PokemonGame]
    EVQ["EventQueue#lt;GameEvent#gt;"]
    PEND["pending GameEvents<br/>(vector, by value)"]
    APP[Application]
    ADB[AssetDatabase]
    SM["StateMachine#lt;IGameState#gt;"]
    GPS[GameplayState]
    CTX1["GameContext ctx_"]
    IM[InteractionManager]
    CTX2["GameContext ctx_ (copy)"]
    META["InteractionAssetMetadata<br/>(active script)"]
    ANIM[AnimationSystem]
    BIND["KeyBindings#lt;PlayerControlComponent#gt;"]
    CMDS["Move/Sprint/Jump/Interact commands"]
    FONT[sf::Font]
    EH[GameplayEventHandler]
    CTRL[GameController]
    EF[EntityFactory]
    WORLD[World]
    REG[Registry]
    MAPOBJ["Map, MapLoader"]

    MAIN -->|"value: owns, declared 1st"| GAME
    MAIN -->|"value: owns, declared 2nd"| APP
    GAME -->|value: owns| EVQ
    EVQ -->|value: owns| PEND
    APP -->|value: owns| ADB
    APP -->|value: owns| SM
    SM -->|unique_ptr: owns| GPS
    GPS -->|value: owns| CTX1
    GPS -->|value: owns| IM
    GPS -->|value: owns| ANIM
    GPS -->|value: owns| BIND
    GPS -->|value: owns| FONT
    GPS -->|"unique_ptr: owns (OnEnter)"| EH
    GPS -->|"unique_ptr: owns (OnEnter)"| CTRL
    BIND -->|shared_ptr: shares| CMDS
    IM -->|value: owns| CTX2
    CTRL -->|value: owns| EF
    CTRL -->|value: owns| WORLD
    WORLD -->|value: owns| REG
    WORLD -->|value: owns| MAPOBJ
    ADB -->|"unique_ptr (repository): owns"| META

    CTX1 -.->|ref: non-owning| EVQ
    CTX2 -.->|ref: non-owning| EVQ
    CTX1 -.->|"refs: non-owning (EngineServices)"| ADB
    CTX1 -.->|"refs: non-owning (EngineServices)"| SM
    IM -.->|"ptr: non-owning (active_)"| META
    CTRL -.->|ref: non-owning| EVQ
    CTRL -.->|ref: non-owning| ADB
    EF -.->|ref: non-owning| ADB
    MAPOBJ -.->|"ref: non-owning (MapLoader)"| EF
    EH -.->|ref: non-owning| EVQ
    EH -.->|ref: non-owning| REG
    EH -.->|ref: non-owning| IM
    EH -.->|ref: non-owning| ADB
    ANIM -.->|ref: non-owning| ADB
```

### Ownership decisions

- **The event queue lives in the game object, not in a state.** `PokemonGame::events_` (`PokemonGame.h:23`) is the only `EventQueue<GameEvent>`. Every `GameContext` refers to it, and so do `GameController` and `GameplayEventHandler`. The queue owns events by value in a `std::vector` (`engine/include/engine/events/EventQueue.h:26`), so events need no heap allocation of their own. The `PokemonGame`-before-`Application` declaration in `src/main.cpp:15-16` keeps this reference valid for the lifetime of every state.
- **`GameContext` is copied, never shared.** It holds `EngineServices` by value and one reference (`GameContext.h:14-15`), so it is cheap to copy. A context built from a temporary still points at long-lived objects. Copies exist in:
  - every state (`GameplayState::ctx_`, and one per overlay)
  - `InteractionManager::ctx_` (`include/game/ecs/interaction/InteractionManager.h:16-17`, `58`). It is initialized from `GameplayState::ctx_`, which is declared before it (`GameplayState.h:28-29`).
- **Session objects are owned through `unique_ptr`.** `GameController` and `GameplayEventHandler` are created in `GameplayState::OnEnter`, not in the constructor (`src/game/state/GameplayState.cpp:66-74`). This keeps map and player loading out of `Application` construction. The cost is that `controller_` is nullable, and `Update` and `Render` dereference it without a check.
- **`GameController` owns the gameplay data, and the systems own nothing.** Entities and components live in `World::registry_` (see [game-world](game-world.md)). Systems are free functions or namespaces that take `Registry&`. The one exception is `AnimationSystem`, which has a warning cache and is owned by `GameplayState`, not by `GameController` (`GameplayState.h:30`).
- **`GameplayEventHandler` holds four references and owns nothing** (`GameplayEventHandler.h:23-26`). The `Registry&` is valid because the handler is created after `GameController`. `InteractionManager&` is valid because `interactions_` is a by-value member of the same `GameplayState`, declared earlier than `eventHandler_`.
- **Entity handles are not ownership.** `GameController::playerId_` and `GameplayState::cameraEntity_` are `EntityID` values (index and generation). They are valid only while the registry hasn't been cleared. `Registry::clear` bumps every generation (`engine/include/engine/ecs/Registry.h:42-49`), so after a map reload a stale id looks up as missing instead of aliasing a new entity.
- **`InteractionManager::active_` points into the asset database.** It is a non-owning `const InteractionAssetMetadata*` (`InteractionManager.h:60`). It stays valid because repositories are never rebuilt after `finalize()` (project-overview §7, rule 3).

## 6. Lifecycle

### 6.1 Bootstrap (process start → first frame)

```mermaid
flowchart TD
    A["main: Logger::AddSink(FileSink(PROJECT_ROOT/game.log))<br/>ConsoleSink commented out"]
    B["PokemonGame game;<br/>events_ default-constructed (empty)"]
    C["Application app(game)"]
    D["game.Config(): EngineConfig from GameConfig (S05)<br/>title, 1024×576, 60 fps, tile 128, tile sheet"]
    E["game.RegisterAssets(db) → GameAssets::registerAndLoad(db)"]
    F["game.CreateInitialState(services)<br/>→ StateFactory::MakeGameplay(GameContext{services, events_})"]
    G["GameplayState ctor:<br/>ctx_ copied → InteractionManager(ctx_)<br/>→ AnimationSystem(assets, PmdClipResolver::make)<br/>→ 11 key bindings (shared_ptr commands)"]
    H["states_.Push: queued, not yet on the stack"]
    I["app.Run(): first frame's states_.Update applies the Push<br/>→ GameplayState::OnEnter (6.2)"]
    X["any exception → LOG_FATAL(e.what()), return 1"]

    A --> B --> C --> D --> E --> F --> G --> H --> I
    C -.-> X
    I -.-> X
```

- **Config.** All engine config comes from `GameConstants` (`src/game/core/PokemonGame.cpp:10-20`). The tile sheet path comes from `AssetPaths` (`Assets::Objects::SIMPLE_SUMMER_TILES`). *Changed in S05:* it comes from `PokemonGame`'s `GameConfig`.
- **Asset registration.** `RegisterAssets` is a one-line forward to `GameAssets::registerAndLoad` (`PokemonGame.cpp:22-25`), covered in [game-assets](game-assets.md).
- **The first state's context.** `CreateInitialState` takes `EngineServices` by value and builds the `GameContext` inline (`PokemonGame.cpp:27-30`). This is the only `MakeGameplay` call in the code base.
- **The error boundary is `main`.** The `try` block covers construction and `Run()` (`src/main.cpp:13-24`). The `FileSink` is added before it, so construction failures are logged. The log goes to `PROJECT_ROOT/game.log`, the source tree, not the build directory (`src/main.cpp:12`).

### 6.2 Gameplay session (`GameController` and `GameplayEventHandler`)

*Changed in S10:* `GameController` is gone. `GameSession` (`include/game/session/GameSession.h`) owns the `EntityFactory`, `World`, `InventoryService`, `AnimationSystem` and the player and camera ids; `GameplayState` owns `unique_ptr<GameSession> session_` (created in `OnEnter`, reset in `OnExit`). Its constructor loads the map (id and spawn passed in by `GameplayState`, maps folder injectable for tests) and spawns the player and camera; `changeMap` respawns both, so the camera no longer desyncs (the `InteractionManager::actor_` problem remains until S13). `InteractionManager` and `GameplayEventHandler` are still owned by `GameplayState` (S14/S12), created after the session and reset before it.

*Changed in S04:* `OnEnter` creates `controller_`, then `interactions_` (now a `unique_ptr<InteractionManager>` given `controller_->itemGrant()`), then `eventHandler_`; `OnExit` resets them in reverse.

```mermaid
flowchart TD
    S0["GameplayState::OnEnter"]
    S1["make_unique#lt;GameController#gt;(map 1, x 200, y 800, assets, events)"]
    S2["entityFactory_ = makeGameEntityFactory(assets)<br/>adds 'interaction' and 'pmdAnimation' builders"]
    S3["world_(assets, entityFactory_) → MapLoader holds factory ref"]
    S4["world_.loadMap(1): registry_.clear() → MapLoader::loadInto<br/>tiles, objects, items, wild creatures"]
    S5["playerId_ = makePlayer(registry, factory, 200, 800)<br/>populate() Result discarded"]
    S6["make_unique#lt;GameplayEventHandler#gt;(events, assets, registry, interactions_)"]
    S7["open font_ (warn on failure)"]
    S8["create camera entity, CameraComponent;<br/>CameraSystem::update once so frame 1 is centred"]
    S9["active: Update/Render every frame while on top;<br/>Render only while an overlay is on top"]
    E1["OnExit (only via Pop/Replace of GameplayState):<br/>eventHandler_.reset() → controller_.reset()"]
    E2["Application shutdown (S07): Clear → OnExit<br/>eventHandler_, interactions_, controller_ reset in order"]

    S0 --> S1 --> S2 --> S3 --> S4 --> S5 --> S6 --> S7 --> S8 --> S9
    S9 -.->|no caller at 8c8e9d2| E1
    S9 --> E2
```

- **Construction order inside `GameController`** follows its initializer list (`src/game/gameplay/GameController.cpp:21-26`): `assets_`, `events_`, `entityFactory_`, `world_`. Then the body loads the map and spawns the player. The map id and spawn point are hard-coded in `GameplayState::OnEnter` (`GameplayState.cpp:66-71`).
- **The player is spawned after the map.** `loadMap` clears the registry first (`src/game/world/World.cpp:8-12`). A player created earlier would be wiped. `makePlayer` calls `EntityFactory::populate` for the `"player"` archetype and ignores the returned `Result` (`include/game/ecs/factories/PlayerFactory.h:28`). It then adds seven components directly (`PlayerFactory.h:30-36`). If the archetype is missing, the player still exists but has no sprite or collision. *Changed in S03:* the `Result` is checked; on failure the player also gets a `PositionComponent`.
- **`OnExit` is unreachable at `8c8e9d2`.** Every `Pop()` in the game is an overlay popping itself:
  - `DialogueState.cpp:44`
  - `InventoryState.cpp:32`
  - `PauseState.cpp:15`
  - `UISystem::HandleDefaultBack`, called from `InventoryState.cpp:106` and `PauseState.cpp:68`

  `Replace` is never called. So `GameplayState` stays at the bottom of the stack until shutdown. The careful reset order in `OnExit` (handler first, then controller, `GameplayState.cpp:105-106`) is never exercised.
- **At shutdown, the actual destruction order is the reverse of the members** (`GameplayState.h:28-38`). `controller_` (declared later) is destroyed before `eventHandler_`. For a moment `GameplayEventHandler::registry_` refers to a destroyed `Registry`. That is harmless today, because the handler's implicit destructor doesn't touch it. The handler header's comment, "destroyed in OnExit() alongside it" (`include/game/events/GameplayEventHandler.h:11-13`), describes the intended path, not the one that runs. *Changed in S07:* shutdown now runs `GameplayState::OnExit` first (`StateMachine::Clear`), so the reset order in `OnExit` is the one that runs.
- **`changeMap` has no caller.** If it were called (`GameController.cpp:60-64`), it would clear the registry and respawn the player. But nothing would update `GameplayState::cameraEntity_`, the camera's follow target, or `InteractionManager::actor_`. The camera entity is destroyed by `clear()`, and the `registry.get<CameraComponent>(cameraEntity_)` guard (`GameplayState.cpp:135`) would then silently stop the camera following the player. *Changed in S13:* `GameSession::requestMapChange` applies the change at the end of `tick`, respawns the player and camera (keeping inventory and health, D23) and publishes `MapLoaded`, on which `InteractionManager` aborts its script. Debug F5 calls it.

### 6.3 A game event

*Changed in S14:* `InteractionManager` is replaced by `InteractionDirector` (`include/game/domain/interaction/`), owned by `GameSession` and run in the schedule's Update stage; it shows dialogue through the `IInteractionPresenter` port (`StateStackPresenter` in `state/`) and grants through `InventoryService`. `DialogueFinished` and `BattleFinished` are deleted: the presenter's `onDone` callback replaces them.

*Changed in S12:* `EventQueue` and the `GameEvent` variant are deleted. `PokemonGame` owns an `EventBus` (`GameContext::events` is `EventBus&`) and dispatches it in `OnFrameEnd`, so events are delivered every frame, even under an overlay. `GameplayEventHandler` is deleted; `InteractionManager` subscribes itself. Facts renamed: `ItemGranted`, `ItemUsed`; `PlayerJumped`, `InventoryOpened`, `GamePaused`, `GameResumed` deleted.

```mermaid
flowchart LR
    P["producer calls events.Push(e)<br/>(appended to pending_)"]
    W{"GameplayState<br/>updated this frame?"}
    D["GameplayEventHandler::Process<br/>Drain: move pending_ into a local batch,<br/>std::visit each → Handle(e)"]
    N["events pushed during Drain<br/>land in the new pending_"]
    Q["wait in pending_"]
    X["destroyed with the batch"]

    P --> W
    W -->|yes| D --> X
    W -->|"no: overlay on top"| Q --> W
    D --> N --> W
```

- **Events are handled in the same frame when produced during gameplay.** `InteractionRequested` and `ItemPickedUp` are pushed inside `controller_->update` and drained later in the same `GameplayState::Update` (`GameplayState.cpp:125`, `139-140`).
- **Events pushed by handlers are deferred one frame.** `Drain` moves the vector out before iterating (`EventQueue.h:17-18`). So `BattleFinished` and `ItemPickedUp`, pushed by `InteractionManager::RunStep` while handling `InteractionRequested` (`InteractionManager.h:94`, `101`), are processed on the next gameplay frame.
- **Events pushed by overlays wait until the overlay pops.** `DialogueFinished` (`DialogueState.cpp:43`) and `ItemConsumed` (`InventoryState.cpp:20`) are pushed while gameplay is blocked. They are drained on the first gameplay frame after the pop.

## 7. Other Architectural Considerations

### Per-frame execution order

*Changed in S11:* the order lives in `buildSessionSchedule` (`src/game/session/SessionSchedule.cpp`) and follows ARCHITECTURE §5.3; simulation runs `fixedSteps` times per frame with `fixedDt` (1/60 s), and `MovementSystem`'s 1/20 s clamp is gone.

*Changed in S10:* the same order now runs in `GameSession::tick` (steps 1–9, then velocity integration, animation, camera); `GameplayState::Update` then drains events and advances the interaction script.

`GameplayState` is at the bottom of the stack. It is updated only when nothing above it blocks updates, which in practice means no overlay is open. Its `Update` (`src/game/state/GameplayState.cpp:109-143`) is the only place the game's simulation runs. The order below is fixed in code. Engine systems are marked **[E]**, and game systems are listed by their [game-ecs](game-ecs.md) names.

```mermaid
flowchart TD
    subgraph SM["StateMachine::Update (engine)"]
        direction TB
        U0{"Escape or I pressed?"}
        U0P["Push Pause / Inventory overlay; return<br/>(no simulation this frame)"]
        U1["bindings_.poll(input) → local PlayerControlComponent"]
        subgraph GC["GameController::update(dt, input)"]
            direction TB
            G1["1 MovementSystem::update(player, input)<br/>velocity from input; per-axis collision + map test; sets MovementState"]
            G2["2 checkItemPickups → ItemPickupSystem::pickup<br/>add to inventory, Push ItemPickedUp, destroy item"]
            G3["3 InteractionSystem::Update<br/>if E: Push InteractionRequested (first overlap; nearest from S29)"]
            G4["4 CreatureAISystem::update<br/>wanderers: set velocity + MovementState"]
            G5["5 [E] DirectionSystem::update<br/>8-way facing from velocity, all entities"]
            G6["6 MovementSystem::update per WanderAIComponent<br/>move by AI velocity with collision"]
            G7["7 MovementAnimationSystem::update<br/>MovementState → AnimationComponent::play(clip)"]
            G8["8 FloatingTextSystem::update<br/>popup follows owner, rises, fades"]
            G9["9 LifetimeSystem::update<br/>tick and destroy expired"]
            G1 --> G2 --> G3 --> G4 --> G5 --> G6 --> G7 --> G8 --> G9
        end
        V1["10 [E] VelocityIntegrationSystem::update#lt;MovementStateComponent#gt;<br/>skips anything with MovementState"]
        V2["11 [E] AnimationSystem::update<br/>advance frames, write SpriteFrameComponent"]
        V3["12 [E] CameraSystem::update(player pos, map bounds, camera)"]
        V4["13 GameplayEventHandler::Process → drain GameEvents"]
        V5["14 InteractionManager::Update → finish timed Wait steps"]
        AP["ApplyPendingOperations (engine)<br/>Push/Pop requested above take effect here"]
        U0 -->|yes| U0P --> AP
        U0 -->|no| U1 --> GC
        GC --> V1 --> V2 --> V3 --> V4 --> V5 --> AP
    end
    R["StateMachine::Render → GameplayState::Render<br/>tiles, sprites (z = collision-box bottom), text"]
    AP --> R
```

Evidence for each step:
- Steps 1–9: `src/game/gameplay/GameController.cpp:35-57`.
- Steps 10–14: `GameplayState.cpp:129`, `131`, `133-137`, `139-140`, `142`.
- Applying pending operations: `engine/include/engine/state/StateMachine.h:31-42`.

Why the order matters, as the code shows it:

- **Facing is resolved once, after all velocities are final.** `DirectionSystem` (step 5) runs after the player's movement (step 1) and the AI's velocity choice (step 4). The comment at `GameController.cpp:43-46` gives this reason. For the player, step 1 has already zeroed a velocity axis that was blocked (`src/game/ecs/movement/MovementSystem.cpp:63-64`, `77-78`). So facing follows the movement that actually happened, not the key that was pressed.
- **AI velocity is applied one step after it's chosen.** The AI sets velocity in step 4. Positions change in step 6, which reuses `MovementSystem` without input, so velocity is not rewritten and blocked AI axes keep their velocity.
- **Clip selection comes before playback.** Step 7 picks the clip and step 11 advances it, so a movement-state change shows in the same frame. `MovementAnimationSystem.h:11-12` gives the rule, and `GameplayState.cpp:130` restates it.
- **Step 10 integrates nothing today.** `VelocityIntegrationSystem` skips entities with `MovementStateComponent` (`engine/include/engine/ecs/systems/VelocityIntegrationSystem.h:17-23`). The only producers of `VelocityComponent` also add `MovementStateComponent`: `PlayerFactory.h:30,33` and `WildPokemonFactory.h:38,40`. No other `add<VelocityComponent>` exists. Floating text moves through `FloatingTextSystem` (step 8), not through velocity. So step 10 is currently a no-op that exists for future drift-only entities.
- **The camera follows the player after all movement.** The camera uses the player's final position for the frame. Its bounds come from `map size × GameConstants::TILE_SIZE` (`GameplayState.cpp:24-29`). *Changed in S05:* bounds use `Map::getTileSize()`; the view size is `GameConfig::cameraViewWidth/Height()` (1024 × 576 world px, 8 × 4.5 tiles).
- **Events are drained after the systems.** Events produced in steps 2 and 3 are handled in step 13 of the same frame (§6.3).
- **Ordering hazards.** `LifetimeSystem` (step 9) can destroy an entity that `FloatingTextSystem` (step 8) has just positioned. That is harmless. `ItemPickupSystem` destroys items while `checkItemPickups` iterates a `view`. That is safe because `Registry::view` returns a materialized vector, as `LifetimeSystem.h:14-15` notes.
- **Time steps differ between systems.** `MovementSystem` clamps `dt` to 1/20 s to avoid tunnelling (`include/game/ecs/movement/MovementSystem.h:18`, `MovementSystem.cpp:12`). The other systems use the engine's `dt`, which is clamped only at 0.25 s ([engine-core §6.3](engine-core.md#63-frame-and-gameclock)). After a hitch, AI timers, lifetimes and animations therefore advance further than positions do. *Changed in S11:* the order lives in `buildSessionSchedule` (`src/game/session/SessionSchedule.cpp`) and follows ARCHITECTURE §5.3; simulation runs `fixedSteps` times per frame with `fixedDt` (1/60 s), and `MovementSystem`'s 1/20 s clamp is gone.

### Design patterns

- **Template method (`IGame`).** `PokemonGame` fills in three hooks and has no control flow of its own.
- **Context object.** `GameContext` extends `EngineServices` by composition. Adding a game service means adding a reference member here, and every state receives it.
- **Mediator.** `GameController::update` is a hand-written system schedule. No system calls another, and all ordering is decided in one function.
- **Event queue + visitor.** Producers push variant alternatives without knowing who handles them. `GameplayEventHandler` uses overload resolution inside `std::visit`, through the generic lambda at `src/game/events/GameplayEventHandler.cpp:19`, so a new alternative without a `Handle` overload is a compile error.

### Design decisions and tradeoffs

| Decision | Benefit | Cost / tradeoff |
|---|---|---|
| The event queue is owned by `PokemonGame`, and states hold a reference | One queue survives all state changes, and the engine needn't be templated on the event type | Lifetime depends on declaration order in `main`. The queue is drained only by `GameplayState` (§6.3) |
| `GameController` is created in `OnEnter`, not at boot | Application construction stays fast and asset-only. A session could in principle be torn down and rebuilt | `controller_` is nullable but dereferenced unchecked. `OnExit` is never reached, so the rebuild path is untested |
| A fixed, hand-ordered system list in `GameController::update`, plus a few engine systems in `GameplayState::Update` | Order is explicit and commented where it matters | The schedule is split across two classes. Steps 10–12 run in the state while steps 1–9 run in the controller, so changing the order means reading both |
| Player movement uses a command-filled `PlayerControlComponent` passed by value | Input is decoupled from movement. `MovementSystem` treats "has input" as "is the player" | The `PlayerControlComponent` added to the player entity (`PlayerFactory.h:35`) is never read or written. The polled local value is what's used |
| `GameConstants` are used directly by many systems, while the engine receives `EngineConfig` | Game code reads constants without plumbing | The tile size is in two places (`EngineConfig::tileSize` and `GameConstants::TILE_SIZE`). Today they're equal, because `Config()` copies one into the other (`PokemonGame.cpp:17`) | *Changed in S05:* one source: `GameConfig::tileSize` feeds `EngineConfig::tileSize`, `Map` (via `MapLoader`), `CreatureAISystem`, `InventoryService` and `GameController`. |
| Event alternatives are kept even with no producer | The handler shape is ready for future features | Four alternatives (`PlayerJumped`, `InventoryOpened`, `GamePaused`, `GameResumed`) have empty handlers (`GameplayEventHandler.cpp:41-44`) and no `Push` anywhere |

### Threading

Single-threaded. Everything here runs inside `Application::Run` on the main thread. `EventQueue` has no synchronization (`EventQueue.h:5-27`), and it isn't needed.

### Observed behaviour

- **The window is 2:1, not 16:9.** `TILES_VISIBLE_Y = TILES_VISIBLE_X * 9 / 16` is integer arithmetic: 8 × 9 / 16 = 72 / 16 truncates to `4` (`include/game/GameConstants.h:15`). So `GAME_RESOLUTION_H = 128 × 4 = 512` and the window is 1024×512 (`GameConstants.h:23-24`). The comment on line 15 says 16:9. The camera computes its height from the same ratio (`GameplayState.cpp:90-92`), so the view is consistent with the window. It just isn't the aspect ratio the comment describes. *Changed in S05:* fixed by D2: 1024×576, view 8 × 4.5 tiles (`GameConfig`).
- **Escape and I take priority over simulation.** Pressing either skips the controller update and event drain for that frame (`GameplayState.cpp:112-122`).
- **Jump input is captured but ignored.** `JumpCommand` sets `jumpRequested` (`include/game/state/GameplayCommands.h:38`), but no system reads it, and nothing pushes `PlayerJumped`.
- **`CameraComponent::followTarget` is written but never read.** It is set at `GameplayState.cpp:93`, but `CameraSystem::update` is given the player's position explicitly instead.
- **An unused include.** `GameController.cpp` includes `engine/ecs/systems/AnimationSystem.h` (`GameController.cpp:6`) but never uses it. Animation playback lives in `GameplayState`.

### Potential risks

- **Bug: world items are added to the inventory twice.**
  1. `ItemPickupSystem::pickup` calls `InventorySystem::addItem` (`src/game/ecs/interaction/ItemPickupSystem.cpp:13`). It also pushes `ItemPickedUp` (`:14`).
  2. `GameplayEventHandler::Handle(ItemPickedUp&)` calls `InventorySystem::addItem` again for the same owner, item and quantity (`src/game/events/GameplayEventHandler.cpp:27-36`).

  *Changed in S04:* fixed. `InventoryService::grant` adds once and pushes `ItemPickedUp` as a fact; the handler no longer adds (D1). `GrantItem` also goes through `grant`.

  So walking over a ground item grants double the quantity. This is latent with current content: the only reachable map, `simple_summer.json`, has no `item_pickups` (see [game-ecs §6.1](game-ecs.md#61-entity-kinds)). The `GrantItem` interaction step only pushes the event (`InteractionManager.h:101`), so it is credited once. The two producers of `ItemPickedUp` disagree about whether the event is a notification or a command.
- **`OnExit` is dead code** (§6.2). Any future save or cleanup logic placed there will not run at shutdown or in any current flow. *Changed in S07:* it runs at shutdown.
- **`changeMap` would desynchronize session state** (§6.2): the camera entity, `followTarget` and `InteractionManager::actor_` would go stale. It also doesn't reset an in-progress interaction script. *Changed in S13:* fixed by `requestMapChange` + `MapLoaded` (§6.2).
- **A `Result` is silently discarded.** `Result` is not marked `[[nodiscard]]` (`engine/include/engine/utility/Result.h:19`), so `makePlayer` ignoring `populate`'s result (`PlayerFactory.h:28`) compiles without a warning. *Changed in S03:* `Result` is `[[nodiscard]]` and `makePlayer` handles it.
- **`controller_` is dereferenced without a check** in `Update` (`GameplayState.cpp:120`, `125`) and in `Render` (`GameplayState.cpp:147`). This is safe only because `OnEnter` always runs before the first `Update` or `Render`, and `OnExit` never runs.
- **The engine boundary leaks into game headers.** `GameController.h` includes `PlayerFactory.h` (`GameController.h:9`), a header-only factory with 12 includes. Every file that includes `GameplayState.h` therefore compiles the player factory.
- **A stale comment.** The comment on `EventQueue::Drain` says it is "Called once per frame by Game, after states_.Update(dt)" (`engine/include/engine/events/EventQueue.h:11`). `Game` no longer exists. The drain happens inside `GameplayState::Update`, not after it.

## 8. Source References

| Topic | Location |
|---|---|
| Entry point, log sink, error boundary | `src/main.cpp:9-25` |
| `PokemonGame` | `include/game/core/PokemonGame.h:15-24`, `src/game/core/PokemonGame.cpp:10-30` |
| `GameContext` | `include/game/core/GameContext.h:12-16` |
| Event types | `include/game/events/GameEvents.h:10-24` |
| Event handler | `include/game/events/GameplayEventHandler.h:14-37`, `src/game/events/GameplayEventHandler.cpp:17-44` |
| Event queue | `engine/include/engine/events/EventQueue.h:5-27` |
| `GameController` members and construction | `include/game/gameplay/GameController.h:18-39`, `src/game/gameplay/GameController.cpp:21-26` |
| Per-frame game systems | `src/game/gameplay/GameController.cpp:33-58` |
| Item pickup | `src/game/gameplay/GameController.cpp:66-85`, `src/game/ecs/interaction/ItemPickupSystem.cpp:7-16` |
| Unused map change | `src/game/gameplay/GameController.cpp:60-64` |
| Session creation, teardown and frame | `src/game/state/GameplayState.cpp:62-143` |
| Player spawn | `include/game/ecs/factories/PlayerFactory.h:18-39` |
| Registry reset on map load | `src/game/world/World.cpp:8-12`, `engine/include/engine/ecs/Registry.h:42-49` |
| Constants | `include/game/GameConstants.h:8-26` | *Changed in S05:* `include/game/core/GameConfig.h` |
| Event producers | `src/game/ecs/interaction/ItemPickupSystem.cpp:14`, `include/game/ecs/interaction/InteractionSystem.h:59`, `include/game/ecs/interaction/InteractionManager.h:94`, `101`, `src/game/state/DialogueState.cpp:43`, `src/game/state/InventoryState.cpp:20` |

## 9. Unknowns and Limitations

- **Which inventory add is intended.** The code doesn't say whether `ItemPickedUp` is meant to be a notification, so that `Handle(ItemPickedUp&)` should not add, or a command, so that `ItemPickupSystem` should not add.  *Changed in S04:* settled by D1: it is a fact.
- **Session teardown.** `OnExit`, `changeMap` and the nullable `controller_` suggest a planned flow that leaves gameplay or switches maps. No code drives it yet, so its intended lifecycle can't be confirmed.
- **Whether the 2:1 window is deliberate.** The integer truncation in `TILES_VISIBLE_Y` contradicts its own comment. The code doesn't show whether the result was accepted on purpose. *Changed in S05:* settled by D2: it was not; the window is 16:9.
- **Map loading internals** are summarized here only as far as `World::loadMap`. The JSON loading path is covered in [game-world](game-world.md). The behaviour of the individual systems listed in the frame order is covered in [game-ecs](game-ecs.md).
