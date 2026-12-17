# Experience and evolution plan

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Target: [ARCHITECTURE.md](ARCHITECTURE.md). Decisions: D64 to D70 in [DECISIONS.md](../02_refactor/DECISIONS.md).
Status and session log: [PROGRESS.md](PROGRESS.md).
Branch: `exp_evo`.

## Goal

The nine Gen 1 starters are in the game and the player is one of them. Defeating a wild Pokemon gives the player's
Pokemon experience; it levels up, and at its species' evolution level it evolves with the classic animation (white,
4–5 swaps between the old and new silhouette, fade in as the evolved Pokemon), keeping its level, exp and damage across
map changes.

**Unchanged:** the ECS, scheduler, event bus, asset database, prefab merge rules, the battle director's outcomes,
the step registry, the render pipeline's passes and sort keys. No new dependency.

## How to use this plan

The rules of the [battle plan](../05_battle/PLAN.md#how-to-use-this-plan) apply: one step per session, in order.
Commit message: `[Evo ENN] <summary>`. ⚑ marks a public API or content format change.

**The owner runs the tests**: the session writes the step's tests and builds Debug once (`cmake --build build-debug`,
which also runs the boundary and layer checks). It doesn't run `ctest`, the test executables or the game. It commits,
marks the step `done, tests pending`, and ends with the test command, the new test names and what to look at in the
game. A reported failure is fixed before the next step.

```powershell
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure
build-debug\PokemonProject.exe          # log: build-debug\game.log
```

**Decisions:** D64–D69 are proposed. D70 holds the owner's answers (2026-12-16): Squirtle, levels 7 and 10, cancel
with Esc or C, the stray `AnimData.xml` deleted.

**The game stays playable after every step.** Until E05 nothing gains exp; until E08 nothing evolves.

| Step | Title | Size | Depends on |
|---|---|---|---|
| E01 | The starters' art: forms from the importer ⚑ | M | |
| E02 | The player is a starter | S | E01 |
| E03 | Species: growth, yield, evolution; the curves ⚑ | M | E01 |
| E04 | `HealthService`: one writer of HP | S | |
| E05 | Experience and levels | M | E03, E04 |
| E06 | The player HUD | S | E05 |
| E07 | Sprite flash (engine) ⚑ | M | |
| E08 | Evolution: the domain ⚑ | M | E02, E05, E07 |
| E09 | Evolution: the screen | M | E08 |
| E10 | Content, and the docs refresh | M | E06, E09 |

```mermaid
flowchart LR
    E01 --> E02 --> E08
    E01 --> E03 --> E05
    E04 --> E05 --> E06 --> E10
    E05 --> E08
    E07 --> E08 --> E09 --> E10
```

E01, E04 and E07 are independent. The recommended order is the table's.

---

## Steps

### E01: The starters' art: forms from the importer ⚑ `[M]`
**Goal:** All nine starters are content, and every Pokemon has a form prefab.
**Depends on:** none. **Decisions:** D63, D64, D70 Q4.
**Do:**
- `scripts/import_pokemon.py` also writes `prefabs/forms/<id>.prefab.json` (sprite, animation, collider, healthBar:
  ARCHITECTURE §3.2), from the same computation as `prefabs/pokemon/<id>`; `--check` covers it. Docstring updated.
- Add the seven new sprite folders to git; remove the stray `assets/textures/pokemon/AnimData.xml` (Q4: it matches none
  of the folders and the importer ignores it). Run the importer: 10 forms, 10 Pokemon prefabs, 7 new sets.
- Fill the seven species stubs (types, base stats: ARCHITECTURE §3.1; Tackle). `types/flying` (strong: grass);
  `grass` weak gains `flying`.
- Charmander: the `viridian_forest` placement uses `pokemon/charmander` (edit `maps/viridian_forest.tmj`, re-run
  `import_tiled.py`). Remove `prefabs/creatures/charmander` and, if nothing else uses them, `sheets/pokemon.sheet.json`
  and its image.
- FORMAT §5.1 (forms). `ShippedContentTests`: every sprite folder has a set, a Pokemon prefab, a form and a species;
  Charizard is fire/flying; grass against flying is ×0.5.
**Done when:** `import_pokemon.py --check` and `import_tiled.py --check` pass, the game loads, and the forest's
Charmander is drawn from its PMD sprite.

### E02: The player is a starter `[S]`
**Goal:** The player walks as the starter of D70 Q1, its look from the art.
**Depends on:** E01. **Decisions:** D64, D70 Q1.
**Do:**
- `characters/player` extends `forms/<starter>`, keeps `movement`, `playerControl`, `inventory`, and has
  `creature: {species: <starter>, level: [5, 5]}`; its hand-tuned sprite, collider and health bar values go.
