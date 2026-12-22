# game-domain

Folders: `games/pokemon_rpg/include/pokemon_rpg/domain/{battle,health,interaction,inventory,items,progression}`, `games/pokemon_rpg/src/domain/...`. Layer `domain`: may include
`core`, `content`, `world`, `ecs`, `events`.

## 1. Overview

Gameplay services with rules: running interaction scripts (`InteractionDirector`), running a battle
(`BattleDirector`, the only code that starts or ends one) and owning the inventory (`InventoryService`, the only
code that mutates `InventoryComponent`), owning HP (`HealthService`), and exp, levels and evolution
(`ProgressionService`, `EvolutionService`, described across layers in [game-progression](game-progression.md)), and the
player's team (`PartyService`), throwing a ball and catching who it hits (`CaptureService`).
Domain code needs UI, so it declares ports, `IInteractionPresenter` and `IEvolutionPresenter`, which the `state` layer
implements. Step types and item effects are applied through handler
tables keyed by C++ type (`StepHandlers`, `ItemEffectHandlers`, and `MoveRunner` for move motions), each an
`engine::TypeDispatcher` (R10), matching the content registries ([game-content](game-content.md)): a test per table
checks that `missing(registry.types())` is empty for the built-ins.

## 2. Important types

| Type | Role |
|---|---|
| `InteractionDirector` | Subscribes to `InteractionRequested` and `MapLoaded`; drops candidates whose script is missing, empty or a completed one-shot, runs the one left or offers two or more (at most 3, then Cancel) through `showChoice` and runs the picked one (D53; running while the menu is open); runs one script at a time, step by step, on a stack of step lists (a branch pushes one, D46); `update(dt)` advances timed steps; marks one-shot scripts completed when the last list ends. |
| `BattleDirector` | `setupAgainst(player, target)` (group_battle G04): the target alone, or its swarm if that fights together (`SwarmQuery::partyOf`), or the team it leads, made by the stage, in its field (trainer_battle T06a); `start({player, opponents, atOnce}, onDone)` → `Result<void, BattleError>` (`AlreadyRunning`, `NoOpponent`, `SameEntity`, `Dead`, `NotACreature`, `NoHealth`); `isRunning`; `phase()`, `phaseProgress()` (trainer_battle T01: more than `Fighting` only with a `BattleSetup::venue`, [game-battle](game-battle.md) §5.6), `atVenue()` (T06b: from the stage's `enter` to its `leave`); `opponents()`, the roster as `{id, fighting}` in joining order (group_battle G02); `update(dt)`, once per fixed step: cooldowns and Hurt (actor_state M05b), then the defeats and the end, then each combatant's `ActorIntentComponent::attack` → `useMove` (§5.3, B10, actor_state M03b); `resolveHits(hits)` (B08), the only code that damages a combatant; `useMove(user, slot, aim)` (B09): checks (`NotInBattle`, `CannotAct` (actor_state M02: no `ActionComponent`), `Busy` (its action is `UsingMove`), `Hurt` (actor_state M05b: its action is `Hurt`), `OnCooldown`, `Airborne` (H08: its `ElevationComponent` isn't grounded), `NoSuchMove`, `NoMotion`; Busy, Hurt and Airborne from `ActorRules`), builds the motion through `MoveRunner::prepare`, starts the action with `ActorAction::start`, sets the cooldown. Subscribes to `MapLoaded` (abort). |
| `MoveRunner` | Builds a move's motion state by its C++ type (D52), as `StepHandlers` runs steps (both `engine::TypeDispatcher`s): `add<TMotion>(handler)`, `prepare(move, MoveStart{user, move, aim, tileSize}, const registry)` → `std::optional<MotionState>`; a handler builds the state and adds nothing (actor_state M02, D92), and `BattleDirector::useMove` commits it with `ActorAction::start` (a user without an `ActionComponent`: `BattleError::CannotAct`). Built in: `dash` builds a `DashState` along `normalize(aim − box centre)` (the facing if the aim is on the centre), range and speed in world px. Owned by `BattleDirector` (optional constructor argument). |
| `DamageCalc` | Pure (B08): `damage(DamageInput)` = ((2·L/5 + 2)·power·A/D/50 + 2) in integer steps, × STAB × effectiveness × roll, rounded down, ≥ 1 unless immune; `effectiveness(moveType, targetTypes)` (product of `TypeInfo::multiplierAgainst`), `stabFor` (×1.5), `roll(random)` (0.85–1.00). |
| `BattleSetup`, `BattleOutcome` | Who fights: the player, the opponents in joining order and how many of them fight `atOnce` (1; D136); how it ended (`Won`, `Lost`, `Fled`, `Aborted`; the enum is in `events/BattleEvents.h`, for `BattleEnded`). |
| `IBattleStage` | Port (trainer_battle T01, D147): `makeParty`, `enter`, `bringIn`, `takeOut` (T06a), `leave`, `forget`. How the director has the world make room for a battle with a venue; never called without one. Implemented by the session's `BattleStage`. |
| `IInteractionPresenter` | Port: `showDialogue(text, onDone)`, `showChoice(text, labels, onChosen(index))` (cancel picks the last). A battle is not UI: no port method. |
| `StepHandlers`, `StepContext`, `StepStatus` | Handler per step type. A handler gets a `StepContext` (`actor`, `target`, `inventory`, `battles`, `presenter`, `done()`, `finishAfter(s)`, `enter(list)` to run a branch after the step, `enterOnDone()` for a branch chosen later, at once or some seconds after the choice, `targetBeaten()` and `onTargetBeaten()`, a callback that remembers the target as beaten, trainer_battle T07) and returns `Done` or `Running`. |
| `InteractionFlags` | What this session remembers by target key; survives map changes, isn't saved. Completed `(targetKey, interactionId)` pairs, which `size()` counts, and the keys of the leaders beaten (`beaten`, `markBeaten`; trainer_battle T07, D154). The director never marks or looks up an empty key. |
| `InventoryService` | `grant(owner, itemId, n)` → `Result<int, InventoryError>`, publishes `ItemGranted`; `use(owner, itemId)` → `Result<UseOutcome, InventoryError>`, publishes `ItemUsed`; `take(owner, itemId, n)`, all or nothing, publishes nothing; read-only `stacks`, `count`. |
| `DropService` | What beaten opponents leave on the ground (battle_state BS07, D187): on `OpponentDefeated`, the species' `drops` for a wild one or a team's leader, `GameConfig::teamDrops` for its members. Spawns the prefab `items/<item>` (`prefabOf`) with a `DroppedComponent` and a `DropBounceComponent` (D195) at the nearest spot the player could walk to, and indexes it. [game-battle §5.8](game-battle.md). |
| `ItemEffectHandlers`, `ItemUseContext` | Handler per effect type; the context gives the user, item id, registry, `HealthService`, bus and tile size, and collects `healed`. |
| `ProgressionService` | The only code that changes exp and level (E05, D65): on `OpponentDefeated` by a wild opponent or one of a led team (the event carries its species, level and which it was; group_battle G01, D131; trainer_battle T06a, D153) grants `Experience::yield × GameConfig::experience.scale`; `grant(entity, n)` raises levels (stats recomputed, max HP through `HealthService`), publishes `ExperienceGained`, then `LeveledUp` per level; `toNextLevel(entity)` (Debug F7). After a grant, a creature that can evolve (`EvolutionService::prepare`) is marked pending; `update(busy)` (stage `EvolutionCheck`) shows the oldest mark through `IEvolutionPresenter::showEvolution` unless a battle or a script runs or an evolution plays, one at a time, clearing the mark (a cancelled evolution comes back after the next grant, D69). `checkAgain(entity)`, for another leader, drops the mark and makes it anew. Owned by `GameSession` after `battles_` and `evolution_`. |
| `EvolutionService` | The only code that evolves a creature (E08; another leader is `PartyService`'s): `prepare(entity)` → `EvolutionView{entity, from, into, names}` when its species has an `evolution` at or below its level; `setWhite` (`SpriteFlashComponent`), `showForm(entity, evolved)` (the evolution's or the current species' form through `FormApplyFn`); `commit` (species, stats and types at the same level, max HP through `HealthService` keeping the damage, the new form, no flash, publishes `Evolved`); `cancel` (the old form, no flash). |
| `PartyService` | The only code that changes the player's team (wild_pokemon WP07, D215, D216, D225). The player's entity is the Pokemon that leads; `others(player)` are those who wait, `CreatureRecord`s in its `PartyComponent`. `add(player, record)` (at most `kMaxSize`, six with the leader), `lead(player, index)` (the player becomes that one, in species, level, exp, stats, HP, moves and form, and the old one waits in its place; refused in a jump, in a move, hurt or while an evolution plays; then `ProgressionService::checkAgain`), `move(player, from, to)` (another place among those who wait, WP11, D230), `release(player, index)` (not the leader). `leader(player)` is a copy of who leads. Each change returns whether it was done, `lead` a `LeadError` if not, and publishes `PartyChanged`. It doesn't know of battles and scripts: `GameSession::changeLeader` asks for them. In a battle it is the director's `IPlayerTeam` (WP12, D231): `sendOut` changes places with the first who has HP left, `recover` heals after the battle, `backInOrder` undoes the changes; in between `lead`, `move` and `release` are refused. `ableToFight(player)` counts who has HP left. |
| `IPlayerTeam` | Port (wild_pokemon WP12, D231): `canSendOut`, `sendOut`, `switchTo` (D233), `isAnotherOut`, `recover`, `backInOrder`. How the director has the next of the player's team come in; implemented by `PartyService`. [game-battle §5.9](game-battle.md). |
| `CaptureService` | The throw of a ball and the catch (wild_pokemon WP08–WP10, D213–D215, D227–D229). `throwBall(thrower, aim)` returns whether one was thrown: it takes one `GameConfig::capture.item` from the inventory, spawns its prefab (`DropService::prefabOf`) with the `ThrownBallComponent` of `ThrownBallSystem::launch` and a `DroppedComponent`, and turns the thrower. Not while the thrower uses a move or is hurt, nor while another ball is in the air; in a jump it may. Without a ball, or else with a full team (`PartyService::isFull`), it publishes `ThrowRefused` and takes nothing. `tryCatch(ball, target)`, for each hit of `ThrownBallSystem`: a wild Pokemon that leads no team joins the thrower's team as it is (`CreatureRecord::of`, `PartyService::add`) and is destroyed, in that step; one in a battle, fighting or in reserve, leaves it first (`BattleDirector::canWithdraw`, `withdraw`, WP10); the ball loses its item components (it is used up) and waits in the air for `capture.flash`, while `CatchEffect` shows the rest; publishes `PokemonCaught`. False for anybody else, off whom the ball falls. Whether the ball keeps who it hit is one function, `keeps`: always, so far. |
| `IEvolutionPresenter` | Port (domain/progression): `showEvolution(evolution, view, onDone(evolved))`; the presenter commits or cancels, then calls `onDone` once. Implemented by `StateStackPresenter` (the dialogues and `EvolutionState`, E09) and the tests' `TestPresenter`. `EvolutionService::token()` expires with the service, so the screen never reaches a destroyed session. |
| `EvolutionTimeline` | Pure: `at(config, t)` → `{white, evolved, done}` and `duration(config)` from `GameConfig::evolution` (fade to white on the old form, `swaps` alternating intervals ending on the new form, hold, fade back). Used by E09's screen. |
| `HealthService` | The only code that changes `HealthComponent` after spawn (E04, D66): `damage`, `heal` (each returns the HP changed, 0 without the component), `restore`, `setMax` (keeps the damage; a living creature keeps at least 1 HP). Owned by `GameSession` before `InventoryService` and `BattleDirector`, which hold it. |
| `UseOutcome`, `InventoryError` | What a use did; why a grant or use was refused (`NoInventory`, `NotInInventory`, `InvalidQuantity`, `NotEnough`). |

Built-in step handlers: `DialogueStep` → `presenter().showDialogue` (Running until the dialogue closes; `{caught}` in its text becomes `battles().caughtName()`, wild_pokemon WP10), `WaitStep` →
`finishAfter(seconds)`, `AlertStep` → `events().publish(Alerted{target, seconds})`, then `finishAfter(seconds)` (no overlay: gameplay goes on), `GrantItemStep` → `inventory().grant` (Done), `TakeItemStep` → `inventory().take` (Done; a
refusal is a warning), `BattleStep` → `battles().start(battles().setupAgainst(actor, target), …)` (Running until the battle ends, then the `won`, `lost`, `fled` or `caught` list through `enterOnDone()`, which is after its Ending (D186), on `Won` against a team after `onTargetBeaten()`'s callback; `Aborted` ends it through `done()` with no list; a refused start is a warning and Done), `AnimationStep` → nothing yet (Done),
`IfStep` → `enter(then or else)` by its condition, `inventory().count` or `targetBeaten()` (Done), `ChoiceStep` → `presenter().showChoice` with
`enterOnDone()` (Running until an option is picked, then the option's steps). Built-in effects: `HealEffect` restores HP (through `HealthService`) and
spawns a "+N HP" popup; `InteractionEffect` publishes `InteractionRequested` with one candidate, the user as actor and target.

## 3. Class relationships

```mermaid
classDiagram
    class InteractionDirector {
        +update(float)
        +isRunning() bool
        -handleRequested(InteractionRequested)
        -abort()
        -runSteps()
        -active_ AssetHandle~InteractionAssetMetadata~
        -token_ LifetimeToken
        -subs_ SubscriptionSet
    }
    class StepContext {
        <<interface>>
        +actor() EntityID*
        +target() EntityID*
        +inventory() InventoryService*
        +battles() BattleDirector*
        +presenter() IInteractionPresenter*
        +done() DoneFn*
        +finishAfter(float)*
        +targetBeaten() bool*
        +onTargetBeaten() BeatenFn*
    }
    class TypeDispatcher~TBase, R, Args~ {
        <<engine>>
        +add~T~(Handler)
        +find(TBase) AnyHandler_ptr
        +missing(types) vector~string~
    }
    class StepHandlers {
        +withBuiltinSteps()$ StepHandlers
    }
    class IInteractionPresenter {
        <<interface>>
        +showDialogue(string, DoneFn)*
    }
    class InteractionFlags {
        +completed(target, id) bool
        +markCompleted(target, id)
        +beaten(target) bool
        +markBeaten(target)
    }
    class InventoryService {
        +grant(EntityID, string, int) Result
        +use(EntityID, string) Result
        +stacks(EntityID) vector~ItemStack~
        -effects_ ItemEffectHandlers
    }
    class ItemEffectHandlers {
        +withBuiltinEffects()$ ItemEffectHandlers
    }
    TypeDispatcher~TBase, R, Args~ <|-- StepHandlers
    TypeDispatcher~TBase, R, Args~ <|-- ItemEffectHandlers
    class BattleDirector {
        +setupAgainst(EntityID, EntityID) BattleSetup
        +start(BattleSetup, DoneFn) Result
        +update(float)
        +canWithdraw(EntityID) bool
        +withdraw(EntityID)
        +caughtName() string
        +isRunning() bool
        +phase() BattlePhase
        -conclude(BattleOutcome)
        -finish()
        -token_ LifetimeToken
        -subs_ SubscriptionSet
    }
    class StateStackPresenter
    class Registry
    class AssetDatabase
    class EventBus

    StepContext <|.. InteractionDirector : private base
    InteractionDirector "1" *-- "1" StepHandlers
    InteractionDirector --> InventoryService : reference
    InteractionDirector --> IInteractionPresenter : reference
    InteractionDirector --> InteractionFlags : reference
    InteractionDirector --> BattleDirector : reference (battle step)
    BattleDirector --> Registry : reference
    BattleDirector --> EventBus : reference
    BattleDirector --> IBattleStage : reference
    BattleDirector --> IPlayerTeam : pointer, none in some tests
    IPlayerTeam <|.. PartyService
    InteractionDirector --> Registry : reference
    InteractionDirector --> AssetDatabase : const reference
    IInteractionPresenter <|.. StateStackPresenter : state layer
    InventoryService "1" *-- "1" ItemEffectHandlers
    InventoryService --> Registry : reference
    InventoryService --> EventBus : reference
```

## 4. Ownership and lifetime

- `GameSession` owns `HealthService`, `InventoryService`, `InteractionFlags`, `EvolutionService`,
  `ProgressionService`, `PartyService`, `BattleDirector`, `CaptureService` and `InteractionDirector` by value and declares them after the `World`, each after the services
  it holds a reference to (health first; the team before the battle director, and that before the interaction director), so the `Registry&` they
  hold outlives them. The presenter is `GameplayState::presenter_`, declared
  before the session in `GameplayState`.
- The director's handlers capture `this`. Its `SubscriptionSet` is its last member, released first. Callbacks handed
  to the presenter (`done()`, `enterOnDone()`, the pick menu's) are guarded by the director's `LifetimeToken`, so a dialogue that closes after the
  session is gone does nothing; they also carry the serial number of their step (incremented per begun step and per
  abort), so a callback from an aborted script, or a second call, is ignored.
- The stack holds `const StepList*`: the script's list or a branch inside one of its steps, all asset data that never
  moves after `finalize()`.
- The running script is an `AssetHandle`, valid for the database's life.
- `BattleDirector` holds the session's `Registry&`, `BattleStage` (as `IBattleStage&`) and `PartyService` (as `IPlayerTeam*`), and PokemonGame's `const AssetDatabase&`, `EventBus&`, `Random&`
  and `const GameConfig&`. The
  combatants are `EntityID`s, checked for `alive` every step. Its `onDone` is wrapped at `start` by its own
  `LifetimeToken` and checks the battle's serial (incremented per start and per abort), as the interaction director's
  callbacks do; its `SubscriptionSet` is its last member.

## 5. Runtime flow

### 5.1 Interaction

```mermaid
sequenceDiagram
    participant IS as "InteractionSystem"
    participant Bus as "EventBus"
    participant Dir as "InteractionDirector"
    participant H as "StepHandlers"
    participant P as "StateStackPresenter"
    participant D as "DialogueState"

    IS->>Bus: publish(InteractionRequested)
    Note over Bus: delivered in PokemonGame::onFrameEnd
    Bus->>Dir: handleRequested
    Dir->>Dir: ignore if a script runs or the menu is open, or the actor is dead; drop candidates with a missing or empty script or (once) a completed target
    alt two or more left
        Dir->>P: showChoice("", labels + Cancel, onChosen)
        P-->>Dir: onChosen(index): Cancel ends here
    end
    Dir->>H: find(step), handler(step, ctx)
    H->>P: showDialogue(text, ctx.done())
    P->>D: push(makeDialogue(text, onDone))
    H-->>Dir: Running (wait for the callback)
    Note over D: player confirms, DialogueState::finish pops itself
    D->>Dir: onDone(): stepDone(serial)
    Dir->>H: next step (GrantItemStep: grant, Done)
    Dir->>Dir: last step done: markCompleted(targetKey, id) unless repeatable
```

`MapLoaded` aborts a running script, with every branch on its stack: the serial number changes, so its pending
callback does nothing.

A branch: the `if` handler calls `ctx.enter(list)` and returns Done; the director advances past the `if`, then pushes
the list. The `choice` handler passes the presenter a callback from `ctx.enterOnDone()`, which does the same once an
option is picked. When a list ends it is popped, and the list below goes on after the step that entered it. The
script is finished when the stack is empty.

### 5.2 Item use

```mermaid
sequenceDiagram
    participant UI as "InventoryState"
    participant Inv as "InventoryService"
    participant Sys as "InventoryRules"
    participant FX as "ItemEffectHandlers"
    participant Bus as "EventBus"

    UI->>Inv: use(player, itemId)
    Inv->>Sys: removeItem(inventory, itemId, 1)
    alt "none removed"
        Inv-->>UI: Err(NotInInventory)
    else "removed"
        loop "each effect in ItemMetadata::effects"
            Inv->>FX: find(effect), apply(effect, ItemUseContext)
            Note over FX: heal: HealthService::heal + "+N HP" popup; interaction: publish InteractionRequested
        end
        Inv->>Bus: publish(ItemUsed)
        Inv-->>UI: Ok(UseOutcome{itemId, healed})
    end
```

The item is removed before any effect runs, so a failed use changes nothing and a use always costs one item.

### 5.3 Battle

A battle is a mode of the session in the world, not a screen (D50). `start` takes the player and a list of opponents in
the order they join (group_battle G02, D136; the `battle` step passes one). It checks everyone (alive, a
`CreatureComponent`, a `HealthComponent` with HP left, nobody named twice), then adds `CombatantComponent` (side) and
`HealthBarComponent` to the player and the first `atOnce` opponents, zeroes
their velocity and sets them `Idle`. The other opponents get a `ReserveComponent`: they aren't combatants, can't be hit and
can't use a move until they join (D137). Every opponent gets a `BattleAIComponent`, as a reserve circles (group_battle G03). Then it publishes `BattleStarted`. An opponent's `BattleAIComponent` gets what it needs to know about its moves
(`AIMoves::of`: their reach, size, heights and timing in world px, D168; without a move it stands still and never attacks) and whether it aims ahead (D170); it walks at its
own `FreeMovementComponent` speed (`wander.speed`, D97). `CreatureAISystem` skips combatants, so the opponent stops wandering;
`BattleAISystem` walks it up to the player instead, and with several opponents decides whose turn it is (D129, [game-battle](game-battle.md) §5.5). The player walks freely (D56 Q1).

`update(dt)` (the `BattleCommands` entry, after `AIMovement`) counts each combatant's `cooldowns` down to 0 and runs its
Hurt down (`ActorAction::recover`, actor_state M05b: `Ready` at 0), then brings the roster up to date and ends
the battle, checked in this order (D54, D130), and if it goes on uses the `attack` of each side's `ActorIntentComponent` (D59, D95;
actor_state M03b): it is cleared and replaces the side's kept press (`ActionComponent::kept`, M04, D99), which is then tried with
`useMove`. It fires: dropped. Refused for a moment (`Busy`, `Hurt`, `OnCooldown`, `Airborne`): kept and tried again each step until
`battle.attackBuffer` s (0.25) after its press. Any other refusal (`NoSuchMove`, `CannotAct`, `NoMotion`, ...) drops it.
Refusals are traced. The battle's end drops it. A side without an intent presses nothing. The `PlayerIntent` stage copies the player's
attack press (left click, right click, E, Q; D233) from the session's input; `BattleAISystem` sets the opponent's (B11). No move starts in the step a battle ends.

| Condition | Outcome | Effect |
|---|---|---|
| an opponent is no longer alive (destroyed by other code) | none | it leaves the roster without `OpponentDefeated` |
| the last opponent was caught (`withdraw`, wild_pokemon WP10) | `Caught` | none |
| the player is no longer alive, or that was the last opponent | `Aborted` | onDone is called |
| an opponent has no HP, a reserve too | none | it leaves the roster and is released, a picture of it is left behind if it leaves the world (`FaintEffect`, D176), with a venue the stage takes it out, `OpponentDefeated` is published, then a wild one (`WildComponent`) is destroyed; a tame one stays |
| that was the last opponent | `Won` | none |
| the player has no HP | `Lost` | the player's HP is set to max where they stand; the opponents keep their damage |
| fewer than `atOnce` opponents fight | none | the next reserves join |
| the player is farther than `GameConfig::battle.fleeDistance` tiles (6) from every fighting opponent, position to position | `Fled` | none |

All but the last row are `settle`, which `resolveHits` calls too. The end removes the battle's components from everyone still alive (and stops the opponents their AI was walking), publishes `BattleEnded`, then calls `onDone(outcome)`,
once and last, so it may start another battle. `MapLoaded` ends a battle as `Aborted` and publishes `BattleEnded`, but
never calls `onDone`: the script that started it is aborted by the same event.

`withdraw(opponent)` (wild_pokemon WP10, D229), for a caught one: off the roster and released, without `OpponentDefeated`, and the caller destroys it. `CaptureService` calls it
after `BattleResolve`, and still has to destroy the caught one, so it decides nothing itself: the next `update` lets a reserve join or ends the battle. `canWithdraw` holds while the battle is `Fighting`, without a venue
or a team, for an opponent with HP.

With a venue the phases and the stage come around this: [game-battle](game-battle.md) §5.6.

`resolveHits(hits)` (the `BattleResolve` entry, after the step's moves) applies the step's `MoveHit`s in order and
empties the buffer. A hit is ignored without a running battle (or after an earlier hit ended it), when attacker or target
is dead, not a combatant (a reserve, an opponent an earlier hit beat) or out of HP, when both are on the same side, or without a move, stats or species. One without effect (`MoveHit::noEffect`, or a type that does ×0)
publishes `MoveHadNoEffect` and changes nothing: no HP is lost, and the target isn't hurt (D193). Otherwise it builds a
`DamageInput` (Attack/Defense for a physical move, Sp. Attack/Sp. Defense for a special one; STAB from the attacker's
species types; effectiveness from the move's type against the target's species types; a roll from `Random`), lowers the
target's HP and publishes `CombatantDamaged`. A target left with no HP publishes `CombatantFainted`; then `settle` defeats
an opponent and ends the battle if it was the last one (`Won`) or the player (`Lost`), so the facts come in that order:
`CombatantDamaged`, `CombatantFainted`, `OpponentDefeated` (an opponent only), `BattleEnded`. Leaving the battle interrupts a
combatant's move first (`ActorAction::interrupt(BattleEnded)` in `release`, actor_state M05a, D104: a dash is put back at its origin
and stopped in that step). A target left with HP is hurt for `battle.hurtTime` (M05b, D101, D106): `ActorAction::hurt`
interrupts its move (`Hit`), the director puts it where the move leaves it, stops it and, if it was using a move, sets
that move's cooldown to 0 (D107). The move's `knockback` pushes it meanwhile (mover MV04, D240): the pushes of a step are worked out
before its first hit is applied ([game-battle](game-battle.md)). Every hit of the step is applied, also one by an attacker an earlier hit hurt (a trade hurts
both). The session re-indexes the combatants and reserves after `BattleCommands` and `BattleResolve`, and drops the destroyed ones. `MoveMotionSystem` appends the hits (B09);
the player's keys reach `useMove` through the intent (B10), the opponent's through `BattleAISystem` (B11).

While a battle runs, `HealthBarSystem` (PostUpdate) eases each combatant's `HealthBarComponent::shown` and
`BattleHudRenderer` draws it (`HealthBarRenderer`, B07); the bars disappear because the end removes `HealthBarComponent`.
Only a script's `battle` step starts a battle in the game: `wild_battle` (the "Battle" option of `route_1`'s
Bulbasaur, and a press on `viridian_forest`'s Bulbasaur) and `wild_ambush` (the proximity trigger of both Charmanders,
E10), and `swarm_battle` and `swarm_ambush` for the flock of `viridian_forest` (a press on the Fearow, the Spearows'
proximity trigger; group_battle G05), and `teams/politoed_battle` for the Politoed there that leads a team (a press;
trainer_battle T08). A defeated opponent that is wild or of a led team gives exp (`ProgressionService`, through `OpponentDefeated`). The whole battle system, across
its layers, is described in [game-battle](game-battle.md).

## 6. Notes and risks

- `AnimationStep` does nothing.
- An `interaction` item effect whose request arrives while another script runs is ignored, and the item is spent.
- `UseOutcome` is only logged; the inventory menu shows no message.

## 7. Source references

| Topic | File |
|---|---|
| Script runner | `games/pokemon_rpg/src/domain/interaction/InteractionDirector.cpp` |
| Battle | `games/pokemon_rpg/src/domain/battle/BattleDirector.cpp` |
| Damage formula | `games/pokemon_rpg/src/domain/battle/DamageCalc.cpp` |
| Move motions | `games/pokemon_rpg/src/domain/battle/MoveRunner.cpp` |
| Step handlers | `games/pokemon_rpg/src/domain/interaction/StepHandlers.cpp` |
| Inventory rules | `games/pokemon_rpg/src/domain/inventory/InventoryService.cpp` |
| Effects | `games/pokemon_rpg/src/domain/items/ItemEffectHandlers.cpp` |
| HP | `games/pokemon_rpg/src/domain/health/HealthService.cpp` |
| Exp, levels, evolution | `games/pokemon_rpg/src/domain/progression/*.cpp` ([game-progression](game-progression.md)) |
