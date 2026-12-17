# Asset format plan: archetypes → prefabs and scenes

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Target format: [FORMAT.md](FORMAT.md). Decisions: D41 to D47 in [DECISIONS.md](../02_refactor/DECISIONS.md).
Status and session log: [PROGRESS.md](PROGRESS.md).
Branch: `refactor/target-architecture`.

## Goal

Every entity in the game is defined the same way: a prefab made of registered ECS components, placed by a scene that
may override any of them. Adding a prop, creature, pickup, NPC or conversation needs no C++.

**Unchanged:** the registry, scheduler, systems, event bus, sort keys, `InteractionDirector` (until A11), the item
effect and step registries, and the parse → validate → link approach that reports every content error at once.

## Why: faults in the current format

| # | Fault | Evidence | Fixed in |
|---|---|---|---|
| 1 | Only part of an entity is in data. Velocity, health, speed, inventory and AI are added in C++ | `PlayerFactory.cpp`, `WildPokemonFactory.cpp` | A07, A08 |
| 2 | Each entity kind has its own map list. A fourth kind means editing the description, parser, spawner and link check | `MapDescription.h`, `MapParser.cpp`, `MapSpawner.cpp`, `MapLinks.cpp` | A08 |
| 3 | One object is three entries. All 33 archetypes in `objects.json` only repeat their own name | `objects.json` | A02, A03 |
| 4 | One tile sheet for the whole game. `submitTile` ignores each tile's `texture` | `RenderSystem.cpp`, `manifest.json` `tileSheet` | A05 |
| 5 | Draw depth comes from the collider, so bushes have 0×0 colliders. Those are solid and block at one point | `GameplayState.cpp`, `AABB.h` | A03, A08 |
| 6 | Animated characters need a dummy 0×0 sprite for their scale | `characters.json`, `species.json` | A04 |
| 7 | A tile is solid only if a Collision entry has the same id. Nothing can author water | `MapSpawner::buildMap` | A05 |
| 8 | Positions are pixels tied to 128 px tiles. `steam_caves.json` uses a 48 px grid | maps | A08 |
| 9 | Completion of one-shot interactions is keyed by list index | `MapSpawner::setTargetKey` | A08 |
| 10 | Two animation formats with different key names | `Animation`, `PmdAnimation` | A04 |
| 11 | Repetition: 33 copies of one texture path; 63 tiles that form a plain grid take 510 lines | `objects.json`, `tileset.json` | A03, A05 |
| 12 | Files mix concerns. Interactions are in `species.json`, and 3 of 4 are unused | `species.json` | A06 |
| 13 | Silent mistakes: unknown keys ignored, unknown item category becomes `Misc`, duplicate ids only warn | parsers | A01, A06 |

## How to use this plan

The rules of the [refactor plan](../02_refactor/PLAN.md#how-to-use-this-plan) apply: one step per session, in order.
Commit message: `[Assets ANN] <summary>`. ⚑ marks a public API change.

**The owner runs the tests** (owner, 2026-12-15). This replaces points 1, 2 and 4 of the refactor plan's Definition of done:

- The session writes the step's tests and builds Debug once the code is finished (`cmake --build build-debug`; it also
  compiles the tests and runs the boundary and layer checks). It doesn't run `ctest`, the test executables or the game.
- It then commits, marks the step `done, tests pending` in PROGRESS.md, and ends with the test command, the new test
  names and what to look at in the game.
- When the owner reports a pass, the next session changes the status to `done`. A failure is fixed before the next step
  starts.

### Running the tests

From the repository root, in PowerShell:

```powershell
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure                       # everything
ctest --test-dir build-debug --output-on-failure -R "^game_tests"      # one suite: engine_tests, game_tests, flappy_tests
ctest --test-dir build-debug --rerun-failed --output-on-failure        # only the last failures
```

Before A06, A08b and A09 are called `done`, also run it for Release: the same commands with `build-release`.

