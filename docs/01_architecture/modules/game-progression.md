# game-progression

Not a folder: experience, levels and evolution as they run through the game's layers (exp_evo plan E01–E10). Each
piece lives in its layer's folder and is also listed on that layer's page; this page shows how they work together.
Target design and decisions: [docs/06_exp_evo/ARCHITECTURE.md](../../06_exp_evo/ARCHITECTURE.md), D64–D70.

## 1. Overview

The player is a creature (a level 5 Squirtle, D70 Q1). Beating a Pokemon that is wild or of a led team (trainer_battle D153) gives exp; enough exp
raises the level, which recomputes the stats and the max HP. A species may name an `evolution` (`into`, `level`): when
a creature reaches that level, the next quiet moment (no battle, no script) shows the evolution screen. The sprite
fades to white, swaps between the two forms faster and faster, and fades back as the new species; Escape or C cancels
it before the commit. The evolved creature keeps its level, exp, moves and the damage it has taken, and changes its
look: the *form* `prefabs/forms/<species>` (sprite, animation, collider, health bar anchor, D64), applied over its
other components.

| Layer | Pieces |
|---|---|
| content | `Species::baseExp`, `growth` (`Growth`: fast, mediumFast, mediumSlow, slow), `evolution {into, level}` (D65); `game.json` `experience {scale}` (D68), `evolution` (the timing), `playerHud` |
| ecs | `ExperienceComponent {exp}` (total exp, added by the `creature` component at the start of its level); `Experience` (the curves and the yield, pure); `SpriteFlashComponent {white}`; `FreeSpot` (the nearest free position for a box); `PlayerCarryOver` (also creature, exp, stats, moves, team) |
| domain | `ProgressionService` (exp and levels, the pending mark, `update`), `EvolutionService` (prepare, the animation's calls, `commit`, `cancel`), `IEvolutionPresenter` (port), `EvolutionTimeline` (pure), `HealthService` (`setMax`) |
| events | `ExperienceGained`, `LeveledUp`, `Evolved` |
| session | `GameSession` owns `evolution_` and `progression_` and binds `FormApplyFn` (`applyForm`: the form, `FreeSpot::settle`, re-index); stage `EvolutionCheck` (first in PostUpdate); `SessionContent::forms` and `checkEvolutions` |
| state, ui | `StateStackPresenter::showEvolution` (the two lines and the screen), `EvolutionState` + `EvolutionAnimation`, `CancelEvolutionCommand`; `PlayerHudRenderer` (name, level, HP bar, exp bar); the "+N Exp" and "Lv. N!" popups in `FeedbackPopups`; Debug F7 (`toNextLevel`); `TextWrap` (the dialogue box) |
| engine | `SpriteDraw::flash` and the flash shader (`SFMLRenderer`, E07); `PrefabLibrary::apply`; `AssetDatabase::idOf` |
| assets | 70 species with forms from `games/pokemon_rpg/scripts/import_pokemon.py`, 58 of them for the biomes and not placed in a map yet (wild_pokemon WP04a; [their chains](../../20_wild_pokemon/POKEMON.md#evolutions)); chains bulbasaur → ivysaur → venusaur, charmander → charmeleon → charizard, squirtle → wartortle → blastoise at 7 and 10 (D70 Q2); two wild starters per map (E10), and in viridian_forest four Spearow and a Fearow, which fly (actor_state M07d) as one swarm (swarm W04), and a Politoed that leads a team (trainer_battle T08) |

## 2. Important types

| Type | Role |
|---|---|
| `Experience` | `ecs/battle/Experience.h`, pure and `constexpr`: `at(growth, level)` (the total exp at the start of a level, 0 at level 1, capped at 100), `levelFor(growth, exp)`, `yield(baseExp, level)` = baseExp · level / 7, at least 1. |
| `ProgressionService` | The only code that changes exp and level (D65). Subscribes to `OpponentDefeated` (group_battle G01, D131): a wild opponent, or one of a led team (its `team`, trainer_battle T06a, D153), grants `yield × experience.scale` (at least 1). `grant(entity, n)` adds exp (capped at level 100's start), raises the level as often as reached (stats from the species, max HP through `HealthService::setMax`), publishes `ExperienceGained` and one `LeveledUp` per level, then marks the creature pending if `EvolutionService::prepare` says it can evolve. `toNextLevel`, `isPending`, `isEvolving`; `checkAgain(entity)` makes the mark anew for another leader. `update(busy)` shows the oldest mark that can still evolve, one at a time. |
| `EvolutionService` | The only code that evolves a creature (D69; that another of the team leads is `PartyService`'s). `prepare(entity)` → `EvolutionView{entity, from, into, fromName, intoName}` or none; `setWhite` (adds or changes `SpriteFlashComponent`); `showForm(entity, evolved)`; `commit` (species, stats and types at the same level, `setMax` keeping the damage, the new form, the flash removed, `Evolved` published, one INFO line); `cancel` (the old form, no flash); `token()` (expires with the service). |
| `FormApplyFn` | `void(EntityID, speciesId)`, bound by `GameSession::applyForm`: `PrefabLibrary::apply` with `SessionContent::forms[speciesId]` (the form's components replace those of the same kind; the rest stay), then `FreeSpot::settle` within one tile and `SessionSpatial::reindex`. A species without a form logs one WARNING and keeps the look (`checkEvolutions` rules it out for chains). |
| `IEvolutionPresenter` | Port: `showEvolution(evolution, view, onDone(evolved))`. The presenter drives the service (white, forms, then `commit` or `cancel`) and calls `onDone` once. Implemented by `StateStackPresenter` and the tests' `TestPresenter`. |
| `EvolutionTimeline` | Pure: `duration(config)` and `at(config, t)` → `Frame{white, evolved, done}`: fade to white over `fadeIn`, `swaps` intervals (the first `firstInterval` s, each next × `speedUp`) alternating the forms and ending on the new one, `hold`, fade back over `fadeOut`. |
| `EvolutionAnimation` | `state/`: plays the timeline through a `Driver` (`setWhite`, `showForm`, `commit`, `cancel`); commits once, when the timeline reaches its fade out. `requestCancel` before the commit shows the old form and fades the white to 0 over `fadeOut`, then cancels; after the commit it is ignored. |
| `EvolutionState` | The overlay that runs the animation (blocks `GameplayState`, which keeps drawing). Escape and C are `CancelEvolutionCommand` (`defaultBindings()`). Its driver checks `EvolutionService::token()` before every call. Pops itself and calls `onDone(evolved)` when the animation ends. |
| `FreeSpot` | `ecs/movement/`: `nearest(navigation, collider, position, self, traversal, maxDistance, z = 0)` searches rings of whole pixels around the position for a box that is in bounds, passable for the traversal and not blocked; `settle(registry, entity, navigation, maxDistance)` moves the entity there. Needed because `MovementSystem` refuses every step whose box still overlaps (found in E08). |
| `PlayerHudRenderer` | `state/`: the player's name and level ("Squirtle  Lv. 5"), the HP bar (group_battle G06) and the exp bar (`expFraction` between this level's start and the next one's) at the bottom left, on `RenderLayer::ScreenOverlay`; layout and colours from `game.json` `playerHud`. After a level up of the player, "Lv. N!" above the name for 1.5 s (`LevelUpNotice`). |
| `PlayerCarryOver` | `ecs/player/`: what a map change keeps of the player: inventory, health, and (E05) `CreatureComponent`, `ExperienceComponent`, `StatsComponent`. Also its `MovesetComponent` and `PartyComponent` (wild_pokemon WP07). A species that isn't the prefab's gets its form back in `enterScene`. |

## 3. Class relationships

```mermaid
classDiagram
    class GameSession {
        -health_ HealthService
        -evolution_ EvolutionService
        -progression_ ProgressionService
        -applyForm(EntityID, string)
    }
    class ProgressionService {
        +grant(EntityID, int) int
        +toNextLevel(EntityID) int
        +update(bool busy)
        +isPending(EntityID) bool
        -pending_ vector~EntityID~
        -token_ LifetimeToken
    }
    class EvolutionService {
        +prepare(EntityID) optional~EvolutionView~
        +setWhite(EntityID, float)
        +showForm(EntityID, bool)
        +commit(EntityID) bool
        +cancel(EntityID)
        +token() LifetimeToken::Watch
        -applyForm_ FormApplyFn
    }
    class IEvolutionPresenter {
        <<interface>>
        +showEvolution(EvolutionService, EvolutionView, DoneFn)*
    }
    class StateStackPresenter
    class EvolutionState
    class EvolutionAnimation {
        +start()
        +update(float)
        +requestCancel()
    }
    class EvolutionTimeline {
        <<namespace>>
        +at(EvolutionConfig, float) Frame
    }
    class HealthService
    class FreeSpot {
        <<namespace>>
        +settle(Registry, EntityID, INavigationQuery, float) bool
    }

    GameSession "1" *-- "1" EvolutionService
    GameSession "1" *-- "1" ProgressionService
    ProgressionService --> EvolutionService : reference
    ProgressionService --> HealthService : reference
    ProgressionService --> IEvolutionPresenter : reference (port)
    EvolutionService --> HealthService : reference
    EvolutionService ..> GameSession : FormApplyFn (applyForm)
    GameSession ..> FreeSpot : after a form
    IEvolutionPresenter <|.. StateStackPresenter : state layer
    StateStackPresenter ..> EvolutionState : pushes (StateFactory::makeEvolution)
    EvolutionState "1" *-- "1" EvolutionAnimation
    EvolutionState --> EvolutionService : reference, checked by token
    EvolutionAnimation ..> EvolutionTimeline
```

## 4. Ownership and lifetime

- `GameSession` declares `health_`, then `evolution_`, then `progression_` (after `battles_`), all after the `World`,
  so the `Registry&` and the services they hold outlive them. The presenter is `GameplayState`'s `StateStackPresenter`,
  declared before the session there; it reaches both ports through `SessionDeps` (`presenter`, `evolutionPresenter`).
- `FormApplyFn` captures the session's `this`; it lives in `evolution_`, a member of the same session.
- `ProgressionService`'s `onDone` is guarded by its own `LifetimeToken`, so a screen that ends after the session is gone
  does nothing. `EvolutionState` holds `EvolutionService&`: the session outlives it because the overlay blocks
  `GameplayState` (no tick, so no map change), and its driver checks `token()` before every call anyway.
  `StateStackPresenter::showEvolution` checks the token when the first line closes, before pushing the screen.
- `pending_` holds `EntityID`s; `update` drops a mark whose entity can no longer evolve (`prepare` finds none).
- `SpriteFlashComponent` exists only during an evolution: `commit` and `cancel` remove it.

## 5. Runtime flow

### 5.1 A win, exp and a level

```mermaid
sequenceDiagram
    participant BD as "BattleDirector"
    participant Bus as "EventBus"
    participant PS as "ProgressionService"
    participant HS as "HealthService"
    participant EV as "EvolutionService"
    participant GS as "GameplayState"

    BD->>Bus: publish(OpponentDefeated{player, opponent, species, level, wild, team})
    Note over Bus: delivered in PokemonGame::onFrameEnd
    Bus->>PS: yield(baseExp, level) x experience.scale
    PS->>PS: grant: exp += n; while exp reaches the next level: level++, stats from the species
    PS->>HS: setMax(new max HP), damage kept
    PS->>Bus: publish(ExperienceGained), then LeveledUp per level
    PS->>EV: prepare(entity)
    EV-->>PS: EvolutionView: mark pending
    Bus->>GS: "+N Exp" popup (FeedbackPopups), "Lv. N!" in the HUD (LevelUpNotice)
```

The win's `won` dialogue ("The wild Pokemon fainted!") belongs to the script that started the battle; until it closes
`interactions.isRunning()` is true, so the evolution waits behind it.

### 5.2 The evolution

```mermaid
sequenceDiagram
    participant SCH as "EvolutionCheck (PostUpdate)"
    participant PS as "ProgressionService"
    participant P as "StateStackPresenter"
    participant ES as "EvolutionState"
    participant EV as "EvolutionService"
    participant GSn as "GameSession::applyForm"

    SCH->>PS: update(battles.isRunning() || interactions.isRunning())
    PS->>P: showEvolution(evolution, view, onDone)
    P->>P: DialogueState "What? X is evolving!"
    P->>ES: push (token checked)
    loop "the timeline"
        ES->>EV: setWhite(w), showForm(evolved)
        EV->>GSn: applyForm(entity, species)
        GSn->>GSn: PrefabLibrary::apply, FreeSpot::settle, reindex
    end
    alt "not cancelled"
        ES->>EV: commit: species, stats, setMax, new form, Evolved
    else "Escape or C before the commit"
        ES->>EV: cancel: old form
    end
    ES->>P: onDone(evolved), pops itself
    P->>P: DialogueState "Congratulations! Your X evolved into Y!" or "Huh? X stopped evolving!"
    P->>PS: onDone: evolving_ = false
```

A cancelled evolution is not marked again until the next grant, so it comes back after the next win (or F7), or when that
Pokemon leads again: `PartyService::lead` drops the old leader's mark and has the check made for the new one (`checkAgain`),
so an evolution belongs to its Pokemon, not to the entity. The same happens when one comes in during a battle and when the
leader comes back after it (wild_pokemon WP12, D231): who reached its level while standing in evolves once it is made the leader.

### 5.3 A map change

`takePlayerCarryOver` copies the creature, exp, stats, moves and team with the inventory and health; `enterScene` spawns the player
prefab (the starter's look), applies the carried components and, if the carried species differs from the prefab's,
calls `evolution.showForm(player, false)` after the spatial rebuild, so the form (evolved, or another leader's) comes back and is settled
against the new scene.

## 6. Notes and risks

- Only the player gains exp and evolves in play (wild creatures are destroyed when they lose), but nothing in the
  services is player-specific.
- `pending_` holds entity ids, and a map change clears the registry (every id dies, the player is respawned). A
  mark still waiting at a map change is dropped by `update` (`prepare` finds the id dead), so that evolution waits
  for the next grant. In play that can't happen: the mark is shown in the first frame without a battle or a script,
  and warps are ignored while a script runs (D48). Debug F5 (cycle the maps) could drop one.
- `FreeSpot::settle` searches one tile; a form that fits nowhere within it stays where it is, overlapping (no case in
  the shipped content).
- Without shader support the flash is skipped (one WARNING from `SFMLRenderer`); the forms still swap.
- Levels past an evolution: a creature two stages behind (e.g. Squirtle given level 10) evolves once per check; the
  next stage is marked after the next grant.

## 7. Source references

| Topic | File |
|---|---|
| Curves and yield | `games/pokemon_rpg/include/pokemon_rpg/ecs/battle/Experience.h` |
| Exp, levels, the pending mark | `games/pokemon_rpg/src/domain/progression/ProgressionService.cpp` |
| Evolution rules | `games/pokemon_rpg/src/domain/progression/EvolutionService.cpp` |
| Timeline | `games/pokemon_rpg/src/domain/progression/EvolutionTimeline.cpp` |
| Form application, carry over | `games/pokemon_rpg/src/session/GameSession.cpp` (`applyForm`, `enterScene`) |
| Free spot | `games/pokemon_rpg/src/ecs/movement/FreeSpot.cpp` |
| Chain checks, forms | `games/pokemon_rpg/src/session/SessionContent.cpp` (`checkEvolutions`) |
| Screen | `games/pokemon_rpg/src/state/EvolutionState.cpp`, `games/pokemon_rpg/src/state/EvolutionAnimation.cpp`, `games/pokemon_rpg/src/state/StateStackPresenter.cpp` |
| HUD | `games/pokemon_rpg/src/state/PlayerHudRenderer.cpp` |
| Tests | `games/pokemon_rpg/tests/{Experience,ProgressionService,EvolutionService,EvolutionTimeline,EvolutionAnimation,FreeSpot,PlayerHud}Tests.cpp` |
