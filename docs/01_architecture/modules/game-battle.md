# game-battle

Not a folder: the battle system as it runs through the game's layers (battle plan B01–B12). Each piece lives in its
layer's folder and is also listed on that layer's page; this page shows how they work together. Target design and
decisions: [docs/05_battle/ARCHITECTURE.md](../../05_battle/ARCHITECTURE.md), D50–D62.

## 1. Overview

A battle is real-time and takes place in the world (D50). The player's side of it, the controls and the menus, is a screen
state of its own, `BattleState`, above a `GameplayState` that goes on updating (D179, [game-state-ui](game-state-ui.md)). It takes the place of `ExplorationState`, which has them outside a battle (D199). An interaction script's `battle` step starts
one between the player and the script's target. Everything else keeps running: the player walks freely, and other
creatures go on wandering, but leave the battle's circle and stay out of it (§5.7). The player attacks with left click, right click, E and Q, one per move slot, aimed at the mouse, and switches its Pokemon with 1–6 (§5.9). The opponent
walks up and tackles on its cooldown. Each hit is damage from stats, the move's category and the types. An opponent
without HP leaves the battle; a wild one is removed. The battle ends `Won` (no opponent is left), `Lost` (the player's Pokemon
has no HP and no other of the team can fight, §5.9; all go back to max where they stand), `Fled` (the player is more than 6 tiles from every fighting opponent), `Caught` (the last opponent went into a ball, wild_pokemon WP10) or
`Aborted` (the player or the last opponent is gone, or the map changed).

A battle can have several opponents: some fight, the others wait in reserve and join as the fighting ones leave
(§5.4, group_battle G02). The `battle` step brings the target's swarm if that fights together (`swarm.battle`, G04). In
the game the flock of viridian_forest does, three at a time (G05); every other battle in the open world has one opponent.

A battle can be given a venue, a fixed place in the world, with a fade in and out around the fighting (§5.6,
trainer_battle T01). A battle with a Pokemon that leads a team does (`team`, T06a, D157): in the game the Politoed
of viridian_forest (T08). All of this page but §5.6 is the open world.

| Layer | Pieces |
|---|---|
| content | Asset kinds `TypeInfo` (`types/`), `Species` (`species/`), `MoveMetadata` (`moves/`) with its `MoveMotion` (`DashMotion`, from `MotionRegistry`); the `battle` step (`BattleStep`: `won`, `lost`, `fled`, `caught` lists) |
| ecs | `CreatureComponent`, `StatsComponent` (`CreatureStats::at`), `MovesetComponent`, `WildComponent`, `HealthBarAnchorComponent` from content; at runtime `CombatantComponent` (side, a cooldown per slot, D174), `BattleAIComponent`, `HealthBarComponent`, `ReserveComponent` (G02); the user's `ActionComponent` (`UsingMove` with its `DashState`, actor_state M02) while a move runs; `MoveHit`; `BattleQuery::inBattle` (battle_state BS03). Systems `BattleAISystem`, `MoveMotionSystem`, `HealthBarSystem` |
| domain | `BattleDirector` (start, `useMove`, `update`, `resolveHits`, the end), `MoveRunner` (motion → its `MotionState`, adds nothing), `DamageCalc`; the ports `IBattleStage` (trainer_battle T01) and `IPlayerTeam` (wild_pokemon WP12); the `BattleStep` handler |
| events | `BattleStarted`, `CombatantDamaged`, `MoveHadNoEffect` (effect_improvements EI05), `CombatantFainted`, `OpponentDefeated` (group_battle G01), `OpponentSentOut` (trainer_battle T06b), `PlayerSentOut` (wild_pokemon WP12), `BattleEnded` (`BattleOutcome`) |
| session | `GameSession` owns the director, its `BattleStage` with the `BattleBounds` it writes (trainer_battle T06a, T03), and the hit buffer; the schedule's battle group, which runs only in a battle, and `BattleAftermath`, which ends what one left (battle_state BS02, [game-session](game-session.md) §5.1) |
| state | `BattleState` (the battle's controls, aim and menus, battle_state BS05) with its `BattleHudRenderer` (what is seen of a battle but the world and the player's HUD, BS06); `AttackCommand(slot)` on left click, right click, E and Q, `SwitchPokemonCommand(place)` on 1–6 (D233), the aim from `windowToWorld`; `BattleAreaRenderer`, `HealthBarRenderer`, `AimMarkerRenderer`, `DamagePopup`; the HUD: `PlayerHudRenderer` (the player's HP, group_battle G06) and `OpponentListRenderer` (every opponent's name, level and HP, the reserves dimmed, G07); with a venue `BattleFadeRenderer` and `SendOutNotice` (trainer_battle T06b) |
| assets | `interactions/wild_battle`, `interactions/wild_ambush`, and with a flock's lines `interactions/swarm_battle`, `interactions/swarm_ambush` (group_battle G05, D135); on `route_1` a Bulbasaur (press: Battle or Talk, level 3–5) and a Charmander (proximity, 1.5 tiles, level 3–4); on `viridian_forest` a Charmander (proximity, level 3–5) and a Bulbasaur (press: Battle, level 3–4) (E10), and the swarm `forest_swarm` in the east: four Spearow (proximity, 1.25 tiles, level 2–4) led by a Fearow (press: Battle, level 6–7) (swarm W04, D125; levels D133), which fight together, three at a time (G05); in the west the Politoed (press, level 7) that leads a Charmander (5) and a Bulbasaur (6) in `meadow_field`, with its script `interactions/teams/politoed_battle` (trainer_battle T08, D159) |

## 2. Important types

