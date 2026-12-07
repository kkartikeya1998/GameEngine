# Architecture Overview

The project is divided into two main layers: **Core** and **Game**.

The Core layer provides reusable engine infrastructure, while the Game layer implements the actual game using that infrastructure.

The separation is intended to keep the engine independent of game-specific logic. Core provides the mechanisms; the Game layer decides how those mechanisms are used.

## 1. Core (`engine/`)

The Core layer contains the fundamental systems and services required to run the application. It provides generic functionality without depending on specific gameplay concepts.

### Core Services

| Service | Description |
|---|---|
| **StateMachine** | Manages the application state stack and coordinates state transitions, updates, and rendering. |
| **InputManager** | Handles input and provides a common interface for querying user input. |
| **AssetDatabase** | Provides access to loaded and managed game assets. |
| **EventQueue** | Generic, templated event queue that transports events without knowing their concrete types or handling their gameplay logic. |
| **GameClock** | Provides timing information used by the application and its update loop. |

These services are owned and wired together by the application-level `Game` class and exposed to states through `GameServices`.

### (Other) Core Modules

Core also contains the lower-level infrastructure used by the game:

- **ECS:** Generic entity-component-system infrastructure, including entities, components' storage, and the registry.
- **Rendering:** Rendering infrastructure, including the renderer abstraction and render submission.
- **Input:** Input handling infrastructure.
- **Assets:** Asset loading, access, and storage (future scope).
- **Events:** Generic event transport.
- **Time:** Application timing infrastructure.
- **State:** State interfaces and state-machine implementation.

Core should not contain gameplay-specific concepts such as inventory rules, dialogue handling, player control, or gameplay events.

## 2. Game (`game/`)

The Game layer contains the actual game implementation. It builds on Core's infrastructure and provides the concrete behavior and data required by the game.

### Game Services and Integration

The game connects its functionality to Core through `GameServices`.

Core provides the service mechanisms, while the game supplies the concrete event types and uses the services to implement its states and gameplay systems.

For example, the engine's generic `EventQueue<T>` is instantiated using the game's `GameEvent` variant. The engine transports these events without needing to know what an inventory, dialogue, or interaction event represents.

### States

Gameplay states implement the state contract provided by Core and define the behavior associated with different parts of the game.

Examples include:

- **GameplayState:** The primary state responsible for coordinating the active gameplay session.
- **PauseState:** Handles the paused game state.
- **InventoryState:** Handles the inventory interface.
- **DialogueState:** Handles the dialogue state.

### GameplayState

`GameplayState` is the main orchestration point for an active gameplay session.

It connects the engine-provided services with the game's gameplay implementation. It coordinates the gameplay controller, ECS systems, event handling, and gameplay updates.

Rather than placing gameplay logic inside the engine or the application-level `Game` class, `GameplayState` coordinates the game-specific systems that operate during the gameplay session.

### Game ECS

The game defines its own ECS components and systems on top of Core's generic ECS infrastructure.

**Components** represent game-specific data associated with entities.

Examples include:
- Player control data
- Position and velocity data
- Animation data
- Inventory data
- Interaction data

**Systems** operate on these components to implement gameplay behavior.

Examples include:
- Animation systems
- Camera systems
- Movement systems
- Interaction systems
- Inventory systems

Core provides the ECS infrastructure; the Game layer provides the actual components and systems.

### Game Events

The Game layer defines its own event types in `GameEvents`.

Examples include:
- `PlayerJumped`
- `ItemPickedUp`
- `ItemConsumed`
- `InteractionRequested`
- `DialogueFinished`
- `BattleFinished`

These events are grouped into the `GameEvent` variant and transported using the Core's generic `EventQueue<GameEvent>`.

The event queue does not interpret or handle these events. Gameplay-specific event handling belongs to the Game layer.

## 3. Architectural Boundary

The intended dependency direction is:

```text
             GAME
              |
              | uses
              v
             CORE
```

**Core responsibilities:**
- Provide reusable infrastructure.
- Define generic interfaces and mechanisms.
- Manage application-level services.
- Remain independent of gameplay-specific types and behavior.

**Game responsibilities:**
- Define gameplay states and transitions.
- Define game-specific ECS components and systems.
- Define concrete game events.
- Implement gameplay rules and behavior.
- Coordinate gameplay through `GameplayState`.

The central principle is:

> Core defines how things work. The Game layer defines what those things mean and how they are used.

This separation allows the game to evolve without turning the engine into a collection of game-specific functionality.

## 4. Demo
<img src="./pokemon_docs/GameDemoItemPickupAndConsume.gif">


## 5. TODO
- Add how C++ concepts are used.
- Elaborate a bit on GameplayState, World, and Maps (+ownership).
- Talk about Data-Oriented Design (how assets define the game structure, and code defines it behaviour).
