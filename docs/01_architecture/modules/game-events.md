# game-events

Folder: `games/pokemon_rpg/include/pokemon_rpg/events` (header-only). Layer `events`: may include `core` (and engine headers).
One header per area (R07): `BattleEvents.h`, `ProgressionEvents.h`, `InteractionEvents.h`, `InventoryEvents.h`,
`WorldEvents.h`. A file includes the header of every event it names, and no other.

## 1. Overview

The game's event types: plain structs carried by the engine `EventBus` ([engine-events](engine-events.md)). Each is
a fact with one producer. Handlers must not repeat the change the event reports; commands are method calls.

## 2. Events

| Event | Fields | Published by | Subscribed by |
|---|---|---|---|
| `InteractionRequested` | `actor`, `candidates` (each `InteractionCandidate`: `target`, `interactionId`, `targetKey`, `label`), nearest first; `one(...)` makes a request of one | `InteractionSystem::update` (player pressed interact near interactables), `updateTouch` (walked into one); the `interaction` item effect (`ItemEffectHandlers`) | `InteractionDirector` (starts the script, or offers a pick menu) |
| `Alerted` | `entity` (the interaction's target), `seconds` | the `alert` step's handler (`StepHandlers`), through `StepContext::events()` | `FeedbackPopups`: the "!" marker over the entity for `seconds` |
| `ItemGranted` | `owner`, `itemId`, `quantity` | `InventoryService::grant` | no game subscriber today (tests observe it) |
| `ItemUsed` | `owner`, `itemId` | `InventoryService::use` | no game subscriber today (tests observe it) |
| `MapLoaded` | `sceneId`, `player`, `camera` | `GameSession` after a requested scene change | `InteractionDirector` (aborts a running script), `BattleDirector` (aborts a running battle) |
| `BattleStarted` | `player`, `opponent` | `BattleDirector::start` | no game subscriber today (tests observe it) |
| `CombatantDamaged` | `attacker`, `target`, `move` (display name), `amount`, `hpLeft`, `effectiveness`, `position` (the target's, at the hit) | `BattleDirector::resolveHits` (B08) | `FeedbackPopups`: the damage popup |
| `CombatantFainted` | `entity` | `BattleDirector::resolveHits`, before the `BattleEnded` of the same hit | no game subscriber today (tests observe it) |
| `BattleEnded` | `player`, `opponent` (dead after `Won` against a wild one), `outcome` (`BattleOutcome`: `Won`, `Lost`, `Fled`, `Aborted`), and the opponent's `opponentSpecies`, `opponentLevel`, `opponentWild`, read before a wild loser is destroyed (E05) | `BattleDirector`, when a battle ends, and on `MapLoaded` (`Aborted`) | `ProgressionService`: exp for a `Won` against a wild opponent (E05) |
| `ExperienceGained` | `entity`, `amount`, `position` (for the popup) | `ProgressionService::grant` (E05) | `FeedbackPopups`: the "+N Exp" popup |
| `LeveledUp` | `entity`, `level`, `position`; one per level, after `ExperienceGained`, stats and max HP already raised | `ProgressionService::grant` (E05) | `LevelUpNotice`: the HUD's "Lv. N!", for the player only (`position` is unused) |
| `Evolved` | `entity`, `from`, `into` (species handles); species, stats, max HP and form already the new ones | `EvolutionService::commit` (E08) | no game subscriber today (tests observe it) |

`targetKey` names the placement (`"<scene id>/<entity id>"`) so a one-shot interaction stays completed when the scene
is entered again; it is empty for item-started interactions.

## 3. Class relationships

```mermaid
classDiagram
    class InteractionRequested {
        +actor EntityID
        +candidates vector~InteractionCandidate~
    }
    class InteractionCandidate {
        +target EntityID
        +interactionId string
        +targetKey string
        +label string
    }
    class ItemGranted {
        +owner EntityID
        +itemId string
        +quantity int
    }
    class ItemUsed {
        +owner EntityID
        +itemId string
    }
    class MapLoaded {
        +sceneId string
        +player EntityID
        +camera EntityID
    }
    class ExperienceGained {
        +entity EntityID
        +amount int
        +position Vec2f
    }
    class LeveledUp {
        +entity EntityID
        +level int
        +position Vec2f
    }
    class Evolved {
        +entity EntityID
        +from AssetHandle~Species~
        +into AssetHandle~Species~
    }
    class BattleStarted {
        +player EntityID
        +opponent EntityID
    }
    class CombatantDamaged {
        +attacker EntityID
        +target EntityID
        +move string
        +amount int
        +hpLeft int
        +effectiveness float
        +position Vec2f
    }
    class CombatantFainted {
        +entity EntityID
    }
    class BattleEnded {
        +player EntityID
        +opponent EntityID
        +outcome BattleOutcome
        +opponentSpecies AssetHandle~Species~
        +opponentLevel int
        +opponentWild bool
    }
    class BattleDirector
    class InteractionSystem
    class ItemEffectHandlers
    class InventoryService
    class GameSession
    class InteractionDirector

    InteractionRequested "1" *-- "1..*" InteractionCandidate
    InteractionSystem ..> InteractionRequested : publishes
    ItemEffectHandlers ..> InteractionRequested : publishes
    InventoryService ..> ItemGranted : publishes
    InventoryService ..> ItemUsed : publishes
    GameSession ..> MapLoaded : publishes
    InteractionDirector ..> InteractionRequested : subscribes
    InteractionDirector ..> MapLoaded : subscribes
    BattleDirector ..> BattleStarted : publishes
    BattleDirector ..> BattleEnded : publishes
    BattleDirector ..> CombatantDamaged : publishes
    BattleDirector ..> CombatantFainted : publishes
    BattleDirector ..> MapLoaded : subscribes
```

## 4. Runtime flow

```mermaid
sequenceDiagram
    participant Sys as "InteractionSystem (FixedUpdate)"
    participant Bus as "EventBus"
    participant Game as "PokemonGame::onFrameEnd"
    participant Dir as "InteractionDirector"

    Sys->>Bus: publish(InteractionRequested)
    Note over Sys,Bus: rest of the frame's update runs
    Game->>Bus: dispatch()
    Bus->>Dir: handleRequested(event)
    Dir->>Dir: start the script (if none runs and the target isn't completed)
```

Events published during a frame are delivered after every state has updated, never inside the publisher's call.
A request published before a map change in the same frame reaches the director after the registry was cleared; the
director ignores it because its actor is no longer alive.

## 5. Source references

| Topic | File |
|---|---|
| Event structs | `games/pokemon_rpg/include/pokemon_rpg/events/BattleEvents.h` (`BattleOutcome`, `BattleStarted`, `CombatantDamaged`, `CombatantFainted`, `BattleEnded`), `ProgressionEvents.h` (`ExperienceGained`, `LeveledUp`, `Evolved`), `InteractionEvents.h` (`InteractionCandidate`, `InteractionRequested`, `Alerted`), `InventoryEvents.h` (`ItemGranted`, `ItemUsed`), `WorldEvents.h` (`MapLoaded`) |
| Producers | `games/pokemon_rpg/src/ecs/interaction/InteractionSystem.cpp`, `games/pokemon_rpg/src/domain/inventory/InventoryService.cpp`, `games/pokemon_rpg/src/domain/items/ItemEffectHandlers.cpp`, `games/pokemon_rpg/src/session/GameSession.cpp`, `games/pokemon_rpg/src/domain/battle/BattleDirector.cpp`, `games/pokemon_rpg/src/domain/progression/ProgressionService.cpp`, `games/pokemon_rpg/src/domain/progression/EvolutionService.cpp` |
| Subscribers | `games/pokemon_rpg/src/domain/interaction/InteractionDirector.cpp`, `games/pokemon_rpg/src/domain/battle/BattleDirector.cpp`, `games/pokemon_rpg/src/domain/progression/ProgressionService.cpp`, `games/pokemon_rpg/src/state/FeedbackPopups.cpp` |
