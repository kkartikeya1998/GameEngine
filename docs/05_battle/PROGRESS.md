# Battle system progress

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Target: [ARCHITECTURE.md](ARCHITECTURE.md) ·
Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D50 onwards), shared with the refactor and the asset plan.
Before this: the [asset format plan](../04_assets/PROGRESS.md) (A01–A12) and the [refactor](../02_refactor/PROGRESS.md)
(S01–S30), both finished.

## Next step

**None: the battle plan is finished.** B12's tests pass and the owner played both battles.
**The owner runs the tests**: see *How to use this plan* in the plan.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → BNNa/BNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| B01 | Window size and window → world | done | ca3b0e4 | 2026-12-15 | D55. Debug built; 6 new engine tests. Mouse buttons dropped (keys 1–4 attack) |
| B02 | Types and species; `creature` names a species ⚑ | done | dbdccd0 | 2026-12-15 | D55, D56 Q3. Debug built; 8 new game tests, 5 changed. The player has 24 HP (Politoed L5), wild Bulbasaur 19 |
| B03 | Moves and the motion registry | done | 15e05b9 | 2026-12-15 | D52. Debug built; 6 new game tests (5 Moves, 1 ShippedContent), 2 new and 1 changed GameComponents. Every creature and the player know Tackle in slot 1 |
| B04 | Several interactions in reach: the pick menu ⚑ | done | 6cb49b2 | 2026-12-15 | D53, D56 Q4. Debug built; 12 new game tests, others updated for the new fields. Label fallback: a missing label is the interaction id, a missing name is left out |
| B05 | The `proximity` trigger | done | d5b221e | 2026-12-15 | D53, D48. Debug built; 6 new game tests, 2 changed |
| B06 | `BattleDirector` and the real `battle` step ⚑ | done (split → B06a/B06b) | | 2026-12-15 | D50, D51, D54, D56 Q1–Q2. Split at the plan's split point; both done in one session |
| B06a | The director, its components and events | done | 5f05a16 | 2026-12-15 | Debug built. `BattleDirector`, `GameSession` ownership, `BattleCommands`, `CreatureAI` skips combatants |
| B06b | The `battle` step: won/lost/fled, `StepContext::battles()`, no `startBattle` ⚑ | done | 721a71a | 2026-12-15 | Debug built. `oak_intro` lost its battle step (it would not load) |
| B07 | Health bars | done | b848098 | 2026-12-15 | D50, D57. Debug built; 8 new game tests, 1 changed. F6 (Debug) starts a battle with the nearest creature until B12 |
| B08 | Damage | done | dab9e73 | 2026-12-15 | D51. Debug built; 15 new game tests, 1 changed. No hit happens in play until B09 |
| B09 | Tackle: the dash | done | df52b2a | 2026-12-15 | D52. Debug built; 14 new game tests, 1 changed. Nothing uses a move in play until B10 |
| B10 | The player attacks: keys 1–4, aimed at the mouse | done, tests pending | 0e25f10 | 2026-12-15 | D55, D56 Q5, D59. Debug built; 17 new game tests, 1 changed. The press goes through `CombatIntent`; aim marker look in `game.json` |
| B11 | The opponent fights back | done | a1560ae | 2026-12-16 | D54, D61. Debug built; 16 new game tests, 1 changed. The opponent closes to its slot-0 dash's reach and tackles on cooldown + 0–0.5 s |
| B12 | Content, and the docs refresh | done | c1bc43b | 2026-12-16 | D57, D62. Debug built; 4 new game tests, 4 changed, 1 removed. F6 gone; new `game-battle.md` |

## Discovered issues (not yet assigned to a step)

| Found in | Issue | Proposed step |
|---|---|---|
| planning | ~~`HealthComponent` is written by `ItemEffectHandlers` (heal) and `BattleDirector` (damage): two writers~~ Closed by `HealthService` (exp_evo E04, D66) | done |
| planning | `ChoiceState` was built for 2–4 script options. The pick menu caps at 3 candidates + Cancel to fit it (D53); more needs a scrolling list | when needed |
| B11 | In a battle the opponent walks straight at the player: it doesn't path around walls, and it ignores its `TileRestrictionComponent` (only `CreatureAISystem`'s wander targets honour it), so it can leave its grass. Fine for open routes | B12 or later, if content needs it |
| planning (A10) | The player can walk away while a script runs without an overlay. In a battle that is wanted (real-time, and fleeing is an outcome), but a `wait` step still has the old problem | owner |

## Session log

Newest first. One entry per session.

```
### YYYY-MM-DD — BNN <title> — <done | done, tests pending | partial | split>
- Changed: <files/areas, 1–3 bullets>
- Behaviour change: <none | describe>
- Tests: <command, new test names>
- Not verified: <what and why>
- Next: <step>
```

