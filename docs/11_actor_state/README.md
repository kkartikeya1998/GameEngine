# Actor state: action, intent, rules and locomotion

What an actor (the player, a wild Pokemon) does is now decided in one place per concern. Before this plan, "is it
attacking" was the presence of a `DashComponent` checked in five systems, the player and the AI moved by different
code paths, and an attack press on cooldown was lost. Now:

- **Action:** what it is doing: `Ready`, `UsingMove` (the dash) or `Hurt`.
- **Intent:** what the player or its AI asks for this step: move, sprint, jump, attack, interact, change locomotion.
  One component for both.
- **Rules:** whether it may *try* something, from its state. One pure function.
- **Locomotion:** how it travels: on foot or flying, with a profile (tiles it may cross, whether it may jump, its
  vertical model, its clips).
- **Elevation** (from the [height plan](../10_height/README.md)): `Grounded`, `Airborne` (a jump's arc) and now
  `Hovering`.

On top of the model the game gained a kept attack press, hit reactions (hurt), flying wild Pokemon that take off and
land, and Spearow and Fearow in viridian_forest.

| Document | Role |
|---|---|
| [PLAN.md](PLAN.md) | Steps M01–M07d: scope, the model, the fixed step, timing diagrams, the smoke test |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D89–D117 (shared log) |

How the code does it now: [game-ecs](../01_architecture/modules/game-ecs.md) (actor, movement, locomotion),
[game-battle](../01_architecture/modules/game-battle.md) (actions in a battle, hurt, the kept press, flyers),
[game-session](../01_architecture/modules/game-session.md) (the fixed step). The schedule is ARCHITECTURE §5.3.

## The model

```mermaid
flowchart TB
    subgraph brains["Brains: write requests only"]
        P["Keys + mouse<br/>(PlayerIntent stage)"]
        CA["CreatureAISystem<br/>wander, hop, land / take off"]
        BA["BattleAISystem<br/>close in, attack"]
    end
    I["ActorIntentComponent<br/>move · sprint · jump · attack · interact · locomotion<br/>(presses last one step)"]
    P --> I
    CA --> I
    BA --> I
    R{{"ActorRules::constraintsOf<br/>motionDriven · moveLocked ·<br/>jumpAllowed · actionStart"}}
    I --> MS["MovementSystem"]
    I --> BD["BattleDirector"]
    I --> IS["InteractionSystem"]
    MS -. asks .-> R
    BD -. asks .-> R
    subgraph state["State: one writer each"]
        L["LocomotionComponent<br/>OnFoot | Flying {landing}<br/>writer: LocomotionRules"]
        E["ElevationComponent<br/>Grounded | Airborne | Hovering<br/>writer: VerticalMotion"]
        A["ActionComponent<br/>Ready | UsingMove | Hurt, kept press<br/>writer: ActorAction"]
    end
    MS --> L
    MS --> E
    BD --> A
    MM["MoveMotionSystem<br/>advances the dash"] --> A
    state --> V["Presentation reads only:<br/>animation, camera, shadow, bars"]
```

**Invariants** (PLAN *The model*):

1. **One writer per state.** `VerticalMotion` changes elevation, `ActorAction` the action, `LocomotionRules` the
   locomotion mode.
2. **An intent is a request, never a result.** No brain writes velocity, z or an action.
3. **A buffer belongs to the acceptor:** the jump buffer is in `ElevationComponent`, the kept attack press in
   `ActionComponent`. The intent itself lives one step.
4. **Rules are permissions; physics accepts.** `ActorRules` says whether an actor may try; `VerticalMotion` still
   decides whether a take-off can happen.
5. **Rules are pure and computed where used.** No cached constraints component.
6. **Presentation reads, never writes.**
7. **Plain components, variants for states**, so a `std::visit` that misses a new alternative fails to compile.

## The fixed step

The order of the stages stays as it was, with one new stage, `PlayerIntent`. The player moves before the AI decides,
so `BattleAI` aims at where the player is now.

```
SpatialIndex → PlayerIntent → PlayerMovement → CreatureAI → BattleAI → AIMovement → BattleCommands → MoveMotion
→ BattleResolve → Direction → VelocityIntegration → ItemPickup → Warp → Interaction/Touch/Proximity → Lifetime
→ ConsumeInputPresses (clears every intent's presses)
```

- `PlayerMovement` and `AIMovement` are the same `MovementSystem::update` call: intent × `FreeMovementComponent`
  speed, x then y then z, tiles from the locomotion profile, z by the profile's vertical model (a jump's arc or the
  hover).
