# Battle system: target architecture

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

[← Battle docs](README.md) · Plan: [PLAN.md](PLAN.md) · Progress: [PROGRESS.md](PROGRESS.md) ·
Decisions: D50–D62 in [DECISIONS.md](../02_refactor/DECISIONS.md) · Whole-game target: [ARCHITECTURE.md](../../ARCHITECTURE.md)

This page was the **target** of B01–B12, which are done; the step notes (*B06:* … *B11:*) record where the code
differs from the first design. How the code works now: [game-battle](../01_architecture/modules/game-battle.md), which
wins where the two differ. It follows the rules of the main ARCHITECTURE.md (layers §3, events vs commands §6,
lifetimes §7) and adds no exception to them.

---

## 1. What the feature does

| # | Behaviour | Where it lives |
|---|---|---|
| 1 | A battle starts from an interaction script with a `battle` step. The script runs because the player **pressed E** next to the entity, or **came within its proximity radius** | `interactable` options (B04), `proximity` trigger (B05), `battle` step (B06) |
| 2 | If **several interactions** are in reach at one press (one entity with several options, or several entities), the player **picks one** from a menu. One candidate runs at once, as today | `InteractionRequested` carries candidates, the director picks (B04) |
| 3 | While a battle runs, every **combatant shows a health bar** above its sprite. The bar drains smoothly towards the real HP | `CombatantComponent` + `HealthBarComponent`, drawn by `GameplayState` (B07) |
| 4 | The player attacks with the **number keys 1–4, one per move slot, aimed at the mouse**. Slot 1 is Tackle for now: it dashes the player's creature towards the mouse until its collider touches a target's collider (or a wall, or the move's range runs out), then it comes back. Each key is a rebindable `AttackCommand(slot)` (command pattern, D55) | `DashComponent`, `MoveMotionSystem` (B09), aim (B01), bindings (B10) |
| 5 | A hit deals **damage from stats**: physical moves use Attack/Defense, special moves Sp. Attack/Sp. Defense; the move's **type** against the target's types gives the multiplier | `species`, `types`, `moves` assets (B02, B03), `DamageCalc` (B08) |
| 6 | The opponent fights back on its own | `BattleAISystem` (B11) |
| 7 | A battle ends when one side has no HP (or the player runs away), and the script continues | `BattleDirector`, `BattleEnded` (B06) |

**Real-time, in the world.** The battle happens on the map, with the camera, sprites and collisions of normal play. It is
a *mode of the session* (`BattleDirector` is running), not a separate screen. See D50 for why it isn't an `IGameState`.

**Later, not in this plan** (§11): special attacks with projectiles (Ember, Water Gun, Vine Whip), more moves per
creature, trainer battles with several creatures, experience and levels, catching.

---

## 2. Where the pieces go (layers)

No new layer and no new layer edge. New folders sit inside existing layers, so `check_layers` needs no change.

```mermaid
flowchart TB
    subgraph ENGINE["engine (B01)"]
        EI["input/ — InputManager::WindowSize (from Resized events)"]
        ER["render/ — CameraView::windowToWorld (pure),<br/>RenderSystem::submitRect (exists) for bars"]
    end
    subgraph GAME["game"]
        direction TB
        APP["app/ — PokemonGame: registers the new asset kinds and components"]
        ST["state/ — GameplayState: aim from the mouse, health bars, aim marker<br/>GameplayBindings: keys 1–4 → AttackCommand(slot)"]
        SE["session/ — GameSession owns BattleDirector; SessionSchedule: new systems;<br/>SessionContext: battles, hits"]
        DO["domain/battle/ — BattleDirector, DamageCalc, MoveRunner (motion start)<br/>domain/interaction/ — battle step handler, candidate pick"]
        EC["ecs/battle/ — CombatantComponent, StatsComponent, DashComponent,<br/>BattleAIComponent, HealthBarComponent, MoveHit;<br/>MoveMotionSystem, BattleAISystem, HealthBarSystem<br/>ecs/interaction/ — options, proximity detect"]
        CO["content/metadata/ — TypeInfo, Species, MoveMetadata, MotionRegistry (dash);<br/>InteractionSteps: BattleStep (won/lost/fled lists)"]
        EV["events/ — BattleStarted, CombatantDamaged, CombatantFainted, BattleEnded;<br/>InteractionRequested gains candidates"]
    end
    APP --> ST --> SE --> DO --> EC --> CO
    DO --> EV
    EC --> EV
    GAME ==> ENGINE
```

| Layer | New or changed | Step |
|---|---|---|
| engine `input/` | `InputManager::WindowSize()` (kept from `Resized` events, seeded by `Application`) | B01 |
| engine `render/` | `windowToWorld(pixel, windowSize, CameraView)` (pure, the backend's mapping) | B01 |
| `content/metadata` | `TypeInfo` (`types/*.type.json`), `Species` (`species/*.species.json`), `MoveMetadata` (`moves/*.move.json`), `MotionRegistry` | B02, B03 |
| `ecs/GameComponents` | `creature.species` becomes a species id ⚑; `creature.moves`; `interactable.options`, `name`; `trigger: "proximity"` | B02–B05 |
| `ecs/battle` | components and pure systems of §4 | B06–B11 |
| `events/` | four facts (§6); `InteractionRequested` carries a candidate list ⚑ | B04, B06, B08 |
| `domain/battle` | `BattleDirector`, `DamageCalc`, `MoveRunner` | B06, B08, B09 |
| `domain/interaction` | `battle` step runs a real battle ⚑; `StepContext::target()`, `battles()`; picking among candidates | B04, B06 |
| `session/` | owns the director; schedule entries; `SessionContext::battles`, `hits` | B06, B09 |
| `state/` | aim, bindings, health bars, aim marker, damage popups | B07, B10 |

---

## 3. Content (data)

All new kinds are one file per asset, found by folder and suffix, id = path (D42). Read with `JsonReader`, checked in the
validate phase, references linked to `AssetHandle<T>` (S19).

### 3.1 Types (`types/<id>.type.json`, B02)

```json
{ "name": "Fire", "strong": ["grass", "ice", "bug"], "weak": ["water", "fire", "rock"], "immune": [] }
```

`strong`: ×2 against these, `weak`: ×0.5, `immune`: ×0. Anything else ×1 (`TypeInfo::multiplierAgainst`). The chart is
the union of all type files; a type listed twice (in one list or across them), or an unknown type, is a load error.
References are ids, as everywhere (D42): `"grass"` is `types/grass.type.json`. *B02:* done, with five types: normal,
fire, water, grass, poison.

### 3.2 Species (`species/<id>.species.json`, B02)

```json
{
  "name": "Bulbasaur",
  "types": ["grass", "poison"],
  "base": { "hp": 45, "attack": 49, "defense": 49, "spAttack": 65, "spDefense": 65, "speed": 45 },
  "moves": ["tackle"]
}
```

1 or 2 types. `moves` is the default move set (1–4). Stats at a level come from one pure function
(`CreatureStats::at(base, level)`, §5.3), so a stat is never stored in a file twice.

### 3.3 Moves (`moves/<id>.move.json`, B03)

```json
{
  "name": "Tackle",
  "type": "normal",
  "category": "physical",
  "power": 40,
  "cooldown": 0.8,
  "motion": { "type": "dash", "range": 1.0, "speed": 14.0 }
}
```

- `category`: `physical` | `special` (§5.3). A `status` category is reserved, not accepted yet.
- `cooldown`: seconds of gameplay time before the user's next move.
- `motion` is a typed entry, read by `MotionRegistry` (a `TypeRegistry<MoveMotion>`, the machinery of steps and item
  effects, D31). B03 registers `dash` (`range`, `speed` in tiles and tiles/s). Special attacks add `projectile` later (§11)
  without touching the director.

### 3.4 Components in prefabs

| Component | Change | Adds |
|---|---|---|
| `creature` ⚑ (B02, B03) | `species` is a species id (was an int). New optional `moves` (overrides the species' moves). `level` unchanged | `CreatureComponent{species handle, level}` (replaces `WildSpawnComponent`), `StatsComponent`, `MovesetComponent`; `HealthComponent` with max HP from stats unless `health` is given |
| `interactable` ⚑ (B04, B05) | Either today's shorthand `{interaction, trigger}` or `options: [{interaction, label, trigger, radius}]`, plus an optional `name` | `InteractableComponent` with one `Option` per entry, each with its own `TriggerContact` |
| `trigger: "proximity"` (B05) | New trigger. `radius` (tiles, > 0, required for it) | fires once when the player's box enters the entity's collider inflated by `radius`; the A10 enter rule (D48) |
| `wild` (B02) | Optional marker `{}`: a wild creature. Its prefab base `creatures/wild_base` has it | `WildComponent` (fainted wild creatures are removed, D54) |

Example: a Bulbasaur that ambushes the player when they come within 2 tiles, and that can also be talked to:

```json
"interactable": {
  "name": "Bulbasaur",
  "options": [
    { "label": "Battle", "interaction": "interactions/wild_battle" },
    { "label": "Pet",    "interaction": "interactions/pet_bulbasaur" },
    { "trigger": "proximity", "radius": 2, "interaction": "interactions/wild_ambush" }
  ]
}
```

The player becomes a creature too (`creature: {"species": "politoed", "level": [5, 5]}`), so both sides of a battle
use the same components and the same damage code (D55).

### 3.5 The `battle` step ⚑ (B06)

```json
{ "type": "battle",
  "won":  [ { "type": "dialogue", "text": "The wild Bulbasaur fainted!" } ],
  "lost": [ { "type": "dialogue", "text": "You ran back to safety..." } ],
  "fled": [] }
```

The opponent is the interaction's target entity. `won`, `lost` and `fled` are optional nested step lists (A11's
`addNested`, D46): the step ends with the battle and then enters the list of the outcome. The old `trainer` field is
removed; trainer battles are §11. *B06:* `trainers/oak_intro` shipped with `{"type": "battle", "trainer": "oak"}`;
nothing references that script, so it lost its battle step and keeps its dialogue.

---

## 4. Runtime data (ECS components)

Plain aggregates in `ecs/battle/` (no base class, S27). Runtime state, never in a file.

| Component | On | Fields | Written by |
|---|---|---|---|
| `CreatureComponent` | every creature (player too) | `AssetHandle<Species> species`, `int level` | spawn |
| `StatsComponent` | every creature | `attack, defense, spAttack, spDefense, speed`, `types[2]` (handles) | spawn (computed once) |
| `MovesetComponent` | every creature | up to 4 `AssetHandle<MoveMetadata>` | spawn |
| `HealthComponent` (exists) | combatants | `currentHP`, `maxHP` | `BattleDirector` (damage), `ItemEffectHandlers` (heal) |
| `CombatantComponent` | entities in the battle | `BattleSide side` (`Player`/`Opponent`), `float cooldown`, `CombatIntent intent` (`attack`, `slot`, `aim`) | added/removed by `BattleDirector`; `intent` by input or AI, `cooldown` by the director |
| `DashComponent` | an entity mid-Tackle | `origin`, `dir`, `maxDistance`, `speed`, `phase` (`Out`/`Back`), `travelled`, `move`, `bool hit` | added by `MoveRunner`, advanced by `MoveMotionSystem`, removed when back |
| `BattleAIComponent` | AI combatants | `thinkTimer` (jitter left, s), `preferredRange` (slot 0's reach, world px), `speed` (px/s) | added and filled by `BattleDirector` for non-player combatants (D61), read/written by `BattleAISystem` |
| `HealthBarComponent` | combatants | `float shown` (0..1, eased), `float hideTimer` | added with `CombatantComponent`; `HealthBarSystem` eases it |
| `WildComponent` | wild creatures | — | spawn |

**Why `CombatantComponent` is added, not authored.** "Can be battled" is a property of the *script* (it has a `battle`
step) and of having a `creature`; "is battling" is runtime. Systems ask `has<CombatantComponent>` to change behaviour:
`CreatureAISystem` skips combatants (they stop wandering), `MovementSystem` skips an entity with a `DashComponent`, and
`GameplayState` draws a bar for each combatant.

**Hits are a value buffer, not an event.** `MoveMotionSystem` appends `MoveHit{attacker, target, move}` to a
`std::vector<MoveHit>` that the session owns and passes in; `BattleDirector::resolveHits` drains it in the same fixed
step. A hit is an intermediate result, not a fact, so it doesn't go on the bus, and the ecs system stays pure (D51).

---

## 5. Domain

### 5.1 `BattleDirector` (domain/battle)

The **only** code that starts or ends a battle and the only code that changes HP in a battle. Owned by `GameSession` by
value, like `InteractionDirector`.

```cpp
enum class BattleOutcome : std::uint8_t { Won, Lost, Fled, Aborted };
enum class BattleError   : std::uint8_t { AlreadyRunning, NotACreature, NoHealth, Dead, NotInBattle, OnCooldown, Busy, NoSuchMove };

struct BattleSetup { EntityID player; EntityID opponent; };          // 1 vs 1 here; a list since group_battle G02 (§11)
using BattleDoneFn = std::function<void(BattleOutcome)>;

class BattleDirector {
public:
    // registry: GameSession's World (declared before the director). events, random: PokemonGame's.
    BattleDirector(Registry &registry, const AssetDatabase &assets, EventBus &events, Random &random,
                   const GameConfig &config);

    // Commands (ARCHITECTURE §6): synchronous, one owner, can fail.
    [[nodiscard]] Result<void, BattleError> start(const BattleSetup &, BattleDoneFn onDone);
    [[nodiscard]] Result<void, BattleError> useMove(EntityID user, std::size_t slot, Vec2f aimWorld);

    // Scheduled (§7): consume intents → useMove; tick cooldowns; check flee distance.
    void update(float dt);
    // Scheduled right after MoveMotionSystem: damage, faint, end.
    void resolveHits(std::vector<MoveHit> &hits);

    bool isRunning() const;
private:
    void finish(BattleOutcome);           // removes combatant components, publishes BattleEnded, calls onDone once
    // ... active battle: participants, onDone_, alive_ token (as InteractionDirector), subs_ last (MapLoaded → abort)
};
```

*B06:* the constructor takes `Registry&`, `EventBus&` and `const GameConfig&` only; the asset database and `Random`
come with the steps that use them (B08, B09). `BattleError` has `AlreadyRunning`, `SameEntity` (an item's script
targets its user), `Dead`, `NotACreature` and `NoHealth`; the others come with `useMove`. `BattleOutcome` is in
`GameEvents.h`, because `BattleEnded` carries it (events sit left of domain). `MapLoaded` publishes
`BattleEnded{Aborted}` (no `onDone`); a side destroyed by other code ends the battle as `Aborted` **with** `onDone`, and
the step then runs no list. Until B08, `update` decides `Won`/`Lost` from HP, so B08's `resolveHits` adds to it.
*B08:* the constructor is `(Registry&, const AssetDatabase&, EventBus&, Random&, const GameConfig&)`. `resolveHits`
ends the battle itself when a hit leaves a side with no HP; `update` keeps its HP checks for HP changed by other code.
A hit is also ignored when a side lacks `StatsComponent` or a species (a combatant made by hand). `CombatantDamaged`
carries the move's display name (events can't name content handles) and the target's `position`, because a fainted
wild target is destroyed before the event is delivered. The damage popup goes through `GameSession::popUp`
(`FloatingTextSystem::spawn`, shared with the heal effect), and a popup whose owner is gone rises and fades from the
owner's last position.
*B09:* `useMove(user, slot, aim)` checks in this order: a combatant of the running battle (`NotInBattle`), not dashing
(`Busy`), off cooldown (`OnCooldown`), a move in the slot (`NoSuchMove`), then `MoveRunner::begin` (`NoMotion` if the
motion has no handler). The director picks the clip (`attack` if the user's animation set has one, else `walk`) and
passes it in `MoveStart`, so `MovementAnimationSystem` stays free of assets. The constructor takes an optional
`MoveRunner` (the built-in one by default), as `InteractionDirector` takes step handlers.
*B10:* the player's press reaches `useMove` through `CombatantComponent::intent` (D59): `BattleCommands` copies
`ctx.intent`'s attack press into the player's intent, and `update` uses each side's intent once, after the cooldowns and
the end checks (so no move starts in the step a battle ends), then clears it. A refused intent is traced and dropped.
*B11:* `start` fills the opponent's `BattleAIComponent` (D61): `preferredRange` = slot 0's `DashMotion::range` × tile
size (0 without a dash: it stands still and never attacks), `speed` = its `WanderAIComponent::wanderSpeed`. The end
also stops the opponent (velocity 0, `Idle`). `BattleAISystem` (scheduled `BattleAI`, §7) walks the opponent towards
the player's box centre until a 0.9 × reach sweep of its box touches the player's, then sets `intent {attack, 0, aim =
the player's box centre}` once its cooldown and a 0–0.5 s jitter (`range(0, 500) / 1000`, drawn at each attack) are
over. `AIMovement` also moves a `BattleAIComponent` entity that doesn't wander.

- `start` checks both entities (alive, `CreatureComponent`, `HealthComponent` > 0), adds `CombatantComponent`,
  `HealthBarComponent` and, on the opponent, `BattleAIComponent`, stops both (velocity 0), then publishes `BattleStarted`.
- The end is decided in `resolveHits` (a side has no HP → `Won`/`Lost`) and in `update` (player farther than the flee
  distance from the opponent → `Fled`, D54). `MapLoaded` → `Aborted` (no step callback continues a dead script).
- `finish`: on `Won` a fainted wild opponent is destroyed (D54); on `Lost` the player's HP goes back to max (D54).
  Combatant components are removed, `BattleEnded` is published, then `onDone(outcome)` is called **once** (liveness
  token + serial, exactly as `InteractionDirector` guards its callbacks, interactions.md §5).

### 5.2 `MoveRunner` (domain/battle)

Turns "user uses move X aimed at P" into ECS data. One handler per motion type, keyed by C++ type, like `StepHandlers`
(D31, D52):

```cpp
struct MoveStart { EntityID user; AssetHandle<MoveMetadata> move; Vec2f aim; float tileSize; std::string clip; };

class MoveRunner {
public:
    template <class TMotion> void add(std::function<bool(const TMotion &, const MoveStart &, Registry &)>);
    bool begin(const MoveMetadata &move, const MoveStart &, Registry &) const; // false: no motion or handler
    static MoveRunner withBuiltinMotions();   // dash → adds DashComponent
};
```

The director calls it from `useMove` after its checks (in battle, not on cooldown, no `DashComponent`, the slot has a
move), then sets the cooldown.

### 5.3 `DamageCalc` (domain/battle, pure)

```cpp
struct DamageInput { int level; int power; int attack; int defense; float stab; float effectiveness; float roll; };
int  DamageCalc::damage(const DamageInput &);                         // ≥ 1 unless effectiveness == 0
float DamageCalc::effectiveness(const TypeInfo &moveType, std::span<const std::string> targetTypes); // product of TypeInfo::multiplierAgainst
// CreatureStats::at(base, level): HP = (2·base·L)/100 + L + 10; other = (2·base·L)/100 + 5
```

`damage = ((2·L/5 + 2) · power · A/D / 50 + 2) · stab · effectiveness · roll`, with `A/D` = Attack/Defense for a
physical move and Sp. Attack/Sp. Defense for a special one, `stab` = 1.5 if the move's type is one of the user's types,
`roll` in [0.85, 1.0] from the injected `Random`. All pure, all unit-tested with fixed inputs.

### 5.4 Interaction changes (domain/interaction)

- **Candidates** (B04). `InteractionRequested{actor, std::vector<InteractionCandidate>}`, where a candidate is
  `{target, interactionId, targetKey, label}`. The director drops candidates whose one-shot is completed. 0 left: ignored.
  1: runs, as today. 2+: `presenter.showChoice("", labels + "Cancel", onChosen)`; the director counts as *running*
  while the menu is open, so other requests are dropped. Label = `"<name>: <label>"`; a missing label falls back to the
  interaction's id, and a missing name is left out (B04). At most 3 candidates + Cancel, nearest first (D53).
- **`battle` step** (B06). Its handler calls `ctx.battles().start({ctx.actor(), ctx.target()}, onOutcome)`. `onOutcome`
  enters the outcome's list through `ctx.enterOnDone()` (as `choice` does). If `start` fails the step logs and ends
  (like `take_item`'s refusal). `IInteractionPresenter::startBattle` is removed: a battle is not UI.
- `StepContext` gains `target()` (the interaction's target entity) and `battles()`.

---

## 6. Events (facts)

Each has a producer when it is added (ARCHITECTURE §6). Subscribers never repeat the change.

| Event | Producer | Subscribers (target) | Step |
|---|---|---|---|
| `InteractionRequested{actor, candidates}` ⚑ (changed) | `InteractionSystem` (press, touch, proximity) | `InteractionDirector` | B04 |
| `BattleStarted{player, opponent}` | `BattleDirector::start` | log; later music | B06 |
| `CombatantDamaged{attacker, target, move, amount, hpLeft, effectiveness}` | `BattleDirector::resolveHits` | `GameplayState`: damage popup (`FloatingText`), "super effective" text | B08 |
| `CombatantFainted{entity}` | `BattleDirector::resolveHits` | log; later a faint animation | B08 |
| `BattleEnded{player, opponent, outcome}` | `BattleDirector::finish` | log; later music, experience | B06 |

`InteractionRequested` stays what it is today: a request from detection to the director, documented as the one
exception in `GameEvents.h`.

---

## 7. Frame schedule (session/SessionSchedule.cpp)

New entries in **bold**. The rest is today's §5.3 table.

| Stage | Systems (in order) |
|---|---|
| FixedUpdate | `SpatialIndex` → `PlayerMovement` (skips a dashing player) → `CreatureAI` (skips combatants) → **`BattleAI`** (opponents: walk towards the player into the reach, set `intent`; B11, D61) → `AIMovement` (skips dashing; also moves a battle AI that doesn't wander) → **`BattleCommands`** (`battles.update(dt)`: the player's intent from `ctx.intent`, then every combatant's intent → `useMove`; cooldowns; flee) → **`MoveMotion`** (dashes advance, re-index, append hits) → **`BattleResolve`** (`battles.resolveHits(ctx.hits)`) → `Direction` → `VelocityIntegration` → `ItemPickup` → `Warp` → `InteractionDetect` → `TouchDetect` → **`ProximityDetect`** → `Lifetime` → `ConsumeInputPresses` (also clears `attackRequested`) |
| Update | `InteractionDirector` |
| PostUpdate | `MovementAnimation` → **`HealthBar`** (ease `shown` towards `currentHP/maxHP`) → `FloatingText` |
| Presentation | `Animation` [E] → `Camera` [E] |

Why this order:
- Intents are set (input, AI) before `BattleCommands` reads them, and a dash starts and moves in the same step, so a
  attack key acts in the first fixed step after it, like every other press.
- `MoveMotion` runs after all ordinary movement, so it sees where the target ends up this step, and before `Direction`,
  which then faces the dasher along the dash (the dash writes velocity for facing only; position is moved by the system).
- `BattleResolve` right after `MoveMotion`: HP changes and a battle can end in the step of the hit.
- `ProximityDetect` after `TouchDetect`: same rule as A10, a press wins over an entry in the same step. While any
  script runs (a battle is inside one), all three detections are dropped by the director (D48), so a second battle
  can't start mid-battle.

---

## 8. Diagrams

### 8.1 Class diagram (target)

```mermaid
classDiagram
    namespace content {
        class TypeInfo {
            +string name
            +vector~handle~ strong, weak, immune
        }
        class Species {
            +string name
            +handle types[2]
            +BaseStats base
            +vector~handle~ moves
        }
        class MoveMetadata {
            +string name
            +handle type
            +Category category
            +int power
            +float cooldown
            +shared_ptr~const MoveMotion~ motion
        }
        class MoveMotion {
            <<abstract>> +string type
        }
        class DashMotion {
            +float range
            +float speed
        }
        class MotionRegistry
        class BattleStep {
            +StepList won
            +StepList lost
            +StepList fled
        }
    }
    namespace ecs {
        class CreatureComponent
        class StatsComponent
        class MovesetComponent
        class HealthComponent
        class CombatantComponent {
            +BattleSide side
            +float cooldown
            +CombatIntent intent
        }
        class DashComponent
        class BattleAIComponent
        class HealthBarComponent
        class InteractableComponent {
            +string name
            +vector~Option~ options
            +string targetKey
        }
        class MoveHit {
            +EntityID attacker
            +EntityID target
            +handle move
        }
        class MoveMotionSystem {
            <<namespace>> +update(reg, nav, spatial, hits, dt)
        }
        class BattleAISystem {
            <<namespace>> +update(reg, player, random, dt)
        }
        class HealthBarSystem {
            <<namespace>> +update(reg, dt)
        }
        class InteractionSystem {
            <<namespace>> +Update()
            +UpdateTouch()
            +UpdateProximity()
        }
    }
    namespace domain {
        class BattleDirector {
            +start(setup, onDone) Result
            +useMove(user, slot, aim) Result
            +update(dt)
            +resolveHits(hits)
            +isRunning() bool
        }
        class MoveRunner {
            +add~TMotion~(fn)
            +begin(move, user, aim, reg)
        }
        class DamageCalc {
            <<namespace>> +damage(in) int
            +effectiveness() float
        }
        class InteractionDirector
        class StepContext {
            <<interface>> +target() EntityID
            +battles() BattleDirector&
        }
    }
    namespace session {
        class GameSession
        class SessionContext {
            +BattleDirector& battles
            +vector~MoveHit~& hits
        }
    }
    namespace state {
        class GameplayState
        class HealthBarRenderer {
            <<namespace>> +submit(rs, reg)
        }
    }

    DashMotion --|> MoveMotion
    MotionRegistry ..> MoveMotion : creates
    MoveMetadata o-- MoveMotion
    Species ..> TypeInfo : handles
    Species ..> MoveMetadata : handles
    MoveMetadata ..> TypeInfo : handle
    GameSession *-- BattleDirector : value
    GameSession *-- InteractionDirector : value
    GameSession *-- SessionContext : value
    BattleDirector *-- MoveRunner : value
    BattleDirector ..> DamageCalc : uses
    BattleDirector ..> CombatantComponent : adds / removes
    BattleDirector ..> HealthComponent : only battle writer
    MoveRunner ..> DashComponent : adds
    MoveMotionSystem ..> DashComponent : advances / removes
    MoveMotionSystem ..> MoveHit : appends
    BattleDirector ..> MoveHit : drains
    InteractionDirector ..|> StepContext
    InteractionDirector --> BattleDirector : reference (battle step)
    GameplayState *-- GameSession : unique_ptr
    GameplayState ..> HealthBarRenderer : calls in Render
    HealthBarRenderer ..> HealthBarComponent : reads
```

### 8.2 Ownership

```mermaid
flowchart TD
    PG["PokemonGame"] -->|value| BUS["EventBus"]
    PG -->|value| RNG["Random"]
    APPL["Application"] -->|value| DB["AssetDatabase (immutable after finalize)<br/>types, species, moves, interactions"]
    GPS["GameplayState"] -->|"unique_ptr"| GS["GameSession"]
    GS -->|value| W["World: Registry, Map"]
    GS -->|value| ID["InteractionDirector"]
    GS -->|"value (after World, before InteractionDirector)"| BD["BattleDirector"]
    GS -->|value| HITS["vector&lt;MoveHit&gt; hits_"]
    GS -->|"value, last"| CTX["SessionContext"]
    BD -->|value| MR["MoveRunner"]
    BD -->|"value, last"| SUBS["Subscription (MapLoaded)"]
    BD -->|"shared_ptr&lt;int&gt;"| TOK["liveness token"]
    BD -.->|"Registry& (GameSession member, declared before)"| W
    BD -.->|"const AssetDatabase& (outlives every session)"| DB
    BD -.->|"EventBus&, Random& (PokemonGame outlives every state)"| BUS
    ID -.->|"BattleDirector& (declared before it in GameSession)"| BD
    STEPCB["battle step's onOutcome (inside BattleDirector)"] -.->|"weak_ptr: non-owning"| TOK2["InteractionDirector's token"]
    W -->|"components"| COMP["CombatantComponent, DashComponent, HealthBarComponent ..."]
    COMP -.->|"AssetHandle&lt;MoveMetadata&gt;"| DB
```

- Every reference member has a type-level reason (rule 7): `BattleDirector` refers to the session's `World` (same
  owner, declared earlier), the asset database (owned by `Application`, outlives the game's states) and PokemonGame's
  bus and RNG. `InteractionDirector` refers to `BattleDirector` (declared before it in `GameSession`).
- Components hold `AssetHandle<T>`, never `const T*` (ARCHITECTURE §7.4).
- Combatants are `EntityID`s (weak, rule 7.5). The director re-checks `alive` each step; `MapLoaded` aborts the battle.

### 8.3 Starting a battle: press with a choice, or proximity

```mermaid
sequenceDiagram
    autonumber
    participant In as GameplayState (bindings)
    participant IS as InteractionSystem (ecs)
    participant Bus as EventBus
    participant ID as InteractionDirector
    participant P as StateStackPresenter
    participant BD as BattleDirector

    alt press E
        In->>IS: intent.interactRequested
        IS->>IS: every press option of every interactable in reach, nearest first
        IS->>Bus: InteractionRequested{actor, [c1, c2, c3]}
    else walk into proximity radius
        IS->>IS: TriggerContact enter rule on collider ⊕ radius
        IS->>Bus: InteractionRequested{actor, [c]}
    end
    Bus->>ID: (dispatched in OnFrameEnd)
    ID->>ID: drop completed one-shots
    alt 2+ candidates
        ID->>P: showChoice(labels + "Cancel")
        P-->>ID: onChosen(i) (ChoiceState, a later frame)
    end
    ID->>ID: run script of the chosen candidate
    ID->>BD: battle step: start({player, target}, onOutcome)
    BD->>BD: add CombatantComponent, HealthBarComponent, BattleAIComponent
    BD->>Bus: BattleStarted
```

### 8.4 Tackle: from key press to damage

```mermaid
sequenceDiagram
    autonumber
    participant GS as GameplayState
    participant Ses as GameSession.tick
    participant BD as BattleDirector
    participant MR as MoveRunner
    participant MM as MoveMotionSystem
    participant Bus as EventBus

    GS->>GS: key 1 (AttackCommand slot 0), aim = windowToWorld(mouse, window, camera)
    GS->>Ses: tick(ft, control{attackRequested, aim})
    Ses->>BD: BattleCommands: update(dt) → useMove(player, slot 0, aim)
    BD->>BD: in battle? cooldown 0? not dashing? slot has a move?
    BD->>MR: begin(tackle, player, aim)
    MR->>MR: add DashComponent{origin, dir = normalize(aim − centre), range, speed, Out}
    BD->>BD: cooldown = move.cooldown
    loop each fixed step
        Ses->>MM: MoveMotion: step along dir (no further than range)
        alt box touches an opposing combatant's collider
            MM->>MM: snap to contact, append MoveHit, phase = Back
        else wall (navigation) or range reached
            MM->>MM: phase = Back (no hit)
        end
        Ses->>BD: BattleResolve: resolveHits(hits)
        BD->>BD: DamageCalc → HealthComponent::Damage
        BD->>Bus: CombatantDamaged (and CombatantFainted, BattleEnded)
    end
    MM->>MM: Back reaches origin → remove DashComponent
```

### 8.5 The dash (per entity)

```mermaid
stateDiagram-v2
    [*] --> Out : MoveRunner adds DashComponent
    Out --> Out : advance speed·dt along dir
    Out --> Back : touched an opposing combatant (MoveHit)
    Out --> Back : blocked by a wall / solid non-combatant
    Out --> Back : travelled == range
    Back --> Back : move towards origin
    Back --> [*] : at origin → component removed
    Out --> [*] : battle ended or entity dead → removed, snapped to origin
    Back --> [*] : battle ended → removed, snapped to origin
```

- The out leg sweeps the box in sub-steps no longer than half the box's smallest side, so a fast dash can't pass through
  a thin collider. A hit snaps to the first touching position, so "moves to the target's collider" is exact.
- The dash ignores the target's solidity (it stops *at* the target's box, it doesn't push it). Walls come from
  `INavigationQuery::isPassable`/`isBlocked`, so a dash never ends inside a wall; the way back retraces a path that was
  free.
- One hit per dash at most (`hit` flag), one target (the first touched, lowest id on a tie).

### 8.6 Battle lifecycle

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Running : start() ok → BattleStarted
    Running --> Running : useMove / resolveHits (HP changes)
    Running --> Ended : opponent HP 0 → Won (wild opponent destroyed)
    Running --> Ended : player HP 0 → Lost (player HP restored to max)
    Running --> Ended : player beyond flee distance → Fled
    Running --> Idle : MapLoaded → Aborted (no BattleEnded handler continues the script)
    Ended --> Idle : components removed, BattleEnded, onDone(outcome) once
```

---

## 9. Presentation (state/)

- **Aim.** `GameplayState::Render` stores the camera view it set. `GameplayState::Update` converts
  `input.MousePosition()` with `windowToWorld(pixel, windowSize, lastView)` and puts it in `control.aim`. One frame of
  camera lag is invisible at 60 Hz and keeps Update free of the render system.
- **Bindings (command pattern).** `GameplayBindings` binds `Num1`–`Num4` (Press) to `AttackCommand(slot)`, an
  `ICommand<GameplayIntent>` that sets `control.attackRequested = true` and `control.attackSlot = slot`. Which move a
  slot holds is data (`MovesetComponent`, from the species or `creature.moves`); which key fires a slot is a binding
  (D35), so either can be swapped without touching the other. A slot with no move does nothing.
- **Health bars.** `HealthBarRenderer::submit(renderSystem, registry, config)` (state/, a free function like `MapRenderer`)
  draws for every `CombatantComponent + HealthComponent + HealthBarComponent + PositionComponent`: an outline, a dark
  box of the full bar's width (max HP) and a fill of width `shown · width`, colour green > 50 %, yellow > 20 %, red
  below, centred `margin` above the bar's anchor. The anchor is the prefab's `healthBar.offset` (image px above the
  position, × the sprite's scale; usually the top of the head), else the top of the current frame. World pass, layer
  above entities. The look (size, border, margin, ease rate, thresholds, colours) is in `game.json` (`healthBar`),
  copied into `GameConfig::battle.healthBar`, not in the renderer (principle 7, D58).
- **Aim marker.** While the player is a combatant, a small rect at the aim point (world pass), and none otherwise.
  *B10:* `AimMarkerRenderer` (state/), its size and colour in `game.json` (`aimMarker`) → `GameConfig::battle.aimMarker`,
  like the health bars (D59). It is drawn through the frame's own view, so it stays under the cursor; the attack's aim
  lags by that frame.
- **Damage numbers.** `GameplayState` subscribes to `CombatantDamaged` and spawns a `FloatingText` above the target
  ("-12", "-24 super effective!") through the session's existing popup path, the way the heal effect shows "+N HP".
- **No battle screen state.** (Superseded by D179: `BattleState` has a battle's controls, menus and HUD, see
  [docs/16_battle_state](../16_battle_state/README.md). The world still isn't frozen.) Pause and inventory stay overlays above `GameplayState`; they freeze the battle
  with the rest of the session (an item heals during a battle).

---

## 10. Rules this design keeps

| Rule | How |
|---|---|
| Engine never names the game | Engine gets the window size and a coordinate conversion only; "attack" is a game binding |
| ecs systems are pure | `MoveMotionSystem`, `BattleAISystem`, `HealthBarSystem`, `UpdateProximity` take `Registry&` + explicit inputs (navigation, spatial index, hit buffer, `Random&`), push no states, keep no statics |
| Only services mutate shared domain state | HP in battle: only `BattleDirector`. Combatant components: only `BattleDirector` adds/removes them |
| Domain uses ports | No new UI port is needed; `startBattle` is removed from `IInteractionPresenter`. The choice menu reuses `showChoice` |
| Facts vs commands | `start`, `useMove` are commands returning `Result`; `BattleStarted`, `CombatantDamaged`, `CombatantFainted`, `BattleEnded` are facts; hits are an internal buffer |
| Content validated once | Types, species, moves, motion params, `proximity` radius, the step's lists: all load errors with `file: path: message` |
| Open for extension | New motion kinds (`MotionRegistry` + `MoveRunner`), new types (a file), new moves (a file), new species (a file), new outcome steps (lists) |
| Pointer invalidation (S28) | `MoveMotionSystem` iterates `collect<DashComponent>()` because it removes `DashComponent`; `resolveHits` copies ids before `destroy` |

---

## 11. Extension points (after this plan)

| Future feature | How it plugs in |
|---|---|
| **Special attacks** (Ember, Water Gun, Vine Whip) | A `projectile` motion: `{"type": "projectile", "prefab": "prefabs/fx/ember", "speed", "range"}`. `MoveRunner` spawns the prefab with a `ProjectileComponent{owner, move, dir}`; `ProjectileSystem` (ecs) moves it, appends a `MoveHit` on the first opposing combatant and destroys it on hit/wall/range (`LifetimeComponent` as the range). Damage already uses `category: special` → Sp. Attack/Sp. Defense, and the move's type → effectiveness and STAB. The director doesn't change |
| Type-based move sets | Species files list their moves; a Fire species lists `ember`. A `slot` key per binding (1–4) or a move wheel selects among them; `CombatIntent::slot` exists from B06 |
| Status moves, effects (burn, paralysis) | `category: "status"` + `effects` list read by a registry (as item effects, D32), a `StatusComponent`, applied by the director |
| Several opponents | In the director since group_battle G02: `BattleSetup {player, opponents, atOnce}`, a roster in joining order, the others in reserve (`ReserveComponent`) until one leaves (D130, D136, D137). A swarm with `battle` brings its members: `setupAgainst`, `SwarmQuery::partyOf` (G04, D132) ([docs/13_group_battle](../13_group_battle/PLAN.md)) |
| Trainer battles | Done (trainer_battle T01–T08): a Pokemon that leads a team, in a closed field ([docs/14_trainer_battle](../14_trainer_battle/README.md)) |
| Experience, levels, catching | Subscribers to `BattleEnded`/`CombatantFainted`; catching is an item effect that calls a director command |
| Battle music, camera shake | Subscribers to `BattleStarted`/`CombatantDamaged` in `state/` |
