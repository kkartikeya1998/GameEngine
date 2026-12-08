# Game States and UI

> *Changed in S20:* the UI font is the manifest's `fonts.ui` (`ctx.content.uiFont`), not `Assets::Fonts::PIXFAY`;
> `UISystem::Render` has no default font argument.
> *Changed in S23:* `UIFont` is deleted. Overlays get a `FontHandle` from `ctx.engine.resources` (the engine
> `ResourceCache`, D33) at first `Render` and pass `resources.get(font_)` to `UISystem::Render`; `GameplayState`
> fetches its handle in `OnEnter` instead of owning an `sf::Font`. The cache loads the font once per process.
> *Changed in S24:* `UISystem::Render` takes the `FontHandle` itself (not `resources.get(font_)`), and UI colours
> and sizes are engine `Color`/`Vec2f` (D34); no SFML type is left in game code.
> *Changed in S25:* `GameplayState` binds into a `GameplayIntent` (`control` for the session tick, plus `openPause`,
> `openInventory`, debug `cycleDebugMap`) built by `GameplayBindings::makeDefault()`; Escape, I and F5 are bindings,
> not direct key checks (D35). Key state is event-driven, so a key is pressed for exactly the frame its press arrives.
> *Changed in S26:* `GameplayState::Render` submits only the tiles in `Culling::visibleTiles` (camera view ± 1 tile),
> and `RenderSystem` culls world sprites outside the view (D36).

## 1. Overview

This module holds the game's concrete screens and the small menu toolkit they share.

| Location | Contents |
|---|---|
| `include/game/state/`, `src/game/state/` | `StateFactory`, the four `IGameState` implementations (`GameplayState`, `PauseState`, `InventoryState`, `DialogueState`), the gameplay input commands (`GameplayCommands.h`) and menu key-binding helpers (`MenuInput.h`) |
| `include/game/ui/` | Header-only menu UI: `Panel`/`MenuOption` and `DialogueBoxData` (data), `UILayout`/`UILayoutResolver` (anchored layout), `UISystem` (navigation and drawing), `UIFont` (font cache), `MenuContext` and menu commands. `src/game/ui/` exists but is empty. |

**Structure.** `GameplayState` is always the bottom of the stack and the only state that runs the simulation. The other three are **overlays**. Each is pushed on top of gameplay, freezes it (the default `BlocksUpdateBelow() == true`), lets it render underneath (`BlocksRenderBelow() == false`), and pops itself.

The UI follows the same split as the ECS: plain data structs (`Panel`, `DialogueBoxData`) plus stateless free functions (`UISystem`, `UILayoutResolver`).

Gameplay session ownership (`GameController`, `GameplayEventHandler`) and the per-frame system order are covered in [game-core](game-core.md). *Changed in S10:* `GameplayState` owns `GameSession session_` (plus `interactions_` until S14; `eventHandler_` deleted in S12, overlays publish to `EventBus&`) and renders from `session_->world()`, `camera()`; `Render` returns early without a session. This page covers the states as screens: input, transitions, overlays and drawing.

## 2. Build Structure

- **CMake project:** `PokemonProject` (root), part of the `PokemonProject` executable (`CMakeLists.txt:37`). *Changed in S02:* `src/game/**` is now the `game` static library; the `PokemonProject` exe is only `src/main.cpp`.
- **Translation units:**
  - `src/game/state/StateFactory.cpp`
  - `src/game/state/GameplayState.cpp`
  - `src/game/state/PauseState.cpp`
  - `src/game/state/InventoryState.cpp`
  - `src/game/state/DialogueState.cpp`

  Everything in `include/game/ui/`, `GameplayCommands.h` and `MenuInput.h` is header-only.
- **Depends on (engine):**
  - [engine-core](engine-core.md): `IGameState`, `StateMachine`
  - [engine-support](engine-support.md): `KeyBindings`, `ICommand`, `InputManager`, `EventQueue`, `Logger`
  - [engine-render](engine-render.md): `RenderSystem`, `RenderLayer`, `CameraView`
  - [engine-ecs](engine-ecs.md): `Registry`, `CameraSystem`, `VelocityIntegrationSystem`, `AnimationSystem`
- **Depends on (game):**
  - [game-core](game-core.md): `GameContext`, `GameController`, `GameplayEventHandler`, `GameConstants` (*Changed in S05:* `GameConfig` instead of `GameConstants`)
  - [game-ecs](game-ecs.md): components, `InteractionManager`, `PmdClipResolver`
  - [game-assets](game-assets.md): `AssetPaths` (font path), `ItemMetadata`
- **Used by:**
  - `PokemonGame`, which calls `StateFactory::MakeGameplay`
  - `InteractionManager`, which calls `StateFactory::MakeDialogue`