| Type | Role |
|---|---|
| `BattleDirector` | The only code that starts or ends a battle and the only code that changes HP in one (D50, D51). Owned by `GameSession`. See [game-domain](game-domain.md) §5.3. |
| `BattleSetup`, `Opponent` | Who fights: `{player, opponents, atOnce, venue, canFlee, team}`, the opponents in the order they join, the starter first, `atOnce` (1) of them at a time (D136); `venue`: §5.6; `canFlee` false: the flee distance doesn't count (D143); `team`: they are a leader and its team, which `OpponentDefeated` passes on (D153). `BattleDirector::opponents()` shows the running battle's roster as `{id, fighting}` in that order. |
| `BattleArea` | Where the running battle takes place (D139, D141): a circle or a rectangle in world px (`circle`, `rectangle`, `bounds`), `contains(point)`, and for a box `containsBox` (all of it) and `overlapsBox` (any of it; T03). `BattleDirector::area()` gives it, none without a battle: the venue's area, which never moves, from the stage's `enter` to its `leave`; without a venue a circle around the player's position (its dash's origin during a dash), `battle.reserveCircle + battle.areaMargin` tiles in radius. No rule of the battle uses it: `BattleAreaRenderer` draws it, and who isn't in the battle keeps out of it (§5.7). `atVenue()` says whether it is a venue's. |
| `OpponentSentOut` | The event at the next one of a led team, in a battle with a venue only (trainer_battle T06b). §5.6. |
| `BattlePhase` | `None`, `Intro`, `Fighting`, `SendOut`, `Ending` (battle_state BS02b, D186), `Outro` (trainer_battle T01, D146): `BattleDirector::phase()`, with `phaseProgress()` (0..1) for the fade; `isDecided()` in the last two. Without a venue a battle is `Fighting`, then `Ending`, with a `SendOut` for each of the player's team that comes in (§5.9). §5.3, §5.6. |
| `BattleVenue` | Where a battle takes place when not simply where it began: `{area, playerPlace, opponentPlace}` (D147). `inField(field, leader)` works the places out for a led team (D152): see §5.6. |
| `IBattleStage` | The port through which the director has the world make room and be restored: `makeParty`, `enter`, `bringIn`, `takeOut`, `leave`, `forget` (D147). Implemented by the session's `BattleStage` (trainer_battle T06a, §5.6); the tests' `TestBattleStage` records the calls. |
| `IPlayerTeam` | The port through which the next of the player's team comes in (wild_pokemon WP12, D231): `canSendOut`, `sendOut`, `switchTo` (D233), `isAnotherOut`, `recover`, `backInOrder`. Implemented by `PartyService`; a director without one lets the player fight alone. §5.9. |
| `DownComponent` | On the player from its Pokemon's faint until the next one is there: it isn't drawn, nor its shadow (`FaintEffect::isHidden`). Empty; added and removed only by the director. |
| `ReserveComponent` | An opponent that hasn't joined yet (D137, G02). Empty. It isn't a combatant, so it can't be hit, and `useMove` refuses it (`NotInBattle`). Added and removed only by the director. |
| `CombatantComponent` | Added by the director when someone joins the fight, removed when they leave it. Systems ask `has<CombatantComponent>` to change behaviour: `CreatureAISystem` skips combatants. What the combatant wants this step is its `ActorIntentComponent`'s `attack` (D59, D95). |
| `AttackRequest` | `{slot, aim}`, the `attack` press of an `ActorIntentComponent` (actor_state M03b). The player's is copied from the session's input by `PlayerIntent`, the opponent's set by `BattleAISystem`; `BattleDirector::update` reads and clears it; it becomes the side's kept press (below). A combatant without an intent is not used. |
| `KeptAttack` | `{slot, aim, left}` in `ActionComponent::kept` (actor_state M04, D99): the side's attack press, written only through `ActorAction` (`keep`, `runDownKept`, `dropKept`). Each step `BattleDirector::update` (after the cooldowns and the end checks) lets a fresh press replace it (with `left` = `battle.attackBuffer`, 0.25 s), then tries it with `useMove`: it fires → dropped; refused `Busy`, `Hurt`, `OnCooldown` or `Airborne` → kept with `dt` less left, dropped when none is left; any other refusal → dropped. At most one is held, so a press never fires twice. The battle's end (`release`) drops it. With Tackle, whose 0.8 s cooldown outlasts its dash by about 0.3 s, a press made during the dash runs out; one made in the last 0.25 s of the cooldown fires when it ends, and one made in the air fires in the landing step. Timelines: [actor_state PLAN, *M04 timing*](../../11_actor_state/PLAN.md). |
| `BattleAIComponent` | Every opponent's, a reserve's too: `state` (an `AIState`, §5.5), and what the director fills in at the start: `moves` (an `AIMove` per move it knows: kind, slot, weight (D175), reach, size, heights and timing in px and s; made by `AIMoves`, D168), `aimsAhead` (its level is at least `battle.aimAheadLevel`, D170) and `order` (its place in the roster). Its state is `BattleAISystem`'s, and starts afresh when a reserve joins. It walks at its `FreeMovementComponent` speed (D97). |
| `ActionComponent` | What a creature is doing (actor_state M02, D90–D92): `Ready`, `UsingMove {move, clip, MotionState motion}` or `Hurt {left, push}` (M05b, D101; `push`: mover MV04, D240), and `kept`, the attack press kept for a moment (`KeptAttack`, M04). Comes with `creature` (D94); changed only by `ActorAction` (`start` from `Ready`, `finish`, `interrupt`, `hurt`, `recover`; `keep`, `runDownKept`, `dropKept`). See [game-ecs](game-ecs.md). |
| `DashState` | The dash's runtime state inside a `UsingMove` (D91): origin, direction, range, speed, reach (world px above its feet; `kUnbounded` without one), windup, phase `Windup`/`Out`/`Back`, travelled, hit. Built by `MoveRunner` (in `Windup` if the move has a windup), committed by `useMove` with `ActorAction::start`, advanced by `MoveMotionSystem`, which finishes the action at the origin. In the windup the user walks as it likes (an opponent's brain stands), and the origin and direction follow; after it the user is motion-driven (`ActorRules`): `MovementSystem` and `BattleAISystem` leave it alone, and the camera stays on its origin (`ActorAction::homeOf`). |
| `MoveHit` | `{attacker, target, move, noEffect}`: one entry of the session's hit buffer, appended by the motions' systems, drained by `resolveHits` in the same step. `noEffect`, an optional `NoEffectReason`, says why the move does nothing to the target (D193); none is a hit. A value, not an event (D51). |
| `MoveRunner` | Builds a move's motion state, keyed by the motion's C++ type (D52, D92): `prepare` reads the registry and adds nothing. Built in: the dash. |
| `DamageCalc` | Pure: the damage formula, STAB, the type chart lookup (`TypeInfo::multiplierAgainst`), the roll from `Random`. |

