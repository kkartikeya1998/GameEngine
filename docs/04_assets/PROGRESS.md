# Asset format progress

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Format: [FORMAT.md](FORMAT.md) · Target: [ARCHITECTURE.md](../../ARCHITECTURE.md) ·
Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D41 onwards), shared with the refactor.
The architecture refactor (S01–S30) came before this and is finished: [its progress](../02_refactor/PROGRESS.md).

## Next step

None: the asset format plan (A01–A12) is finished. The current work is the battle system:
[docs/05_battle/PROGRESS.md](../05_battle/PROGRESS.md). A12's tests passed and the game plays as before (owner). Opening
both maps in Tiled hasn't been reported yet. Open issues are under *Discovered issues*.
**The owner runs the tests**: see *How to use this plan* in the plan.

A step that changes behaviour updates the affected `docs/01_architecture` page itself; there are no "Changed in SNN" notes
(D40).

## Status

Legend: `todo` · `in progress` · `done` · `blocked (reason)` · `split → ANNa/ANNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| A01 | Strict reader and `ComponentRegistry` | done | 8eedd89 | 2026-12-15 | D45. 438 ctest cases in Debug (20 new). Nothing uses them yet |
| A02 | Prefabs: load, extend, merge, spawn | done | 91689b1 | 2026-12-15 | D41, D45. 457 ctest cases in Debug (19 new). Nothing uses them yet |
| A03 | Sheets, `sprite` and `collider` | done | 85cc590 | 2026-12-15 | D43. 473 ctest cases in Debug (16 new). Only tests load sheets and prefabs |
| A04 | One animation format | done | fa64e75 | 2026-12-15 | D43, D45. 487 ctest cases in Debug (14 new). Only tests load animation sets |
| A05 | Tilesets and several tile images ⚑ | done | 77e2a76 | 2026-12-15 | D43. 494 ctest cases in Debug (10 new, 3 removed). Only tests load tileset files |
| A06 | One file per asset: items and interactions ⚑ | done | 2dd9109 | 2026-12-15 | D42. 498 ctest cases in Debug (6 new, 2 removed), 497 in Release. The first shipped content in the new format |
| A07 | The game's components | done | 7369447 | 2026-12-15 | D45. 520 ctest cases in Debug (22 new). Only tests load the prefabs |
| A08 | Scenes ⚑ | split → A08a/A08b | | | The plan's split point |
| A08a | The scene loader | done | 7717dec | 2026-12-15 | D44. 536 ctest cases in Debug (16 new), 535 in Release. Only tests load scenes |
| A08b | The content switch ⚑ | done | 8b59a97 | 2026-12-15 | D42, D44, D45. 544 ctest cases in Debug (11 new, 3 removed), 543 in Release. The game plays prefabs and scenes |
| A09 | Delete the old path, refresh the docs | done | fcbfeb1 | 2026-12-15 | D41, D43, D45. 489 ctest cases in Debug (14 new, 69 removed), 488 in Release. Prefabs and scenes are the only way to define an entity |
| A10 | Warps and touch triggers | done | cf9bfd3 | 2026-12-15 | D48. 510 ctest cases in Debug (21 new). The player walks between `route_1` and `viridian_forest`. Release not built |
| A11 | Branching interactions ⚑ | done | 87c4b78 | 2026-12-15 | D46. 525 ctest cases in Debug (15 new). The fox in `viridian_forest` trades a Potion for a Pokeball. Release not built |
| A12 | Tiled importer | done | 0cffe1d | 2026-12-15 | D49. 525 ctest cases in Debug (none new). Both scenes are generated from `maps/*.tmj`, with the same data |

## Discovered issues (not yet assigned to a step)

Add anything you find that is out of scope for the current step. Assign it to a step, or create one, when you plan.
Issues from the refactor that are still open are in [its progress](../02_refactor/PROGRESS.md#discovered-issues-not-yet-assigned-to-a-step).

| Found in | Issue | Proposed step |
|---|---|---|
| analysis | `steam_caves.json` (map 3) uses tiles and objects that don't exist. *A09:* it is in `archive/assets/`, still in the old map format, next to the metadata that defines them | owner (or A12) |
| asset plan | Bushes block at one point: their 0×0 colliders default to `solid: true`, and `AABB::intersects` is true for a zero-size box inside another. *A08b:* bushes have no collider | done in A08b |
| A04 | The PMD `Sleep` sheets have one row of frames, not 8, so `sleep` shows nothing for any direction but down, in both formats. Nothing plays `sleep` yet. The new format can say it as `"strips": {"down": 0}` with `"columns": 2` | when `sleep` is used |
| A09 | A very small but non-zero frame duration (a `durations` entry or a copy's `speed` far outside any real value) would still keep `AnimationSystem` busy for a very long time, as before. A minimum duration in `AnimationSet::read` would rule it out | when needed |
| A09 | `scripts/__pycache__/` is tracked by git, and its script is gone | owner |
| A10 | Nothing stops the player walking while a script runs (a `wait` step, the battle stub): only an overlay such as a dialogue freezes the session. A10 makes warps and touch triggers ignore entries then (D48), but the player can still wander off mid-script | A11 or owner |
| Pokemon folders | ~~PMD clips have different frame heights (Politoed: idle 64, walk 72), and sprites are drawn from the frame's bottom centre, so a creature shifts by half the difference (4 px) when it changes clip. Bulbasaur's are equal. A per-clip origin in the animation set (PMD frames are centred) would fix it~~ Fixed in height H02: a clip's `offset`, written by `import_pokemon.py` from each clip's `-Shadow.png`, puts its feet where Idle's are (Politoed's walk: `[0, -4]`) | done |
| A10 | ~~`InteractionSystem::Update` logs two INFO lines per interact press (`E pressed`, `HIT`) inside the fixed step~~ Removed in battle B04 | done |

## Session log

Newest first. One entry per session.

```
### YYYY-MM-DD — ANN <title> — <done | partial | split>
- Changed: <files/areas, 1–3 bullets>
- Behaviour change: <none | describe>
- Tests: <added/changed>
- Follow-ups: <items added to "Discovered issues" or next step notes>
```

<!-- entries go below this line -->

### 2026-12-16 — Pokemon sprite folders (after the battle plan) — done, tests pending
- Changed: sprite folders moved to `assets/textures/pokemon/<id>/` (`bulbasaur` from `textures/creatures/`,
  `politoed` from `textures/characters/`). New `scripts/import_pokemon.py` (with `--check`) replaces
  `import_pmd_animation.py`: per folder it writes the animation set, a wild prefab `pokemon/<id>` with its sort offset,
  collider and health bar offset read from the art, and a species stub if none exists (D63). `prefabs/creatures/bulbasaur`
  is replaced by the generated `pokemon/bulbasaur` (route_1 regenerated from its map). FORMAT §2, §4, new §5.1.
- Behaviour change: the Bulbasaur's collider is its shadow, 28×12 world px (was 32×24), its depth line 10 px lower
  (sort offset −15 image px, was −20) and its bar 4 px higher (offset 38, was 36). Every generated set has `run`. A
  wild Politoed prefab exists (`pokemon/politoed`), placed nowhere.
- Tests: `build-debug\tests\game_tests.exe -ts="ShippedContent"`. New: "every Pokemon sprite folder has its animation
  set, a wild prefab pokemon/<id> and a species". Changed: "game.json sets the health bars' look, ..." (Bulbasaur 38),
  "the Bulbasaur wanders, ..." (prefab id, collider, depth), "the sets of things that move ..." (comment).
- Follow-ups: the per-clip frame height shift, under *Discovered issues*.

### 2026-12-15 — A12 Tiled importer — done, tests pending
- Changed: `scripts/import_tiled.py` (with `--check`); `maps/route_1.tmj`, `maps/viridian_forest.tmj` and
  `maps/tilesets/summer.tsj`, written once from the scenes by a script that isn't kept. FORMAT §6.1 and the README say
  how to edit maps. D49 has the details.
- Content: both scenes regenerated. Same data: compared as parsed JSON with the files before; `viridian_forest` is
  byte for byte the same, `route_1` has one entity on one line instead of five.
- Behaviour change: none.
- Tests: no C++ change, so none added; `ShippedContentTests` covers the generated scenes. The importer was run on both
  maps (`--check` passes) and on a broken map in the scratchpad, which gave one error for each of 11 problems.
  Not run: ctest.
- Not verified: opening the maps in Tiled (no Tiled here). The owner should check that both look like the game.
- Build result: Debug, no warnings, boundary and layer checks pass.
- A11's tests passed and the trade works in the game (owner). A11's commit is 87c4b78.

### 2026-12-15 — A11 Branching interactions — done, tests pending
- Changed: steps `choice`, `if` (condition `hasItem`) and `take_item`; `InventoryService::take` (all or nothing, error
  `NotEnough`). `InteractionDirector` runs a stack of step lists; `StepContext` gained `enter` and `enterOnDone`.
  `TypeRegistry::addNested` reads and checks nested lists, with nested error paths. `IInteractionPresenter::showChoice`,
  `ChoiceState` and `StateFactory::MakeChoice`. D46 has the details.
- Public API (⚑): `IInteractionPresenter` and `StepContext` have new pure virtual functions; a presenter or step context
  outside the repo would have to add them. `InteractionAssetMetadata::steps` is a `StepList` (the same vector type).
- Content: `interactions/trades/potion_for_pokeball` (FORMAT §8.5) on the fox `trader_fox` in `viridian_forest`.
- Behaviour change: none for the existing scripts. The forest has a trader.
- Tests: 4 in `StepRegistryTests.cpp`, 5 in `InteractionDirectorTests.cpp`, 2 in `InventoryServiceTests.cpp`, 3 in
  `StateStackPresenterTests.cpp`, 1 in `ShippedContentTests.cpp` (and the forest's entity count). Fixtures:
  `scripts/interactions/` `trade`, `nestedBranches`, `declinableGift`; `broken/branches/`. `TestPresenter` records
  choices. Not run.
- Build result: Debug, no warnings, boundary and layer checks pass. Release not built.
- A10's tests passed and the player walks between the maps (owner). A10's commit is cf9bfd3.

### 2026-12-15 — A10 Warps and touch triggers — done, tests pending
- Changed: component `warp` (`WarpComponent`) and `WarpSystem`; `interactable.trigger: "touch"`, started by
  `InteractionSystem::UpdateTouch`. Both use the enter rule in `ecs/interaction/TriggerContact.h`. Schedule: `Warp` after
  `ItemPickup`, `TouchDetect` after `InteractionDetect`. `MapChangeFn` in `SessionContext`. `SessionContent::load` checks
  every placed warp's scene and spawn (`SceneLibrary::forEach`). `ComponentRegistry` parses every component before the
  first check, and `ComponentCheck::def<TDef>()` lets the warp and touch checks reject a solid collider. D48 has the
  details. Scene parser, spawner and prefab library untouched.
- Content: `prefabs/triggers/warp` (template). `route_1` has `to_viridian_forest` at the left end of the path and the
  spawn `from_viridian_forest`; `viridian_forest` has `to_route_1` at the bottom end of the path and `from_route_1`.
- Behaviour change: the two maps are connected. A `touch` interactable, a warp with a solid collider and a warp to a
  missing scene or spawn are new load errors. Component check errors keep their order.
- Tests: `WarpSystemTests.cpp` (5 cases); 4 in `InteractionSystemTests.cpp`, 4 in `GameComponentsTests.cpp`, 4 in
  `GameSessionTests.cpp`, 2 in `ShippedContentTests.cpp`, 1 each in `ComponentRegistryTests.cpp` and
  `SessionContentTests.cpp`. Changed: the schedule order and context (`SessionScheduleTests.cpp`), the trigger error, the
  entity counts of both shipped scenes, the prefab count of `fixtures/session/` (a warp on the `corner` spawn of
  "second"). Not run.
- Build result: Debug, no warnings, boundary and layer checks pass. Release not built.
- Docs: FORMAT.md, ARCHITECTURE.md §5.3, the `game-ecs`, `game-session` and `engine-ecs` pages, the `rpg-engine-dev`
  skill (gitignored, so not in the commit).
- Follow-ups: two rows in *Discovered issues*. The status table's commit column is filled by the next session.

### 2026-12-15 — A09 Delete the old path — done
- Changed: everything on the plan's A09 list is deleted, and with it what lost its last user: `Atlas`, `ClipResolver`,
  `CollisionData`, the `defaults` and root sections of `AssetDatabase`, `anyIdStartsWith`, and the three scripts that wrote
  old formats. `PlayerFactory` is now `ecs/player/PlayerCarryOver`; `RenderData::autoScale` is `imageScale`
  (`metadata/ImageScale.h`). `assets/_archive/` and `steam_caves.json` are in `archive/assets/`. Details in D41, D43, D45.
- Behaviour change: none in play. FORMAT §7 was wrong about the draw depth: no prefab ever used the collider for it.
- Tests: the migration tests and their fixtures are gone. New: `ShippedContentTests.cpp` (8 cases, on `assets/` itself) and
  `SpriteDepthTests.cpp`. `AssetDatabaseTests.cpp` and `AnimationSystemTests.cpp` cover the same generic behaviour with
  sections of their own and with animation sets. Not run.
- Build result: Debug and Release, no warnings, boundary and layer checks pass.
- A08b's tests passed (owner: 544 in Debug, 543 in Release) and the game ran without errors.
- Docs: ARCHITECTURE.md, the module pages, FORMAT.md and the `rpg-engine-dev` skill (gitignored, so not in the commit).
- For A10: add `warp` in `ecs/GameComponents`. `requestMapChange(sceneId, spawn)` already takes what a warp says.

### 2026-12-15 — A08b The content switch — done
- Changed: `scripts/convert_assets.py` wrote the sheet, the tileset, 33 props and both scenes. The creature files moved to
  `assets/`, `game.json` replaced `manifest.json`, `steam_caves.json` is a draft. `SessionContent` (new) loads the prefabs
  and scenes; `GameSession` enters scenes by id and spawn name. `MapCatalog`, `kFallbackSpawn` and the speeds in
  `GameConfig` are gone. Details in D42, D44, D45.
- Behaviour change: bushes don't block any more (FORMAT §9.4).
- Tests: `SceneMigrationTests.cpp` (5 cases: both maps and all 33 props, old against new), `SessionContentTests.cpp` (4),
  one each in `PokemonGameTests.cpp` and `ContentManifestLoaderTests.cpp`. `GameSessionTests.cpp` runs on
  `fixtures/session/`. Not run.
- Build result: Debug and Release, no warnings, boundary and layer checks pass.
- A08a's tests passed (owner, Debug and Release).
- For A09: the old path is only used by tests now. `ARCHITECTURE.md` and the `rpg-engine-dev` skill still describe the
  manifest, archetypes and map files. `takePlayerCarryOver` and `applyPlayerCarryOver` in `PlayerFactory.h` must stay.

### 2026-12-15 — A08a The scene loader — done
- Changed: `Scene`, `SceneParser`, `SceneLibrary` and `SceneSpawner` in `session/`, beside the old map loader. Every scene
  is compiled at load, with named spawns and the target key `<scene>/<id>`. D44 has the details.
- Behaviour change: none. `PokemonGame` doesn't load prefabs or scenes yet.
- Tests: `SceneParserTests.cpp` (10 cases), `SceneLibraryTests.cpp` (6, spawner included), with `TestScenes.h` and
  `fixtures/scenes/`.
- First run (owner): 1 failure. A scene file that isn't an object also got a false "size" error. Fixed, not run again.
- Build result: Debug, no warnings, boundary and layer checks pass. Release not built.
- A07's tests passed (owner, 519 of 519; Debug lists 520, Release one fewer).
- For A08b: load the `PrefabLibrary` and `SceneLibrary` in `PokemonGame::CreateInitialState` (the database is final
  there), and compare both shipped maps with the old loader.

### 2026-12-15 — A07 The game's components — done, tests pending
- Changed: `ecs/GameComponents` registers nine components (FORMAT §7, all but `warp`); `PokemonGame` owns the
  `ComponentRegistry`. `JsonReader` gained `range` (with `Range<T>`) and reads lists of `[x, y]`. D45 has the details.
- `AnimationSystem` plays an entity without a direction facing down, which resolves the A04 issue about animated props.
- Prefabs: player, wild base, Bulbasaur, Charmander, fox and pickup, as fixtures in `tests/game/fixtures/creatures/`.
- Behaviour change: none. Every animated entity in the game has a direction already.
- Tests: `GameComponentsTests.cpp` (11 cases), `CreaturePrefabTests.cpp` (6, the prefabs against `makePlayer` and
  `makeWildPokemon`), three in `JsonReaderTests.cpp`, one each in `AnimationSystemTests.cpp` and `PokemonGameTests.cpp`.
  `AnimationSetMigrationTests.cpp` uses the new prefab ids. Not run.
- Found: an old entity starts on the clip `walk` and changes to `idle` at its first update; the prefabs start on `idle`.
- Build result: Debug, no warnings, boundary and layer checks pass. Release not built.
- A06's tests passed (owner, Debug and Release).
- Follow-ups for A08b: move the fixture prefabs, sheet and animation sets to `assets/`; remove the speeds from `GameConfig`.

### 2026-12-15 — A06 One file per asset: items and interactions — done, tests pending
- Changed: `Item` and `Interaction` are `registerFiles` kinds, loaded by folder in `GameAssets::registerAndLoad`.
  `registerFiles` takes a validator and gives `read` the id; `ValidationContext` reports at a path in the file; `JsonReader`
  gained `forEachObject` and `contains`; step and effect parsers use `JsonReader`. D42 has the details.
- Content: both items and all four interactions moved to `assets/items/` and `assets/interactions/`, with the new key names.
  `items.json` is gone. `route1_wild_gift` is now `route1/wild_gift` (two uses in `simple_summer.json`) and `oak_intro` is
  `trainers/oak_intro`, as in FORMAT §8.
- Build: `copy_assets` removes the old copy first.
- Behaviour change: none in play. Unknown keys and categories in these files now stop the start.
- Tests: `ItemInteractionMigrationTests.cpp` (2 cases, the shipped files against their old entries), two new in
  `JsonReaderTests.cpp`, one in `SheetTests.cpp`, one in `GameAssetsTests.cpp`. The registry, item and interaction tests are
  rewritten for the new reader, with two cases merged into others. Fixtures `items.json` etc. became folders. Not run.
- Build result: Debug and Release, no warnings, boundary and layer checks pass.
- A05's tests passed (owner, 494 of 494).

### 2026-12-15 — A05 Tilesets and several tile images — done, tests pending
- Changed: `Tileset` (`content/`) and `TerrainType` (`core/`); `Map` holds `TileLayer`s and `Tile` only terrain and
  traversal; `MapRenderer` (`state/`) draws the layers; `submitTile` takes a texture handle and a rectangle, and
  `RenderSystem` no longer needs the `Render` repository. D43 has the details.
- Removed: `EngineConfig::tileSheetPath` (public API, Flappy's use too), the manifest's `tileSheet`, `Map::set_tile`.
- `MapSpawner::buildMap` turns a map's old tile names into one tileset, until A08b.
- Behaviour change: none intended for the shipped maps. A tile image that can't be decoded no longer stops the start (D43).
- Tests: `TilesetTests.cpp` (4 cases, one against the 63 old tiles), `MapRendererTests.cpp` (2, one map drawn from two
  images), two new in `MapTests.cpp`, one in `MapSpawnerTests.cpp`, one in `RenderSystemTests.cpp`, where the three
  tile sheet cases are gone. Not run.
- Build: Debug, no warnings, boundary and layer checks pass.
- A04's tests passed (owner, 487 of 487).

### 2026-12-15 — A04 One animation format — done, tests pending
- Changed: `AnimationSet` (with `rows8`, `strips`, `copy`) and `Rows8`, which replaces the game's `PmdDirectionOrder.h`;
  the `animation` component; `sprite.sheet` and `frame` optional with an `animation`, whose set then gives the scale of the
  sprite, sort offset and collider (A03's follow-up); `AnimationSystem` looks in the sets first. D43 and D45 have the details.
- `scripts/import_pmd_animation.py` writes the new format. Its output for Bulbasaur equals FORMAT §9.2.
- Behaviour change: none. No game loads animation sets yet.
- Tests: `AnimationSetTests.cpp` (5 cases), `AnimationSetMigrationTests.cpp` (4: the three sets and prefabs against their old
  entries), four new in `EngineComponentsTests.cpp`, one in `AnimationSystemTests.cpp`. Not run.
- Build: Debug, no warnings, boundary and layer checks pass.
- A03's tests passed (owner, 473 of 473).
- Follow-ups: two rows in *Discovered issues* (animated props without a direction, the `Sleep` sheets). The `politoed` set
  needs a `run` clip that the script doesn't write: `"run": {"copy": "walk", "speed": 2}` (A08b; it's in the fixture).

### 2026-12-15 — A03 Sheets, `sprite` and `collider` — done, tests pending
- Changed: `Sheet`; `AssetDatabase::registerFiles` and `loadFolder` (one file per asset, also for A04 to A06);
  `engine/ecs/EngineComponents` (`sprite`, `collider`); `ComponentCheck` can look up assets and require another component, so
  `ComponentRegistry::parse` takes the database; `JsonReader::child` and `keys`. D43 and D45 have the details.
- `SpriteAssetComponent::sortOffset` is optional and only prefabs set it. The depth rule moved from
  `GameplayState::Render` to `spriteDepth` (`ecs/graphics/SpriteDepth.h`), unchanged for old entities.
- Behaviour change: none. No game calls `loadFolder` or loads prefabs yet.
- Tests: `SheetTests.cpp` (3 cases), `EngineComponentsTests.cpp` (6), `PropPrefabTests.cpp` (5: the tree, banner and bush of
  FORMAT §9 against their old entries, and `spriteDepth`), two new in `JsonReaderTests.cpp`. Not run.
- Build: Debug, no warnings, boundary and layer checks pass.
- A02's tests passed (owner).
- Follow-ups: A04 makes `sprite.sheet` and `frame` optional when there is an `animation`, and then `collider` has to take
  its scale from the animation set.

### 2026-12-15 — A02 Prefabs — done, tests pending
- Changed: new `engine/ecs/PrefabLibrary` and `engine/assets/AssetFiles` (`findAssetFiles`: folder, suffix and `_` rules of
  D42, also for A06). `JsonReader` gained `object` and `MissingKeys`, `ComponentRegistry` gained `templateErrors`.
  D45 has the details decided here.
- Behaviour change: none. No game loads prefabs yet.
- Tests: `PrefabLibraryTests.cpp` (14 cases), `AssetFilesTests.cpp` (3), two new cases in `JsonReaderTests.cpp`. Not run.
- Build: Debug, no warnings, boundary and layer checks pass.
- A01's tests passed (owner, 438 of 438).
- Follow-ups: the library is loaded from a finalized `AssetDatabase`, so a broken section and a broken prefab show up in
  two separate runs until A08 reports them together. A null for a key inside a component that its parent doesn't have
  (`"collider": {"siez": null}`) is ignored, as in RFC 7396; only component names are checked.

### 2026-12-15 — A01 Strict reader and `ComponentRegistry` — done, tests pending
- Changed: new `engine/assets/JsonReader`, `engine/ecs/ComponentRegistry` (with `ComponentCheck`) and
  `engine/ecs/SpawnContext.h` (with `ComponentDefs`). No existing code changed. D45 has the details decided here.
- Behaviour change: none. No game uses the new classes yet.
- Tests: `JsonReaderTests.cpp` (12 cases), `ComponentRegistryTests.cpp` (8). Not run. The asserts on a duplicate name
  or definition type have no test, because they abort.
- Build: Debug, no warnings, boundary and layer checks pass. `Flappy.exe` wasn't relinked: the owner had it running.
- Before this step: the merge of `flappy` changed only docs, and the last ctest run on that code passed 418 of 418.
- Follow-ups: A02 has to tell a missing required key from other errors, for `template` prefabs (`JsonReader` reports
  plain strings). A03 is the first step whose checks look up other assets, so it gives `ComponentCheck` a way to do
  that. A07 adds `JsonReader::range`, which the `creature` example in FORMAT §7 uses.

### 2026-12-15 — Asset format plan — done
- Changed: `docs/04_assets/PLAN.md` (A01–A12) and `docs/04_assets/FORMAT.md` (target format, interactions, migration example);
  D41–D47; this file's *Next step*, status table and three *Discovered issues* rows. No code or content.
- Behaviour change: none.
- Tests: none added. A throwaway script checked the migration example of FORMAT §9 against the current content: 4 entities,
  77 tiles, 63 tileset rectangles and 6 clips give the same values.
- Afterwards: the owner accepted D42 and D47. `flappy` merged without conflicts. The merged tree builds in Debug; its tests
  haven't been run.