- **Include cycles:**
  - `game-ecs ⇄ game-states-ui`: `InteractionManager.h` includes `StateFactory.h` and `DialogueState.h` (`include/game/ecs/interaction/InteractionManager.h:5-6`). `GameplayState.h` includes `InteractionManager.h` (`include/game/state/GameplayState.h:11`). *Changed in S14:* the `ecs → state` edge is gone; `StateStackPresenter` (`state/`) implements the domain port `IInteractionPresenter`, and `GameplayState` owns it and passes it to the session.
  - `game-core ⇄ game-states-ui`: see [project-overview §4](../project-overview.md#4-module-dependencies).

## 3. Important Classes

### States

| Class | Kind | Role |
|---|---|---|
| `StateFactory` | namespace of 4 functions | The only place concrete states are constructed. Returns `unique_ptr<IGameState>`, so callers include one header instead of four. `include/game/state/StateFactory.h:17-23`, `src/game/state/StateFactory.cpp:9-27` |
| `GameplayState` | `IGameState` | Owns the gameplay session (see [game-core](game-core.md)), maps keys to `PlayerControlComponent` through `KeyBindings`, opens Pause (Escape) and Inventory (I), and draws the world. `include/game/state/GameplayState.h:15-39` |
| `PauseState` | `IGameState` overlay | Dims the screen and shows a Continue / Quit menu. `include/game/state/PauseState.h:27-45` |
| `InventoryState` | `IGameState` overlay | Lists the player's item stacks plus Close. Using an item pushes `ItemConsumed`. Holds `Registry&` to read the player's `InventoryComponent`. `include/game/state/InventoryState.h:24-52` |
| `DialogueState` | `IGameState` overlay | Shows one text box. Confirm or cancel pushes `DialogueFinished` and pops itself. `include/game/state/DialogueState.h:14-31`. *Changed in S14:* it takes an `onDone` callback instead; `finish()` pops, then calls it once, so a next dialogue pushed from it appears in the same frame |
| `PauseActionContext`, `InventoryActionContext` | structs of references | Built fresh each frame and passed to menu option commands, so each command sees exactly what it needs. `PauseState.h:15-19`, `InventoryState.h:15-22` |
| `MoveCommand`, `SprintCommand`, `JumpCommand`, `InteractCommand` | `ICommand<PlayerControlComponent>` | Gameplay key meanings. `include/game/state/GameplayCommands.h:7-49` |
| `MenuInput` | namespace | Shared recipes for menu bindings: Up/Down/Enter/Escape plus extra back keys. `include/game/state/MenuInput.h:7-24` |

### UI

| Class | Kind | Role |
|---|---|---|
| `Panel<ActionContext>` | template struct | Title, `vector<MenuOption>`, cursor index, `UILayout`, `UIType`. Holds data only. `include/game/ui/Panel.h:17-24` |
| `MenuOption<ActionContext>` | template struct | Label plus `shared_ptr<ICommand<ActionContext>>` run on confirm. `Panel.h:10-14` |
| `DialogueBoxData` | struct | Speaker, text and layout. `include/game/ui/DialogueBoxData.h:6-10` |
| `UILayout`, `UISize`, `UIPadding`, `UIRect` | structs and enums | Declarative anchor (left/centre/right × top/centre/bottom), fixed or percent size, pixel offset, and the resolved rectangle. `include/game/ui/UILayout.h:4-40` |
| `UILayoutResolver::Resolve` | free function | `UILayout` → `UIRect` against the game resolution. `include/game/ui/UILayoutResolver.h:9-58` | *Changed in S05:* bounds are a required argument; `UISystem` passes `viewportBounds(RenderSystem::viewportSize())`.
| `UISystem` | namespace of templates | `HandleNavigation` (wrap-around cursor, fire on confirm), `Render(Panel)`, `Render(DialogueBoxData)`, `HandleDefaultBack` (cancel → `Pop`). `include/game/ui/UISystem.h:13-118` |
| `UIFont::GetShared` | free function, function-local static cache | Loads each font path once and returns `const sf::Font&`. `include/game/ui/UIFont.h:8-23` |
| `MenuContext` + 4 commands | struct, `ICommand<MenuContext>` | Menu intent (`navigateUp/Down`, `confirm`, `cancel`) built by `KeyBindings::poll`. `include/game/ui/MenuCommands.h:5-33` |
| `UIType` | enum | `NonDiegetic`, `Diegetic`, `Spatial`, `Meta`. `include/game/ui/UIType.h:3-8` |

## 4. Class Relationships

### 4.1 States

```mermaid
classDiagram
    namespace Engine {
        class IGameState {
            <<abstract>>
            +OnEnter()
            +OnExit()
            +Update(const FrameTime&)*
            +Render(RenderSystem&, const FrameTime&)*
            +BlocksUpdateBelow() bool
            +BlocksRenderBelow() bool
        }
        class StateMachine~State~
        class KeyBindings~Context~ {
            +bind(Key, shared_ptr~ICommand~, TriggerMode)
            +poll(InputManager) Context
        }
        class ICommand~Context~ {
            <<interface>>
            +execute(Context&)*
        }
        class Registry
        class EventQueue~T~
        class InputManager
    }
    namespace Game {
        class StateFactory {
            <<namespace>>
            +MakeGameplay(GameContext) unique_ptr~IGameState~
            +MakePause(GameContext) unique_ptr~IGameState~
            +MakeInventory(GameContext, Registry&, EntityID) unique_ptr~IGameState~
            +MakeDialogue(GameContext, string) unique_ptr~IGameState~
        }
        class GameContext {
            <<struct>>
        }
        class GameplayState {
            -GameContext ctx_
            -KeyBindings~PlayerControlComponent~ bindings_
            -sf_Font font_
            -unique_ptr~GameController~ controller_
        }
        class PauseState {
            -GameContext ctx_
            -KeyBindings~MenuContext~ navInput_
            -Panel~PauseActionContext~ panel_
            -path fontPath_
        }
        class InventoryState {
            -GameContext ctx_
            -Registry& registry_
            -EntityID player_
            -bool_ptr openFlag_
            -bool needsRefresh_
            -KeyBindings~MenuContext~ navInput_
            -Panel~InventoryActionContext~ panel_
            -RefreshOptions()
        }
        class DialogueState {
            -GameContext ctx_
            -KeyBindings~MenuContext~ navInput_
            -DialogueBoxData box_
            -string text_
            +BlocksRenderBelow() bool
        }
        class PauseActionContext {
            <<struct>>
            +StateMachine& stateMachine
            +InputManager& input
        }
        class InventoryActionContext {
            <<struct>>
            +InventoryComponent_ptr inventory
            +const AssetDatabase& assets
            +EntityID player
            +StateMachine& stateMachine
            +EventQueue~GameEvent~& events
        }
        class InteractionManager
        class GameController
    }

    IGameState <|-- GameplayState
    IGameState <|-- PauseState
    IGameState <|-- InventoryState
    IGameState <|-- DialogueState
    StateFactory ..> GameplayState : creates
    StateFactory ..> PauseState : creates
    StateFactory ..> InventoryState : creates
    StateFactory ..> DialogueState : creates
    GameplayState ..> StateFactory : MakePause, MakeInventory
    InteractionManager ..> StateFactory : MakeDialogue
    GameplayState "1" *-- "1" GameContext
    PauseState "1" *-- "1" GameContext
    InventoryState "1" *-- "1" GameContext
    DialogueState "1" *-- "1" GameContext
    GameplayState "1" *-- "1" InteractionManager
    GameplayState "1" *-- "0..1" GameController : unique_ptr
    GameplayState "1" *-- "1" KeyBindings
    PauseState "1" *-- "1" KeyBindings
    InventoryState "1" *-- "1" KeyBindings
    DialogueState "1" *-- "1" KeyBindings
    KeyBindings "1" o-- "0..*" ICommand : shared_ptr
    InventoryState --> Registry : registry_ (GameController's)
    PauseState ..> PauseActionContext : builds per frame
    InventoryState ..> InventoryActionContext : builds per frame
    PauseActionContext --> StateMachine
    PauseActionContext --> InputManager
    InventoryActionContext --> StateMachine
    InventoryActionContext --> EventQueue
```

Notes:
- **Which `KeyBindings` each state holds.** `KeyBindings` is instantiated twice:
  - `KeyBindings<PlayerControlComponent>` in `GameplayState` (`GameplayState.h:36`)
  - `KeyBindings<MenuContext>` in the three overlays (`PauseState.h:41`, `InventoryState.h:48`, `DialogueState.h:27`)
- **Commands are `o--` (shared).** `KeyBindings` holds `shared_ptr` commands (`engine/include/engine/input/KeyBindings.h:36-41`). `GameplayState` really does share them: one `MoveCommand` instance is bound to both W and Up, and so on (`src/game/state/GameplayState.cpp:41-56`).
- **`openFlag_` is a `bool*`**, shown as `bool_ptr`. It is always `nullptr`, because `StateFactory::MakeInventory` never passes it (`StateFactory.cpp:21`).
- **`GameplayState` doesn't include `AssetPaths.h` directly.** Its default font argument names `Assets::Fonts::PIXFAY` (`GameplayState.h:20`), which compiles only through `InteractionManager.h:3`.

### 4.2 UI toolkit

```mermaid
classDiagram
    namespace Engine {
        class ICommand~Context~ {
            <<interface>>
            +execute(Context&)*
        }
        class RenderSystem {
            +submitRect(layer, z, x, y, w, h, color, screenSpace)
            +submitText(layer, z, font, text, x, y, size, color, screenSpace)
        }
    }
    namespace Game {
        class Panel~ActionContext~ {
            <<struct>>
            +UIType type
            +string title
            +vector~MenuOption~ options
            +int selectedIndex
            +UILayout layout
        }
        class MenuOption~ActionContext~ {
            <<struct>>
            +string label
            +shared_ptr~ICommand~ command
        }
        class DialogueBoxData {
            <<struct>>
            +string speaker
            +string text
            +UILayout layout
        }
        class UILayout {
            <<struct>>
            +HorizontalAnchor h
            +VerticalAnchor v
            +UISize size
            +UIPadding offset
        }
        class UIRect {
            <<struct>>
            +float x
            +float y
            +float width
            +float height
        }
        class UISystem {
            <<namespace>>
            +HandleNavigation(Panel&, MenuContext, ActionContext&)
            +Render(Panel, RenderSystem&, Font)
            +Render(DialogueBoxData, RenderSystem&, Font)
            +HandleDefaultBack(MenuContext, StateMachine&) bool
        }
        class UILayoutResolver {
            <<namespace>>
            +Resolve(UILayout, UIRect) UIRect
        }
        class UIFont {
            <<namespace>>
            +GetShared(path) Font
        }
        class MenuContext {
            <<struct>>
            +bool navigateUp
            +bool navigateDown
            +bool confirm
            +bool cancel
        }
        class UIType {
            <<enumeration>>
            NonDiegetic
            Diegetic
            Spatial
            Meta
        }
    }

    Panel "1" *-- "0..*" MenuOption : options
    Panel "1" *-- "1" UILayout
    Panel "1" *-- "1" UIType
    DialogueBoxData "1" *-- "1" UILayout
    MenuOption "1" o-- "1" ICommand : shared_ptr
    UISystem ..> Panel : reads and moves cursor
    UISystem ..> DialogueBoxData : reads
    UISystem ..> MenuContext : reads
    UISystem ..> UILayoutResolver : Resolve
    UISystem ..> RenderSystem : submits
    UILayoutResolver ..> UILayout
    UILayoutResolver ..> UIRect : returns
```

Notes:
- **`MenuOption` and `ICommand` share the same parameter.** In code, `ICommand` is instantiated with the panel's own `ActionContext` (`Panel.h:13`), not with `MenuContext`. The diagram can't show that link between the two template parameters.
- **`UISystem` owns nothing and has no state.** It is a set of free functions. The only state in the UI layer is the font cache inside `UIFont::GetShared` (see §5).

## 5. Ownership Model

```mermaid
flowchart TD
    SM["StateMachine#lt;IGameState#gt;"]
    GPS[GameplayState]
    PS[PauseState]
    IS[InventoryState]
    DS[DialogueState]
    CTRL[GameController]
    REG["Registry (World)"]
    GFONT["sf::Font font_"]
    BINDS["KeyBindings (per state)"]
    CMDS["ICommand objects"]
    PANEL["Panel#lt;Ctx#gt;"]
    OPTS["MenuOption list"]
    OPTCMD["option commands<br/>Resume, Quit, UseItem(i), Close"]
    BOX[DialogueBoxData]
    ACTX["Pause/InventoryActionContext<br/>(stack temporary, per frame)"]
    CACHE["UIFont cache<br/>static unordered_map#lt;path, sf::Font#gt;"]
    RS[RenderSystem]
    INV["player InventoryComponent"]

    SM -->|"unique_ptr: owns (bottom)"| GPS
    SM -->|"unique_ptr: owns (overlays, 0..*)"| PS
    SM -->|unique_ptr: owns| IS
    SM -->|unique_ptr: owns| DS
    GPS -->|unique_ptr: owns| CTRL
    CTRL -->|"value: owns (via World)"| REG
    REG -->|"value: owns (component pool)"| INV
    GPS -->|value: owns| GFONT
    GPS -->|value: owns| BINDS
    PS -->|value: owns| BINDS
    BINDS -->|shared_ptr: shares| CMDS
    PS -->|value: owns| PANEL
    IS -->|value: owns| PANEL
    PANEL -->|value: owns| OPTS
    OPTS -->|shared_ptr: shares| OPTCMD
    DS -->|value: owns| BOX
    IS -.->|"ref: non-owning (registry_)"| REG
    ACTX -.->|"ptr: non-owning, re-fetched each frame"| INV
    PS -.->|"const ref per Render call"| CACHE
    IS -.->|"const ref per Render call"| CACHE
    DS -.->|"const ref per Render call"| CACHE
    RS -.->|"ptr: non-owning, until endFrame"| CACHE
    RS -.->|"ptr: non-owning, until endFrame"| GFONT
```

### Ownership decisions

- **Every state is owned by the engine's stack and nothing else.** `StateFactory` returns a `unique_ptr`, the caller moves it into `StateMachine::Push`, and the stack is the only owner after that ([engine-core §5](engine-core.md#5-ownership-model)). States never keep pointers to one another. Overlays reach the stack only through `GameContext::engine.states`.
- **`InventoryState::registry_` borrows the gameplay registry.** The reference (`InventoryState.h:42`) points into `GameController`'s `World`, owned by the `GameplayState` underneath. It stays valid only because:
  - the inventory is always pushed above gameplay, and
  - nothing can remove gameplay or reload the map while the overlay is open (`OnExit` and `changeMap` are never called, see [game-core §6.2](game-core.md#62-gameplay-session-gamecontroller-and-gameplayeventhandler)).
- **The `InventoryComponent*` is not cached.** *Changed in S04:* the state no longer touches the component; it reads `InventoryService::stacks()` copies. `InventoryState` re-fetches it each frame when it builds `InventoryActionContext` (`src/game/state/InventoryState.cpp:109`), so pool rehashes between frames can't leave it dangling.
- **Action contexts are per-frame temporaries.** They are built on the stack in `Update` and contain only references (`PauseState.cpp:71`, `InventoryState.cpp:109`). Commands receive them by reference and must not store them. None do.
- **Fonts are owned in two places:**
  - `UIFont::GetShared` keeps a function-local `static std::unordered_map<path, sf::Font>` (`include/game/ui/UIFont.h:12`). It is created on first use and destroyed at static destruction, after `main` returns, so after the window is gone. References into an `unordered_map` stay valid across rehash, so the returned `const sf::Font&` is stable. A font that fails to load stays cached as an empty `sf::Font`. The warning is logged only once.
  - `GameplayState` owns its own `sf::Font font_` (`GameplayState.h:33`), loaded from the same `PIXFAY` path in `OnEnter` (`GameplayState.cpp:76-81`). So the same font file is loaded twice.

  `RenderSystem` keeps only a pointer to the font until `endFrame`. Both owners outlive the frame.
- **Menu option commands are `shared_ptr`, but each has exactly one owner.** Options are rebuilt with `make_shared` per entry (`PauseState.cpp:58-59`, `InventoryState.cpp:84-90`). Nothing else holds those pointers. The `shared_ptr` comes from the `ICommand` interface shared with `KeyBindings`, not from any real sharing.

## 6. Lifecycle

### 6.1 Stack transitions

```mermaid
flowchart TD
    BOOT["PokemonGame::CreateInitialState<br/>→ MakeGameplay"]
    G["GameplayState (bottom)<br/>OnEnter once, OnExit never"]
    P[PauseState]
    I[InventoryState]
    D[DialogueState]
    QUIT["input.RequestQuit()<br/>loop exits next frame"]

    BOOT -->|Push| G
    G -->|"Escape (WasKeyPressed): Push MakePause"| P
    G -->|"I: Push MakeInventory(registry, player)"| I
    G -->|"InteractionManager Dialogue step:<br/>Push MakeDialogue(text)"| D
    P -->|"Escape or Continue: Pop"| G
    P -->|Quit| QUIT
    I -->|"Escape, I or Close: Pop"| G
    D -->|"Enter, E or Escape:<br/>Push DialogueFinished, Pop"| G
```

- **The stack is at most two deep.** Overlays block updates below them, and only gameplay pushes overlays. So the stack holds gameplay plus at most one overlay. No overlay pushes another state.
- **Every transition is deferred.** Pushes from `GameplayState::Update` (`GameplayState.cpp:112-122`) and from `InteractionManager::RunStep` (`InteractionManager.h:84`), and every overlay `Pop`, take effect at the end of `StateMachine::Update` ([engine-core §6.2](engine-core.md#62-state-lifecycle-in-statemachine)). The overlay first updates on the frame after it was pushed. Because `WasKeyPressed` is edge-triggered, the key that opened an overlay can't also close it.
- **Escape in a dialogue doesn't abort the script.** It behaves exactly like confirm: it pushes `DialogueFinished` (`DialogueState.cpp:41-45`), so the interaction script advances to its next step.

### 6.2 Overlay lifetime

```mermaid
flowchart TD
    A["StateFactory::MakeX(ctx, ...)<br/>ctor: copy GameContext, resolve font path (default PIXFAY),<br/>bind keys, set panel/box layout"]
    B["Push → queued → applied end of frame → OnEnter<br/>Inventory: RefreshOptions() builds option list"]
    C["each frame: Update (top, not blocked)<br/>poll MenuContext → HandleDefaultBack / HandleNavigation"]
    R["each frame: Render after GameplayState::Render<br/>(bottom-up)"]
    E["Pop → applied end of frame → OnExit → unique_ptr destroyed<br/>Inventory: clears *openFlag_ if set (never set)"]
    S["Application shutdown while open:<br/>destructor only"]
    A --> B --> C --> E
    B --> R
    C --> S
```

- **Pause and Dialogue log only in `OnEnter`/`OnExit`** (`PauseState.cpp:29-37`, `DialogueState.cpp:6-14`). `InventoryState::OnEnter` builds the option list from the player's current inventory (`InventoryState.cpp:59-63`).
- **The font is resolved in the constructor but loaded at first render.** Each overlay constructor defaults an empty path to `Assets::Fonts::PIXFAY` (`PauseState.cpp:44`, `InventoryState.cpp:45`, `DialogueState.cpp:21`). The font is loaded lazily by `UIFont::GetShared` at first `Render`. After that it is cached for the whole process.

### 6.3 Using an item (Inventory → gameplay)

```mermaid
flowchart TD
    U1["Inventory frame N: Enter on 'Potion x1'<br/>UseItemCommand → events.Push(ItemConsumed)<br/>needsRefresh_ = true"]
    U2["frame N+1: RefreshOptions()<br/>inventory unchanged → still 'Potion x1'"]
    U3["more confirms → more ItemConsumed queued"]
    U4["Escape/I/Close → Pop"]
    U5["first gameplay frame after pop:<br/>GameplayEventHandler drains every ItemConsumed"]
    U6["InventorySystem::handleItemConsumed per event:<br/>removeItem(1) — result ignored<br/>heal if healAmount #gt; 0 — even when nothing was removed"]
    U1 --> U2 --> U3 --> U4 --> U5 --> U6
    U2 --> U4
```

*Changed in S04:* this flow is gone. `UseItemCommand` calls `InventoryService::use` synchronously (remove first, fail if none, heal, popup, then push the `ItemConsumed` fact), and `InventoryState` calls `RefreshOptions()` in the same frame, so the count drops immediately and an emptied stack disappears. `InventoryState` now holds `InventoryService&` (via `StateFactory::MakeInventory(ctx, InventoryService&, player)`) instead of `Registry&`; `InventoryActionContext` is `{InventoryService&, player, stateMachine}`; `needsRefresh_` is removed.

This flow follows directly from two facts. `GameEvent`s are drained only in `GameplayState::Update`, and an open overlay blocks that update ([game-core §6.3](game-core.md#63-a-game-event)). See §7, *Potential risks*, for the consequences.

## 7. Other Architectural Considerations

### Input model

- **Keys are mapped to a per-frame value.** Each state owns a `KeyBindings<Context>`. Every frame, `poll` default-constructs a `Context` and lets each triggered command set fields on it (`KeyBindings.h:24-33`). Each state then interprets that value:
  - `GameplayState` gets a `PlayerControlComponent` and hands it to `GameController::update`.
  - Overlays get a `MenuContext` and hand it to `UISystem`.
- **Hold vs press.** Movement and sprint keys are `Hold`. Jump, interact and all menu keys are `Press` (`GameplayState.cpp:49-59`, `MenuInput.h:14-17`).
- **Rebinding a key replaces it.** `KeyBindings::bind` replaces an existing binding for the same key (`KeyBindings.h:18-20`). So `BindBackKey(Escape)` after `BindDefaults` (which already binds Escape to cancel) is a harmless no-op (`PauseState.cpp:46-47`, `InventoryState.cpp:46-47`).
- **Escape and I are hard-coded in `GameplayState`.** They are checked directly with `input.WasKeyPressed` (`GameplayState.cpp:112-122`), not through `bindings_`, so they can't be rebound the way movement keys can.
- **Simultaneous keys add up.** Holding W and Up gives `move = (0, -2)`, because `MoveCommand` adds to `move` (`GameplayCommands.h:17`). `MovementSystem` normalizes any vector longer than 1 ([game-ecs](game-ecs.md)).

### Rendering and layering

- **The render queue is sorted once per frame.** `StateMachine::Render` calls each visible state bottom-up between `beginFrame`/`endFrame`. All submissions go into one queue, stable-sorted by `(RenderLayer, z)` (`engine/src/render/RenderSystem.cpp:93-97`). So layer and z decide what is drawn on top, not the order states render in.
- **Overlay layers:**
  - Pause: the full-screen dim is `ScreenOverlay` at z 0 (`PauseState.cpp:78-84`).
  - Pause and Inventory panels: backdrop at `ScreenOverlay` z 1, text at z 2 (`include/game/ui/UISystem.h:39-68`).
  - Dialogue: drawn on `RenderLayer::UI` (`UISystem.h:75`), the topmost layer (`engine/include/engine/render/RenderLayer.h:3-12`).
- **All UI is screen space.** Every UI submit passes `screenSpace = true`. Layouts resolve against `GameConstants::GAME_RESOLUTION_W/H` (`UILayoutResolver.h:10-12`), so UI positions are in window pixels (1024×512, see [game-core §7](game-core.md#observed-behaviour)), independent of the camera. *Changed in S05:* layouts resolve against `RenderSystem::viewportSize()` (1024×576, D2). `PauseState` sizes its dim and the panel's y offset from the viewport each `Render`.
- **`GameplayState::Render` draws the whole map every frame.** It submits every tile (`GameplayState.cpp:158-167`), with no visibility culling in the game or in `RenderSystem::submitTile`. It keeps doing so while an overlay is open, because overlays don't block rendering. Sprites are z-sorted by the bottom of their collision box (`GameplayState.cpp:176-181`).

### Design patterns

- **Factory.** `StateFactory` hides the concrete state types from callers, and from the `game-ecs` → `state` dependency in particular, which needs only `StateFactory.h`. `InteractionManager.h` still includes `DialogueState.h` directly (`InteractionManager.h:5`), which defeats part of that.
- **Command.** `ICommand<Context>` is used twice: key → intent (`KeyBindings`) and menu option → action (`MenuOption`). The two are kept apart by different context types (`MenuContext` vs `PauseActionContext`/`InventoryActionContext`).
- **Data plus stateless systems** for UI. `Panel` and `DialogueBoxData` are aggregates. `UISystem` and `UILayoutResolver` are free functions, which mirrors the ECS style (the comment at `UISystem.h:12` says so).
- **Template over the action context.** Each state has its own option-command vocabulary without a shared base context.

### Design decisions and tradeoffs

| Decision | Benefit | Cost / tradeoff |
|---|---|---|
| Overlays are separate states that block updates below | Gameplay freezes with no `paused` flag in gameplay code. Each overlay's input is isolated | Anything that should keep running, such as event handling, also freezes (§6.3). The `GameClock` doesn't pause either, so `InteractionManager`'s `Wait` steps keep counting `TotalTime()` while paused (`InteractionManager.h:51`) |
| `InventoryState` emits `ItemConsumed` instead of mutating the inventory | The inventory rules live in one place (`InventorySystem`) | Effects are delayed until the overlay closes, and the menu can't show the result (§6.3) |
| `Panel` is templated on the action context | Option commands are type-safe and get exactly the references they need | One `Panel` instantiation per state. `UISystem` functions are templates, so all UI code lives in headers |
| UI layout resolves against compile-time constants | Simple, with no window-size plumbing | UI doesn't adapt if the window is resized. The `GAME_RESOLUTION` aspect ratio (2:1 in practice) dictates the layout |
| One font cache per process, plus a separate font in `GameplayState` | Overlays share one loaded font, and failures are logged once | The same file is loaded twice. The cache is global mutable state, not owned by any engine object |

### Threading

Single-threaded. `UIFont`'s static cache has no lock and none is needed, because it is only reached from `Render` on the main thread.

### Observed behaviour

- **States log every frame in Debug builds.** Each overlay calls `LOG_INFO` in both `Update` and `Render` (`PauseState.cpp:64`, `77`; `InventoryState.cpp:98`, `118`; `DialogueState.cpp:38`, `51`). `GameplayState` uses `LOG_TRACE` (`GameplayState.cpp:111`). In Debug the minimum level is `Trace` (`engine/src/logging/Logger.cpp:3-8`), so `game.log` gets two lines per frame per overlay. Release filters them out (minimum level `Warning`). *Changed in S03:* the overlays' `Update`/`Render` lines are `LOG_TRACE`.
- **Unused UI features:**
  - `Panel::type` / `UIType` is set (`PauseState.cpp:52`, `InventoryState.cpp:50`) but never read.
  - `UISizeMode::Percent` is supported by the resolver (`UILayoutResolver.h:17-21`), but no layout uses it.
  - `DialogueBoxData::speaker` is drawn if set (`UISystem.h:88-95`), but nothing sets it.
  - The default font argument of `UISystem::Render(Panel)` (`UISystem.h:35`) is never used, because every caller passes a font.
- **`DialogueState::BlocksRenderBelow()` override** returns `false`, which is the inherited default (`DialogueState.h:23`). `text_` duplicates `box_.text`.
- **Stale comments and TODOs:**
  - `PauseState.cpp:9` says "OnResume() fires on GameplayState below". No `OnResume` exists in `IGameState` or anywhere else.
  - `PauseState.h:9` includes `GameEvents.h` with a "TODO: replace by PauseEventHandler". The include isn't used, and `GamePaused`/`GameResumed` are never pushed.
  - `UILayoutResolver.h:3` keeps an "ASSUMPTION on include path — adjust to match your tree" comment on an include that works.

### Potential risks

- **Bug: using an item while the inventory is open has delayed and unbounded effects.**
  1. `UseItemCommand` only pushes `ItemConsumed` (`InventoryState.cpp:19-20`).
  2. The queue isn't drained while the overlay is open, so the `needsRefresh_` rebuild (`InventoryState.cpp:99-103`, `112-113`) re-reads an unchanged inventory, and the counts never go down while the menu is open.
  3. The player can confirm the same entry repeatedly. Every press queues another `ItemConsumed`.
  4. After the pop, `InventorySystem::handleItemConsumed` runs once per queued event. It calls `removeItem(..., 1)` and ignores the result, then applies `healAmount` without checking that an item was removed (`src/game/ecs/inventory/InventorySystem.cpp:61-76`).

  So a single healing item used N times heals N times. *Changed in S04:* fixed (see §6.3).
- **The `InventoryState` borrows the registry.** *Changed in S04:* it borrows `InventoryService&` instead; the same lifetime argument applies. It is safe only while gameplay can't tear down or switch maps under an open overlay. If `changeMap`, a battle state or a save/load flow is added while the inventory is open, `registry_` (or the stored `player_` id) could dangle or go stale. *Changed in S13:* map changes exist but are requested only by `GameplayState` (F5, Debug) while it is on top, and applied at the end of `GameSession::tick`, so an open overlay never sees one.
- **Two sources of screen size.** UI uses `GameConstants::GAME_RESOLUTION_*` directly. The engine window uses `EngineConfig::windowWidth/Height`. They agree today because `PokemonGame::Config` copies one into the other (`src/game/core/PokemonGame.cpp:14-15`).
- **Layer choice is inconsistent.** Dialogue uses the `UI` layer and menus use `ScreenOverlay`, so a dialogue box would draw above any menu. With the current two-deep stack, the two never appear together.

## 8. Source References

| Topic | Location |
|---|---|
| State construction | `include/game/state/StateFactory.h:17-23`, `src/game/state/StateFactory.cpp:9-27` |
| Gameplay bindings and overlay pushes | `src/game/state/GameplayState.cpp:41-59`, `112-122` |
| Gameplay rendering | `src/game/state/GameplayState.cpp:145-197` |
| Gameplay commands | `include/game/state/GameplayCommands.h:7-49` |
| Pause menu | `include/game/state/PauseState.h:15-45`, `src/game/state/PauseState.cpp:10-87` |
| Inventory menu | `include/game/state/InventoryState.h:15-52`, `src/game/state/InventoryState.cpp:7-120` |
| Dialogue | `include/game/state/DialogueState.h:14-31`, `src/game/state/DialogueState.cpp:16-53` |
| Menu bindings | `include/game/state/MenuInput.h:12-23`, `include/game/ui/MenuCommands.h:5-33` |
| Panel data | `include/game/ui/Panel.h:10-24`, `include/game/ui/DialogueBoxData.h:6-10` |
| Layout | `include/game/ui/UILayout.h:4-40`, `include/game/ui/UILayoutResolver.h:9-58` |
| UI logic and drawing | `include/game/ui/UISystem.h:16-118` |
| Font cache | `include/game/ui/UIFont.h:10-22` |
| Key binding engine side | `engine/include/engine/input/KeyBindings.h:16-41`, `engine/include/engine/input/ICommand.h:7-12` |
| Item consumption | `src/game/ecs/inventory/InventorySystem.cpp:61-76` |
| Render ordering | `engine/src/render/RenderSystem.cpp:93-97`, `engine/include/engine/render/RenderLayer.h:3-12` |

## 9. Unknowns and Limitations

- **Intended semantics of in-menu item use.** The code doesn't say whether multiple uses per menu visit are meant to be possible, or whether item effects are meant to apply immediately. Either answer changes where `ItemConsumed` should be handled (see also [game-core §9](game-core.md#9-unknowns-and-limitations)).
- **Purpose of `openFlag_` and `UIType`.** Both look like hooks for a future caller, such as a HUD toggle or diegetic UI, but nothing in the code shows the plan.
- **Whether a deeper stack is planned.** No overlay pushes another state, so behaviour with nested overlays, such as dialogue during a menu, is unexercised. The layer inconsistency above would matter then.
- **Rendering cost.** Whole-map submission per frame has not been measured, because the analysis is static.