## 3. Class relationships

```mermaid
classDiagram
    class GameSession
    class BattleDirector {
        +setupAgainst(player, target) BattleSetup
        +start(BattleSetup, DoneFn) Result
        +useMove(EntityID, slot, aim) Result
        +update(dt)
        +resolveHits(vector~MoveHit~)
        +isRunning() bool
        +opponents() span~Opponent~
        +area() optional~BattleArea~
        +phase() BattlePhase
        +phaseProgress() float
    }
    class IBattleStage {
        <<interface>>
        +makeParty(leader) vector~EntityID~
        +enter(BattleSetup)
        +bringIn(opponent, place)
        +takeOut(opponent)
        +leave()
        +forget()
    }
    class BattleStage
    class MoveRunner {
        <<engine TypeDispatcher>>
        +begin(MoveMetadata, MoveStart, Registry) bool
    }
    class DamageCalc {
        <<namespace>>
        +damage(DamageInput) int
    }
    class BattleAISystem {
        <<namespace>>
        +tuningOf(BattleConfig, tileSize) Tuning
        +update(Registry, navigation, spatial, player, Tuning, Random, dt)
    }
    class AIMoves {
        <<namespace>>
        +of(MoveMotion, slot, tileSize) optional~AIMove~
        +of(MovesetComponent, AssetDatabase, tileSize) vector~AIMove~
    }
    class MoveMotionSystem {
        <<namespace>>
        +update(Registry, navigation, spatial, hits, dt)
        +directionTo(Vec2f, Vec2f, Vec2f) Vec2f
    }
    class SwarmQuery {
        <<namespace>>
        +partyOf(Registry, member, near) optional~SwarmParty~
    }
    class MovePath
    class CombatantComponent
    class ReserveComponent
    class ActorIntentComponent
    class BattleAIComponent
    class ActionComponent
    class DashState
    class MoveHit
    class BattleStep
    class StepHandlers

    GameSession *-- BattleDirector
    GameSession *-- BattleStage
    IBattleStage <|.. BattleStage
    BattleDirector --> IBattleStage : reference, only with a venue
    GameSession *-- MoveHit : hits_ buffer
    BattleDirector *-- MoveRunner
    BattleDirector ..> DamageCalc : resolveHits
    BattleDirector ..> SwarmQuery : setupAgainst
    BattleDirector ..> CombatantComponent : adds, removes
    BattleDirector ..> ReserveComponent : adds, removes
    BattleDirector ..> ActorIntentComponent : uses and clears attack
    BattleDirector ..> BattleAIComponent : adds, fills
    BattleDirector ..> AIMoves : start
    MoveRunner ..> DashState : builds
    BattleDirector ..> ActionComponent : ActorAction start, keeps the refused press
    ActionComponent *-- DashState : UsingMove motion
    BattleAISystem ..> ActorIntentComponent : sets move and attack
    BattleAISystem ..> MoveMotionSystem : directionTo
    BattleAISystem ..> MovePath : isClear
    MoveMotionSystem ..> ActionComponent : advances the dash, ActorAction finish
    MoveMotionSystem ..> MoveHit : appends
    StepHandlers ..> BattleStep : runs
    StepHandlers ..> BattleDirector : setupAgainst and start, through StepContext
```

## 4. Ownership and lifetime

- `GameSession` owns `BattleDirector` by value, after `World` (the director holds `Registry&`) and `BattleStage` (it holds an
  `IBattleStage&`), and before
  `InteractionDirector`, which reaches it through `StepContext::battles()`. Nothing outside the session can start a
  battle: `GameSession` exposes only `battles() const`.
- The battle's components exist only while it runs. An opponent loses them when it is beaten; the end removes
  `CombatantComponent`, `HealthBarComponent`, `BattleAIComponent` and `ReserveComponent` from everyone still alive and
  stops the opponents that fought. First it interrupts each one's move
  (`ActorAction::interrupt(BattleEnded)`, actor_state M05a, D104): a dash still running is put back at its origin and
  stopped in the step the battle ends, and the session's battle-stage wrapper re-indexes the combatants and reserves
  afterwards and drops the destroyed ones from the index (the director has no `SpatialIndex`). `MoveMotionSystem` still snaps a dasher that is no longer a combatant, as a
  fallback for a component removed by other code.
- `onDone` is guarded by a liveness token and the battle's serial, as `InteractionDirector` guards its callbacks: a
  call after the director is gone, or for an aborted battle, does nothing. `MapLoaded` aborts without calling it,
  because the script is aborted by the same event.
- The hit buffer is the session's `std::vector<MoveHit>`, empty between fixed steps.

## 5. Runtime flow

### 5.1 Starting

```mermaid
sequenceDiagram
    participant P as "Player"
    participant IS as "InteractionSystem"
    participant ID as "InteractionDirector"
    participant BS as "BattleStep handler"
    participant BD as "BattleDirector"

    alt "press E next to the Bulbasaur"
        P->>IS: interact press
        IS->>ID: InteractionRequested (Battle and Talk candidates)
        ID->>ID: showChoice("Bulbasaur: Battle", "Bulbasaur: Talk", "Cancel")
    else "walk within 1.5 tiles of the Charmander"
        IS->>ID: InteractionRequested (updateProximity, wild_ambush)
        ID->>ID: alert: "!" over the Charmander for 1 s (Alerted), gameplay goes on
    end
    ID->>BS: run the battle step
    BS->>BD: setupAgainst(actor, target)
    BD-->>BS: the target, or its swarm in joining order (SwarmQuery::partyOf)
    BS->>BD: start(setup, onOutcome)
    BD->>BD: checks, adds CombatantComponent, HealthBarComponent, BattleAIComponent (its moves)
    BD-->>ID: BattleStarted (published); the step is Running
```

### 5.2 One fixed step of a battle