- Politoed stays as a species, set, form and Pokemon prefab (a possible wild Pokemon); nothing places it.
- Tests: `ShippedContentTests` (the player's species and its set has `run`; the player's collider is the form's).
- **Behaviour change:** the player's collider and draw depth come from the starter's shadow, not hand values.
**Done when:** The player spawns as the starter and walks, runs and battles as before (owner).

### E03: Species: growth, yield, evolution; the curves ⚑ `[M]`
**Goal:** A species says how fast it levels, how much exp it gives and what it evolves into.
**Depends on:** E01. **Decisions:** D65, D69, D70 Q2.
**Do:**
- `Species`: required `baseExp` (1–1000) and `growth` (`fast`, `mediumFast`, `mediumSlow`, `slow`); optional
  `evolution {into, level}` (into names another species, not itself; level 2–100; no cycle along `into`).
- `SessionContent::load` checks that every species with an `evolution` and its `into` have a form
  (`prefabs/forms/<id>`), and keeps `forms` (species id → `ComponentDefs`, compiled once).
- `ecs/battle/Experience.h` (moved there from domain in E05: the `creature` spawn needs it): `at`, `levelFor`,
  `yield` (ARCHITECTURE §5.1); `Growth` is in `Species.h`.
- Content: the ten species get `baseExp`, `growth: mediumSlow` and the chains' `evolution` (levels by Q2).
- FORMAT §4 (species). Tests: the four curves at levels 1, 2, 5, 16, 36, 100; `levelFor` at and between thresholds, the
  cap; `yield`; broken fixtures (unknown growth, `into` unknown, `into` itself, a two-species cycle, level 1, a missing
  form); shipped chains.
**Done when:** The shipped species load with their chains, and a broken chain stops the load with its file and path.

### E04: `HealthService`: one writer of HP `[S]`
**Goal:** Only one service changes `HealthComponent`, before progression becomes a third writer.
**Depends on:** none. **Decisions:** D66.
**Do:**
- `domain/health/HealthService`: `damage`, `heal`, `restore`, `setMax` (keeps the damage; clamps). Owned by
  `GameSession`, before `inventory_` and `battles_`, which take it in their constructors; the item effects reach it
  through `ItemUseContext`. (No `SessionContext::health`: no system needs it.)
- `BattleDirector` (damage, the loss restore) and `ItemEffectHandlers` (heal) call it. Spawn and carry-over keep
  writing it directly (they create it).
- Tests: each method, clamping, `setMax` up and down; existing battle and item tests unchanged.
- Closes the battle plan's discovered issue "two writers".
**Done when:** No code but `HealthService`, spawn and carry-over writes `HealthComponent`, and the battle and item tests
pass.

### E05: Experience and levels `[M]`
**Goal:** A win against a wild Pokemon gives exp, and enough exp raises the level and the stats.
**Depends on:** E03, E04. **Decisions:** D65, D68.
**Do:**
- `ecs/battle/ExperienceComponent` (`exp`), added by the `creature` spawn as `Experience::at(growth, level)`.
- `BattleEnded` carries the opponent's species, level and wildness (read before a wild one is destroyed) ⚑.
- `domain/progression/ProgressionService` (ARCHITECTURE §5.2): `BattleEnded` `Won` against a wild one awards; `grant` raises levels, stats and max HP (through `HealthService`),
  publishes `ExperienceGained`, `LeveledUp`. Owned by `GameSession` after `battles_`. `GameConfig::experience.scale`
  (`game.json` `experience`, default 1).
- `PlayerCarryOver` carries `CreatureComponent`, `ExperienceComponent`, `StatsComponent`.
- `GameplayState`: "+N Exp" and "Lv. N!" popups. Debug F7: `grant` the exp to the next level.
- Tests: a won wild battle awards the yield; lost/fled/aborted and a non-wild opponent award nothing; one grant across
  two levels publishes two `LeveledUp`; stats and HP after a level (damage kept); level 100 cap; carry-over keeps level
  and exp across a map change.
**Done when:** In play, a win shows "+N Exp" and, often enough, "Lv. N!", and the level survives a warp (owner).

### E06: The player HUD `[S]`
**Goal:** The player sees its Pokemon's name, level and progress to the next level.
**Depends on:** E05.
**Do:**
- `state/PlayerHudRenderer::submit` from `GameplayState::Render`: name, `Lv. N`, exp bar; look in `game.json`
  `playerHud` (`GameConfig::playerHud`).
- Tests: the bar fraction (at a level's start 0, halfway 0.5, level 100 full) and the layout as pure functions.
**Done when:** The HUD shows and its bar fills after a win (owner).

### E07: Sprite flash (engine) ⚑ `[M]`
**Goal:** Any sprite can be drawn partly or fully white.
**Depends on:** none. **Decisions:** D67.
**Do:**
- `ResolvedSprite::flash`, `SpriteDraw::flash` (0–1, default 0); `RenderSystem::submit` copies it.
- `SFMLRenderer`: a fragment shader from a string at construction; a sprite with `flash > 0` is drawn with it. Without
  shader support: one WARN, flashed sprites drawn plain.
- Game: `ecs/graphics/SpriteFlashComponent{white}`; `GameplayState` passes it into `ResolvedSprite`.
- Tests (`engine_tests`): `RenderSystem` passes `flash` through to the recorded draw; default 0.
- No game name in the engine (`check_engine_boundary`).
**Done when:** A test sees the flash reach the draw, and the game draws as before (no entity has the component yet).

### E08: Evolution: the domain ⚑ `[M]`
**Goal:** The player's Pokemon can become its evolution: species, stats and look, and stays evolved across maps.
**Depends on:** E02, E05, E07. **Decisions:** D64, D69.
**Do:**
- `domain/progression/EvolutionService` (ARCHITECTURE §5.3): `prepare`, `setWhite`, `showForm`, `commit`; `Evolved`
  event. `FormApplyFn` bound by `GameSession` over `SessionContent::forms` and the component registry.
- `ProgressionService` marks pending after a grant; `update` in stage `EvolutionCheck` (after the interaction stages)
  calls `IEvolutionPresenter::showEvolution(view, onDone)` when no battle and no script runs. The port in
  `domain/progression`; `TestPresenter` and a stub `StateStackPresenter::showEvolution` that commits at once (the
  screen is E09).
- `EvolutionTimeline::at` (pure, ARCHITECTURE §5.4); `GameConfig::evolution` from `game.json`.
- `enterScene` applies the carried species' form after the carry-over.
- Check that applying a form sets the sprite frame at once (the animation system doesn't run under the overlay); fix
  it in the `animation` spawn if not.
- Tests: commit changes species, stats (same level), max HP (damage kept), collider and animation set to the form's,
  publishes `Evolved` once; pending waits for a running script and a running battle; no evolution without a chain or
  below the level; one evolution per mark; an evolved player is still evolved after a warp; the timeline's phases,
  swap count, ending on the new form, `white` at 0 when done.
**Done when:** A test win that reaches the level evolves the player once the `won` script ends, and in play the player
changes species (without the animation yet) (owner).

### E09: Evolution: the screen `[M]`
**Goal:** The evolution plays like the originals.
**Depends on:** E08. **Decisions:** D67, D70 Q3.
**Do:**
- `state/EvolutionState` (overlay, blocks and renders below): drives `EvolutionService` from `EvolutionTimeline`,
  `commit` once, pops, calls `onDone(evolved)`. Liveness token on the service.
- Cancel (Q3): `CancelEvolutionCommand` bound to Esc and C (Press, rebindable). Until the commit, a press shows the old
  form, fades the white out (`fadeOut`), and ends without `commit`; the pending mark returns after the next win.
- `StateStackPresenter::showEvolution`: dialogue "What? <Name> is evolving!" → `EvolutionState` → dialogue
  "Congratulations! Your <Name> evolved into <Into>!", or after a cancel "Huh? <Name> stopped evolving!". The player
  faces down for the animation.
- Tests: with a fake service, the state's calls over time (fade, 5 swaps in order, commit once at the end, white
  back to 0); a second update after the end does nothing; a cancel mid-swap shows the old form, never commits, ends
  with white 0; a cancel press after the commit is ignored; the pending mark is set again by the next win.
**Done when:** The owner sees the player turn white, swap 5 times faster and faster, and fade in evolved (F7 to get
there quickly).

### E10: Content, and the docs refresh `[M]`
**Goal:** Levelling up is playable with the shipped maps, and the docs describe the code as it is.
**Depends on:** E06, E09.
**Do:**
- Content: wild starters on the maps for exp (e.g. a second wild Pokemon per map: the starters the player isn't),
  wild levels so that the first evolution takes a handful of wins (with Q2's levels); edit `maps/*.tmj`, re-run
  `import_tiled.py`.
- Docs: new `docs/01_architecture/modules/game-progression.md`; `game-battle`, `game-domain`, `game-ecs`, `game-session`,
  `game-state-ui`, `engine-render` pages; ARCHITECTURE.md §5.3 table, §9 rows; FORMAT.md; this folder's README
  "what changed"; the `rpg-engine-dev` skill's recipes (add a Pokemon: forms; add a chain).
**Done when:** The owner plays from level 5 to the first evolution without F7, and `game.log` has no ERROR/FATAL.

---

## Smoke test (from E05)

The [battle smoke test](../05_battle/PLAN.md#smoke-test-from-b07), plus:
1. Win a wild battle: "+N Exp" pops up after the battle; the HUD's bar grows.
2. Win until a level up: "Lv. N!" pops up; the HUD's level rises.
3. Warp to the other map and back: level and exp are kept.
4. Lose and flee a battle: no exp.
5. Reach the evolution level (or press F7 in Debug): after the `won` line, "What? ... is evolving!", the white fade,
   5 swaps, the fade in, "Congratulations! ...". The player walks as the evolved Pokemon; its health bar sits above
   its new head in the next battle.
6. Warp after evolving: still evolved.
7. Start an evolution again and press Esc (or C) during the swaps: the old form fades back, "Huh? ... stopped
   evolving!", the Pokemon is unchanged; the next win tries again. I during the evolution does nothing.

## Afterwards (not planned yet)

Moves learned at a level, a party, stone evolutions, saving: ARCHITECTURE §11.