### 2026-12-16 — B12 Content, and the docs refresh (c1bc43b) — done, tests pending
- Content: `interactions/wild_battle` (repeatable: the battle with a line for `won`, `lost`, `fled`) and
  `interactions/wild_ambush` (repeatable: "A wild Pokemon attacks!", then the battle). `maps/route_1.tmj`: the
  Bulbasaur is `name: "Bulbasaur"` with the options `Battle` (`wild_battle`) and `Talk` (`route1/wild_gift`).
  `maps/viridian_forest.tmj`: a new Charmander (`charmander_1`, level 3–5, tile (7.5, 3.5)) with `wild_ambush` on
  `proximity`, radius 1.5. Scenes regenerated with `scripts/import_tiled.py` (`--check`: both match). Decisions: D62.
- Removed: the Debug F6 battle (D57): `GameSession::startDebugBattle`, `DebugBattleCommand`,
  `GameplayIntent::debugBattle`, the binding and `GameplayState`'s call.
- Behaviour change: pressing E at the Bulbasaur opens the menu "Bulbasaur: Battle / Bulbasaur: Talk / Cancel" (after
  the one-shot gift is taken, E battles at once). Walking towards the fox in `viridian_forest` triggers the
  Charmander's ambush. F6 does nothing.
- Tests: `build-debug\tests\game_tests.exe -ts="ShippedContent,GameSession"` and
  `build-debug\tests\game_tests.exe -tc="GameplayBindings*"`. New: ShippedContent "the Bulbasaur of route_1 offers
  Battle, then Talk, under its name, both on a press", "the Charmander of viridian_forest ambushes a player who comes
  within 1.5 tiles", "wild_battle and wild_ambush are repeatable battles with a line for each outcome, the ambush after
  a line"; GameplayBindings "F6 is bound to nothing" (replaces "F6 starts a debug battle only in Debug builds").
  Changed: ShippedContent "everything in assets/ loads, ..." (viridian_forest has 7 entities), "the banner and the
  Bulbasaur of route_1 have keys of their own for the gift" (looks for the gift among the options), "the fox in
  viridian_forest trades, ..." (skips the Charmander); GameSession "an attack press not yet used when the map changes
  is dropped" (starts the battle through the fixture's script, so it now runs in Release too). Removed: GameSession
  "startDebugBattle fights the nearest live creature, ...".
- Docs: new `docs/01_architecture/modules/game-battle.md` (linked from the modules README, game-domain, game-ecs,
  game-session); game-domain, game-ecs, game-session, game-state-ui (F6 gone), engine-input (mouse position and
  window size, how the aim uses them); ARCHITECTURE.md §5.4 (`BattleDirector`, the pick menu on
  `IInteractionPresenter::showChoice`), §5.6, §9 (two rows), §10 (battles are no longer a non-goal), the docs table;
  FORMAT.md (the options example, the shipped battles in §8.6); battle README (what changed, B01–B12) and
  ARCHITECTURE header (now a record; game-battle wins where they differ); D57 marked done.
- In the game (Debug): see *Done when* in the plan: route_1, E at the Bulbasaur → menu → Battle; win (keep pressing
  1), lose (stand still), flee (walk 6+ tiles away), each with its line. Then viridian_forest: walk towards the fox,
  "A wild Pokemon attacks!", the same three outcomes. `game.log` should have no ERROR/FATAL.
- Not verified: ctest and the game were not run (owner); Release not built.
- *Owner:* tests pass; both battles play fine.
- Next: none (the plan ends with B12).

