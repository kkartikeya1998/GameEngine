# Actor state plan

Status: **accepted** (owner, 2026-12-17: D89–D100 as recommended). Progress: [PROGRESS.md](PROGRESS.md). Decisions:
[DECISIONS.md](../02_refactor/DECISIONS.md) D89–D117. Branch: `actor_state` (from `height`, `b360fde`). Commits:
`[Actor MNN] <summary>`. ⚑ marks a public API or content format change. The general step rules (definition of done,
sizes) are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md). The review behind this plan is the owner's architecture page
"Actor state architecture" (claude.ai artifact, 2026-12-17); this file is the record.

## Goal

What an actor does is decided in one place per concern, so that new moves, hit reactions, surfing and flying can be
added without touching every system:

- **Action** (behavioural): what it is doing. `Ready` or `UsingMove`, later `Hurt`. Moves stay data (move files,
  `MotionRegistry`, `MoveRunner`); attack types never become states.
- **Locomotion** (behavioural, later): how it traverses the world. `OnFoot`, `Surfing`, `Flying`. It provides a
  profile (passability, speed, whether it may jump, the vertical model, clips); it does no physics.
- **Elevation** (physical, exists): `Grounded | Airborne`, z, the floor, the jump buffer and the landing recovery.
  Kept as it is (D89).
- **Intent** (requests): what the player or the AI asks for this step. One component for both.
- **Rules**: whether an actor may *try* something, from the state above. One pure function.

**Unchanged:** the ECS and its pools, the scheduler and its stages, the event bus, `MotionRegistry`, the
`TypeDispatcher` in `MoveRunner`, the move file format, `VerticalMotion` and the jump's feel (D82, D84), D85's dodge,
the camera's hold on the dash origin (D60), interaction scripts, the dialogue overlay.

## What is there today (checked against the source, 2026-12-17)

- **"Is it attacking"** is the presence of `DashComponent` (`ecs/battle/DashComponent.h`: origin, dir, range, speed,
  reach, windup, phase, travelled, move, hit, clip). It is checked in `MovementSystem.cpp:32` (skip the mover),
  `BattleDirector.cpp:182` (`Busy`), `BattleAISystem.cpp:73` (skip), `MovementAnimationSystem.cpp:73` (play its clip)
  and `SessionSchedule.cpp:176` (the camera holds its origin). `MoveRunner`'s dash handler adds it;
  `MoveMotionSystem` advances it over `collect<DashComponent>()` and removes it (`endDash`), also when the battle ended
  mid-dash (the user has no `CombatantComponent`): the only interruption there is.
- **The air rule** (D85) is in `BattleDirector::useMove` (`BattleError::Airborne`), after the cooldown check. Check
  order there: NotInBattle → Busy → OnCooldown → Airborne → NoSuchMove → NoMotion.
- **Elevation:** only `VerticalMotion::takeOff` and `step` change `ElevationComponent::mode`. `Airborne` holds the
  closed-form arc (z0, v0, t); vertical speed and the jump clip's progress are derived from it. `Flying` is a
  placeholder nothing enters. `ElevationComponent` comes with `creature` (D83) and is re-added by `PlayerCarryOver`.
- **Locomotion:** `Traversal` is a bitmask the entity may use at once (`Map::isPassable` lets Walking|Surfing onto land
  and water together). `MovementCapabilityComponent` comes from content `"traversal"`, which no shipped prefab uses.
  Speed: `FreeMovementComponent` (the player only, `"movement"`), `WanderAIComponent::wanderSpeed` (wanderers),
  `BattleAIComponent::speed` (copied from `wanderSpeed` at battle start). No acceleration.
- **Intent:** the player's input reaches the session as a `PlayerControlComponent` value: `GameSession::tick` merges
  presses into `intent_` (kept until a fixed step has run), which systems get as `ctx.intent`. The
  `PlayerControlComponent` on the player entity is a marker: no source file reads its fields. `MovementSystem` sets
  the player's velocity from the input (`input` non-null means the player) and zeroes a blocked axis; an AI's velocity is
  set by `CreatureAISystem` / `BattleAISystem`, kept when blocked, and those systems write its `MovementStateComponent`
  too. The AI's hop calls `VerticalMotion::takeOff` itself (`takeOffHop`). Attacks already share an intent:
  `CombatantComponent::intent` (`CombatIntent`), written by `BattleAISystem` or copied from the player by
  `battleCommands`, used once by `BattleDirector::useIntent`.
- **Scripts:** a `battle` step keeps its script running for the whole fight (`InteractionDirector::isRunning()`), and
  the player walks during `alert` and `wait` steps. Dialogue and choices push overlays that freeze gameplay.
- **Evolution:** `GameSession::applyForm` applies the form prefab (sprite, animation, collider, health bar) and
  removes nothing, so components added by `creature` survive it.

## The model

```
 Keys + mouse ──GameSession::intent_──┐   CreatureAI ──┐   BattleAI ──┐
                     (PlayerIntent)   ▼                ▼              ▼
                           ActorIntentComponent  (a request; presses cleared every step)
                     move · sprint · jump │                 attack │          interact │
                                          ▼                        ▼                   ▼
                                    MovementSystem          BattleDirector      InteractionSystem
                                          │ asks                   │ asks
                                          ▼                        ▼
                         ActorRules::constraintsOf(actor)  (pure, evaluated where used)
                                          │ if allowed             │ if allowed
                                          ▼                        ▼
            LocomotionComponent    ElevationComponent         ActionComponent ◄── MoveMotionSystem
               (later, M06)       writer: VerticalMotion    writer: ActorAction      (advances, finishes)
                                          │                        │
                                          └──── presentation reads only (animation, camera, shadows, bars)
```

**Invariants**

1. **One writer per state.** `VerticalMotion` changes elevation, `ActorAction` changes action, `LocomotionRules`
   (M06) changes locomotion. Each is tested at its transitions.
2. **An intent is a request, never a result.** No brain writes velocity, z or action state.
3. **A buffer belongs to the acceptor**, because its expiry depends on the acceptor's state: the jump buffer stays in
   `ElevationComponent`, the kept attack (M04) goes in `ActionComponent`. The intent itself lives one step.
4. **Rules are permissions, physics is acceptance.** `ActorRules` says whether an actor may try (it is busy, it is in
   the air); `VerticalMotion` still decides whether the take-off can happen (grounded, recovery).
