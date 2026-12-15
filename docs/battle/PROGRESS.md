# Battle system progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Target: [ARCHITECTURE.md](ARCHITECTURE.md) ·
Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D50 onwards), shared with the refactor and the asset plan.
Before this: the [asset format plan](../assets/PROGRESS.md) (A01–A12) and the [refactor](../refactor/PROGRESS.md)
(S01–S30), both finished.

## Next step

**B02 is `done, tests pending`**: the owner runs the tests and the game (session log). Then **B03: Moves and the
motion registry**. D56's questions are answered (owner, 2026-12-15); nothing is waiting on the owner.
**The owner runs the tests**: see *How to use this plan* in the plan.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → BNNa/BNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| B01 | Window size and window → world | done | 7d4dead | 2026-12-15 | D55. Debug built; 6 new engine tests. Mouse buttons dropped (keys 1–4 attack) |
| B02 | Types and species; `creature` names a species ⚑ | done, tests pending | 7774bf3 | 2026-12-15 | D55, D56 Q3. Debug built; 8 new game tests, 5 changed. The player has 24 HP (Politoed L5), wild Bulbasaur 19 |
| B03 | Moves and the motion registry | todo | | | D52 |
| B04 | Several interactions in reach: the pick menu ⚑ | todo | | | D53, D56 Q4 |
| B05 | The `proximity` trigger | todo | | | D53, D48 |
| B06 | `BattleDirector` and the real `battle` step ⚑ | todo | | | D50, D51, D54, D56 Q1–Q2. Split point in the plan |
| B07 | Health bars | todo | | | D50 |
| B08 | Damage | todo | | | D51 |
| B09 | Tackle: the dash | todo | | | D52 |
| B10 | The player attacks: keys 1–4, aimed at the mouse | todo | | | D55, D56 Q5 |
| B11 | The opponent fights back | todo | | | D54 |
| B12 | Content, and the docs refresh | todo | | | |

## Discovered issues (not yet assigned to a step)

| Found in | Issue | Proposed step |
|---|---|---|
| planning | `HealthComponent` is written by `ItemEffectHandlers` (heal) and will be by `BattleDirector` (damage): two writers. Acceptable while heals happen only through items; a `HealthService` would make it one if a third writer appears | when a third writer appears |
| planning | `ChoiceState` was built for 2–4 script options. The pick menu caps at 3 candidates + Cancel to fit it (D53); more needs a scrolling list | when needed |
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
- Not verified: ctest and the game were not run (owner); Release not built.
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
- Changed: new `docs/battle/` (README, ARCHITECTURE, PLAN, PROGRESS); D50–D56 in DECISIONS.md; pointers from
  ARCHITECTURE.md, the asset progress and the `rpg-engine-dev` skill. No code.
- Behaviour change: none.
- Next: B01, after the owner answers D56 for the steps that need it.
