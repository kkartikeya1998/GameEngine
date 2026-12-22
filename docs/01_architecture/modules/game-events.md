# game-events

Folder: `games/pokemon_rpg/include/pokemon_rpg/events` (header-only). Layer `events`: may include `core` (and engine headers).
One header per area (R07): `BattleEvents.h`, `ProgressionEvents.h`, `InteractionEvents.h`, `InventoryEvents.h`,
`PartyEvents.h`, `CaptureEvents.h`, `WorldEvents.h`. A file includes the header of every event it names, and no other.

## 1. Overview

The game's event types: plain structs carried by the engine `EventBus` ([engine-events](engine-events.md)). Each is
a fact with one producer. Handlers must not repeat the change the event reports; commands are method calls.

## 2. Events

| Event | Fields | Published by | Subscribed by |
|---|---|---|---|
| `InteractionRequested` | `actor`, `candidates` (each `InteractionCandidate`: `target`, `interactionId`, `targetKey`, `label`), nearest first; `one(...)` makes a request of one | `InteractionSystem::update` (player pressed interact near interactables), `updateTouch` (walked into one); the `interaction` item effect (`ItemEffectHandlers`) | `InteractionDirector` (starts the script, or offers a pick menu) |
| `Alerted` | `entity` (the interaction's target), `seconds` | the `alert` step's handler (`StepHandlers`), through `StepContext::events()` | `FeedbackPopups`: the "!" marker over the entity for `seconds` |
| `ItemGranted` | `owner`, `itemId`, `quantity` | `InventoryService::grant` | `FeedbackPopups`: the "+N Potion" popup (battle_state BS07, D188) |
| `ItemUsed` | `owner`, `itemId` | `InventoryService::use` | no game subscriber today (tests observe it) |
| `MapLoaded` | `sceneId`, `player`, `camera` | `GameSession` after a requested scene change | `InteractionDirector` (aborts a running script), `BattleDirector` (aborts a running battle) |
| `BattleStarted` | `player`, `opponents` (in joining order; those beyond `atOnce` wait in reserve; group_battle G02) | `BattleDirector::start` | no game subscriber today (tests observe it) |
| `CombatantDamaged` | `attacker`, `target`, `move` (display name), `amount`, `hpLeft`, `hpLost` (not more than the target had), `hpMax`, `effectiveness`, `position` (the target's, at the hit), `used` (the move's handle), `middle` (of the target's body as drawn), `head` (how far above `position` its head was drawn) | `BattleDirector::resolveHits` (B08) | `FeedbackPopups`: the damage popup and the move's hit effect; `GameplayState`: the shake, if the player was hit (D191) |
| `MoveHadNoEffect` | `attacker`, `target`, `used` (the move's handle), `reason` (`NoEffectReason`: `Type`, its type is immune to the move's; `Flying`, it flies and the move lies on the ground), `position` and `head` as `CombatantDamaged`'s | `BattleDirector::resolveHits`, in place of `CombatantDamaged`: no HP lost, nobody hurt (effect_improvements EI05, D193). One who dodged (a jump, a rock) isn't reported | `FeedbackPopups`: "No effect" |
| `CombatantFainted` | `entity` | `BattleDirector::resolveHits`, before the `OpponentDefeated` (an opponent) and the `BattleEnded` (the player or the last opponent) of the same hit | no game subscriber today (tests observe it) |
| `OpponentDefeated` | `player`, `opponent` (dead if it was wild), and what it was: `species`, `level`, `wild`, read before a wild one is destroyed (group_battle G01, D131), and `team`: it fought in a led team, the leader too (trainer_battle T06a), `leader`: it is that leader, and `position`: where it stood, a dash taken back; none if it was in no place (battle_state BS07) | `BattleDirector`, once per opponent without HP, whatever took it, before any `BattleEnded` | `ProgressionService`: exp for a wild opponent (E05) or one of a team (D153). `DropService`: what it leaves on the ground (D187) |
| `OpponentSentOut` | `player`, `opponent`, `species` | `BattleDirector`, once for each opponent that joins in a `SendOut` (trainer_battle T06b), so only with a venue and not for those who fight from the start | `SendOutNotice`: "Charmander joins in!" |
| `PlayerSentOut` | `player` (the same entity as before), `species` (of who fights now) | `BattleDirector`, for each of the player's team that comes in after a faint or by the player's switch (D233), with or without a venue (wild_pokemon WP12, D231); after the `PartyChanged` of it | `SendOutNotice`: "Go, Mareep!" |
| `BattleEnded` | `player`, `outcome` (`BattleOutcome`: `Won`, `Lost`, `Fled`, `Caught`, `Aborted`) | `BattleDirector`, when a battle ends, and on `MapLoaded` (`Aborted`) | no game subscriber today (tests observe it) |
| `ExperienceGained` | `entity`, `amount`, `position` (for the popup) | `ProgressionService::grant` (E05) | `FeedbackPopups`: the "+N Exp" popup |
| `LeveledUp` | `entity`, `level`, `position`; one per level, after `ExperienceGained`, stats and max HP already raised | `ProgressionService::grant` (E05) | `LevelUpNotice`: the HUD's "Lv. N!", for the player only (`position` is unused) |
| `Evolved` | `entity`, `from`, `into` (species handles); species, stats, max HP and form already the new ones | `EvolutionService::commit` (E08) | no game subscriber today (tests observe it) |
| `PartyChanged` | `player`, `change` (`PartyChange`: `Joined`, `Leads`, `Released`, `Moved`), `species` (of who joined, leads now, was released or moved) | `PartyService` (wild_pokemon WP07) | `LevelUpNotice`: the notice ends when another leads |
| `ThrowRefused` | `thrower`, `reason` (`ThrowRefusal`: `NoBall`, `TeamFull`) | `CaptureService::throwBall` (wild_pokemon WP08), when a press threw nothing for one of these reasons | `FeedbackPopups`: "No Pokeballs left", "Your team is full" |
| `PokemonCaught` | `catcher`, `caught` (gone by now), `species`, `position` (where it stood), `head` (how far above it its head was drawn) | `CaptureService::tryCatch` (wild_pokemon WP09), after the `PartyChanged`; in a battle too (WP10), without an `OpponentDefeated` | `FeedbackPopups`: "Caught Mareep!" |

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
        +opponents vector~EntityID~
    }
    class CombatantDamaged {
        +attacker EntityID
        +target EntityID
        +move string
        +amount int
        +hpLeft int
        +hpLost int
        +hpMax int
        +effectiveness float
        +position Vec2f
        +used AssetHandle~MoveMetadata~
        +middle Vec2f
        +head float
    }
    class MoveHadNoEffect {
        +attacker EntityID
        +target EntityID
        +used AssetHandle~MoveMetadata~
        +reason NoEffectReason
        +position Vec2f
        +head float
    }
    class CombatantFainted {
        +entity EntityID
    }
    class OpponentDefeated {
        +player EntityID
        +opponent EntityID
        +species AssetHandle~Species~
        +level int
        +wild bool
        +team bool
        +leader bool
        +position optional~Vec2f~
    }
    class OpponentSentOut {
        +player EntityID
        +opponent EntityID
        +species AssetHandle~Species~
    }
    class BattleEnded {
        +player EntityID
        +outcome BattleOutcome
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
    BattleDirector ..> MoveHadNoEffect : publishes
    BattleDirector ..> CombatantFainted : publishes
    BattleDirector ..> OpponentDefeated : publishes
    BattleDirector ..> OpponentSentOut : publishes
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
| Event structs | `games/pokemon_rpg/include/pokemon_rpg/events/BattleEvents.h` (`BattleOutcome`, `BattleStarted`, `CombatantDamaged`, `NoEffectReason`, `MoveHadNoEffect`, `CombatantFainted`, `OpponentDefeated`, `OpponentSentOut`, `BattleEnded`), `ProgressionEvents.h` (`ExperienceGained`, `LeveledUp`, `Evolved`), `PartyEvents.h` (`PartyChange`, `PartyChanged`), `CaptureEvents.h` (`ThrowRefusal`, `ThrowRefused`, `PokemonCaught`), `InteractionEvents.h` (`InteractionCandidate`, `InteractionRequested`, `Alerted`), `InventoryEvents.h` (`ItemGranted`, `ItemUsed`), `WorldEvents.h` (`MapLoaded`) |
| Producers | `games/pokemon_rpg/src/ecs/interaction/InteractionSystem.cpp`, `games/pokemon_rpg/src/domain/inventory/InventoryService.cpp`, `games/pokemon_rpg/src/domain/items/ItemEffectHandlers.cpp`, `games/pokemon_rpg/src/session/GameSession.cpp`, `games/pokemon_rpg/src/domain/battle/BattleDirector.cpp`, `games/pokemon_rpg/src/domain/progression/ProgressionService.cpp`, `games/pokemon_rpg/src/domain/progression/EvolutionService.cpp`, `games/pokemon_rpg/src/domain/party/PartyService.cpp`, `games/pokemon_rpg/src/domain/capture/CaptureService.cpp` |
| Subscribers | `games/pokemon_rpg/src/domain/interaction/InteractionDirector.cpp`, `games/pokemon_rpg/src/domain/battle/BattleDirector.cpp`, `games/pokemon_rpg/src/domain/progression/ProgressionService.cpp`, `games/pokemon_rpg/src/state/FeedbackPopups.cpp`, `games/pokemon_rpg/src/state/LevelUpNotice.cpp` |