### 2026-12-16 — B11 The opponent fights back (a1560ae) — done, tests pending
- Changed: `ecs/battle/BattleAISystem` (new, pure): per entity with `BattleAIComponent` + `CombatantComponent`, while
  the player is a combatant: walks towards the player's box centre until a sweep of 0.9 × its reach along the aim
  touches the player's box (`MoveMotionSystem::sweepEntry`), then stops and, off cooldown and with its `thinkTimer`
  run out, sets `intent {attack, slot 0, aim = the player's box centre}` and draws `thinkTimer = range(0, 500) / 1000`.
  A dashing AI is left alone. `BattleAIComponent` gained `speed`; `BattleDirector::start` fills `preferredRange` (slot
  0's `DashMotion::range` × tile size, 0 for none) and `speed` (`WanderAIComponent::wanderSpeed`); the end stops the
  opponent (velocity 0, Idle). Schedule: `BattleAI` between `CreatureAI` and `AIMovement` (23 entries);
  `AIMovement` also moves a `BattleAIComponent` entity without `WanderAIComponent`. `MoveMotionSystem`: when the exact
  contact point overlaps a solid target by rounding (the player is solid), the dash stops 0.01 px short and still
  hits (found while writing B11: an AI dashing from fractional positions would miss). Decisions: D61.
- Behaviour change: in a battle the opponent fights back. An opponent with no dash move in slot 0 stands still (all
  shipped creatures know Tackle). The jitter is drawn only at an attack, so the first attack in reach is at once.
- Tests: `build-debug\tests\game_tests.exe -ts="BattleAISystem,BattleDirector,SessionSchedule,GameSession,MoveMotion"`. New:
  BattleAISystem (all 11: "out of reach the opponent walks towards the player's box centre at its speed, and doesn't
  attack", "in reach the opponent stops and attacks with slot 0, aimed at the player's box centre", "the reach is the
  gap between the boxes along the aim, with a margin of REACH_FRACTION", "a walking opponent attacks once it has closed
  in, and not before", "the opponent waits out its cooldown, then 0 to 0.5 s of jitter, before each attack", "the
  jitter doesn't count down during the cooldown", "an attack the director refused is set again after the next
  jitter", "the same seed gives the same attacks, step for step", "mid-dash the opponent is left alone", "an opponent
  with no reach stands still and never attacks", "when the battle is over the AI does nothing: ..."); BattleDirector
  "start gives the opponent's AI the reach of its slot-0 dash in world px, and its wander speed", "an opponent with no
  move, or not a wanderer, gets no reach or no speed", "the end stops the opponent its AI was walking, and leaves the
  player's velocity alone"; GameSession "an armed opponent walks up and tackles on its cooldown until the battle is
  Lost, the player never attacking" (the plan's *Done when*); MoveMotion "a dash still hits a solid target whose box
  the contact point rounds into, stopping a hair short". Changed: SessionSchedule "systems are registered in the
  ARCHITECTURE 5.3 order" (`BattleAI`, size 23).
- Docs: battle ARCHITECTURE §4, §5.1, §7; ARCHITECTURE.md §5.3 row; game-ecs, game-session, game-domain.
- In the game (Debug): F6 next to a wild creature and stand still: it walks up (walk clip) to within about a tile,
  tackles every 0.8–1.3 s, the player's bar drops with damage numbers, and the battle ends Lost with the player's HP
  back to max where they stand. Walking more than 6 tiles away still flees; 1 still attacks.
- Not verified: ctest and the game were not run (owner); Release not built.
- *Owner:* tests pass; in the game the opponent fights back.
- Next: B12.

### 2026-12-15 — B10 The player attacks: keys 1–4, aimed at the mouse (0e25f10) — done, tests pending
- Changed: `PlayerControlComponent` `attackRequested`/`attackSlot`/`aim`; `AttackCommand(slot)` bound `Num1`–`Num4`
  (Press); `GameplayState` keeps `lastView_` and fills the aim with `windowToWorld`; `GameSession::tick` takes slot and
  aim with a press, `applyMapChange` and `ConsumeInputPresses` clear it. `BattleCommands` copies the press into the
  player's `CombatantComponent::intent`; `BattleDirector::update` uses each side's intent once, after the cooldowns and
  end checks (D59). `AimMarkerRenderer` + `AimMarkerConfig` (`game.json` `aimMarker`, read like `healthBar`).
- Behaviour change: in a battle, 1 dashes the player towards the mouse (Tackle); 2–4 do nothing (empty slots). A press
  outside a battle, on cooldown or mid-dash is dropped, not retried. A white 10×10 marker follows the mouse during a
  battle. `TestSession` also loads `fixtures/creatures/` (Tackle); the schedule fixture loads it too.
- Tests: `build-debug\tests\game_tests.exe -ts="SessionSchedule,BattleDirector,GameSession,ContentManifestLoader,AimMarker"`
  and `build-debug\tests\game_tests.exe -tc="GameplayBindings*"` (those cases have no suite). New:
  GameplayBindings "keys 1 to 4 request an attack ...", "an attack fires on the press, ...", "a move slot can be bound
  to another key"; SessionSchedule "an attack press uses its slot's move in the next fixed step, and only once", "an
  attack press with no battle, or on an empty slot, ...", "an attack press refused on cooldown is dropped, ...";
  BattleDirector "update uses a combatant's attack intent once, and clears it", "a refused intent is cleared, ...", "no
  move starts in the step the battle ends"; GameSession "an attack press in a battle dashes the player at its aim ...",
  "an attack press outside a battle, or on an empty slot, does nothing", "an attack press not yet used when the map
  changes is dropped" (Debug only); ContentManifestLoader "without an aimMarker section ...", "aimMarker sets the
  marker's size, ...", "a broken aimMarker lists every problem"; AimMarker "the marker is the configured size, ...",
  "submit draws the marker ...". Changed: SessionSchedule "presses are cleared after a fixed step ..." (attack too).
- In the game (Debug): F6 next to a wild creature, point at it, press 1: the player dashes towards the mouse and back,
  the opponent's bar drops, a damage number pops up. 2–4 do nothing. The marker follows the mouse only in the battle.
  The log should have no ERROR/FATAL.
- Owner's first run: 1 failure, GameSession "an attack press in a battle dashes ...": the test aimed at (x, y − 8),
  but `CollisionComponent::resolve` puts a box at x − w/2 + offsetX, y − h + offsetY, so with offset (−8, −16) the
  centre is (x − 8, y − 24). The code was right; the test (and a schedule test's aim) now use the real box centres.
- Not verified: ctest and the game were not run (owner); Release not built.
- Owner's hand check: works, with two changes asked for (D60): the camera no longer follows the player's dash (it
  stays on `DashComponent::origin`), and Tackle's dash range is 1 tile (`assets/moves/tackle.move.json`; the test
  fixture's Tackle keeps 3). New test: SessionSchedule "the camera stays on the dash's origin while the player
  dashes". Changed: ShippedContent's Tackle range.
- Next: B11.

### 2026-12-15 — B09 Tackle: the dash (df52b2a) — done, tests pending
- Changed: `ecs/battle/DashComponent.h`, `ecs/battle/MoveMotionSystem` (swept out leg with sub-steps ≤ half the box's
  smallest side, exact contact via `sweepEntry`, one hit, wall/edge/solid stop, range, exact return, snap back when no
  longer a combatant, re-index, facing velocity); `domain/battle/MoveRunner` (`dash` handler); `BattleDirector::useMove`
  (`NotInBattle`, `Busy`, `OnCooldown`, `NoSuchMove`, `NoMotion`; sets the cooldown; picks `attack` or `walk` as the
  clip) and an optional `MoveRunner` constructor argument. `MovementSystem` skips a dashing entity;
  `MovementAnimationSystem` plays the dash clip once. Schedule: `MoveMotion` between `BattleCommands` and
  `BattleResolve` (22 entries).
- Behaviour change: none in play (nothing calls `useMove` until B10).
- Tests: `build-debug\tests\game_tests.exe -ts="MoveMotion,BattleDirector,SessionSchedule,MovementSystem,GameSession"`.
  New: MoveMotion "a dash stops exactly at the target's collider, hits it once, and returns to the exact origin", "a
  dash that touches nothing turns at its range and comes back", "a wall stops the dash just before it, without a hit",
  "only the first opposing combatant is hit, and allies and bystanders are passed through", "a fast dash can't pass
  through a thin collider", "a diagonal dash hits a target off the axis", "the battle ending mid-dash snaps the dasher
  back to its origin and stops it", "each move re-indexes the dasher at its collider", "MovementSystem leaves a
  dashing entity alone, and it plays its dash clip once", "sweepEntry is the fraction of the move at which two boxes
  first touch"; BattleDirector "useMove aimed at the target's centre: one MoveHit, damage, and the user ends at its
  origin" (the *Done when*), "useMove refuses outside a battle, mid-dash, on cooldown and for an empty slot, and
  changes nothing", "the dash goes towards the aim from the box's centre, and plays walk without an attack clip", "a
  battle that ends mid-dash snaps the dasher back to its origin". Changed: SessionSchedule order (MoveMotion, 22).
- Docs: battle ARCHITECTURE §5.1, §5.2; ARCHITECTURE.md §5.3; game-domain, game-ecs, game-session.
- Not verified: ctest and the game were not run (owner); Release not built. Nothing to see in the game yet.
- *Owner:* tests pass.
- Next: B10.

### 2026-12-15 — B08 Damage (dab9e73) — done, tests pending
- Changed: `domain/battle/DamageCalc` (pure: `damage`, `effectiveness`, `stabFor`, `roll`); `ecs/battle/MoveHit.h`;
  `GameSession::hits_` and `SessionContext::hits`; `BattleDirector(registry, assets, events, random, config)` and
  `resolveHits(hits)`, scheduled as `BattleResolve` right after `BattleCommands` (21 entries; `MoveMotion` goes between
  them in B09). Events `CombatantDamaged` (with the move's name and the target's position) and `CombatantFainted`.
- Popups: `FloatingTextSystem::spawn` is the one popup path (the heal effect uses it now); a popup whose owner is gone
  rises and fades from the owner's last position (it used to freeze). `GameSession::popUp`; `GameplayState` subscribes
  to `CombatantDamaged` and shows `DamagePopup::of(amount, effectiveness)`.
- Behaviour change: none in play (no move hits anything until B09). Heal popups look the same.
- Tests: `build-debug\tests\game_tests.exe -ts="DamageCalc,DamagePopup,BattleDirector,GameSession,SessionSchedule,InteractionDirector,ItemPickupSystem,InventoryService"`.
  New: DamageCalc "the formula in integer steps, then the modifiers, rounded down", "STAB is x1.5, and the type
  multiplier x2, x0.5 or x0", "a hit that isn't immune does at least 1, and a Defense of 0 counts as 1", "physical and
  special inputs are just the stats given: the director picks them", "effectiveness multiplies over the target's
  types", "STAB when the move's type is one of the attacker's", "the roll is in 0.85..1.00"; DamagePopup "the amount,
  with super effective, not very effective or no effect", "a plain hit is white, and super effective stands out from
  not very effective"; BattleDirector "a hit on an opponent with 1 HP ends the battle Won: CombatantDamaged,
  CombatantFainted, BattleEnded, in order" (the *Done when*), "a physical hit uses Attack and Defense, and lowers HP by
  the formula", "a special hit uses Sp. Attack and Sp. Defense, with STAB and the type chart", "same-side hits, hits by
  or on non-combatants, on dead ids and without a move are ignored", "without a battle hits are dropped; after the hit
  that ends one, the rest of the step's hits are too"; GameSession "popUp shows text half a tile above its owner, which
  rises and fades on once the owner is gone". Changed: SessionSchedule order (BattleResolve, size 21). Fixtures that
  build a `BattleDirector` (InteractionDirector ×3, ItemPickupSystem, SessionSchedule, BattleDirector) pass assets and a
  `Random`.
- Docs: battle ARCHITECTURE §5.1; ARCHITECTURE.md §5.3; game-domain, game-events, game-ecs, game-session, game-state-ui.
- Not verified: ctest and the game were not run (owner); Release not built. Nothing in the game can be checked yet.
- *Owner:* tests pass.
- Next: B09.

### 2026-12-15 — B07 Health bars (b848098) — done, tests pending
- Changed: `ecs/battle/HealthBarSystem.h` (pure: `targetOf`, `ease`, `update(registry, rate, dt)`), scheduled in
  PostUpdate between `MovementAnimation` and `FloatingText` (20 entries); `state/HealthBarRenderer` (`fillColor`,
  `barRects`, `submit`), called from `GameplayState::Render` after the sprites, on `ForegroundEffects`;
  `GameConfig::battle.healthBar` (`HealthBarConfig`: 64×8 px, margin 6, ease 1 bar/s, thresholds 0.5/0.2, colours).
- Debug only: F6 → `DebugBattleCommand` → `GameplayIntent::debugBattle` → `GameSession::startDebugBattle()` (the
  nearest live creature other than the player; outside a script, so warps aren't blocked; D57). Removed in B12.
- `HealthBarComponent::hideTimer` is still unused: a bar lives exactly as long as its `CombatantComponent`.
- Behaviour change: in a battle both sides show a bar; in Debug builds F6 starts a battle. Release: none.
- Tests: `build-debug\tests\game_tests.exe -ts="HealthBar,SessionSchedule,GameSession,GameplayBindings"`.
  New: HealthBar "a new bar is full", "easing moves towards the target at the rate, and never past it", "the target
  is currentHP / maxHP, and 0 without a max", "the system drains a full bar towards the HP over frames, and skips a
  bar without health", "the fill is high above 50 %, mid above 20 %, low at 20 % and below", "the bar is centred
  above the sprite's top, by the margin, and the fill is shown times its width", "submit draws a background and a
  fill for each combatant, and nothing for others", "an empty bar draws only its background"; GameSession
  "startDebugBattle fights the nearest live creature, outside a script, and the bars come and go with it" (Debug
  only); GameplayBindings "F6 starts a debug battle only in Debug builds". Changed: SessionSchedule "systems are
  registered in the ARCHITECTURE 5.3 order" (HealthBar, size 20).
- Docs: ARCHITECTURE.md §5.3, README (F6), D57; game-ecs, game-session, game-state-ui, game-core, game-domain.
- Not verified: ctest and the game were not run (owner); Release not built.
- *Owner:* tests pass, and the bars work in the game. Asked for the bar closer to the sprite, thinner, and outlined
  as a box of the max-HP width: now 64×4 px in a 1 px border (`border`, `borderColor`), margin 2 (was 64×8, margin 6).
  The rect tests changed for the outline ("submit draws an outline, a background and a fill ...", "an empty bar
  draws only its outline and background, and no border draws no outline"). Tests pending again.
- *Owner:* do both: a per-creature offset now, the look in `game.json` (D58). New prefab component `healthBar`
  (`offset`, image px above the position; needs a sprite) → `HealthBarAnchorComponent`; `HealthBarRenderer::anchorHeight`
  prefers it to the frame's top. The player (Politoed) has 60, the Bulbasaur 36 (measured from the PMD frames: the
  heads reach 47–70 and 31–40 image px; the frames are 64–72 and 40); Charmander's sheet frame has no padding and keeps
  the frame's top. `game.json` gained an optional `healthBar` section (every key optional), read by
  `ContentManifestLoader` into `ContentManifest::healthBar` and copied into `GameConfig` by `PokemonGame`.
  Tests: `build-debug\tests\game_tests.exe -ts="HealthBar,ContentManifestLoader,GameComponents,ShippedContent,SessionContent"`.
  New: ContentManifestLoader "without a healthBar section the bars keep their built-in look", "healthBar sets the
  look of the bars, and a key it leaves out keeps its built-in value", "a broken healthBar lists every problem";
  GameComponents "healthBar anchors the bar its offset in image px above the position, and needs a sprite"; HealthBar
  "the bar's anchor is the healthBar offset times the sprite's scale, else the frame's top", "a combatant with a
  healthBar anchor gets its bar above the anchor, not the frame"; ShippedContent "game.json sets the health bars'
  look, and the player and the Bulbasaur anchor their bars at their heads". Fixtures `health_bar/`,
  `broken/health_bar/`. `TestSession` and `SessionContentTests` initialise the new manifest field. FORMAT §2, §7.
- *Owner:* "looks perfect" in the game after 10399a6; B07 marked done.
- Next: B08.

### 2026-12-15 — B06 `BattleDirector` and the real `battle` step (B06a + B06b) — done, tests pending
- Changed (B06a, 5f05a16): `domain/battle/BattleDirector` (`start` → `Result<void, BattleError>`, `isRunning`,
  `update(dt)`: cooldowns, then a side gone → Aborted, opponent 0 HP → Won, player 0 HP → Lost, player > 6 tiles →
  Fled; private `finish`: components removed, a wild loser destroyed, a loser player's HP to max, `BattleEnded`, then
  `onDone` once and last, guarded by token + serial; MapLoaded → `BattleEnded{Aborted}`, no `onDone`).
  `ecs/battle/` `CombatantComponent`, `HealthBarComponent`, `BattleAIComponent` (data only). `BattleOutcome`,
  `BattleStarted`, `BattleEnded` in `GameEvents.h`. `GameConfig::battle.fleeDistance` (6). `GameSession` owns the
  director (after `world_`, before `interactions_`); `SessionContext::battles`; `BattleCommands` after `AIMovement`
  (19 systems; a destroyed opponent leaves the spatial index at once). `CreatureAISystem` skips combatants.
- Changed (B06b): `BattleStep` is `won`/`lost`/`fled` (nested, optional) ⚑, `trainer` is an unknown key.
  `StepContext::battles()`; `InteractionDirector` takes a `BattleDirector&`. The handler starts the battle with
  `{actor, target}` and enters the outcome's list through `enterOnDone()`; `Aborted` ends the step through `done()`
  with no list; a refused start logs a warning and the step is Done. `IInteractionPresenter::startBattle` removed ⚑
  (`StateStackPresenter`'s stub and test, `TestPresenter::battles`).
- Decisions in the code (ARCHITECTURE §5.1 note): the constructor takes Registry, EventBus and GameConfig only
  (assets and Random come with B08/B09); `SameEntity` error (an item's script targets its user); `BattleOutcome`
  lives in `GameEvents.h`; of both sides at 0 HP in one step the player wins; flee distance is position to position.
- Content: `trainers/oak_intro` keeps its dialogue and loses `{"type": "battle", "trainer": "oak"}`, which no longer
  loads; nothing references the script. The plan said nothing shipped with `trainer`.
- Fixtures: `battleThenGift` is `battle` (won: "You won!", lost: "You lost...", fled: []) then a potion;
  `badValues` has a `battle` with a bad `lost` dialogue (still 9 errors).
- Behaviour change: none in play (no shipped scene starts a battle until B12).
- Tests: `build-debug\tests\game_tests.exe -ts="BattleDirector,InteractionDirector,GameSession,SessionSchedule,CreatureAISystem,StepRegistry,GameAssets,StateStackPresenter,ItemPickupSystem,ShippedContent"`.
  New: BattleDirector (16 cases, new suite); CreatureAISystem "a combatant does not wander: its velocity and wander
  state are left as they are"; InteractionDirector "the battle step fights the target; Won runs the won list, then the
  script goes on", "Lost runs the lost list, Fled its empty list, and either way the script goes on", "a battle step
  whose target can't battle is skipped, and the script goes on", "a battle that ends because its opponent stopped
  existing runs no list, and the script goes on", "MapLoaded during a battle aborts it and the script: no list runs,
  and the battle can start again", "a request while a battle runs is dropped: the battle is inside a running script";
  GameSession "a battle script runs to the end of its won list when the opponent's HP hits 0" (the plan's *Done
  when*), "the opponent stops wandering while the battle runs, and the player walks freely", "walking more than 6
  tiles from the opponent flees: the fled list (empty), then the script goes on", "a warp entered during a battle is
  ignored: the battle runs inside its script", "a map change aborts the battle and its script, and the session runs
  on"; StepRegistry "battle reads its won, lost and fled lists, and trainer is an unknown key". Changed: SessionSchedule
  order + count (19), StepRegistry "the built-in types parse ...", GameAssets "a broken fixture set lists every
  validation error ...", InteractionDirector "of more than three candidates ..." (and the old "a battle that finishes
  inside startBattle ..." is replaced), the director fixtures of ItemPickupSystem and SessionSchedule. Removed:
  StateStackPresenter "startBattle is a stub that finishes at once and pushes nothing".
- Docs: FORMAT §8.1, §8.3, new §8.6; game-domain (battle §5.3), game-ecs, game-events, game-session, game-state-ui,
  game-content, game-core; asset interactions.md; ARCHITECTURE.md §5.3 and the port row; battle ARCHITECTURE §3.5,
  §5.1; refactor PROGRESS S19 issue (`trainerId` gone).
- In the game: plays as before; no shipped script starts a battle. The log should have no ERROR/FATAL.
- Not verified: ctest and the game were not run (owner); Release not built.
- *Owner:* InteractionDirector "it subscribes on construction and unsubscribes when destroyed" failed: the fixture
  now holds a BattleDirector, which also subscribes to `MapLoaded` (2, then 1 after the reset, not 1 then 0). A test
  I didn't read when adding the battle director to that fixture. Fixed (762d40e); the rest (136 cases) passed.
  *Owner:* tests pass after the fix (Debug).
- Next: B07.

### 2026-12-15 — B05 The `proximity` trigger — done, tests pending
- Changed: `InteractableComponent::Trigger::Proximity` and `Option::radius` (world px); `interactable` reads
  `trigger: "proximity"` with `radius` (tiles, required, > 0; an error on other triggers), converted with the tile
  size at spawn. Proximity needs a collider, which may be solid. `InteractionSystem::requestEntered` is shared by
  `UpdateTouch` and the new `UpdateProximity` (zone = box inflated by the radius, TriggerContact per option, lowest id).
  `ProximityDetect` is scheduled after `TouchDetect`.
- Content: none (B12).
- Behaviour change: none in play.
- Tests: `build-debug\tests\game_tests.exe -ts="InteractionSystem,GameComponents,GameSession,SessionSchedule"`.
  New: InteractionSystem "coming within the radius of a proximity option requests it once, and again only after
  leaving", "a player who starts inside a proximity zone must leave it first", "a proximity option is started neither
  by the key nor by touch, and a press option not by coming near"; GameComponents "a proximity option has its radius
  in tiles, as world px, and may have a solid collider", "radius is required and > 0 for proximity, and only for
  proximity"; GameSession "coming near a proximity interactable starts its script once per entry, and not while a
  script runs". Changed: SessionSchedule "systems are registered in the ARCHITECTURE 5.3 order", GameComponents "an
  interactable needs a known interaction, a known trigger and a collider" (the trigger list).
- Docs: FORMAT §7, §8.2; game-ecs, game-session; ARCHITECTURE.md §5.3.
- In the game: plays as before.
- Not verified: ctest and the game were not run (owner); Release not built.
- *Owner:* SessionSchedule failed: the same case also counts every system (`scheduler.size() == 17`), which I missed
  when adding `ProximityDetect` to its order list. Now 18. The rest passed. *Owner:* tests pass after the fix.
- Next: B06.

### 2026-12-15 — B04 Several interactions in reach: the pick menu — done, tests pending
- Changed: `InteractableComponent` ⚑ is `name`, `options` (interaction id, label, trigger, its own `TriggerContact`)
  and `targetKey`; `interactable` reads the shorthand (one option, `name` allowed) or `{name, options}`.
  `InteractionRequested` ⚑ is `{actor, candidates}` of `InteractionCandidate{target, interactionId, targetKey, label}`
  (`InteractionRequested::one` for one). `InteractionSystem::Update` requests every press option in reach, nearest
  entity first, then option order; `UpdateTouch` one candidate; the per-press INFO logs are gone (asset issue A10).
  `InteractionDirector` drops runnable-less candidates, runs one, or opens `showChoice("", labels + Cancel)` (at most
  3), and is running while it is open; MapLoaded closes it. `StepContext::target()`.
- Decision detail: labels are `"<name>: <label>"`; a missing label falls back to the interaction id and a missing name
  is left out (`"Battle"`, `"Bulbasaur: wild/pet"`), not `"<id>: Battle"`. ARCHITECTURE §5.4 says so now.
- Content: none (B12). Every shipped interactable is the shorthand: one option, so the game runs as before.
- Behaviour change: none in play. The log no longer has `InteractionSystem: E pressed` / `HIT` INFO lines.
- Tests: `build-debug\tests\game_tests.exe -ts="InteractionSystem,InteractionDirector,GameComponents,GameSession,InventoryService,ItemPickupSystem,SceneLibrary,ShippedContent"`.
  New: InteractionSystem "every press option of an entity in reach is a candidate, ...", "candidates of several
  entities in reach come nearest entity first", "each touch option has its own enter rule, ..."; InteractionDirector
  "two candidates open the pick menu with their labels and Cancel, and the picked one runs", "Cancel runs nothing,
  and the next request runs", "completed one-shots are dropped, and a single candidate left runs at once", "a request
  while the pick menu is open is dropped", "of more than three candidates the menu shows the first three, then
  Cancel", "MapLoaded closes the pick menu: a later answer runs nothing", "target() is the target of the candidate
  that runs"; GameComponents "interactable options keep their order, labels and triggers, under one name",
  "interactable options: at least one, each with a known interaction, and not mixed with the shorthand". Changed for
  the new fields: InteractionSystem (5), GameSession (2), InventoryService, GameComponents (2), SceneLibrary,
  ShippedContent (2: each shipped interactable has exactly one option), InteractionDirector and ItemPickupSystem
  (`InteractionRequested::one`).
- Docs: FORMAT §7, §8.2; game-ecs, game-domain, game-events; battle ARCHITECTURE §5.4; asset PROGRESS A10 issue.
- In the game: press E at the banner, the Bulbasaur and the fox: each runs at once as before (no menu).
- Not verified: ctest and the game were not run (owner); Release not built.
- *Owner:* two InteractionSystem cases failed: they had two interactables in reach and still required one candidate.
  Fixed (both are candidates now, nearest or lower id first) and renamed "the nearest overlapping interactable comes
  first, whatever its creation order" and "of equal distances the lower entity id comes first". The rest passed. *Owner:* tests pass after the fix (Debug;
  build-release was older than B03, so its run says nothing until it is rebuilt).
- Next: B05.

### 2026-12-15 — B03 Moves and the motion registry — done, tests pending
- Changed: asset kind `MoveMetadata` (`moves/`, `.move.json`) and `MotionRegistry` (`TypeRegistry<MoveMotion>`,
  `dash`) in `content/metadata`; `GameAssets::registerSections` takes the motion registry like steps and effects
  (null = built-in), and `TestAssets::makeAssets` passes one through. `TypeRegistry` gained `parseEntry`/
  `validateEntry` for one typed object (a move's `motion`). `Species.moves` (1–4, required); `creature.moves`
  (optional, 1–4) replaces them; spawn adds `ecs/battle/MovesetComponent` (4 slots + count).
- Content: `moves/tackle` (normal, physical, 40, cooldown 0.8, dash range 3 speed 14); every species lists `["tackle"]`.
- Behaviour change: none in play (nothing reads moves yet). A species without `moves`, or a move that doesn't parse,
  stops the start.
- Tests: `build-debug\tests\game_tests.exe -ts="Moves,Species,GameComponents,ShippedContent,SceneSpawner,PokemonGame"`
  (ctest names have no suite, so a ctest `-R` on suite names matches nothing; `ctest -R "^game_tests:"` runs them all).
  New: `MoveTests.cpp` ("a move loads with its type, category, power, cooldown and motion, ...", "a species lists its
  moves in slot order", "the motion is read alone: ...", "broken moves and species moves stop the load with every
  problem", "a registry the caller passes reads motions the built-in one doesn't know"); GameComponents "creature
  knows its species' moves, ..." and "creature.moves replaces the species' moves"; ShippedContent "Tackle is a normal
  physical dash, and every creature of both scenes and the player know it in slot 1". Changed: GameComponents "bad
  values are reported at their key" (moves cases). Fixtures: `creatures/moves/` (tackle, ember), every fixture
  species lists moves, `broken/creatures/moves/ember` (the count stays 10), new `broken/moves/`, `custom_motion/`.
- Docs: FORMAT.md (Move kind, species and creature `moves`), game-ecs.md, game-content.md (also the B02 kinds, which
  it had missed).
- In the game: it should play as before; the log should have no ERROR/FATAL.
- Not verified: ctest and the game were not run (owner); Release not built. *Owner:* tests pass.
- Next: B04.

### 2026-12-15 — B02 Types and species; `creature` names a species — done, tests pending
- Changed: asset kinds `TypeInfo` (`types/`) and `Species` (`species/`) in `content/metadata`, registered in
  `GameAssets`; `ecs/battle/` `CreatureComponent`, `StatsComponent`, `WildComponent`, `CreatureStats`;
  `creature.species` is a species id ⚑ and adds stats and HP, new `wild` component; `WildSpawnComponent` deleted.
- Content: five types, three species (bulbasaur, charmander, politoed); `wild_base` has `wild`; the player is a level
  5 Politoed with no `health` override.
- Behaviour change: the player's max HP is 24, not 100 (Politoed at level 5, D56 Q3); a Potion still heals 10. Wild
  creatures get a `HealthComponent` (nothing reads it yet). Ids are file paths without the folder (`"grass"`, not
  `"types/grass"`), as for every other kind (D42); the battle docs' examples were corrected.
- Tests: `ctest --test-dir build-debug --output-on-failure -R "Species|GameComponents|ShippedContent|SceneSpawner|PokemonGame"`.
  New: `SpeciesTests.cpp` (4 cases); GameComponents "creature adds its stats at the level, ...", "health on a creature
  replaces the max HP of its stats, in any order", "wild marks a wild creature". Changed: GameComponents "creature
  rolls a level ..." and "bad values ...", ShippedContent player and Bulbasaur cases, SceneSpawner "entities spawn in
  file order ...". Fixtures `creatures/` and `broken/creatures/`.
- In the game: it should play as before; the log should have no ERROR/FATAL (a broken species would stop the start).
- Not verified: ctest and the game were not run (owner); Release not built. *Owner:* tests pass.
- Next: B03.

### 2026-12-15 — B01 Window size and window → world — done, tests pending
- Changed: `InputManager::WindowSize`/`setWindowSize` (from `Resized`, seeded in `Application`); `windowToWorld` in
  `engine/render/CameraView.h`; tests in `InputManagerTests.cpp` and the new `CameraViewTests.cpp`.
- Behaviour change: none (nothing in the game reads them yet).
- Owner's answers to D56 recorded: Q1–Q4 as recommended; Q5 = keys 1–4 per move slot, Tackle on 1, as rebindable
  `AttackCommand(slot)` (D55). B01 lost its mouse-button part; B10 rewritten for the keys.
- Tests: `ctest --test-dir build-debug --output-on-failure -R "InputManager|windowToWorld"`. New: "InputManager: the
  window size is the given size until a resize event changes it", "InputManager: a resize to a zero side (a minimized
  window) keeps the last size", and the four "windowToWorld: ..." cases.
- Not verified: ctest and the game were not run (owner runs them); Release not built. *Owner:* tests pass.
- Next: B02.

### 2026-12-15 — Plan — done
- Changed: new `docs/05_battle/` (README, ARCHITECTURE, PLAN, PROGRESS); D50–D56 in DECISIONS.md; pointers from
  ARCHITECTURE.md, the asset progress and the `rpg-engine-dev` skill. No code.
- Behaviour change: none.
- Next: B01, after the owner answers D56 for the steps that need it.