- `BattleCommands` takes each combatant's attack press, or its kept press, through `ActorAction::start`.
- `BattleResolve` applies hits: a hit that leaves HP hurts its target and interrupts its move.

## What an actor can do now

| Feature | How it works | Tuning |
|---|---|---|
| Kept attack press (M04) | A press refused because the actor is busy, on cooldown or in the air is kept and retried each step until it fires or the buffer runs out; a newer press replaces it | `game.json` `battle.attackBuffer` (0.25 s) |
| Hurt (M05) | A hit that leaves HP stops its target for a moment: no walking or jumping, its move cut (cooldown given back), the `hurt` clip once. A press made while hurt fires when it ends. The battle's end interrupts any move; the dasher is back at its origin in that step | `battle.hurtTime` (0.2 s) |
| Locomotion (M06) | `LocomotionRules::profileOf` gives the tiles an actor may cross, whether it may jump, its vertical model and its clips. `traversal` is gone | — |
| Flying (M07a) | A flyer hovers `flight.height` above the floor, eased and bobbing, never below it. It crosses ground and water, flies over low tops, is blocked by bodies and walls, can't jump, plays `hover` | `game.json` `flight` |
| Take-off and landing (M07b) | The intent's `locomotion` press asks for a mode in the actor's `modes`. A landing comes straight down (no bob) and touches down on foot; it is refused where a walker couldn't stand. The wander AI of a creature with both modes lands or takes off with a 1-in-4 roll | — |
| Flying in a battle (M07c) | A combatant flyer comes down to `flight.battleHeight` (0.1 tile), inside Tackle's reach, and may start a move while hovering; it rises again when the battle ends | `flight.battleHeight` |

The heights, from PLAN *M07 heights and timing*:

```
 tiles above the floor      out of a battle                in a battle
 0.75 ± 0.04  ~~F~~         flyer: above the jump and every reach
 0.50         player's jump apex
 0.25         ──── Tackle's reach ────────────────────────────────────
 0.10 ± 0.04                                                ~~F~~   flyer: within reach, in ~0.3 s
 0.00         ground
```

## Content

- **A flyer:** a mover (`movement` or `wander`) with
  `"locomotion": {"mode": "flying", "modes": ["flying", "onFoot"]}`. `modes` lists the modes it may enter, and must
  include `mode`; with `["flying"]` it never lands. A wild prefab is generated by `import_pokemon.py`, so a wild flyer
  sets this in its map placement (Tiled custom properties `locomotion.mode` and `locomotion.modes`), as
  viridian_forest's do. FORMAT §5.1 and §7.
- **A flyer's art:** a PMD sprite folder with `Hover`, which `import_pokemon.py` turns into the looping `hover` clip.
  Without one the flyer plays its on-foot clips.
- **`game.json`:** `battle` (`attackBuffer`, `hurtTime`) and `flight` (`height`, `battleHeight`, `ease`, `bob`,
  `bobPeriod`) are new optional sections (FORMAT §2). `ShippedContent` checks that `battleHeight + bob` is within every
  dash's reach and `height − bob` above the jump.
- **viridian_forest:** four Spearow (ambush within 1.25 tiles, levels 3–5, held to the tiles x 4–8, y 0–1) and a
  Fearow (battle on a press, levels 6–8); all of them fly, land and take off.

## Behaviour changes

All intended, and each listed in its commit body:

- A wild Pokemon walking into a wall stops on the blocked axis and idles, as the player does (D98). A wanderer's speed
  is a `FreeMovementComponent`; `movement` together with `wander` is now a load error (D97).
- An attack press made a moment too early (busy, on cooldown, in the air) is no longer lost (D99).
- A hit stops its target for 0.2 s and cancels the move it was using; its cooldown comes back (D101–D107).
- When a battle ends, the dasher is back at its origin in that step, not the next (D104).
- The `traversal` component is gone: a file naming it fails to load with "unknown component" (D109).
- viridian_forest has 13 entities: the five flying wild Pokemon are new.
- A Fearow at level 6 gives more experience than the starting Squirtle needs to evolve, so one win over it evolves
  Squirtle.