The games: `build-debug\PokemonProject.exe` (log `build-debug\game.log`) and `build-debug\Flappy.exe`
(log `build-debug\flappy.log`). The steps of the [smoke test](../02_refactor/PLAN.md#smoke-test) apply.

**The old path keeps working until A08b.** Steps A01 to A07 add the new path beside it and test it with fixtures, so
the game stays playable after every step. A06 is the exception: it moves items and interactions over completely.

| Step | Title | Size | Depends on |
|---|---|---|---|
| A01 | Strict reader and `ComponentRegistry` | M | |
| A02 | Prefabs: load, extend, merge, spawn | M | A01 |
| A03 | Sheets, `sprite` and `collider` | M | A02 |
| A04 | One animation format | M | A02 |
| A05 | Tilesets and several tile images ⚑ | M | A01 |
| A06 | One file per asset: items and interactions ⚑ | M | A01 |
| A07 | The game's components | M | A03, A04, A06 |
| A08 | Scenes: loader (a), then switch the content (b) ⚑ | L | A05, A07 |
| A09 | Delete the old path, refresh the docs | S | A08 |
| A10 | Warps and touch triggers | M | A08 |
| A11 | Branching interactions ⚑ | M | A06 |
| A12 | Tiled importer | M | A08 |

## Steps

### A01: Strict reader and `ComponentRegistry` `[M]`
**Goal:** One registration says how a component is parsed, checked and added to an entity.
**Depends on:** none. **Decisions:** D45.
**Do:**
- `engine/assets/JsonReader`: `required<T>(key)`, `optional(key, default)`, `vec2`, `rect`, `oneOf`. It records the keys
  read and reports any left over, with the path (`components.collider.size`). It collects errors instead of stopping at
  the first.
- `engine/ecs/ComponentRegistry`: `add<TDef>(name, parse, check, spawn)`. Adding a name twice asserts.
- `SpawnContext`: the entity, its registry and the asset database, `add<T>(...)`, `ensure<T>()` (adds only if absent) and
  `def<TDef>()` (another component of the same prefab, e.g. the collider reading the sprite's scale).
- Tests: unknown key, missing key, wrong type, several errors in one pass, `ensure`, `def` in either registration order.
**Done when:** A test registers a fake component and spawns it from JSON without touching any other file.

### A02: Prefabs `[M]`
**Goal:** An entity's definition is one file.
**Depends on:** A01. **Decisions:** D41, D45.
**Do:**
- `PrefabLibrary`: loads `prefabs/**`, resolves `extends` (cycles are errors), merges with `json::merge_patch`, parses every
  prefab once into typed defs.
- `spawn(registry, prefabId, position)` adds the components from the typed defs, with no JSON access.
- `compile(prefabId, override)` merges a scene override and returns typed defs, for A08. The merged JSON of each prefab is
  kept for this.
- `template` prefabs: missing required keys are allowed in the file, not in a compiled result.
- Tests: two-level `extends`, cycle, override by key, array replaced, `null` removes, template used incomplete.
**Done when:** Fixture prefabs spawn the expected components, and every error names its file and path.

### A03: Sheets, `sprite` and `collider` `[M]`
**Goal:** Props are authored once, and depth doesn't depend on collision.
**Depends on:** A02. **Decisions:** D43.
**Do:**
- `Sheet` resource, and the engine components `sprite` and `collider`.
- `SpriteAssetComponent` gains `sortOffset` in world pixels. `GameplayState::Render` uses it when the entity came from a
  prefab. The collider-based depth stays for old entities until A09.
- Tests: the tree, bush and banner of FORMAT §9 give the same world-space values as the old entries.
**Done when:** The three example props match, and a sprite without a collider sorts by `sortOffset`.

### A04: One animation format `[M]`
**Goal:** One parser and one clip lookup for both kinds of sheet.
**Depends on:** A02. **Decisions:** D43.
**Do:**
- `AnimationSet` resource with `rows8`, `strips`, `copy` and `speed`, and the engine component `animation`. The
  direction order of `rows8` moves from `PmdDirectionOrder.h` into the engine under that name.
- `AnimationSystem` resolves `(set, clip)` directly. The custom resolver stays only for old entities until A09.
- `scripts/import_pmd_animation.py` writes the new format.
- Tests: the Politoed, Bulbasaur and fox sets give the same frame rectangles and durations as today, for every clip,
  direction and frame. A copied clip at speed 2 equals today's `run`.
**Done when:** Those comparisons pass, and `copy` of an unknown clip or of itself is an error.

### A05: Tilesets and several tile images ⚑ `[M]`
**Goal:** Maps with different art work in one game, and tiles can be solid or water.
**Depends on:** A01. **Decisions:** D43, D47.
**Do:**
- `Tileset` resource. `submitTile` takes a texture handle and a rectangle, so it no longer looks tiles up by name per frame.
- `Map` holds layers of tile indices. `Tile` keeps terrain and traversal only.
- The old tile names are read as one tileset until A08b.
- `EngineConfig::tileSheetPath` is removed. It is a public API, so Flappy's use of it (`FlappyApp.cpp`) is removed too.
- Tests: two tilesets in one map, terrain from any layer, an index out of range is an error.
**Done when:** The game looks identical, and a fixture map draws from two images.

### A06: One file per asset: items and interactions ⚑ `[M]`
**Goal:** The new file layout, with the simplest real content moved to it.
**Depends on:** A01. **Decisions:** D42.
**Do:**
- Asset discovery: kind from folder and suffix, id from path, `_` skipped. `AssetDatabase` takes one file per entry beside its
  sections (Flappy keeps using sections).
- Move both items and all four interactions out of `items.json` and `species.json`. Rename the step keys (FORMAT §9.3).
- Step and effect parsers use `JsonReader`, so `"txet"` is an error. An unknown item category is an error.
- Tests: each shipped item and interaction parses to the same data. Unknown key, unknown step type, unknown item.
**Done when:** The gift and the potion work as before, and adding a sign needs one new interaction file.

### A07: The game's components `[M]`
**Goal:** Everything the factories add in C++ can be written in a prefab.
**Depends on:** A03, A04, A06.
**Do:**
- `ecs/GameComponents`: `registerGameComponents(ComponentRegistry&, Random&)` with the game rows of FORMAT §7, except
  `warp`. `PokemonGame` owns both the `Random` and the registry, which is why the reference is safe.
- Prefabs for the player, wild base, Bulbasaur, Charmander (`species4`), the fox and the pickup. Player speed, sprint and health, and the wild speed, move from
  `GameConfig` and `makePlayer` into prefabs. (The prefabs are test
  fixtures until A08b, and the old values stay until then: D45.)
- Tests: the player and Bulbasaur prefabs give the same component set and values as `makePlayer` and `makeWildPokemon`.
**Done when:** Those comparisons pass. The game doesn't use the prefabs yet.

### A08: Scenes ⚑ `[L]`
**Goal:** A map is tile layers and one list of entities.
**Depends on:** A05, A07. **Decisions:** D43, D44.
**Do (a), the loader:**
- `SceneParser` and `SceneSpawner` beside `MapParser` and `MapSpawner`. Every scene is compiled at startup, so a bad
  override is a startup error.
- Named spawns. Placement ids, and the target key `<scene>/<id>`.

**Do (b), the switch:**
- `scripts/convert_assets.py` converts sheets, the tileset, the 33 props and the two working maps, following FORMAT §9.3. Run
  once, check the result, commit it. It writes exact positions, not rounded ones.
- Scene ids are strings in `GameSession`, `MapLoaded`, `MapCatalog` and the F5 debug key. `game.json` replaces
  `manifest.json`.
- Move the prefabs, sheet and animation sets of `tests/game/fixtures/creatures/` to `assets/`, and remove the speeds from
  `GameConfig` (D45).
- The player is spawned from its prefab. A map change still carries inventory and health over.
- `steam_caves.json` moves to a `_drafts` folder: 68 of its tile names and its 25 objects don't exist.
- Tests: for both maps, the old and new loaders give the same entities, components and tiles, except for the bushes' colliders.
**Split point:** (a) with fixture scenes, then (b).
**Done when:** The smoke test passes on converted content. **Behaviour change:** bushes no longer block.

### A09: Delete the old path `[S]`
**Goal:** One way to define an entity.
**Depends on:** A08.
**Do:**
- Delete `EntityFactory`, `ArchetypeDefinition`, `ArchetypeFields.h`, `GameEntityFactory`, `PlayerFactory` (keep the
  carry-over), `WildPokemonFactory`, `MapParser`, `MapSpawner`, `MapLinks`, `PmdAnimationSetMetadata`, `PmdClipResolver`,
  `TileAtlas`, the `Render`, `Collision` and `Animation` sections, `assets/metadata/`, `assets/maps/` and
  `scripts/convert_assets.py`, which reads them.
- Move `assets/_archive/` out of `assets/`, so the build stops copying it (owner).
- Update ARCHITECTURE.md, the module pages and the recipes in the `rpg-engine-dev` skill.
**Done when:** A search for `archetype` in `engine/`, `include/` and `src/` finds nothing.

### A10: Warps and touch triggers `[M]`
**Goal:** The test of the design: a new kind of entity without loader changes.
**Depends on:** A08.
**Do:**
- Component `warp` and a `WarpSystem` that calls `requestMapChange` when the player enters its box. It must not fire again for a
  player who arrives on a warp until they have left it.
- `interactable.trigger: "touch"`, with the same enter rule.
- A template prefab `triggers/warp`. Connect the two maps both ways.
- An error for a `warp` whose scene or spawn doesn't exist.
**Done when:** The player walks between the maps, and the diff doesn't touch the scene parser, spawner or prefab loader.

### A11: Branching interactions ⚑ `[M]`
**Goal:** Scripts can ask and decide.
**Depends on:** A06. **Decisions:** D46.
**Do:**
- Steps `choice` and `if`, parsed and checked recursively. Step paths in errors show the nesting
  (`steps[0].options[1].steps[0]`).
- `InteractionDirector` runs a stack of step lists. `StepContext::enter(list)` pushes one.
- `IInteractionPresenter::showChoice(text, labels, onChosen)`, with a state for it. Escape picks the last option.
- `InventoryService::take` and the step `take_item` (FORMAT §8.4). Condition `hasItem`.
- Tests: both branches, nested branches, a map change inside a branch aborts, the trade refuses without a potion.
**Done when:** The trade of FORMAT §8.5 works in the game.

### A12: Tiled importer `[M]`
**Goal:** Maps are painted, not typed.
**Depends on:** A08.
**Do:**
- `scripts/import_tiled.py`: a Tiled JSON map (`.tmj`) becomes a scene. Object class → prefab, object name → id, custom
  properties → overrides.
- From then on the Tiled file is the source, and the scene file is generated. Say so in the README.
**Done when:** One shipped map is rebuilt from Tiled with the same result.

## Risks

| Risk | Handling |
|---|---|
| A failure is noticed late, because the owner runs the tests | No step starts while the previous one's tests fail or are unreported |
| The conversion changes a value nobody notices | A03, A04, A07 and A08 compare old and new results in tests before anything is deleted |
| Two paths exist for several steps | Only A09 removes code. Steps A01 to A08a don't change what the game loads, except A06 |
| A folder scan loads unfinished files | `_` prefix for drafts. Anything else that is broken stops startup with a message |
| The prefab system grows into a scripting language | Prefabs hold values only. Decisions belong in systems and interaction steps |

## Not in this plan

A save system (A08's placement ids prepare for it), battles, species data (stats, learnsets), sound, hot reload and
an in-game editor.