5. **Rules are pure and computed on use.** No cached constraints component: an action starts and a landing happens in
   the middle of the step, and a cache would be stale for every later system.
6. **Presentation reads, never writes.** Animation and camera are downstream of state.
7. **Plain components.** Variants for states (`ComponentPool` rejects polymorphic types, S27), so a `std::visit` that
   misses a new alternative fails to compile.

**Not in the model:** direction states (facing comes from velocity, `DirectionSystem`); `Talking`/`Interacting`
actions (a script spans a battle, so an exclusive action state would block every fight; a script may later become a
constraint source); generic startup/active/recovery phases (the dash's legs are distance-based, so phases stay per
motion); acceleration; a locomotion variant with one alternative before surfing is planned.

## The fixed step (D96)

Today's order stays; two stages change.

| Order | Stage | Change |
|---|---|---|
| 1 | SpatialIndex | — |
| 2 | **PlayerIntent** | new (M03a): copies `ctx.intent` into the player's `ActorIntentComponent` |
| 3 | PlayerMovement | M01 asks `ActorRules`; M03a: no `input` argument |
| 4 | CreatureAI | M03a: writes intents |
| 5 | BattleAI | M03a/M03b: writes intents |
| 6 | AIMovement | M03a: the same call as the player's |
| 7 | BattleCommands | M02: `ActorAction::start`; M03b: no copy of the press; M04: the kept press |
| 8 | MoveMotion | M02: advances `ActionComponent` |
| 9 | BattleResolve | M05: a hit may interrupt |
| 10 | Direction · VelocityIntegration · ItemPickup · Warp · Interaction/Touch/Proximity · Lifetime | M03b: interact from the intent |
| 11 | ConsumeInputPresses | M03a: also clears every `ActorIntentComponent`'s presses |

Why not "every intent first": the player moves before the AI decides today, so BattleAI aims at where the player is
now and each mover re-indexes before the next collides with it. Why actions start after movement: the flee check
measures both final positions and a dash moves in the step of its press (MoveMotion runs right after). A dash that
starts in step 7 locks movement from the next step, as today.

## Steps

### M01: `ActorRules` over today's data `[S]`

- `ecs/actor/ActorRules.h/.cpp`: `enum class ActionRefusal { None, Busy, Airborne }`,
  `struct ActorConstraints { bool motionDriven; ActionRefusal actionStart; }`,
  `ActorRules::constraintsOf(const Registry &, EntityID)`. Busy wins over Airborne. Underneath it still reads
  `has<DashComponent>` and `ElevationComponent::grounded()`.
- `MovementSystem` returns on `motionDriven` (the dash skip). `BattleDirector::useMove` maps `Busy` and `Airborne` to
  its errors, keeping today's check order (Busy, then the cooldown, then Airborne). `BattleAISystem` skips a
  `motionDriven` combatant.
- Not here: `MovementAnimationSystem` and the camera read the dash's clip and origin; that is presentation reading
  state, not a rule, and it moves in M02. A `jumpAllowed` flag comes with the first action that leaves movement free
  but forbids jumping; today a jump can't be reached while motion-driven.
- Tests: `ActorRulesTests` (a bare entity; dashing; airborne; dashing and airborne → Busy; grounded). The existing
  MovementSystem, BattleDirector and BattleAISystem suites pass unchanged.
- No behaviour change.

### M02: `ActionComponent` replaces `DashComponent` ⚑ `[M–L]`

- `ecs/battle/DashState.h` (renamed from `DashComponent.h`: `DashPhase`, `DashState` without `move` and `clip`).
  `ecs/actor/ActionComponent.h`: `MotionState = std::variant<DashState>`, `Ready`,
  `UsingMove { AssetHandle<MoveMetadata> move; std::string clip; MotionState motion; }`,
  `ActionState = std::variant<Ready, UsingMove>`, `ActionComponent { ActionState state; }`.