## What changed

| Step | Commit | What the code gained |
|---|---|---|
| M01 | 1c4d3eb | `ActorRules::constraintsOf` (`ActionRefusal`, `ActorConstraints`), asked by `MovementSystem`, `BattleAISystem`, `BattleDirector::useMove` |
| M02 | c263d55 | `ActionComponent` (`Ready \| UsingMove`) and `ActorAction` replace `DashComponent`; `MoveRunner::prepare` builds a motion without adding anything |
| M03a | 1f4bc65, ef84a46 | `ActorIntentComponent` (move, sprint, jump) for every mover; one `MovementSystem` path; the `PlayerIntent` stage; the AI writes intents |
| M03b | 4fdffc3 | The intent's `attack` and `interact`; `CombatIntent` gone; the session's input is an intent too |
| M04 | dedd519 | The kept attack press (`ActionComponent::kept`), `game.json` `battle.attackBuffer` |
| M05a | 42d548b | `ActorAction::interrupt` (battle end, hit): a dash leaves its actor at its origin |
| M05b | 3b056dd, d80bc04 | `Hurt` in the action, `battle.hurtTime`, `ActorConstraints::moveLocked`, the `hurt` clip; the battle's end ends a Hurt |
| M06 | 163ec51 | `LocomotionComponent`, `LocomotionRules::profileOf`; `MovementCapabilityComponent` and `traversal` removed |
| M07a | d452329 | `Flying`, `LocomotionKinds`, prefab `locomotion`; `Hovering` and `VerticalMotion::hover`; `game.json` `flight`; `jumpAllowed` |
| M07b | 4a156b8 | The intent's `locomotion` press, `LocomotionRules::request`/`touchDown`, the landing; the AI's 1-in-4 roll |
| M07c | 31986af | `hoverHeightOf`: a combatant flyer at `battleHeight`; a hoverer may start a move |
| M07d | 1231e4d, e6bfbf6 | Spearow and Fearow (sprites, sets, forms, species), the `hover` clip from the importer, the flock in viridian_forest |

Plan documents: `0193e58` (the plan, D89–D100), `d8698ff` (M06 and M07 detailed, D109–D117); one `[Docs]` commit per
step marks it done.

## Not done, and open

- **A flock ambushes one at a time.** A battle has one opponent, so each Spearow starts its own `wild_ambush`; a group
  battle needs battles with several opponents, a plan of its own.
- **Balance:** one win over the Fearow evolves the starting Squirtle. Lower its levels or `experience.scale` if that's
  unwanted.
- A flyer is spawned on the ground and rises to its hover in its first half second.
- Spearow doesn't evolve into Fearow (a one-line content step: `"evolution": {"into": "fearow", "level": 20}`).
- Left for later with their feature (PLAN *Later, with their feature*): a move's interrupt policy (D102), surfing
  (D109), a leap attack. Not in the model by design: knockback (D101), talking or interacting as action states
  (D90).

All of these are in [PROGRESS.md](PROGRESS.md) *Discovered issues*.

## Merging `actor_state` into `main`

`actor_state` was branched from `height`, which was never merged, so the merge brings both plans: 48 commits on top
of `main` (`1ce78c9`), about 300 files. Both plans are finished, every step's tests and smoke test passed (the owner's
runs), and Debug and Release build without warnings with the layer and engine-boundary checks passing.

| Part | Steps | Decisions | Readme |
|---|---|---|---|
| Two fixes before the plans | `e6a2432` (level-up line in the HUD, the ambush's "!"), `ade5b4b` (a StepRegistry test) | — | — |
| Height and jumping | H01–H09 | D79–D88 | [height](../10_height/README.md) |
| Actor state, locomotion, flying | M01–M07d | D89–D117 | this page |

Check after the merge:

```powershell
cmake --build build-debug
cmake --build build-release
cmake -P tools/check_layers.cmake
cmake -P tools/check_engine_boundary.cmake
ctest --test-dir build-debug --output-on-failure
python games/pokemon_rpg/scripts/import_pokemon.py --check
python games/pokemon_rpg/scripts/import_tiled.py --check
```

Then run the game once through PLAN *Smoke test* and the height plan's (jumping over the low fence on route_1, the
dodge, the flock in viridian_forest), and check `game.log` for `ERROR` or `FATAL`.
