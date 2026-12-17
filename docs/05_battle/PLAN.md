# Battle system plan

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Target: [ARCHITECTURE.md](ARCHITECTURE.md). Decisions: D50 to D56 in [DECISIONS.md](../02_refactor/DECISIONS.md).
Status and session log: [PROGRESS.md](PROGRESS.md).
Branch: `feature/battle-system`.

## Goal

The player can fight a creature in the world: a battle starts when the player presses E next to it (picking from a menu
when several interactions are in reach) or walks into its proximity radius; both sides show health bars; the player
attacks with the keys 1–4 (one per move slot, Tackle on 1) in the direction of the mouse, and the creature fights back; damage comes from stats, move category and types,
so special attacks plug in later without changing the battle code.

**Unchanged:** the ECS, scheduler, event bus, asset database and its stages, prefabs and scenes, the step registry and
the director's step stack (A11), the render pipeline. No new dependency.

## How to use this plan

The rules of the [refactor plan](../02_refactor/PLAN.md#how-to-use-this-plan) apply: one step per session, in order.
Commit message: `[Battle BNN] <summary>`. ⚑ marks a public API or content format change.

**The owner runs the tests**, as in the [asset plan](../04_assets/PLAN.md#how-to-use-this-plan): the session writes the
step's tests and builds Debug once (`cmake --build build-debug`, which also runs the boundary and layer checks). It
doesn't run `ctest`, the test executables or the game. It commits, marks the step `done, tests pending`, and ends with
the test command, the new test names and what to look at in the game. A reported failure is fixed before the next step.

```powershell
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure
build-debug\PokemonProject.exe          # log: build-debug\game.log
```

**Decisions:** D50–D56. The owner answered D56's questions on 2026-12-15.

**The game stays playable after every step.** Until B06 the `battle` step is the stub it is today; until B12 no shipped
scene starts a battle, so only tests and debug content exercise it.

| Step | Title | Size | Depends on |
|---|---|---|---|
| B01 | Window size and window → world | S | |
| B02 | Types and species; `creature` names a species ⚑ | M | |
| B03 | Moves and the motion registry | M | B02 |
| B04 | Several interactions in reach: the pick menu ⚑ | M | |
| B05 | The `proximity` trigger | S | B04 |
| B06 | `BattleDirector` and the real `battle` step ⚑ | L | B02, B04 |
| B07 | Health bars | S | B06 |
| B08 | Damage | M | B03, B06 |
| B09 | Tackle: the dash | M | B08 |
| B10 | The player attacks: keys 1–4, aimed at the mouse | S | B01, B09 |
| B11 | The opponent fights back | M | B09 |
| B12 | Content, and the docs refresh | M | B05, B07, B10, B11 |

```mermaid
flowchart LR
    B01 --> B10
    B02 --> B03 --> B08
    B02 --> B06
    B04 --> B05 --> B12
    B04 --> B06 --> B07 --> B12
    B06 --> B08 --> B09 --> B10 --> B12
    B09 --> B11 --> B12
```

B01, B02 and B04 are independent; they can be done in any order. The recommended order is the table's.

---

## Steps

### B01: Window size and window → world `[S]`
**Goal:** The game can ask where the mouse is in the world.
**Depends on:** none. **Decisions:** D55.
**Do:**
- `InputManager::WindowSize()` / `setWindowSize`: the last `Resized` size, seeded by `Application` with the size it
  created the window with; a zero side (minimized) is ignored.
- `engine/render/CameraView.h`: `Vec2f windowToWorld(Vec2f pixel, Vec2u windowSize, const CameraView &)`, matching how
  `SFMLRenderer::beginWorldView` sets its view (the view fills the window and stretches, no letterbox).
- Mouse buttons are **not** added: attacks are on keys 1–4 (D56 Q5).
- Tests (`engine_tests`): window size from `setWindowSize` and `Resized`, zero sides ignored; `windowToWorld` at the
  centre, the corners, after a resize, with a zero side.
**Done when:** The tests pass and no game file changed.

### B02: Types and species; `creature` names a species ⚑ `[M]`
**Goal:** Creatures have types and stats from data.
**Depends on:** none. **Decisions:** D55, D56 (Q3).
**Do:**
- Asset kinds `TypeInfo` (`types/`, `.type.json`) and `Species` (`species/`, `.species.json`), format in
  ARCHITECTURE §3.1–3.2. Validators: 1–2 species types, all base stats 1–255, references exist, a type not listed twice.
  `TypeInfo::multiplierAgainst(defendingTypeId)` is the chart's lookup (no separate chart object).
- `CreatureStats::at(base, level)` (pure, `ecs/battle/CreatureStats.h`).
- `creature.species` is a species id ⚑. `CreatureComponent{handle, level}` replaces `WildSpawnComponent`; spawn also
  adds `StatsComponent` and, unless the prefab has `health`, `HealthComponent` with max HP from stats. New `wild`
  marker component (`WildComponent`), set in `creatures/wild_base`.
- Content: `types/normal|fire|water|grass|poison` (others as needed), `species/bulbasaur|charmander|politoed`; prefabs
  updated; the player gets `creature: {"species": "politoed", "level": 5}` (Q3) and loses its `health` override (max
  HP from Politoed's stats, Q3).
- FORMAT.md: new kinds (§ asset kinds), `creature` row in §7. Tests in `GameComponentsTests.cpp`, a new
  `SpeciesTests.cpp`, broken fixtures (unknown type, three types, stat 0), `ShippedContentTests` still loads.
**Done when:** Every shipped creature spawns with stats and a max HP from its species, and a broken species stops the
load with its file and path.

### B03: Moves and the motion registry `[M]`
**Goal:** Moves are data, and how a move moves is a registered type.
**Depends on:** B02. **Decisions:** D52.
**Do:**
- Asset kind `MoveMetadata` (`moves/`, `.move.json`, ARCHITECTURE §3.3). `category`: `physical` | `special`
  (`status` is an error for now). `power` 1–250, `cooldown` > 0.
- `MotionRegistry`: a `TypeRegistry<MoveMotion>` with `dash` (`range` > 0 tiles, `speed` > 0 tiles/s). Shared through
  `GameAssets::registerSections` as the step registry is.
- `Species.moves` (1–4, required) and optional `creature.moves` (1–4) → `MovesetComponent` at spawn.
- Content: `moves/tackle` (normal, physical, 40, cooldown 0.8, dash range 3 speed 14). Every shipped species lists it.
- Tests: parse/validate, unknown motion type, a species naming a missing move, a `creature.moves` override.
**Done when:** Every shipped creature spawns with Tackle in slot 0.

### B04: Several interactions in reach: the pick menu ⚑ `[M]`
**Goal:** One entity can offer several interactions, and a press with several in reach lets the player choose.
**Depends on:** none. **Decisions:** D53, D56 (Q4).
**Do:**
- `interactable`: either the shorthand `{interaction, trigger}` (unchanged content keeps working) or
  `{name, options: [{interaction, label, trigger}]}`; at least one option. `InteractableComponent` holds
  `name`, `vector<Option{interactionId, label, trigger, TriggerContact contact}>` and `targetKey` ⚑.
- `InteractionRequested{actor, vector<InteractionCandidate{target, interactionId, targetKey, label}>}` ⚑.
  `InteractionSystem::Update` collects every `press` option of every interactable in reach, nearest entity first, then
  option order. `UpdateTouch` publishes one candidate. Remove the two per-press INFO logs (PROGRESS issue from A10).
- `InteractionDirector`: drops completed one-shots; 0 → ignored; 1 → runs; 2+ → `showChoice` with
  `"<name>: <label>"` labels (fallback: the interaction id), at most 3 + `Cancel`; it is running while the menu is up;
  `Cancel` ends without running anything. `StepContext::target()` added (the chosen candidate's target).
- Content: none yet (B12). FORMAT §7/§8.2 updated.
- Tests: two options on one entity → menu; two entities → nearest first; one completed one-shot leaves one → runs at
  once; cancel; a second request while the menu is open is dropped; the shorthand still parses; `target()`.
**Done when:** The tests pass and the shipped game behaves as before (each shipped interactable has one option).

### B05: The `proximity` trigger `[S]`
**Goal:** An interaction can start when the player comes near an entity.
**Depends on:** B04. **Decisions:** D53, D48.
**Do:**
- `trigger: "proximity"` with required `radius` (tiles, > 0; an error on other triggers). The zone is the entity's
  collider inflated by `radius`; the collider may be solid (unlike `touch`).
- `InteractionSystem::UpdateProximity` (TriggerContact enter rule, D48: starts unarmed, armed when the player is seen
  outside; lowest id of several). Schedule `ProximityDetect` after `TouchDetect`.
- Tests: fires on entry only once until left; doesn't fire for a player spawned inside; ignored while a script runs
  (the director drops it); radius validation.
**Done when:** A test scene's proximity option starts its script once per entry.

### B06: `BattleDirector` and the real `battle` step ⚑ `[L]`
**Goal:** A script can start a battle between the player and its target, and continue by outcome.
**Depends on:** B02, B04. **Decisions:** D50, D51, D54, D56 (Q1, Q2).
**Split point:** B06a = director + components + events with tests driving it directly; B06b = the step, its lists, the
`StepContext::battles()` wiring and the removal of `startBattle`.
**Do:**
- `ecs/battle/CombatantComponent.h`, `HealthBarComponent.h`, `BattleAIComponent.h` (data only for now).
- `domain/battle/BattleDirector` (ARCHITECTURE §5.1): `start`, `isRunning`, `update(dt)` (flee distance, cooldowns),
  `finish` with outcomes; MapLoaded → `Aborted`; liveness token for `onDone`. `update` checks each side's HP every
  step, so until B08 tests end a battle by setting `HealthComponent` to 0 through the registry (no test-only API).
- Events `BattleStarted`, `BattleEnded` in `GameEvents.h`.
- `GameSession` owns it (after `world_`, before `interactions_`); `SessionContext::battles`; schedule `BattleCommands`.
  `CreatureAISystem` skips combatants.
- `BattleStep`: `trainer` removed ⚑, `won`/`lost`/`fled` nested lists (`addNested`). Handler: `ctx.battles().start(...)`,
  enters the outcome's list via `enterOnDone()`; a failed start logs and ends the step.
  `IInteractionPresenter::startBattle` removed ⚑ (`StateStackPresenter`, `TestPresenter`).
- Outcomes (Q2): `Won` destroys a wild opponent; `Lost` restores the player's HP to max; `Fled` when the player is
  farther than `GameConfig::battle.fleeDistance` tiles from the opponent.
- Tests: start/refuse (not a creature, no HP, already running), outcomes, onDone once, abort on map change (no
  callback), the step's lists, opponents stop wandering, warps ignored during a battle (script running).
**Done when:** A test script `battle` → `won` dialogue runs to the end when the opponent's HP hits 0.

### B07: Health bars `[S]`
**Goal:** Every combatant shows its HP above its sprite while the battle runs.
**Depends on:** B06. **Decisions:** D50.
**Do:**
- `HealthBarSystem` (PostUpdate): eases `shown` towards `currentHP / maxHP` (configurable rate), starts full.
- `state/HealthBarRenderer::submit` (ARCHITECTURE §9), called from `GameplayState::Render`; bar size, offset, colours in
  `GameConfig::battle.healthBar`.
- A Debug-only binding (F6) starts a battle with the nearest creature, to see bars before B12 (removed in B12).
- Tests: easing, colour thresholds and bar rectangle as pure functions.
**Done when:** In a debug battle, both entities show a full green bar that disappears when the battle ends (owner).

### B08: Damage `[M]`
**Goal:** A hit lowers HP by the formula, and a battle ends by HP.
**Depends on:** B03, B06. **Decisions:** D51.
**Do:**
- `domain/battle/DamageCalc` (ARCHITECTURE §5.3): `damage`, `effectiveness`, STAB, roll from `Random`.
- `ecs/battle/MoveHit.h`; `GameSession` owns `std::vector<MoveHit> hits_`; `SessionContext::hits`.
- `BattleDirector::resolveHits`: ignores hits by or on non-combatants, same-side hits and dead ids; applies damage;
  publishes `CombatantDamaged`, `CombatantFainted`; ends the battle. Schedule `BattleResolve`.
- `GameplayState` shows the damage as a floating number (subscription, `FloatingText`).
- Tests: the formula with fixed inputs (physical vs special stats, STAB, ×2, ×0.5, ×0, minimum 1), resolveHits ends
  the battle, same-side hit ignored.
**Done when:** A test hit on an opponent with 1 HP ends the battle `Won` and publishes all three facts in order.

### B09: Tackle: the dash `[M]`
**Goal:** Using Tackle moves the user to the target's collider and back.
**Depends on:** B08. **Decisions:** D52.
**Do:**
- `ecs/battle/DashComponent.h`, `MoveMotionSystem::update(registry, navigation, spatial, hits, dt)` (ARCHITECTURE §8.4,
  §8.5): sub-stepped sweep, snap at contact, wall stop, range, way back, re-index each move, one hit per dash,
  `collect` because it removes components.
- `domain/battle/MoveRunner` with `dash`; `BattleDirector::useMove` (checks, cooldown).
- `MovementSystem`/`PlayerMovement`/`AIMovement` skip dashing entities. Facing along the dash.
- Schedule `MoveMotion` before `BattleResolve`. Animation: the walk clip during the dash (an `attack` clip if the set
  has one).
- Tests: dash hits a target in range and returns to the exact origin; misses at range; stops at a wall; one hit only;
  can't start while dashing or on cooldown; battle end mid-dash snaps back.
**Done when:** In a test, `useMove(player, 0, targetCentre)` produces one `MoveHit` and the player ends at its origin.

### B10: The player attacks: keys 1–4, aimed at the mouse `[S]`
**Goal:** During a battle, the keys 1–4 use the move in that slot towards the mouse. Slot 1 is Tackle.
**Depends on:** B01, B09. **Decisions:** D55, D56 (Q5).
**Do:**
- `PlayerControlComponent`: `attackRequested`, `attackSlot` (0–3), `aim` (world). Cleared by `ConsumeInputPresses`.
- `GameplayBindings`: `AttackCommand(slot)` (an `ICommand<GameplayIntent>`), bound `Num1`→0 … `Num4`→3 (Press).
  `GameplayState` fills `aim` from the mouse with the last camera view (ARCHITECTURE §9) and draws the aim marker while
  the player is a combatant.
- `BattleCommands` passes the player's intent to `useMove(player, slot, aim)`; an empty slot, or a press outside a
  battle, does nothing (and logs nothing per frame).
- Tests: `AttackCommand` sets the slot; rebinding a slot to another key; intent → `useMove` in the next fixed step,
  once; a press with no battle, or on an empty slot, is ignored.
**Done when:** In a debug battle, pressing 1 dashes the player towards the mouse and the opponent's bar drops; 2–4 do
nothing (owner).

### B11: The opponent fights back `[M]`
**Goal:** An opponent approaches, aims at the player and tackles on its own cooldown.
**Depends on:** B09. **Decisions:** D54.
**Do:**
- `BattleAISystem::update(registry, player, random, dt)` (pure): moves towards the player until within the move's
  range, waits `cooldown + jitter`, sets `intent{attack, slot 0, aim = player centre}`. Random only from `Random`.
- Schedule `BattleAI` before `AIMovement`; the director reads every combatant's intent in `BattleCommands`.
- Tests: approaches, attacks in range only, respects the cooldown, deterministic with a seed, stops when the battle ends.
**Done when:** A seeded test battle ends `Lost` when the player never attacks.

### B12: Content, and the docs refresh `[M]`
**Goal:** The shipped game has battles, and the docs describe the code as it is.
**Depends on:** B05, B07, B10, B11.
**Do:**
- `interactions/wild_battle` (battle with `won`/`lost`/`fled` dialogues), `interactions/wild_ambush` (a line, then a
  battle). Bulbasaur in `route_1`: `Battle` + one talk option (press, shows the menu), Charmander in
  `viridian_forest`: a proximity ambush. Edit `maps/*.tmj` and re-run `scripts/import_tiled.py` (scenes are generated).
- Remove the Debug F6 battle binding.
- Docs: a new `docs/01_architecture/modules/game-battle.md`, the affected module pages (`game-domain`, `game-ecs`,
  `game-session`, `game-state-ui`, `engine-input`), ARCHITECTURE.md §5.3 table, §5.4 (`IInteractionPresenter`), §9 rows,
  §10 (battles are no longer a non-goal), FORMAT.md, this folder's README "what changed".
**Done when:** The owner plays both battles (press with the menu, proximity) to a win, a loss and a flee, and
`game.log` has no ERROR/FATAL.

---

## Smoke test (from B07)

The [refactor smoke test](../02_refactor/PLAN.md#smoke-test), plus:
1. Walk up to the battle creature, press E: the menu lists its options and Cancel; Cancel closes it.
2. Pick Battle: both bars appear. Point the mouse at it and press 1: the player dashes, the bar drains, a number pops up.
3. Let it hit you to 0: the `lost` dialogue shows, your HP is back to max.
4. Start again and walk away: the `fled` dialogue shows.
5. Win: the creature disappears; pressing E where it stood does nothing.
6. The proximity creature starts its battle once per approach.
7. During a battle, Esc and I open their overlays and the battle is frozen beneath them.

## Afterwards (not planned yet)

Special attacks with projectiles and type-based move sets, move selection (1–4), status moves, trainer battles,
experience, catching: ARCHITECTURE §11.