- `ecs/actor/ActorAction.h/.cpp` (the only writer): `start(ActionComponent &, UsingMove)` (from `Ready` only; false
  otherwise), `finish(ActionComponent &)`; queries `usingMove(const ActionComponent *)`, `motion<T>(...)`, and
  `homeOf(...)` (the position the motion returns to: the dash's origin, for the camera).
- `ActorRules`: `motionDriven` comes from `locksOf(const DashState &)`, through `std::visit` over the motion; Busy
  from any `UsingMove`.
- The `creature` spawn adds `ActionComponent` (next to `ElevationComponent`, `GameComponents.cpp`), and so does
  `PlayerCarryOver` (not carried: the player arrives Ready).
- `MoveRunner` becomes `TypeDispatcher<MoveMotion, std::optional<MotionState>, const MoveStart &, const Registry &>`:
  a handler builds the state and adds nothing. `BattleDirector::useMove` commits it with `ActorAction::start`; a user
  without an `ActionComponent` is refused (`BattleError::CannotAct`), never given one. Its re-lookup of the combatant
  after `begin` goes (nothing is added any more).
- `MoveMotionSystem` iterates `each<ActionComponent>` (it adds and removes nothing now) and `get_if<DashState>`;
  `endDash` ends with `ActorAction::finish`. `MovementAnimationSystem` plays `UsingMove::clip`; the camera uses
  `homeOf`.
- Docs: `game-battle.md`, `game-ecs.md`, `game-domain.md`, ARCHITECTURE §5.3 rows.
- Tests: `ActorActionTests` (start only from Ready, finish, the queries, `homeOf`). Migrated: `MoveMotionSystemTests`,
  `BattleDirectorTests`, `BattleAISystemTests`, `MovementAnimationSystemTests`, `GameSessionTests`,
  `SessionScheduleTests` (about 45 references). `GameComponentsTests`: `creature` adds a Ready `ActionComponent`.
- No behaviour change.

### M03a: The intent for move, sprint and jump ⚑ `[M]`

- `ecs/actor/ActorIntentComponent.h`: `move` (a direction, length ≤ 1), `sprint`, `jump`. Added by `addMotion` in
  `GameComponents.cpp` (every entity that `"movement"` or `"wander"` makes a mover; D94).
- The `wander` spawn also adds `FreeMovementComponent{speed, 1}` (D97); `WanderAIComponent::wanderSpeed` and
  `BattleAIComponent::speed` go. A prefab with both `movement` and `wander` is a load error.
- `MovementSystem::update(registry, id, navigation, jump, dt)`: no `input`. Every mover's velocity comes from its intent
  × its speed (sprint × the multiplier); a blocked axis is zeroed for everyone; every mover's gait is written here.
  Without an intent or a `FreeMovementComponent` it does nothing (as without one today).
- The new `PlayerIntent` stage copies `ctx.intent` (move, sprint, jump) to the player. `ConsumeInputPresses` clears
  `jump` on every intent.
- `CreatureAISystem` writes `move` (the unit direction to its target, or zero) and, for a hop, `jump` (still only when
  grounded and out of recovery, so the press is taken at once); `takeOffHop` and the `MovementStateComponent` writes
  go. `BattleAISystem`'s walk and stand write `move`.
- Removes the skill's pitfall "MovementSystem treats input non-null as the player".
- Behaviour change (D98): a blocked AI's velocity is zeroed on the blocked axis, so against a wall it faces along the
  free axis and plays idle instead of walking in place.
- Docs: `game-ecs.md`, `game-session.md`, ARCHITECTURE §5.3, FORMAT `wander` row (its speed is the mover's speed).
- Tests: MovementSystem (an AI and the player through one path; a blocked AI stops on that axis), CreatureAISystem
  (asserts intents, not velocities; a hop requests a jump and is airborne after AIMovement), BattleAISystem,
  SessionSchedule (the new stage), GameComponents (`wander` adds the intent and the speed; the conflict error),
  ShippedContent.

### M03b: The intent for attack and interact `[S–M]`

- `ActorIntentComponent` gets `std::optional<AttackRequest{slot, aim}> attack` and `interact`. `PlayerIntent` copies
  them; `BattleAISystem` writes `attack`; `BattleDirector::useIntent` reads and clears it. `CombatIntent`,
  `CombatantComponent::intent` and the copy in `battleCommands` go. `InteractionSystem::update` reads the player's
  intent.
- `GameSession::tick` takes the intent type; `PlayerControlComponent` becomes an empty marker (`"playerControl"`
  keeps its meaning: this entity takes the player's input).
- Docs: `game-battle.md`, `game-state-ui.md`, `game-session.md`, FORMAT `playerControl` row.
- Tests: BattleDirector, BattleAISystem, InteractionSystem, GameplayBindings, GameComponents.
- No behaviour change.

### M04: The kept attack press ⚑ `[S–M]`

- `ActionComponent::kept`: `std::optional<KeptAttack{slot, aim, left}>`, written only through `ActorAction`.
- `BattleDirector`: a press refused for `Busy`, `OnCooldown` or `Airborne` is kept for `battle.attackBuffer` s
  (`game.json`, > 0; 0.25 proposed, D99) with its press-time aim; a newer press replaces it; it runs down each step and
  is tried after the step's fresh intent; any other refusal drops it; the battle's end clears it.
- Docs: FORMAT (`game.json` `battle`), `game-battle.md`.
- Tests: kept while busy and fired when the dash ends; kept through the cooldown; kept in the air and fired on
  landing; dropped after the buffer; replaced by a newer press; cleared at the battle's end.
- Behaviour change (intended): an early press is no longer lost.

#### M04 timing (settled with the owner, D99)

Numbers are the shipped Tackle (`moves/tackle`: windup 0.35 s, a rush of 1 tile out and back at 14 tiles/s, about
0.07 s each way, cooldown 0.8 s), a fixed step of 1/60 s (about 16.7 ms), the jump's `airTime` 0.55 s and
`attackBuffer` 0.25 s (`game.json` `battle`, D99). A kept press is tried in every step until 0.25 s after its own press (about 15
steps); a refusal doesn't restart its time.

Where it happens in one fixed step:

```
PlayerIntent     the step's fresh press, if any, is copied to the player's intent
PlayerMovement   a jump lands here: a press kept for Airborne can fire in the landing step
BattleAI         the opponent's press
BattleCommands   BattleDirector::update
                   1. cooldowns -dt (a move is ready in the step its cooldown reaches 0)
                   2. the end checks (no move starts in the step a battle ends; the end clears the kept press)
                   3. each side: a fresh press replaces the kept one, then the kept one is tried:
                      it fires -> cleared
                      Busy, OnCooldown or Airborne -> kept, its time -dt, dropped when it runs out
                      any other refusal (NoSuchMove, CannotAct, NoMotion, NotInBattle) -> dropped
MoveMotion       a dash advances; back at its origin the action ends: a press kept for Busy can fire from the next step
```

Legend: `P` press, `k` kept (tried each step), `*` fires, `X` dropped, `-` replaced; `w` windup, `>` out, `<` back,
`c` cooldown, `^` in the air. One character is 20 ms.

```
A. Pressed mid-dash (Busy): the cooldown outlasts the dash, so the press runs out
              0    100  200  300  400  500  600  700  800  900  1000
              |....|....|....|....|....|....|....|....|....|....|
action        wwwwwwwwwwwwwwwwww>>><<<
cooldown      cccccccccccccccccccccccccccccccccccccccc
press         P              PkkkkkkkkkkkkX
              P at 0 starts Tackle. P at 300: Busy, kept. From ~500 the dash is over but the
              cooldown refuses it; at 550 its 0.25 s are up and it is dropped (X). Nothing fires.

B. Pressed during the cooldown: fires in the step the cooldown ends
              0    100  200  300  400  500  600  700  800  900  1000
              |....|....|....|....|....|....|....|....|....|....|
action        wwwwwwwwwwwwwwwwww>>><<<                wwwwwwwwww
cooldown      cccccccccccccccccccccccccccccccccccccccccccccccccc
press         P                               Pkkkkkkk*
              P at 650: OnCooldown, kept until 900. The cooldown reaches 0 at 800: the kept
              press is tried and fires (*), with the aim it had at 650. Today it is lost.

C. Pressed in the air: fires in the landing step, if the landing comes within 0.25 s
              0    100  200  300  400  500  600  700  800  900  1000
              |....|....|....|....|....|....|....|....|....|....|
elevation     ^^^^^^^^^^^^^^^^^^^^^^^^^^^^
press 1                           Pkkkkkkk*
press 2               PkkkkkkkkkkkX
              A jump at 0 lands at 550 (airTime 0.55 s). Press 1 at 400: Airborne, kept; the
              landing step lands it in PlayerMovement, before BattleCommands, so it fires at 550.
              Press 2 at 150 runs out at 400, still in the air: dropped.

D. A newer press replaces the kept one: at most one is held, so a press never fires twice
              0    100  200  300  400  500  600  700  800  900  1000
              |....|....|....|....|....|....|....|....|....|....|
cooldown      cccccccccccccccccccccccccccccccccccccccc
slot 0                                      Pkkkk-
slot 1                                           Pkkkk*
              Slot 0 pressed at 600 is kept; slot 1 pressed at 700 replaces it (-), with its
              own aim and its own 0.25 s, and fires at 800. Slot 0 never fires.
```

So for Tackle, a press during the dash never fires (A): the cooldown ends about 0.3 s after the dash, more than the
buffer. The press that counts is the one made in the last 0.25 s of the cooldown (B). "Fired when the dash ends" needs
a move whose cooldown ends before its dash does; the test uses one.

### M05: Hurt and interruption (D101–D108)

Detailed 2026-12-17 from the outline and settled with the owner (D101–D108 as recommended, with `hurtTime` 0.2 s).
Split: M05a (the interruption, no format change), then M05b (Hurt, ⚑ `game.json`). The interrupt policy on the move
waits for a move that needs one (D102).

What is there today (checked against the source, 2026-12-17):

- The only interruption is the battle's end mid-dash: `BattleDirector::release` removes `CombatantComponent`, and
  `MoveMotionSystem` sees no combatant in the *next* `MoveMotion` and calls `endDash` (snap to the origin, re-index,
  `ActorAction::finish`). A battle that ends in `BattleCommands` (flee, HP checks) is snapped in the same step, as
  `MoveMotion` comes after; one that ends in `BattleResolve` (a faint) a step later.
- `MovementSystem` returns on `motionDriven` *before* `VerticalMotion::step`: a motion-driven actor's z waits. Harmless
  for the dash (a dasher is grounded), but an actor hit in the air would hang there if Hurt were motion-driven.
- A dash can hit an airborne target: the hit span is `[z, z + reach]` from the dasher's floor (D85) and creatures'
  colliders are unbounded above (D86), so a target below `reach` (0.25 tile: the first and last ~80 ms of a 0.5-tile
  jump) is hit.
- `BattleAISystem` presses on cooldown + 0..500 ms jitter (D54); its think timer runs only while the cooldown is 0.
- Every PMD set has a non-looping `hurt` clip (2 + 8 sixtieths, about 0.17 s); `animations/fox` has none.
- Only `BattleDirector::resolveHits` → `apply` damages (D51); `apply` publishes `CombatantDamaged`, then on 0 HP
  `CombatantFainted` and `finish`.

#### M05a: The interruption `[S]`

- `ecs/actor/ActionComponent.h`: `enum class InterruptReason : std::uint8_t { BattleEnded, Hit }` (Hit is first used in
  M05b).
- `ActorAction::interrupt(ActionComponent &, InterruptReason) -> std::optional<Vec2f>`: ends a `UsingMove` (→ Ready)
  and returns where its motion leaves the actor; from Ready, nothing (none). The kept press is not touched (`release`
  drops it, as now). Each motion decides through an overload, as `locksOf` does: `restOf(const DashState &,
  InterruptReason)` → the origin, for both reasons (D103). A motion without one doesn't compile.
- `BattleDirector::release` calls `interrupt(id, BattleEnded)` (a private helper: `ActorAction::interrupt`, then the
  position set to the returned point and `stop`), so the dasher is at its origin in the step the battle ends (D104).
- The session's battle-stage wrapper (`forgetDestroyedCombatants` in `SessionSchedule.cpp`, renamed
  `afterCombatantsStep`) also re-indexes the combatants it collected that are still alive: an interrupt may have
  moved them, and the director has no `SpatialIndex`.
- `MoveMotionSystem`'s no-combatant path stays as a fallback and ends through the same `ActorAction::interrupt`
  (unreachable from the director now; a test builds it by hand).
- Behaviour change (D104): a battle that ends by a hit (a faint) snaps the dasher in that step, not the next. The
  stages after `BattleResolve` (`Warp`, `ItemPickup`, interaction) see it at its origin, not mid-rush, and it can walk
  from the next step. A battle that ends in `BattleCommands` is unchanged.
- Docs: `game-battle.md`, `game-ecs.md`, ARCHITECTURE §5.3 (`BattleResolve`).
- Tests: ActorAction (interrupt from UsingMove → Ready, returns the origin; from Ready → none; the kept press stays);
  BattleDirector (a faint mid-dash leaves the dasher at its origin and Ready right after `resolveHits`, with no
  `MoveMotion` step; a flee mid-dash the same); MoveMotionSystem (the no-combatant fallback still snaps);
  SessionSchedule (after a faint in `BattleResolve` the dasher is at its origin and indexed there in the same step).

#### M05b: Hurt ⚑ `[M]`

- `struct Hurt { float left; }`; `ActionState = std::variant<Ready, UsingMove, Hurt>` (a new alternative at the end:
  the tests' positional `ActionComponent{...}` keep their meaning). No knockback (D101).
- `ActorAction::hurt(ActionComponent &, float seconds) -> std::optional<Vec2f>`: `interrupt(Hit)` if it uses a move,
  then `Hurt{seconds}` (from Hurt it restarts). `ActorAction::recover(ActionComponent &, float dt)`: `left` −dt, Ready
  at 0. `homeOf(Hurt)` is none.
- `game.json` `battle.hurtTime` (seconds, > 0, default 0.2; D101) → `BattleTuning::hurtTime` (last) →
  `GameConfig::battle.hurtTime`.
- `BattleDirector::apply`: after `CombatantDamaged`, a target left with HP is hurt (`hurt`, placed, `stop`); a
  target at 0 HP faints and is not hurt (the end interrupts it, D104). A move interrupted by a hit gives its cooldown
  back (D107). Hits of one step are simultaneous: every one is applied, so a trade hurts both (D106).
- `BattleDirector::update` runs down Hurt with the cooldowns (`recover`), before the end checks and the presses: a
  press kept for Hurt fires in the step Hurt ends.
- `ActorRules`: `ActorConstraints::moveLocked` (new, D105): its move and jump requests are ignored, its z still falls.
  Hurt is `moveLocked`, not `motionDriven`. `ActionRefusal::Hurt`; Busy and Hurt can't both hold (one action), Hurt
  wins over Airborne.
- `MovementSystem`: on `moveLocked`, velocity 0, no take-off, `VerticalMotion::step` as usual, gait Idle.
  `BattleAISystem` skips a `moveLocked` combatant as a `motionDriven` one (it neither walks nor presses).
- `BattleError::Hurt`; `useMove` order NotInBattle → CannotAct → Busy → Hurt → OnCooldown → Airborne → NoSuchMove →
  NoMotion; `isMomentary` includes Hurt (the press is kept, D99).
- `MovementAnimationSystem`: Hurt plays `hurt` once (not restarted while it lasts), or `idle` if the set has none
  (D108). The camera follows the position (`homeOf` none), which is where it already held.
- Docs: FORMAT (`game.json` `battle.hurtTime`), `game-battle.md`, `game-ecs.md`, `game-domain.md`, ARCHITECTURE §5.3
  (`BattleCommands`, `BattleResolve`) and a §9 row for M05.
- Tests: ActorAction (hurt from Ready, from UsingMove (the origin returned), from Hurt (restarts); recover ends Ready;
  the kept press survives); ActorRules (Hurt: moveLocked, not motionDriven, `ActionRefusal::Hurt`; Hurt in the air →
  Hurt); MovementSystem (moveLocked: no walk, no take-off, an airborne one falls and lands, Idle); BattleAISystem (a
  hurt opponent neither walks nor presses); BattleDirector (a hit hurts either side for `hurtTime`; a hit in the
  windup ends the dash at the origin with its cooldown back; a trade hurts both; a faint is not hurt; `useMove` while
  hurt → `Hurt`; a press while hurt is kept and fires when Hurt ends; the battle's end leaves Ready);
  MovementAnimationSystem (the hurt clip, once; idle without one); ContentManifestLoader (`hurtTime` default, set,
  ≤ 0 an error); SessionSchedule (Hurt runs down in `BattleCommands`; a hit in `BattleResolve` locks movement from the
  next step); GameSession (an exchange: the opponent's Tackle hurts the player, who stands for `hurtTime`, then walks
  and attacks).
- Behaviour change (intended): a hit stops its target for `hurtTime` and cancels the move it was using.

#### M05 timing (settled with the owner, D101, D105–D107)

The numbers of *M04 timing*: Tackle (windup 0.35 s, out and back about 0.06 s each to a contact, cooldown 0.8 s), a
fixed step of 1/60 s, `attackBuffer` 0.25 s, the jump 0.5 tile high over 0.55 s, and `hurtTime` 0.2 s (D101).
Legend as there, plus `H` hurt. One character is 20 ms.

Where it happens in one fixed step (M05b):

```
PlayerMovement   moveLocked: no walk, no take-off; z still steps (a hurt actor in the air falls and lands)
BattleAI         skips a hurt opponent: no walk, no press
BattleCommands   1. cooldowns and Hurt -dt (Hurt at 0 -> Ready)
                 2. the end checks
                 3. the presses: a press kept for Hurt fires in the step Hurt ends
MoveMotion       a dash advances and appends its hits
BattleResolve    each hit: damage; 0 HP -> faint, the battle ends (interrupt(BattleEnded): snap, Ready);
                 else hurt (interrupt(Hit): a dash snaps to its origin, its cooldown back; Hurt{hurtTime})
                 the session re-indexes the combatants
```

```
E1. A counter in the windup, the cooldown kept (rejected): the first mover stays first
              0    100  200  300  400  500  600  700  800  900  1000 1100 1200 1300 1400
              |....|....|....|....|....|....|....|....|....|....|....|....|....|....|
A action      wwwwwwwwwwwwwwwwww>>><<<                wwwwwwwwwwwwwwwwww>>><<<
A cooldown    cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc
B action           wwwwwwwwwwwwwwwHHHHHHHHHH               wwwwwwwwwwwwwwwHHHHHHHHHH
B cooldown         ccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc
              A starts at 0, B at 100. A's rush hits B in its tell at 400: B is hurt to 600, but its
              cooldown runs to 900, A's to 800. A starts again at 800 and hits B's next tell at 1200.
              B gets out only by a jump at A's tell (D85), and the opponent never jumps: against
              the AI this is a lock.

E2. The same, the cooldown given back (D107): the hurt side gets the next chance
              0    100  200  300  400  500  600  700  800  900  1000 1100 1200 1300 1400
              |....|....|....|....|....|....|....|....|....|....|....|....|....|....|
A action      wwwwwwwwwwwwwwwwww>>><<<                wwwwwwwwwwwHHHHHHHHHH
A cooldown    ccccccccccccccccccccccccccccccccccccccccccccccccccc
B action           wwwwwwwwwwwwwwwHHHHHHHHHHwwwwwwwwwwwwwwwwww>>><<<
B cooldown         ccccccccccccccc          cccccccccccccccccccccccccccccccccccccccc
              B's interrupted Tackle gives its cooldown back at 400. Free at 600, B starts at once
              (the player's kept press; the AI after its 0..500 ms jitter) and hits A's tell at
              1020; A gets its cooldown back. Who goes first next is a race, not a lock.

F. Hit in the air: the arc goes on (D105)
              0    100  200  300  400  500  600  700  800  900  1000
              |....|....|....|....|....|....|....|....|....|....|
A action      wwwwwwwwwwwwwwwwww>>><<<
B elevation                    ^^^^^^^^^^^^^^^^^^^^^^^^^^^^
B action                          HHHHHHHHHH
motionDriven                   ^^^==========^^^^^^^^^^^^^^^^^^^^
              B jumps at 340, too late: at 400 it is still below the reach and is hit. moveLocked:
              it falls on, can't steer while hurt, steers again from 600, lands at 890. Were Hurt
              motionDriven, MovementSystem would skip VerticalMotion::step and B would hang (=).

G. A press while hurt: kept, it fires when Hurt ends (D105)
              0    100  200  300  400  500  600  700  800  900  1000
              |....|....|....|....|....|....|....|....|....|....|
B action                          HHHHHHHHHH
press 1                            Pkkkkkkkk*
press 2                      PkkkkkkkkkkkX
              Hurt 400-600. Press 1 at 420: refused (Hurt), kept; Hurt ends at 600 in BattleCommands
              and the press fires in that step (its cooldown is back, D107). As Hurt (0.2 s) is
              shorter than the buffer (0.25 s), every press made while hurt lasts to its end. Press 2,
              made at 300 before the hit, keeps its own time and runs out at 550: dropped.

H. The battle's end through interrupt (M05a, D104)
              step N                                        step N+1
today         MoveMotion: hit . BattleResolve: faint, end   PlayerMovement: skipped (UsingMove)
              (release) . Warp, pickups: dasher mid-rush    MoveMotion: no combatant -> snap, Ready
M05a          MoveMotion: hit . BattleResolve: faint, end   PlayerMovement: walks
              (release -> interrupt: snap, Ready) .
              the session re-indexes . Warp: at its origin
```

### M06: Locomotion, flying's part (D109) ⚑ `[S–M]`

Detailed 2026-12-17 for flying (the first flyer is a wild Pokemon, not the player). Surfing stays out: no `Surfing`
alternative until surfing is taken up (*Not in the model*: no one-alternative variant before its feature is planned;
flying is planned now, so M06's `OnFoot`-only variant gets `Flying` in M07a of the same session).

What is there today (checked against the source, 2026-12-17):

- `MovementCapabilityComponent { Traversal flags }` comes from content `"traversal": {"modes": [...]}`, which no shipped
  prefab uses. Three readers: `MovementSystem` (`isPassable` of each axis), `MoveMotionSystem`'s `isFree` (the dash)
  and `FreeSpot::settle` (an evolution's move-out); without one, `Walking`.
- `Map::isPassable` (tested in `MapTests`, `SessionNavigationTests`): walls block every mode; water needs `Surfing` or
  `Flying`; any other tile needs one of the tile's flags, which are `Walking` on every tile (no loader sets them). So
  `Traversal::Flying` alone cannot cross ground; `Walking | Flying` crosses ground and water.
- The clips movement plays are fixed in `MovementAnimationSystem::clipNameFor` (`idle`, `walk`, `run`).

Scope:

- `ecs/movement/LocomotionComponent.h`: `struct OnFoot {}`, `using LocomotionMode = std::variant<OnFoot>`,
  `struct LocomotionComponent { LocomotionMode mode; }`. `addMotion` (`GameComponents.cpp`) adds it to every mover,
  OnFoot (D94's reasoning: it is what `MovementSystem` moves by). Runtime only in M06; M07a gives it a content key.
- `ecs/movement/LocomotionRules.h/.cpp`: `enum class VerticalModel : std::uint8_t { Ballistic }` (Hover in M07a),
  `struct LocomotionClips { const char *idle, *walk, *run; }`,
  `struct LocomotionProfile { Traversal passable; bool jumpAllowed; VerticalModel vertical; LocomotionClips clips; }`;
  `LocomotionRules::profileOf(const LocomotionMode &)` (one overload per alternative through `std::visit`, so a new mode
  without a profile doesn't compile) and `profileOf(const Registry &, EntityID)` (OnFoot without a component).
  OnFoot: `Walking`, jump allowed, Ballistic, `idle`/`walk`/`run`. No speed scale: nothing differs in speed until
  surfing (D93's rule: a field comes with its first source). No writer function yet: M07b's take-off and landing
  bring `LocomotionRules::request`, the only writer (D92, D110).
- Readers switch to `profile.passable`: `MovementSystem`, `MoveMotionSystem::isFree` (via `advanceOut`),
  `FreeSpot::settle`. `MovementAnimationSystem` plays `profile.clips`.
- `MovementCapabilityComponent`, `TraversalDef` and the `"traversal"` key go (⚑ FORMAT §7): the profile is the one
  source of what an actor may cross. `Traversal` stays the tiles' vocabulary. The unlock (the modes an actor may
  enter) comes back with the first transition.
- Docs: FORMAT §7 (`traversal` row removed), `game-ecs.md`, ARCHITECTURE §9 row.
- Tests: new `LocomotionRulesTests` (OnFoot's profile; no component is OnFoot); GameComponents (`movement` and
  `wander` add an OnFoot `LocomotionComponent`; the `traversal` cases go; `"traversal"` is now an unknown key);
  FreeSpot (`settle` walks by the profile; its flier case moves to M07a); MovementSystem, MoveMotionSystem and
  MovementAnimationSystem pass unchanged.
- No behaviour change for shipped content (no prefab uses `traversal`).

### M07: Flying (D110–D117)

Settled with the owner 2026-12-17: D109–D117 as recommended, except D110: take-off and landing now (not "always
flying"). Split: M07a (the hover model and a flying mode, ⚑ `game.json` `flight` and prefab `locomotion`), M07b
(take-off and landing), M07c (a flyer in a battle), M07d (Spearow, Fearow and the flock in viridian_forest, ⚑ the
importer's `hover` clip).

What is there today (checked against the source, 2026-12-17):

- `ElevationMode = variant<Grounded, Airborne, Flying>`; `Flying` is entered by nothing, and `VerticalMotion::step`
  returns on it (`VerticalMotionTests` "Flying is left alone"). Only `VerticalMotion` writes elevation (D92).
- `ActorRules::constraintsOf`: `motionDriven`, `moveLocked`, `actionStart` (None, Busy, Hurt, Airborne); Airborne is
  `!elevation->grounded()`. No `jumpAllowed`. `MovementSystem` takes off unless `moveLocked`; `CreatureAISystem`'s
  `canHop` checks grounded and recovery only.
- Every creature's collider has no height (D86): its span is `[z, +inf)`, so it blocks a body at any height; finite
  tops are the low rocks and the low fence.
- The dash's hit span is `[z, z + reach]` from the dasher's z (D85; Tackle 0.25 tile), and `advanceOut` assumes the
  dasher is grounded. A target is hit when its span overlaps.
- Shadows (D87): at the floor under the entity, `1 − 0.5·clamp(height / jump.height)` of its width. Sprites and the
  health bar are drawn raised by z; draw depth is `max(position + sortOffset, floor depth + 1)` (H04).
- Proximity triggers, warps and pickups compare footprints only (D88).
- PMD Spearow's `Idle` and `Walk` stand and hop on the ground; its `Hover` flaps in place. Fearow's `Idle`, `Walk` and
  `Hover` all flap. `import_pokemon.py` imports neither's `Hover`.

#### M07a: Flying and the hover model ⚑ `[M]`

- `LocomotionMode = std::variant<OnFoot, Flying>`, `Flying { bool landing; }` (landing from M07b);
  `enum class LocomotionKind { OnFoot, Flying }` names a mode in content and requests. `LocomotionComponent` gains
  `modes` (the kinds it may enter: the unlock, D110). Prefab key `"locomotion": {"mode": "onFoot" | "flying",
  "modes": [...]}` (absent: onFoot only; `modes` defaults to `[mode]` and must include it; needs `movement` or
  `wander`, else a load error), read by `addMotion` through `ctx.def<LocomotionDef>()`. Flying's profile: passable `Walking | Flying` (ground and water, never walls; `Map` unchanged), jump not
  allowed, `VerticalModel::Hover`, clips `hover`/`hover`/`hover` (D112, D113, D115).
- `ElevationMode`: `Flying` becomes `Hovering { float base; float t; }` (D111): physical state, written only by
  `VerticalMotion`. `VerticalMotion::Hover { height, battleHeight, ease, bob, bobPeriod }` in world px, s and 1/s, from
  `game.json` `"flight"` (tiles and seconds; `ContentManifest::flight` → `GameConfig::flight`, each a new last member).
  `VerticalMotion::hover(elevation, hover, aboveFloor, floor, dt)`: from Grounded or Airborne it becomes Hovering
  from its z (the jump buffer and recovery cleared); `base` eases to `floor.z + aboveFloor`
  (`base += (goal − base)·(1 − e^(−ease·dt))`); `z = max(floor.z, base + bob·sin(2π·t / bobPeriod))`. `step` on a
  Hovering actor (a Ballistic profile, reached by no shipped content) starts a fall from its z.
- `MovementSystem`: z by the profile's model (`step` or `hover`, at `hover.height`); a take-off only when
  `constraints.jumpAllowed`.
- `ActorConstraints::jumpAllowed` (D113, D93's first source): false when motion-driven, move-locked or the profile
  forbids it. `CreatureAISystem::canHop` asks it, so a flyer's hop roll idles again (as an actor that can't hop today).
- `MovementAnimationSystem`: the profile's clip for the gait, or the OnFoot clip if the set has none (a set without
  `hover` flies with `idle`/`walk`/`run`).
- Docs: FORMAT §2 (`game.json` `flight`) and §7 (`locomotion` row), `game-ecs.md`, `game-core.md`, ARCHITECTURE §5.3
  (`PlayerMovement`/`AIMovement`) and a §9 row; D89's last sentence superseded by D111.
- Tests: VerticalMotion (hover eases from the ground to the height, bobs within ±bob, follows a top below it, never
  below the floor; from Airborne it takes over; `step` on Hovering falls; "Flying is left alone" goes), LocomotionRules
  (Flying's profile), ActorRules (`jumpAllowed`: OnFoot yes, Flying no, hurt or dashing no), MovementSystem (a flyer
  rises and holds, crosses water, passes over a low top and is blocked by an unbounded box, a jump press does nothing),
  CreatureAISystem (a flyer never hops), MovementAnimationSystem (Flying plays `hover`; without one, `idle`/`walk`),
  GameComponents (`locomotion` flying, onFoot, an unknown mode, without a mover), ContentManifestLoader (`flight`
  default, set, errors), FreeSpot (the flier case back, by its profile).
- Behaviour change: none for shipped content (nothing flies until M07c).

#### M07b: Take-off and landing `[M]`

- `ActorIntentComponent::locomotion`: `std::optional<LocomotionKind>`, a one-step request (cleared by
  `clearPresses`, D95). No brain writes the mode.
- `LocomotionRules` (the only writer, D92): `request(component, kind, grounded)` → whether it was taken: a kind not in
  `modes` is refused; OnFoot → Flying only when grounded (not mid-jump), then `Flying{}`; Flying → OnFoot becomes
  `Flying{landing = true}`; Flying{landing} → Flying cancels the landing. `touchDown(component)`: a landing Flying →
  OnFoot.
- `MovementSystem`, before the take-off: a request is tried unless motion-driven or move-locked; a landing is refused
  where a walker couldn't stand (`isPassable` of the footprint with OnFoot's `passable`: not over water).
  `VerticalMotion::hover` with `aboveFloor` 0 (a landing) eases down without the bob and touches down within 1 world px
  of the floor: Grounded at the floor's z (no recovery), returns true; `MovementSystem` then calls `touchDown`.
  A take-off from the ground is Grounded → Hovering from z: it rises.
- `CreatureAISystem`: a creature whose `modes` has both kinds, at the end of an idle, asks for the other mode with a
  chance of 1 in `MODE_CHANGE_CHANCE_DENOMINATOR` (4), then idles again for `IDLE_TIMER_MIN`; else as today (hop or
  move). Only two-mode creatures roll, so every other wanderer's random sequence is unchanged. A landed Spearow walks
  and hops as any walker (its `Walk` is a hop on the ground).
- Docs: `game-ecs.md`, ARCHITECTURE §5.3 (`CreatureAI`, `AIMovement`), FORMAT `locomotion`.
- Tests: LocomotionRules (each request and refusal, touchDown), VerticalMotion (a landing eases down without the bob
  and touches down; from the ground a hover rises), MovementSystem (a land request: down, then OnFoot and Grounded;
  refused over water; a take-off request: only grounded, then rises; ignored mid-dash or hurt; a kind not in `modes`
  ignored), CreatureAISystem (a two-mode flyer lands and takes off by the roll; a one-mode one never asks).
- Behaviour change: none for shipped content.

#### M07c: A flyer in a battle `[S]`

- `LocomotionRules::hoverHeightOf(registry, id, hover)`: a landing flyer 0, a combatant flyer
  `flight.battleHeight` (0.1 tile, inside Tackle's reach), others `flight.height` (0.75) (D114). `MovementSystem`
  passes it to `hover`. A flyer that landed fights on foot (its brain doesn't run in a battle, D114).
- `ActorRules`: `actionStart = Airborne` only for a ballistic `Airborne`; a hoverer may start a move. The dash keeps
  its z (motion-driven: `MovementSystem` skips it, so the hover pauses), and its hit span is `[z, z + reach]` from its
  hover z (`advanceOut`'s comment corrected). A hurt flyer hovers on (moveLocked steps z, D105).
- `ShippedContentTests`: `flight.battleHeight + flight.bob` is below every dash's `reach` (so every move can hit a
  flyer in a battle); `flight.height − flight.bob` is above `jump.height` (out of a fight it is over every jumper).
- Docs: `game-battle.md`, ARCHITECTURE §5.3 (`BattleCommands`: Airborne is ballistic only), FORMAT `flight`.
- Tests: ActorRules (Hovering: may start a move), MovementSystem (a combatant flyer eases down to the battle height,
  back up after), BattleDirector (a flyer uses Tackle while hovering; the player's Tackle hits a flyer at the battle
  height and misses one at cruise height), SessionSchedule (the battle starts: the flyer is within the reach after
  0.3 s).
- Behaviour change: none for shipped content (still nothing flies).

#### M07d: Spearow, Fearow and the flock ⚑ `[S]`

- `import_pokemon.py`: `Hover` → clip `hover` (looping; its offset puts its feet on Idle's). Only Spearow and Fearow
  have one, so no shipped set changes.
- Run the importer: `animations/spearow|fearow`, `prefabs/forms/…`, `prefabs/pokemon/…`, species stubs, filled in
  (D117): Spearow normal/flying, base 40/60/30/31/31/70, baseExp 52, mediumFast; Fearow normal/flying, base
  65/90/65/61/61/100, baseExp 155, mediumFast; both `["tackle"]`. No evolution (wild only).
- The flock: wild prefabs can't be hand-edited, so the map placements set `locomotion` (`mode` flying, `modes`
  flying and onFoot: they land and take off). viridian_forest:
  four Spearow (`wild_ambush`, proximity radius 1.25, levels [3, 5]) in the north-east, each held to the same block of
  tiles by `wander.allowedTiles`; one Fearow (`wild_battle`, levels [6, 8]) in the north-west. Re-run `import_tiled.py`.
- Docs: FORMAT §5.1 (the `hover` clip), the add-a-Pokemon recipe (a flyer's placement), PROGRESS.
- Tests: ShippedContent (the two species' types and stats; viridian_forest's flyers fly and start in open ground);
  `import_pokemon.py --check` and `import_tiled.py --check` pass.
- Behaviour change (intended): viridian_forest has five flying wild Pokemon.

#### M07 heights and timing (D111, D114)

Numbers: `tileSize` 128 world px, the jump 0.5 tile over 0.55 s, Tackle's `reach` 0.25 and `windup` 0.35 s, and the
proposed `flight`: `height` 0.75, `battleHeight` 0.1, `bob` 0.04 (tiles), `bobPeriod` 1.2 s, `ease` 6 /s.

```
Heights above the floor (tiles)        out of a battle              in a battle
 0.79 ┤                                ┐ flyer 0.75 ± 0.04:
 0.75 ┤  ~~~F~~~                       ┘ above every jump and reach
 0.50 ┤  player's jump apex (0.5)
 0.39 ┤                                                              ┐ the flyer's own Tackle reaches
      │                                                              │ [z, z + 0.25]: the player clears
      │                                                              ┘ it in ~0.26 s of a 0.55 s jump
 0.25 ┤  Tackle's reach from the ground (D85) ─────────────────────────────
 0.14 ┤                                                              ┐ flyer 0.1 ± 0.04:
 0.10 ┤                                                   ~~~F~~~    ┘ inside the reach: it can be hit
 0.00 ┴  floor (the shadow is here, half size above 0.5)
```

```
The battle starts at 0: base = 0.1 + 0.65·e^(−6t) (tiles; + bob)
              0    100  200  300  400  500  600  700  800 ms
              |....|....|....|....|....|....|....|....|
z  > 0.25     ^^^^^^^^^^^^^^^                               out of reach (a dash meets the body, no hit)
z <= 0.25                    ..........................     within the reach, bob included, from ~0.3 s
player        P wwwwwwwwwwwwwwwwww>>*                       a Tackle pressed at 0 connects at ~0.4 s: a hit
              Ease 4 /s would reach it only at ~0.44 s, so a Tackle pressed at once could pass over it.
```

Out of a battle, a flyer rises from the ground in the first steps after the map loads (95 % of the way in 0.5 s): the
spawn has no `GameConfig`, so it starts grounded at z 0.

### Later, with their feature

- **A move's interrupt policy** (from M05, D102): with the first move that must not be interrupted in some phase.
  `"interrupt": "always" | "windup" | "never"` on the move (absent: always); `never` takes the damage without Hurt.
- **Surfing** (after M06, D109): a `Surfing` alternative and its profile (passable water, a speed scale, no jump),
  surf's way on and off (`LocomotionRules::enter`, the first writer of the mode), the unlock of the modes an actor may
  enter.
- **A leap attack.** `VerticalMotion::launch(elevation, arc)`, and an air permission for that motion in `ActorRules`.

## Risks

- Test combatants made by hand have no `ActionComponent` after M02: `useMove` must refuse them cleanly, and the
  fixtures add one.
- `SessionScheduleTests` pin the stage order: M03a adds a stage.
- M03a changes how blocked wanderers look (D98).
- `MoveMotionSystem` moves from `collect` to `each`: it must still add and remove nothing (the Debug `each` guard
  catches it).

## Smoke test

Run `build-debug\PokemonRPG.exe` (PowerShell):

1. Walk, sprint, collide with props and the map's edge. Space: one jump per press, a press just before landing jumps
   again.
2. Wild Pokemon wander and hop in place. (From M03a) one walking into a wall stops and idles.
3. Start a battle: the opponent closes in and Tackles after its tell; the camera holds while either dashes; a jump at
   the tell dodges.
4. Press 1 to Tackle: windup, rush, hit, return. Attack in the air: nothing (from M04: it fires on landing if within
   the buffer). Press again mid-dash: nothing (from M04 still nothing with Tackle, whose cooldown outlasts its dash; a
   press in the last 0.25 s of the cooldown fires when it ends; see *M04 timing*).
5. Win a battle while a dash is out: the dasher snaps back to its origin.
6. Press E at an NPC: the dialogue opens and advances.
7. Take a warp mid-jump: you arrive grounded.
8. (From M05) Let the opponent Tackle you: the player flinches (the `hurt` clip) and can't walk or jump for 0.2 s,
   then moves again; a key 1 pressed meanwhile fires as it ends. Tackle the opponent before it starts its own: your
   rush hits it in its tell, it flinches and its Tackle never comes. A hit that faints it ends the battle with you
   back at your dash's origin at once.
9. `game.log`: no `ERROR`/`FATAL`.
