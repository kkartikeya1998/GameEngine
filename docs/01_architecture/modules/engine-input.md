# engine-input

Folders: `engine/include/engine/input`, `engine/src/input`.

## 1. Overview

Input is event-driven. The window backend translates platform events into engine `WindowEvent`s; `Application`
feeds them into `InputManager` at the start of every frame; states read key state from it, usually through a
`KeyBindings<Context>` table that turns keys into a state-specific context struct. The engine knows physical keys
only. What a key means is decided by the game's bindings and commands.

## 2. Important types

| Type | Role |
|---|---|
| `Key` | Engine key enum (`Key::W`, `Key::Escape`, ...; `Key::Unknown` for unmapped keys). |
| `WindowEvent` | A variant of `Closed`, `FocusLost`, `FocusGained`, `KeyPressed`, `KeyReleased`, `MousePressed`, `MouseReleased`, `MouseMoved`, `Resized`. |
| `InputManager` | `beginFrame`, `handleEvent`, `isKeyDown`, `wasKeyPressed`, `isButtonDown`, `wasButtonPressed`, `mousePosition`, `windowSize` (the last `Resized` size, seeded by `Application` through `setWindowSize`; a zero side is ignored), `shouldQuit`, `requestQuit`. |
| `KeyBindings<Context>` | `bind(key, command, TriggerMode)`, `poll(input)` → a fresh `Context` with every triggered command applied. |
| `ICommand<Context>` | `execute(Context&)`: what one bound key does to the context. |
| `TriggerMode` | `Hold` (fires while `isKeyDown`) or `Press` (fires on `wasKeyPressed`). |
| `SfmlInput` | Engine-private translation `sf::Event` → `WindowEvent`, `sf::Keyboard::Key` → `Key`. |

## 3. Class relationships

```mermaid
classDiagram
    class InputManager {
        +beginFrame()
        +handleEvent(WindowEvent)
        +isKeyDown(Key) bool
        +wasKeyPressed(Key) bool
        +mousePosition() Vec2f
        +windowSize() Vec2u
        +shouldQuit() bool
        -held_ array~bool~
        -pressedFrame_ array~bool~
    }
    class WindowEvent {
        +data variant
    }
    class KeyBindings~Context~ {
        +bind(Key, shared_ptr~ICommand~, TriggerMode)
        +poll(InputManager) Context
        -bindings_ vector~Binding~
    }
    class ICommand~Context~ {
        <<interface>>
        +execute(Context)*
    }
    class GameplayIntent
    class MoveCommand
    class IRenderer {
        <<interface>>
        +pollEvent() optional~WindowEvent~*
    }

    KeyBindings~Context~ "1" o-- "0..*" ICommand~Context~ : shared_ptr per binding
    KeyBindings~Context~ ..> InputManager : poll reads
    InputManager ..> WindowEvent : handleEvent
    IRenderer ..> WindowEvent : produces
    ICommand~Context~ <|.. MoveCommand : game, Context = GameplayIntent
    MoveCommand ..> GameplayIntent : sets control.move
```

`MoveCommand` and `GameplayIntent` are game types (`pokemon_rpg/state/`), shown to make the generic `Context` concrete.

`KeyBindings` binds a key or a `MouseButton`. In a battle left click, right click, E and Q attack
(`AttackCommand(slot)`), 1–6 switch the Pokemon (`SwitchPokemonCommand(place)`, D233), and
`BattleState` turns `mousePosition()` into the aim with `windowToWorld(pixel, windowSize(), view)`
([engine-render](engine-render.md)).

## 4. Runtime flow

```mermaid
sequenceDiagram
    participant OS as "SFML window"
    participant BE as "SFMLRenderer::pollEvent"
    participant App as "Application::run"
    participant IM as "InputManager"
    participant GS as "ExplorationState::update"
    participant KB as "KeyBindings#lt;GameplayIntent#gt;"

    App->>IM: beginFrame() (clears this frame's presses)
    loop "every pending window event"
        App->>BE: pollEvent()
        BE->>OS: pollEvent, SfmlInput::toWindowEvent (unused events skipped)
        BE-->>App: WindowEvent
        App->>IM: handleEvent(event)
    end
    App->>GS: (through StateMachine::update)
    GS->>KB: poll(input)
    KB->>IM: isKeyDown / wasKeyPressed per binding
    KB-->>GS: GameplayIntent (move, sprint, jump, interact, openPause, openInventory)
```

- `wasKeyPressed(k)` is true for exactly one frame per press (OS key repeats don't count). `isKeyDown(k)` is true
  while held, and also for a tap pressed and released between two frames.
- Losing focus releases every key. `Closed` sets `shouldQuit`, which ends `Application::run`.
- `poll` runs bindings in insertion order; if two opposing keys are held, the last matching binding wins.
- Because presses are per frame, the key that opens an overlay can't also close it in the same frame (the overlay
  is pushed at the end of `StateMachine::update` and first updates next frame).

## 5. Source references

| Topic | File |
|---|---|
| Key state rules | `engine/include/engine/input/InputManager.h`, `engine/src/input/InputManager.cpp` |
| Bindings | `engine/include/engine/input/KeyBindings.h` |
| SFML translation | `engine/src/input/SfmlInput.h`, `engine/src/input/SfmlInput.cpp` |
| The game's keymap | `games/pokemon_rpg/src/state/GameplayBindings.cpp` |