```mermaid
flowchart TD
    A["CreatureAI: combatants and reserves skipped"] --> B["BattleAI: moves each opponent's state on; on its turn one draws a move, walks into its reach and sets its attack intent; the others rest or circle"]
    B --> C["AIMovement: moves them by their move intents"]
    C --> D["BattleCommands: BattleDirector::update: cooldowns, defeats, end checks (Won, Lost, Fled), then each attack intent (the player's copied by PlayerIntent) → useMove → MoveRunner builds a DashState → ActorAction::start"]
    D --> E["MoveMotion: winds up while it may walk, dashes out (swept; first opposing box within its reach → MoveHit; one above it blocks, no hit) and back"]
    E --> F["BattleResolve: resolveHits: without effect → MoveHadNoEffect and nothing else; else DamageCalc → HP, CombatantDamaged; no HP left → CombatantFainted; an opponent: OpponentDefeated, the next one joins; the player or the last opponent: the end"]
    F --> G["PostUpdate HealthBar: bars ease towards the HP; BattleHudRenderer draws bars and the aim marker, FeedbackPopups makes the damage popups"]
```

### 5.3 The end

The defeats come first: for each opponent without HP `OpponentDefeated` is published, with what it was, and a wild one is
destroyed (`defeat`, group_battle G01, D131). Then `conclude(outcome)`: a `Lost` player's HP
and its team's goes back to max, who fainted in a battle that ended otherwise stands up with 1 HP (D218), and after `Won`, `Lost` and `Caught` the `Ending` begins (battle_state BS02b, D186). It lasts `battle.ending` (1.5 s), or longer, until no wave, projectile, burst, cone, end of one or
one-shot art (a faint's picture too) is left, and a ball with somebody in it lies still (`effectsLeft`). It is decided: moves are interrupted, a cast not let go vanishes, what flies hits nobody, no AI takes a turn and
`PlayerIntent` gives the player an empty intent, so nobody moves; everyone is still in the battle. `Fled` and `Aborted` have no Ending: the player runs on, and `BattleAftermath` ends what is in the air.
Then `close`: with a venue the Outro comes (§5.6), without one the components are removed at once. Then `finish`: the battle's state is cleared, `BattleEnded` is published, and `onDone(outcome)` runs once and last. The `BattleStep` handler enters the step's `won`, `lost`, `fled` or `caught` list; `Aborted` ends the step with no list. Both shipped scripts are `repeatable`, so a
fled or lost battle can be fought again; a won one can't, because the wild opponent is gone.

**The faint (D176, D177).** An opponent that so leaves the world (a wild one, or any with a venue) is still seen for a moment. `defeat` has
`FaintEffect::spawn` make a picture of it, after `release` (a dash is back at its origin) and before it is away or destroyed: an entity of
its own with its position, facing, elevation (one that flew stays in the air), sprite and shadow, and nothing that a rule, the index or the HUD looks for.
It plays `hurt` for `battle.hurtTime`, then it is hidden and shown three times, `battle.faintBlink` (0.12 s) each: 0.92 s in all. The
picture flashes white at its start as anybody does who is hit (`HitFlash`, D190: `battle.hitFlash`, 0.08 s, worked out from how long it has been hurt). The
blink is worked out from the `LifetimeComponent`'s time left, and both renderers leave a hidden one out. It is a one-shot, so
`GameSession::tickUnderOverlay` plays it on under a dialogue, the pause menu and the inventory hold it, and a map change clears it.

The exp and the next one joining don't wait: they come in the step of the faint. After the last faint the `Ending` waits for the picture, so `BattleEnded`, the script's next step
and the fade of an `Outro` come once it is gone (D186, which replaces the waits of D177). The player's own faint has no picture, and so no flash.

### 5.4 Several opponents (group_battle G02)

`setupAgainst(player, target)` (G04, D136) decides who is in. A target that leads a team brings that (§5.6). Else `SwarmQuery::partyOf` gives the target first, the other
members of its swarm by their distance to the player, then the leader, and how many fight at a time (D127). Members
without HP, or away (D148), are left out. A target without a swarm, or in one without `battle` (D132), fights alone. So any member's
script, by ambush or press, starts the battle of the whole swarm (D128), and its `won`, `lost` or `fled` list runs at the
end, even if that member fainted long before.

The roster holds the opponents in joining order, which never changes during a battle. The first `atOnce` fight; the rest
are in reserve and circle farther out (§5.5).

```mermaid
flowchart TD
    S["update, after the cooldowns,<br/>or a hit left someone without HP"] --> G["settle: opponents destroyed by other code<br/>leave, without OpponentDefeated"]
    G --> A{"player gone, or nobody left?"}
    A -->|"yes, the last one was caught"| C["Caught"]
    A -->|"yes, else"| AB["Aborted"]
    A -->|no| D["each opponent without HP, a reserve too:<br/>off the roster, released, its picture left behind,<br/>OpponentDefeated, a wild one destroyed"]
    D --> W{"nobody left?"}
    W -->|yes| WON["Won"]
    W -->|no| L{"player without HP?"}
    L -->|"yes, and nobody of its team has any"| LOST["Lost"]
    L -->|"yes, else"| NEXT["SendOut, §5.9"]
    L -->|no| F["the next reserves join<br/>while there is room"]
```

- `settle` is the only place that decides `Won`, `Lost`, `Caught` and `Aborted`, for a hit and for HP changed by other code. `Won`
  is checked before `Lost`: if the player and the last opponent are out of HP in one step, the player wins. If others
  are left it is `Lost`, and the beaten one still counts as defeated (D130).
- Who is caught (`withdraw`, wild_pokemon WP10, D229) is off the roster at the hit, a reserve too, and the next `settle` does the rest. Only the last one to leave counts: one caught and the last one beaten is `Won`.
- `Fled` is checked in `update` after the reserves joined, against the fighting opponents only. The survivors keep their
  HP, after `Lost` too.
- One that joins gets what an opponent gets at the start (its AI with its reach, cooldowns 0) and is stopped. It acts from
  the next step, as `BattleAI` runs before `BattleCommands`.
- A faint that doesn't end the battle leaves the player's move alone: a dash goes back to its origin as usual.
- `onDone` runs last, after all battle state is cleared, so it may start the next battle. The hits left over from the step
  don't reach that one.

### 5.5 An opponent's states (D172), and taking turns (group_battle G03, D129)

`BattleAISystem` runs one state machine per opponent; the director doesn't know it. `AIState` is a `std::variant` in
`BattleAIComponent`, so each state's data goes with it.

```mermaid
stateDiagram-v2
    [*] --> AIWaiting : joins
    AIWaiting --> AIApproaching : a turn is free and it has waited longest: draws a move
    AIApproaching --> AIAttacking : the move has begun
    AIApproaching --> AIApproaching : 6 s out of reach: draws another one
    AIApproaching --> AIWaiting : 3 s without a move, if others wait
    AIAttacking --> AIResting : the move is over, or a hit cut it short
    AIResting --> AIWaiting : the rest is over and a move is off cooldown
```

| State | What it does |
|---|---|
| `AIWaiting` | Circles the player with `battle.circle` between the two bodies; a reserve at `battle.reserveCircle`, for as long as it is one |
| `AIApproaching` | Goes for one move (D168): closes in, stops in its reach if the way is clear, attacks |
| `AIAttacking` | Uses it, standing |
| `AIResting` | For a random time of `battle.rest` (D173) it stands, or walks round the player at the distance it is at: the time to answer it |

- An opponent has the turn while it approaches or attacks, and at most `battle.attackers` (1) have it. A single opponent, or the last one of a
  group, finds it free whenever its rest is over, so it never circles.
- The turn is free in the step a rest begins, so the next one flies in while the last attacker rests. A tie goes to the
  earlier one in the roster.
- `isAvailable` in `BattleAISystem.cpp` says which moves it can draw: those off cooldown (D174). A new rule against a move goes there.
- Hurt isn't a state: the state goes on meanwhile, and a hit doesn't make a rest longer.
- A hit on an opponent that hasn't begun its move doesn't end its turn.
- How far out: `battle.circle` plus the radius of both bodies (half the diagonal of the box), at most `battle.reserveCircle` (D209). So a large one
  is out of a dash's reach too. A reserve's distance is from box centre to box centre.
- The circle: within a quarter of its radius an opponent bends onto it, farther off it heads in or out at an angle. If
  `MovementSystem` blocked its way round (a zeroed velocity, D98), it turns round, at most every 0.5 s. Blocked only on
  the way in, it slides on round the obstacle.
- An opponent without a move stands still, takes no turn and doesn't count as fighting here.
- The wander AI skips a reserve as it skips a combatant, and a swarm whose leader is in either keeps its focus.

### 5.6 With a venue: phases and the stage (trainer_battle T01, T06, D146, D147)

```mermaid
stateDiagram-v2
    [*] --> Intro : start, with a venue
    Intro --> Fighting : two fades are over
    Fighting --> SendOut : an opponent left, a reserve waits and there is room
    Fighting --> SendOut : the player's Pokemon fainted, another can fight
    SendOut --> Fighting : battle.sendOut s are over
    Fighting --> Ending : won or lost
    SendOut --> Ending : the same
    Ending --> Outro : battle.ending s are over and no effect is left
    Fighting --> Outro : fled, or a side is gone
    SendOut --> Outro : a side is gone
    Outro --> [*] : BattleEnded, onDone
```

| Phase | Length | The stage | What goes on |
|---|---|---|---|
| `Intro` | 2 × `battle.fade` (0.3 s) | `enter` between the fades | Everyone has their battle components and stands still |
| `Fighting` | open | `takeOut` for each one beaten, in that step | As without a venue |
| `SendOut` | `battle.sendOut` (1 s) | `bringIn` for each that joins, at its end; `takeOut` as in `Fighting` | The player walks. Cooldowns, Hurt, defeats and the end checks go on. A move under way goes on, its hits don't count |
| `Ending` | `battle.ending` (1.5 s), or until no effect is left | — | It is decided: moves are interrupted, a lost player's HP is back. Nobody moves. No fade yet (§5.3, D186) |
| `Outro` | 2 × `battle.fade` | `leave` between the fades, after everyone was released | Decided as in the `Ending`. Nobody moves |

- **Without a venue there is only `Fighting` and `Ending`,** and the player's own `SendOut` (§5.9): the next reserve joins in the step
  of the faint, and the stage is never called.
- Attacks, hits and AI turns happen in `Fighting` only: `useMove` refuses (`NotInBattle`), `resolveHits` drops the hits, the
  `BattleAI` stage is skipped. A phase that begins drops the kept presses and the opponents' intents. In `Intro`, `Ending` and
  `Outro` the `PlayerIntent` stage gives the player an empty intent. The hits of the step that begins a `SendOut` all count (D106).
- `leave` runs exactly once, before `BattleEnded`, which comes before `onDone`. If the map changed, `forget` runs in its
  place (nothing if `leave` was done). A refused `start` with a venue calls `leave`, so that a party from `makeParty` goes; not while
  the stage holds a running battle, whose own `leave` clears up everything.
- The director passes the venue on and knows nothing of maps, prefabs or bystanders.

**Against a led team** (T06a, D156, D157) `setupAgainst` finds a `TeamComponent` on the target. The stage makes the team
(`makeParty`); the setup has the leader first, one at a time, no fleeing, `team` set, and a venue from `BattleVenue::inField`:
the sides face each other along the field's longer side, each a quarter of it from its edge and in the middle of the other one, the
opponents on the leader's side. A square field takes the axis on which the leader is farther from the middle (sideways if neither).
A leader level with the middle has the opponents on the right, or at the top.

What the session's `BattleStage` does, the only code that hides, brings back or places anyone for a battle:

| Call | What happens |
|---|---|
| `makeParty` | The leader's members are made from `SessionContent::teams` with their species' form, and are away at once. The leader stays where it is: the screen is still fading |
| `enter` | Creatures and NPCs whose box reaches into the field go away (D144); props, items and signs stay. Everyone in the setup leaves their place, which is kept with facing and height. The edge is set, with all of them as fighters. The player, then the first `atOnce` opponents, appear at their side's place or the nearest free spot in the field, on the ground, facing each other |
| `bringIn` | The same for the next one, facing the player where they are now |
| `takeOut` | Away at once. A wild one is destroyed by the director right after; a team's waits for `leave` |
| `leave` | The edge goes first. The made members are destroyed, out of the index too. Both sides leave the field, then the player and the leader come back where and as they stood, then the bystanders; each at most 2 tiles beside it if someone stands there by now. A leader has full HP, won or lost. Safe to repeat; without an `enter` only the made ones go |
| `forget` | No edge, nothing to restore. `GameSession::enterScene` calls it too, before the new scene asks the navigation |

- Each of a team gives exp as it faints, the leader too: `OpponentDefeated::team` (D153).
- `makeParty` while a battle runs keeps what must come back for that one; its `leave` takes both teams away.
- After a win the leader counts as beaten (T07, D154): the `battle` step marks its target in `InteractionFlags` from `onDone`, so
  at the end of the `Outro`, and the `if` condition `beaten` has the leader only talk from then on. After a loss it fights
  again with a new, whole team. A map change during the `Ending` or the `Outro` is `Aborted`: not beaten, although the fight was won.
- In the game: the Politoed of viridian_forest (T08, D159). To make another: [docs/14_trainer_battle](../../14_trainer_battle/README.md#make-a-team).

What is seen of it (T06b, D152), nothing of which happens without a venue (but for the player's "Go, Mareep!", §5.9):

| What | How |
|---|---|
| The fade | `BattleFadeRenderer`, last in the frame, over the world and the HUD: from clear to black and back in `Intro` and `Outro`, by `phaseProgress()`. Black for the middle fifth, as the world changes in the first step past the middle and a slow frame draws it some steps later. A menu opened meanwhile lies over it. With `battle.fade` 0 nothing is drawn |
| Health bars, aim marker, opponents' list | `BattleHudRenderer` leaves them out until the field is there (`Intro` and not `atVenue()`), although the battle has begun |
| The camera | The `Camera` entry: while `atVenue()` and the field fits the view (8 × 4.5 tiles), it rests on the field's middle, still kept inside the map. In a larger field it follows the player as ever. It jumps there and back while the screen is black |
| "Charmander joins in!" | `OpponentSentOut`, published in `SendOut` after `bringIn` for each that joins, so not for the leader → `SendOutNotice` → `SendOutNoticeRenderer`: top centre, 2 s, the fight goes on. `BattleState` owns the notice, so it goes with the battle at the latest. Several sent out at once are listed |

### 5.7 Who isn't in the battle (battle_state BS03, D181, D185)

They go on living, but don't get in its way. This is the open world's; in a team's field the bystanders are away and the edge keeps the rest out (§5.6).

- **They leave.** `KeepClear`, a battle system between the brains and `AIMovement`, turns the move intent of every wanderer that isn't in the battle: inside the circle of
  `area()` it walks straight out, at the edge it walks along it. It runs until the battle is over, so in the `Ending` too. Who never walks stays: the fox, a team's leader.
- **Until they are out, they are no obstacle.** The circle goes with the player, who is faster than they are. Who is in the battle (`BattleQuery::inBattle`: fighting or in reserve) and a
  Pokemon that isn't walk and dash through each other (`CollisionQuery::isAreaBlocked`). Fighters still block fighters, outsiders outsiders, and props and the fox everyone. If the
  battle ends with two in one place, both can walk away: a mover never blocks the way out of itself.
- **What lies on the map stays there** until the battle is over: `ItemPickup` takes only items with a `DroppedComponent` (§5.8).

### 5.8 What a beaten one drops (battle_state BS07, D185, D187)

`DropService` (`domain/items/`) hears `OpponentDefeated`, as `ProgressionService` does for exp, so a drop comes as each faints, and can be picked up while the rest still fight.

| Who | Leaves |
|---|---|
| A wild one (a flock's too), and the leader of a team | What its species lists in `drops`, each entry rolled on its own: a potion in 25 % |
| A team's other members | `game.json` `teamDrops`: one coin for each level, in 50 % |

- It lies where the opponent stood, or at the nearest spot within 2 tiles where the player could be on foot (`FreeSpot`): a flyer may be beaten over water. No such spot: no drop, and a line in the log.
  The spot is looked for as the player, so that a team's drop stays inside the field's edge.
- It jumps up and bounces twice (`DropBounce`, `game.json` `dropBounce`, effect_improvements EI08, D195), and can be picked up from its first landing on, after 0.4 s. Its place is fixed from the
  start: only its picture is raised, with a shadow on the ground. It goes on under a dialogue.
- It stays until it is picked up or the map changes; after a team's battle it lies in the field, in the open world. The team comes back after a loss and drops again, as it gives exp again.
- The event arrives after the tick. If that tick changed the map, the event's player is gone with the old one, and nothing is dropped on the new one.
- The item is the prefab `prefabs/items/<item>`; that each has one is checked at load (`SessionContent::checkDrops`). "+1 Potion" over the player says it was picked up (`FeedbackPopups`).

### 5.9 The player's team (wild_pokemon WP12, D217, D218, D231, D233)

The player's entity stays the same one and changes its Pokemon, so the setup, the opponents' target and the camera need no change.

| When | What |
|---|---|
| Its HP is 0 and another has some (`settle`) | `playerFaints`: a `SendOut` begins, from the start if an opponent's was running, in the open world too. The move is interrupted, the faint's picture is left behind, and the player gets a `DownComponent`, loses its health bar and its intent is held (`PlayerIntent`, `isPlayerDown()`). No attacks, hits or AI turns, as in any `SendOut`; the inventory stays shut |
| `battle.sendOut` s later | `playerComesIn`: `IPlayerTeam::sendOut` puts the first who waits with HP left in its place, with no cooldowns, and `PlayerSentOut` is published: "Go, Mareep!". An opponent that waits joins in the same step |
| Another faints | The same again |
| The player presses 1–6 (`ActorIntentComponent::switchTo`, D233), in `Fighting` | `useSwitch`: `IPlayerTeam::switchTo` puts that one in its place at once, and `PlayerSentOut` is published. The cooldowns stay, slot by slot. Nothing if the one that is out uses a move, is hurt or in the air, if the exp of a defeat isn't given yet, or if that one is out already, has no HP or isn't there. The press isn't kept |
| Nobody has HP left | `Lost`, everybody at full HP |
| The battle is decided | `recover`: who has 0 HP stands up with 1 |
| Everyone is released (`disband`) | `backInOrder`: who led before leads again and the others wait in their old places, those caught meanwhile behind them |

- **The numbers** are the places of before the battle, 1 being who led, whoever is out: `PartyService` works them out from the changes in `sentOut_`.
- **Exp** goes to who fights as the opponent faints. `ProgressionService` gives it to the entity when `OpponentDefeated` is delivered, at
  the end of the frame, and a frame can have several steps. So the change of places, the flight and the end of the `Ending` wait for
  the delivery (`expToCome`).
- **An evolution** plays after the battle and only for who leads then. One that came in and reached its level keeps the exp, and
  evolves once it is made the leader; the leader's own evolution is checked again as it comes back.
- **If the last opponent and the player faint in one step** the battle is won, as before, and the player has 1 HP.
- **A map change** (Debug F5) aborts the battle without its end, so `GameSession::applyMapChange` calls `recover` and `backInOrder` itself.
- **The HUD** shows "Team 2/3" beside the player's bars in a battle: who can still fight, of all. Not for a team of one.

## 6. Notes and risks

- An opponent on its turn walks straight at the player. It doesn't path around walls (in a group it passes the turn on
  after 3 s), and it ignores its
  `TileRestrictionComponent` (only wander targets honour it), so it may leave its grass during a battle.
- An opponent goes for one move at a time (D168), drawn when it gets its turn from those of its `BattleAIComponent::moves` that are off cooldown, by their `weight` (D175: `battle.slotWeights` by slot, or the creature's own from `MovesetComponent::weights`; `brainOf` in `BattleDirector.cpp` hands them over); a single one isn't drawn. It walks up until that move
  reaches the player (worked out per `AIMove::Kind` in `BattleAISystem`, with 0.9 of the range), and draws another one after 6 s out of reach. It holds a projectile, a burst and a cone back while
  `MovePath::isClear` finds a wall or a prop at the move's height (D169). It aims at the player's box centre, or with `aimsAhead` a projectile and a burst with a range at where the player walks to (D170). It stands while it uses any move.
- A new motion adds its reach in `AIMoves` (without it no opponent uses the move; `ShippedContentTests` checks every species' moves), its handler to `MoveRunner`, its state to `MotionState` and its `ActorRules::locksOf` and `homeOf` overloads (a missing one doesn't compile).
- An area move (Surf, the `wave` motion): `WaveState` is the cast, which its user walks through; `WaveSystem` then
  makes a wave, an entity with a `WaveComponent` and no collider: a front `width` across its way and `depth` along it, turned with the aim (D194;
  `WaveSystem::footprintOf`). Its back starts at the middle of its user. It goes through everything and appends one `MoveHit`
  per opposing combatant when it arrives there, so the nearest is hit first; what it passes over in a step is one longer box, so nobody is skipped. Reserves aren't hit. It ends after its range, at the edge of the field or the
  map, and when its user fights no more. It leaves a `WaveEndComponent` entity there, for its art. `MoveEffectSystem` gives both the art the move names (`effects.travel`, D160, D163); `WaveRenderer` draws a blue box for one without.
- A projectile (Ember, the `projectile` motion, D164): `ProjectileState` is the cast (both run by `runCastWindups`); `ProjectileSystem`
  then makes a `ProjectileComponent` entity without a collider, which flies to the first opposing combatant (one `MoveHit`), wall, solid
  prop, edge of the field or map, or its range, swept in short steps. It too is over when its user fights no more. The `ProjectileEndComponent` it leaves, on the middle of
  whom it hit (D189) or else where it stopped, becomes the one-shot `effects.impact`, which stands in for `effects.hit`.
- A burst (Lava Plume, Whirlpool, Bulldoze; the `burst` motion, D166, D167): `BurstState` is the cast; `BurstSystem` then makes a `BurstComponent` entity in the middle of
  the user, or at the aim within `range` (`MovePath::reach` stops it at walls and props), which grows to its ellipse and appends one `MoveHit` per opposing combatant. It goes on if
  its user is hit and is over when its user fights no more. Its art is started by a `BurstStartComponent` entity and doesn't depend on it.
  A `groundOnly` one (Whirlpool, Bulldoze; D178) and its art are at z 0, also when its user stands on a rock (the way to the aim is still looked at from the user's height), and it hits only feet at most `BurstSystem::kGroundTolerance` (1 px) above that. One who jumped or stands on a prop dodged it and gets nothing.
  On who flies (`LocomotionRules::isFlying`, also while landing, until touchdown) it has no effect: one `MoveHit` with `NoEffectReason::Flying` per burst, at any height, so also in the first moments of a battle, when a flyer is still above the burst (D193).
- A cone (Flamethrower, the `cone` motion, D166): the action goes on while it blows (`ConeState::blowing`), so a hit on the user ends it and no other move starts; the user walks.
  Its `ConeComponent` entity is put at the edge of its user's footprint and turned to the aim in every step, and leaves a `ConeEndComponent` if it had come all the way out.
- Both find their targets with `AreaHits::collect`: by `engine::Shapes` ([engine-physics](engine-physics.md)) against the target's footprint, by height (and the rule of `groundOnly`; one the move has no effect on is taken at any height), and only if `MovePath::isClear` finds no wall or prop as high as the move on the way to the target's middle.
- The dodge (H08, D85): Tackle winds up for 0.35 s (`windup`; the player may walk meanwhile, an opponent stands) before it rushes, and hits only up to 0.25 tiles (`reach`)
  above its user's feet. A jump at the tell lifts the target's feet above the reach; its body
  blocks only where the two spans overlap, so the dash goes on under a jumper with no hit. `useMove` refuses a user in a jump's or a fall's arc
  (`BattleError::Airborne`), so no move starts in the air; the press is kept like one on cooldown and fires in the landing step if that comes within `battle.attackBuffer` (M04). Busy and Airborne come
  from `ActorRules::constraintsOf` (actor_state M01), checked in the order Busy, Hurt (M05b), the move's cooldown, Airborne; a user without an `ActionComponent` is refused before them (`CannotAct`, M02). The opponent never jumps
  (`BattleAISystem` doesn't, and combatants skip `CreatureAISystem`).
- A flyer in a battle (actor_state M07c, D114): a combatant whose locomotion is `Flying` hovers at `game.json`
  `flight.battleHeight` (0.1 tile ± the bob: inside Tackle's reach, checked for every dash by `ShippedContentTests`) and
  rises back to `flight.height` when the battle ends. It is in reach about 0.3 s after the start (PLAN *M07 heights and
  timing*). A hoverer may start a move (`Airborne` is an arc only); its dash keeps its z (MovementSystem skips a
  motion-driven actor), so it hits `[z, z + reach]` and the player's jump clears it for less of the arc than a
  grounded Tackle. Hurt, it hovers on (moveLocked still steps z). A flyer that landed fights on foot; its brain doesn't
  run in a battle, so it neither lands nor takes off there (a landing under way finishes).
- Hurt (actor_state M05, D101–D108): every hit that leaves its target with HP hurts it for `battle.hurtTime` (0.2 s),
  either side. The move it was using is interrupted (`ActorAction::hurt` → `interrupt(Hit)`: a dash is put back at its
  origin) and gives that move's cooldown back (D107), so after a counter in its windup the hurt side gets the next chance
  instead of being locked out. While hurt it stands (`ActorRules`: `moveLocked`, its z still falls, so a target hit in
  the air below the reach lands), `BattleAISystem` leaves it alone, and `useMove` refuses it (`BattleError::Hurt`, kept
  like a press on cooldown: as 0.2 s < the 0.25 s buffer, a press made while hurt fires in the step Hurt ends). A
  target that faints isn't hurt (the end interrupts it). The hits of one step are simultaneous, so a trade hurts both.
- Knockback (mover MV04, D240): a move's `knockback` (tiles; Tackle 0.25) pushes whoever its hit hurts away from the attacker, from middle to
  middle, evenly for as long as the Hurt lasts: `Hurt::push`, in world px/s. `resolveHits` works out the pushes of a step before it
  applies the first hit, as that may put a dasher back at its origin: so the order of the hits doesn't change a direction. `MovementSystem`
  moves the hurt one by it in its own turn, so walls, water, a field's edge, other fighters and falling hold as in a walk. It keeps
  its facing and plays `hurt`. A later hit replaces the push, also by none; of two in one step on one target the later one's stays. It
  ends with the Hurt, so with the battle too. It may take the player onto a warp or past the flee distance, as walking may.
  `SessionContent::checkKnockback` stops the start if one is faster than 480 px/s (8 px a step).
  One of a team, or a wild one, is seen hurt all the same, as a picture (§5.3).
  Hurt runs down in `update` with the cooldowns. Every move can be interrupted in every phase: a policy on the move
  waits for one that needs another (D102). It plays the `hurt` clip (D108). Timelines:
  [actor_state PLAN, *M05 timing*](../../11_actor_state/PLAN.md).
- A battle runs inside a script, so warps, touch and proximity triggers are ignored while it runs (D48). Walking away
  ends it as `Fled` beyond 6 tiles from every fighting opponent.
- `HealthComponent` is changed only through `HealthService` (E04, D66): `BattleDirector` (damage, the Lost reset), `BattleStage` (a leader after its battle), the heal item effect, level-ups and evolutions (`setMax`).
- A defeated opponent that is wild or of a led team gives the player exp: `OpponentDefeated` carries its species, level and which of them it was, and `ProgressionService` grants the yield (D131). Exp, levels and evolution: [game-progression](game-progression.md).
- One battle at a time, one Pokemon on the player's side. Switching creatures and special moves are later work
  ([docs/05_battle/ARCHITECTURE.md](../../05_battle/ARCHITECTURE.md) §11).

## 7. Source references

| Topic | Files |
|---|---|
| The director | `games/pokemon_rpg/include/pokemon_rpg/domain/battle/BattleDirector.h`, `games/pokemon_rpg/src/domain/battle/BattleDirector.cpp` |
| The stage | `games/pokemon_rpg/include/pokemon_rpg/domain/battle/IBattleStage.h`, `BattleVenue.h`, `games/pokemon_rpg/include/pokemon_rpg/session/BattleStage.h`, `games/pokemon_rpg/src/session/BattleStage.cpp`, `games/pokemon_rpg/tests/TestBattleStage.h` |
| Motions, damage | `games/pokemon_rpg/include/pokemon_rpg/domain/battle/MoveRunner.h`, `DamageCalc.h` and their `.cpp` |
| The battle step | `games/pokemon_rpg/src/domain/interaction/StepHandlers.cpp` (`BattleStep`), `games/pokemon_rpg/include/pokemon_rpg/content/metadata/InteractionSteps.h` |
| A swarm's party | `games/pokemon_rpg/include/pokemon_rpg/ecs/npc/SwarmQuery.h`, `games/pokemon_rpg/src/ecs/npc/SwarmQuery.cpp` |
| AI, dash, bars | `games/pokemon_rpg/include/pokemon_rpg/domain/battle/AIMoves.h` and its `.cpp`, `games/pokemon_rpg/src/ecs/battle/BattleAISystem.cpp`, `MoveMotionSystem.cpp`, `games/pokemon_rpg/include/pokemon_rpg/ecs/battle/HealthBarSystem.h` |
| Components | `games/pokemon_rpg/include/pokemon_rpg/ecs/battle/` |
| Content kinds | `games/pokemon_rpg/include/pokemon_rpg/content/metadata/TypeInfo.h`, `Species.h`, `MoveMetadata.h`, `MoveMotions.h` |
| Schedule | `games/pokemon_rpg/src/session/SessionSchedule.cpp` (`BattleAI`, `battleCommands`, `MoveMotion`, `battleResolve`, `HealthBar`) |
| Presentation | `games/pokemon_rpg/src/state/BattleState.cpp`, `BattleHudRenderer.cpp`, `GameplayState.cpp`, `GameplayRenderer.cpp`, `FeedbackPopups.cpp`, `BattleAreaRenderer`, `HealthBarRenderer`, `AimMarkerRenderer`, `PlayerHudRenderer`, `OpponentListRenderer`, `BattleFadeRenderer`, `SendOutNotice`, `SendOutNoticeRenderer`, `DamagePopup` in `pokemon_rpg/state/` |
| Shipped content | `games/pokemon_rpg/assets/interactions/wild_battle.interaction.json`, `wild_ambush.interaction.json`, `swarm_battle.interaction.json`, `swarm_ambush.interaction.json`, `teams/politoed_battle.interaction.json`, `games/pokemon_rpg/maps/route_1.tmj`, `games/pokemon_rpg/maps/viridian_forest.tmj` |
