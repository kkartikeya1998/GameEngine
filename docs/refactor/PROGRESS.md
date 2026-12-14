# Refactor progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Target: [ARCHITECTURE.md](../../ARCHITECTURE.md) · Decisions: [DECISIONS.md](DECISIONS.md)

## Next step

**A10**, warps and touch triggers, of the asset format plan ([docs/assets/PLAN.md](../assets/PLAN.md), format in
[FORMAT.md](../assets/FORMAT.md)), once the owner reports that A09's tests pass in Debug and Release and the game plays
as before (then set A09 to `done`).
**The owner runs the tests**: see *How to use this plan* there.

S01–S30 are done. A step that changes behaviour updates the affected `docs/architecture` page itself; there are no
"Changed in SNN" notes (D40).

## Status

Legend: `todo` · `in progress` · `done` · `blocked (reason)` · `split → SNNa/SNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| S01 | Engine test harness | done | 29acc43 | 2026-12-07 | doctest v2.5.3, 45 ctest cases, 1 `should_fail` |
| S02 | Game library + game tests | done | d0b9ad3 | 2026-12-07 | D12. 33 game ctest cases, 2 `should_fail` (S04) |
| S03 | Hardening: nodiscard, hangs, JSON UB | done | 29c766d | 2026-12-07 | D13. 103 ctest cases (25 new), `EntityID{}` = `NullEntity` |
| S04 | InventoryService ⚑ | done | dc4f0ad | 2026-12-07 | D1 implemented, D14. 108 ctest cases, 1 `should_fail` (S27) |
| S05 | GameConfig + Random | done | 5f265ce | 2026-12-07 | D2 implemented, D15. 134 ctest cases, 1 `should_fail` (S27) |
| S06 | FrameTime + fixed step ⚑ | done | dd21b9c | 2026-12-07 | D4 implemented, D16. 140 ctest cases, 1 `should_fail` (S27) |
| S07 | Application owns game, hooks, shutdown ⚑ | done | b1bc296 | 2026-12-07 | D9 implemented, D5 hook added (used from S12), D17. 148 ctest cases, 1 `should_fail` (S27) |
| S08 | SystemScheduler | done | 044d4ae | 2026-12-07 | D18. 157 ctest cases, 1 `should_fail` (S27). Unused until S11 |
| S09 | EventBus | done | 816f39d | 2026-12-07 | D19. 175 ctest cases, 1 `should_fail` (S27). Unused until S12 |
| S10 | GameSession | done | a5a05d4 | 2026-12-07 | D20. 183 ctest cases, 1 `should_fail` (S27). Not split. `InteractionManager`/`GameplayEventHandler` stay in `GameplayState` (S14/S12) |
| S11 | Session schedule + fixed step | done | 99ce05c | 2026-12-07 | D21. 190 ctest cases, 1 `should_fail` (S27). Order per ARCHITECTURE §5.3 |
| S12 | Events → EventBus ⚑ | done | 4e64d33 | 2026-12-08 | D1, D5 implemented, D22. 192 ctest cases, 1 `should_fail` (S27). `InteractionManager` holds the subscriptions (D20) |
| S13 | Map change flow | done | 5a7739e | 2026-12-08 | D23. 201 ctest cases, 1 `should_fail` (S27). Inventory and health carried over (owner) |
| S14 | Interaction port + director | done | 0ab4998 | 2026-12-08 | D24. 211 ctest cases, 1 `should_fail` (S27). Director owned by `GameSession`; Wait counts session time |
| S15 | Navigation port + Traversal | done | 8631438 | 2026-12-08 | D25. 223 ctest cases, 1 `should_fail` (S27). Port implemented by `SessionNavigation` in `session/` (owner); AI signature unchanged |
| S16 | MapParser / MapSpawner | done | 4faf4b4 | 2026-12-08 | D26. 233 ctest cases, 1 `should_fail` (S27). Not split. Banner interaction honoured |
| S17 | check_layers + header diet | done | b71a521 | 2026-12-08 | D27. 233 ctest cases, 1 `should_fail` (S27). `assets/` → `content/`, `PokemonGame` → `app/` |
| S18 | Asset validation phase | done | 75a9bee | 2026-12-08 | D28 (D13 decided: guards stay). 243 ctest cases, 1 `should_fail` (S27) |
| S19 | AssetHandle + link phase | done | a7f1d95 | 2026-12-08 | D29. 251 ctest cases, 1 `should_fail` (S27). Not split |
| S20 | Manifest + asset resolver ⚑ | done | 52067c8 | 2026-12-08 | D10 accepted, D12 superseded, D30. 264 ctest cases, 1 `should_fail` (S27). `/assets/` tracked and restructured |
| S21 | Interaction steps as types | done | 27bb98b | 2026-12-08 | D6 implemented, D8 superseded, D31. 281 ctest cases, 1 `should_fail` (S27). No content change |
| S22 | Item effects registry | done | 7b0551d | 2026-12-08 | D32. 291 ctest cases, 1 `should_fail` (S27). Potion migrated to `effects` (owner) |
| S23 | ResourceCache | done | 7ec7ece | 2026-12-08 | D33. 299 ctest cases, 1 `should_fail` (S27). Each texture/font file loaded once |
| S24 | Engine render value types ⚑ | done | c495f1c | 2026-12-08 | D34 (owner chose the API). 308 ctest cases, 1 `should_fail` (S27). Not split; no SFML in game code |
| S25 | Event-driven input ⚑ | done | 9a12f20 | 2026-12-08 | D35 (owner chose the API). 324 ctest cases, 1 `should_fail` (S27). Not split |
| S26 | Sort keys + culling | done | e48ff67 | 2026-12-08 | D36. 332 ctest cases, 1 `should_fail` (S27). steam_caves checked by a unit test (not loadable) |
| S27 | ECS API cleanup | done | a4f084d | 2026-12-08 | D37 (owner chose the test and API). 338 ctest cases = 153 + 184 doctest + 1 death test, no `should_fail`. Not split |
| S28 | Sparse-set storage | done | 54e1905 | 2026-12-08 | D38 (owner chose the guard and page layout). 350 ctest cases in Debug = 164 + 184 doctest + 2 death tests, 349 in Release (+1). Not split (owner) |
| S29 | Spatial index | done | 7203bd8 | 2026-12-08 | D39 (owner chose freshness and "nearest"). 374 ctest cases in Debug = 164 + 208 doctest + 2 death tests, 373 in Release |
| S30 | Docs refresh + cleanup | done (S30a/S30b/S30c) | | 2026-12-08 | Owner: code first, then docs |
| S30a | Cleanup | done | 9efbbaf | 2026-12-08 | D40. 373 ctest cases in Debug = 164 + 207 doctest + 2 death tests, 372 in Release |
| S30b | Content validation | done | 231b51d | 2026-12-08 | D40. 382 ctest cases in Debug = 168 + 212 doctest + 2 death tests, 381 in Release |
| S30c | Docs | done | 3370eed | 2026-12-08 | D40. Docs review in the session log. 382 ctest cases in Debug, 381 in Release (unchanged) |

### Asset format

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| A01 | Strict reader and `ComponentRegistry` | done | 5a48871 | 2026-12-15 | D45. 438 ctest cases in Debug (20 new). Nothing uses them yet |
| A02 | Prefabs: load, extend, merge, spawn | done | 924fb98 | 2026-12-15 | D41, D45. 457 ctest cases in Debug (19 new). Nothing uses them yet |
| A03 | Sheets, `sprite` and `collider` | done | c6eef92 | 2026-12-15 | D43. 473 ctest cases in Debug (16 new). Only tests load sheets and prefabs |
| A04 | One animation format | done | 80873a0 | 2026-12-15 | D43, D45. 487 ctest cases in Debug (14 new). Only tests load animation sets |
| A05 | Tilesets and several tile images ⚑ | done | 91dbb55 | 2026-12-15 | D43. 494 ctest cases in Debug (10 new, 3 removed). Only tests load tileset files |
| A06 | One file per asset: items and interactions ⚑ | done | 88cfbd1 | 2026-12-15 | D42. 498 ctest cases in Debug (6 new, 2 removed), 497 in Release. The first shipped content in the new format |
| A07 | The game's components | done | 2461598 | 2026-12-15 | D45. 520 ctest cases in Debug (22 new). Only tests load the prefabs |
| A08 | Scenes ⚑ | split → A08a/A08b | | | The plan's split point |
| A08a | The scene loader | done | 64bc349 | 2026-12-15 | D44. 536 ctest cases in Debug (16 new), 535 in Release. Only tests load scenes |
| A08b | The content switch ⚑ | done | 03c106c | 2026-12-15 | D42, D44, D45. 544 ctest cases in Debug (11 new, 3 removed), 543 in Release. The game plays prefabs and scenes |
| A09 | Delete the old path, refresh the docs | done, tests pending | | 2026-12-15 | D41, D43, D45. 489 ctest cases in Debug (14 new, 69 removed), 488 in Release. Prefabs and scenes are the only way to define an entity |
| A10 | Warps and touch triggers | todo | | | |
| A11 | Branching interactions ⚑ | todo | | | |
| A12 | Tiled importer | todo | | | |

## Discovered issues (not yet assigned to a step)

Add anything you find that is out of scope for the current step. Assign it to a step, or create one, when you plan.

| Found in | Issue | Proposed step |
|---|---|---|
| analysis | `steam_caves.json` (map 3) uses tiles and objects that don't exist. *A09:* it is in `archive/assets/`, still in the old map format, next to the metadata that defines them | owner (or A12) |
| analysis | Existing skills are named `SKILLS.md` and are not loaded by Claude Code (must be `SKILL.md`) | owner |
| setup | `.claude/` is gitignored, so the `rpg-engine-dev` skill exists only on this machine | owner |
| S04 | `UseOutcome`/use feedback is only logged (INFO); the inventory menu shows no message when a use fails. Unreachable today because emptied stacks disappear on refresh | UI step |
| S05 | UI pixel sizes (panel 600×120 / 400×300 / 600×150, font sizes, paddings) are fixed pixels, not viewport-relative; fine at 1024×576 but won't scale if the resolution changes. S24 changed only the types, not the sizes | UI step |
| S11 | No render interpolation: positions change only in fixed steps (60 Hz) and frames that run 0 or 2 steps may look uneven at a 60 fps cap. `FrameTime::alpha` is unused. Only matters if the owner sees jitter | S26 (or a new step) |
| S20 | `copy_assets` copies all of `assets/` (about 9 MB) on every build. *A06:* it removes the old copy first, so deleted files don't stay there. `copy_directory_if_different` needs CMake 3.26 (project minimum is 3.20) | owner (raise the minimum) |
| S19 | Interaction step `animationId` and `trainerId` aren't linked: no section holds script animations or trainers (the `Animation` step is a no-op TODO). S21 kept both as they were (D31) | battle / animation step (new) |
| S21 | One-shot target keys are `<map id>/<list>/<index>` (D31): reordering or inserting entries in a map file's lists changes later keys. Harmless while flags are session-scoped; a save system will want a placement `"id"` in map files (content change, owner). *A08b:* solved, the keys are `<scene>/<id>` | done in A08b |
| S22 | Using an item whose `interaction` effect arrives while a script runs spends the item and starts nothing (the director ignores the request). Only reachable while a Wait step runs | UI / item step |
| S16 | Map ids are plain `int` (D23, D26). A `MapId` type would make map ids and other ints impossible to mix up. *A08b:* scene ids are strings | done in A08b |
| S27 | `each` has no early exit. *S29:* both "first match" loops now query the `SpatialIndex`, whose `query` can stop early (D39), so no caller needs it today. Add it (or a `view` range, D38) when one does | when needed |
| S01 | In Git Bash, `PATH` finds Git for Windows' `libstdc++-6.dll` before ucrt64's, so `PokemonProject.exe` started from Git Bash fails with `0xc0000139`. Tests avoid it (D11). PowerShell is fine. *S30c:* documented in `README.md` | owner |
| asset plan | Bushes block at one point: their 0×0 colliders default to `solid: true`, and `AABB::intersects` is true for a zero-size box inside another. *A08b:* bushes have no collider | done in A08b |
| A04 | The PMD `Sleep` sheets have one row of frames, not 8, so `sleep` shows nothing for any direction but down, in both formats. Nothing plays `sleep` yet. The new format can say it as `"strips": {"down": 0}` with `"columns": 2` | when `sleep` is used |
| A09 | A very small but non-zero frame duration (a `durations` entry or a copy's `speed` far outside any real value) would still keep `AnimationSystem` busy for a very long time, as before. A minimum duration in `AnimationSet::read` would rule it out | when needed |
| A09 | `scripts/__pycache__/` is tracked by git, and its script is gone | owner |

## Session log

Newest first. One entry per session.

```
### YYYY-MM-DD — SNN <title> — <done | partial | split>
- Changed: <files/areas, 1–3 bullets>
- Behaviour change: <none | describe>
- Tests: <added/changed>
- Follow-ups: <items added to "Discovered issues" or next step notes>
```

<!-- entries go below this line -->

### 2026-12-15 — A09 Delete the old path — done, tests pending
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
- Changed: `docs/assets/PLAN.md` (A01–A12) and `docs/assets/FORMAT.md` (target format, interactions, migration example);
  D41–D47; this file's *Next step*, status table and three *Discovered issues* rows. No code or content.
- Behaviour change: none.
- Tests: none added. A throwaway script checked the migration example of FORMAT §9 against the current content: 4 entities,
  77 tiles, 63 tileset rectangles and 6 clips give the same values.
- Afterwards: the owner accepted D42 and D47. `flappy` merged without conflicts. The merged tree builds in Debug; its tests
  haven't been run.

### 2026-12-08 — S30c Docs — done
- Changed: `docs/architecture/**` rewritten from the code, one page per current module: engine core, ecs, render,
  assets, events (new), input (new), support; game core, events (new), content (new, replaces game-assets), world,
  ecs, domain (new), session (new), state-ui (new, replaces game-states-ui), app (new). `project-overview.md` has the
  layer graph, component graph, frame sequence and startup/asset-load flow; every module page has a class diagram
  and at least one flowchart or sequence diagram (ECS, fixed-step schedule with the SpatialIndex rebuild/re-index,
  map change, interaction, item use, input, render). No "Changed in SNN" notes. `ECS_ARCHITECTURE.md` and
  `RESOURCE_MANAGEMENT.md` folded in (engine-ecs §4, engine-assets, engine-render) and deleted; `README.md` rewritten
  as the entry point (build, run, controls, layout, links, demo gif). ARCHITECTURE.md retitled (no longer "target"),
  §4/§5 headings, wrong signatures fixed, the unimplemented items marked *Not implemented* and listed in §9.
- Code (comments and dead code only): `InventoryState`'s `openFlag` parameter removed (no caller passed it);
  comments that described old code or history fixed in `KeyBindings.h`, `Atlas.h`, `AssetDatabase.cpp`
  (`applyDefaults`), `CreatureAISystem.h` (facing), `WildPokemonFactory.cpp`, `UISystem.h` (`Render`,
  `HandleDefaultBack`), `PauseState.cpp` (twice), `InventoryService.h` (`grant`: content item ids are checked at
  load), `InventoryState.cpp`.
- Behaviour change: none.
- Tests: none added (no behaviour change). ctest: Debug 382 = 168 + 212 + 2, Release 381. Both builds no warnings,
  boundary OK (103 files), layers OK (123 files). Debug smoke run (script, PowerShell): exit 0, no `[ERROR]`/`[FATAL]`,
  `MapLinks: 2 maps checked`, maps 1 → 2 → 1 loaded, Pause and Inventory entered and exited. Not verified: how the
  screens looked, walking, interaction and item use in the window (covered by tests only).
- Docs review (claims checked, by script over every page in `docs/architecture` and `README.md`): every class in a
  class diagram and every sequence-diagram participant exists in the code (`git grep -w`); every backticked
  repository path exists; every relative link resolves; Mermaid labels are quoted, use `#lt;`/`#gt;` and have no `;`;
  no "Changed in S"; no control characters. No `file:line` references are used (files only).
- Docs review (claims checked by hand against the code): the stage table and system order
  (`SessionSchedule.cpp`); the SpatialIndex rebuild first and re-index after each mover (`SessionSpatial`,
  `GameSession.cpp`); map change order, with everything that can throw before `replaceMap`; interaction flow
  (director guards, `done()` token and run/step numbers, `MapLoaded` abort, one-shot flags); item use (one item
  removed before effects run, then `ItemUsed`); interaction detection (8 px reach, nearest by box centres, ties to the
  lower id); sort-key bit layout and `stable_sort`; sprite culling (view plus one tile) and `Culling::visibleTiles`;
  `ResourceCache` placeholder + one ERROR; `AssetDatabase` lifecycle and `file:id: Section: message` errors;
  `EventBus` rounds (4) and `Subscription` lifetime; `StateMachine` deferred ops (8 rounds), `Clear` order, render
  walk; blocking defaults (`BlocksUpdateBelow` true, `BlocksRenderBelow` false); `GameClock` clamp, 60 Hz, 5 steps;
  key bindings; the layer table against `check_layers.cmake`; `Application` member order; `LaunchOptions`
  precedence; `main`'s exit codes (2 bad argument, 1 exception).
- Docs review (fixes made): `Vec<T>` → `Vec2<T>`; `Subscription`'s member is `id_`; `GameContext` lifetime wording;
  the overview's include-cycle explanation, with `IGameState` and `IInteractionPresenter` added to its diagram;
  the link-error wording in game-content; the `MovementState` values; draw stats "at most every 5 s"; `state` and
  `ui` may include each other; `Random` is a game core type, not engine support. In ARCHITECTURE.md: `InputEvent` →
  `WindowEvent`, `render_` → `window_` + `renderSystem_`, `&validateItem` → `&ItemMetadata::validate`,
  `GameContext::content` added, `GameSession` takes `int` map ids and `const PlayerControlComponent&`, the session
  doesn't hold subscriptions (the director does), no `IInventoryView`, `InventoryError` (not `UseError`), no
  `InteractionStarted` event, `FrameTime::alpha` unused.
- Follow-ups: S01 Git Bash row now documented. The local `rpg-engine-dev` skill (gitignored) still says
  `docs/architecture` is "as of 8c8e9d2 plus Changed in SNN notes"; updated on this machine.

### 2026-12-08 — S30b Content validation — done
- Changed: `IAssetResolver::check` (+ `resolveChecked`): a content reference must stay inside the asset root and name
  a file; `FileSystemAssetResolver` implements it (an empty root checks nothing). The `Render`/`Animation` parsers
  (`AssetDatabase`) and the `PmdAnimation` parser (`GameAssets`) resolve textures through it; the manifest loader
  checks every entry with it. New `session/MapLinks` (`check`, `checkAll`): every listed map is parsed, its file id
  compared with the manifest's, and its tile render ids, archetypes, `species<id>` archetypes, item ids and
  `interaction` overrides checked; `PokemonGame::CreateInitialState` runs it. `speciesArchetype(int)` added to
  `WildPokemonFactory.h` (shared by the spawner and the check). D40 extended.
- Behaviour change: startup now fails (FATAL, exit 1) on a texture reference that leaves the root or names a missing
  file, on a manifest path that leaves the root, and on any bad reference in a listed map, a map file whose `id`
  isn't the listed one, or a listed map that doesn't parse. Before, textures became a placeholder + ERROR at first
  use and map problems were logged and skipped when that map spawned (or threw on load). Shipped content passes.
- Tests: `FileSystemAssetResolverTests` +3 (existing/missing/`..` inside, leaving the root incl. an absolute path,
  `resolveChecked` and the empty root), `AssetDatabaseTests` +1 (both texture errors as `file:id` content errors;
  the resolve test now uses a temp root holding the files), `ContentManifestLoaderTests` (fixture gains a `..` entry:
  9 errors), new `MapLinksTests` (5: clean map, every unknown reference once with its place, a parsed file, a clean
  `checkAll`, one exception for an id mismatch + a missing file + a bad map). ctest: Debug 382 = 168 + 212 + 2,
  Release 381 = 168 + 212 + 1.
- Verified: both builds no warnings, boundary OK (103 files), layers OK (123 files: +2). Debug smoke run (script):
  exit 0, no `[WARN ]`/`[ERROR]`/`[FATAL]`, `MapLinks: 2 maps checked`, maps 1/2/1 loaded, 7 `ResourceCache: loaded`
  lines, `129 draws submitted` on map 1, `64` on map 2. Negative runs on a copy of the assets (`--assets`): an
  `objects.json` texture rewritten to `assets://../...` → exit 1, FATAL `objects.json:SS_Object_Campfire: Render:
  texture '...' leaves the asset root`; a map object archetype renamed → exit 1, FATAL `MapLinks: 1 content error:
  ...simple_summer.json: map_objects[0]: unknown archetype 'SS_Object_Nope'`. Not verified: how the overlays looked;
  the window opens briefly before a MapLinks failure closes it (the check runs after the window is created).
- Follow-ups: none new. Discovered issues S19 (map link pass) and S20 (resolver) closed.

### 2026-12-08 — S30a Cleanup — done
- Changed: S30 split into S30a cleanup, S30b content validation, S30c docs (owner; PLAN). `tbd/` deleted:
  `HealthComponent` → `game/ecs/health/`, `LifetimeComponent` + `LifetimeSystem` → `game/ecs/lifetime/` (7 includes
  updated; same `ecs` layer, so no CMake or `check_layers` change). Owner-picked discovered issues: the idle roll uses
  `IDLE_TIMER_MAX_ADD` (`CreatureAISystem::idleJitter`, same 0–199 hundredths); `healAmount`/`interactionId` parsing
  removed; `GameSession::world() const` added and `GameplayState::Render` reads a `const Registry&`. Leftover code:
  `ComponentAssetRepository`'s JSON-section constructors (only tests used them) and its `json.hpp` include. Stale
  comments fixed: `IAssetRepository` (`AssetManager`), `ComponentAssetRepository` (deleted repository classes),
  `EngineExceptions` (`Game::Run`/`Game::Update`), `SFMLRenderer.cpp` (`Game`'s constructor), `AssetError.h` and
  `Result.h` (`exceptions/` paths → `utility/`), `RenderSystem::endFrame` (says it clears; `beginFrame` does),
  `PmdDirectionOrder` (said 4 rows; maps 8), `InventorySystem.h` (item use and the always-0 overflow), `PauseState.cpp`
  (`OnResume` doesn't exist), `EngineServices.h` (event queue → bus), `InventorySystemTests.cpp` (`handleItemConsumed`).
  D40.
- Behaviour change: an item with `healAmount` or `interactionId` now fails the load ("... is no longer supported;
  write \"effects\" instead") instead of loading with a WARN. Shipped content has neither. Nothing else.
- Tests: `ItemMetadataTests`: the two legacy cases replaced by one (both keys are a parse error, also with an empty
  `effects`). `CreatureAISystemTests` bounds the idle timer by `IDLE_TIMER_MAX_ADD`. `GameSessionTests` reads through
  the const `world()`. `RenderSystemTests`/`StateMachineTests` build the empty repository from a map. ctest: Debug
  373 = 164 + 207 + 2, Release 372 = 164 + 207 + 1.
- Verified: both builds no warnings, boundary OK (103 files), layers OK (121 files). Debug smoke run (script, window in
  front): Enter, F5 held (map 2), F5 tap (map 1), Escape twice, I twice, exit 0; no `[WARN ]`/`[ERROR]`/`[FATAL]`;
  maps 1/2/1 loaded; 7 `ResourceCache: loaded` lines; `129 draws submitted` on map 1, `64` on map 2. Not verified:
  how the pause/inventory overlays looked (no screen).
- Follow-ups: unreferenced asset files stay (owner): `_archive/` (8), `maps/steam_caves.json`,
  `textures/tiles/SpriteResource_Objects.png`, `textures/tiles/steam_caves.png`, `textures/characters/player.png`,
  `fonts/Readme-1.txt` (font licence) and 129 unused politoed/bulbasaur sprite-pack frames. Docs under
  `docs/architecture` are not touched here; S30c rewrites them.

### 2026-12-08 — S29 Spatial index + nearest interactable — done
- Changed: new `world/SpatialIndex` (uniform grid, one cell per tile, broad phase only: `query(box, fn)` reports
  candidates once in ascending id order and can stop early; off-grid boxes clamp to border cells) and
  `session/SessionSpatial` (`boxOf`, `rebuild`, `reindex`). `GameSession` owns `spatial_`; `SessionNavigation` and
  `SessionContext` reference it. New first fixed-step system `SpatialIndex` (rebuild); `PlayerMovement`/`AIMovement`
  re-index each entity right after moving it; `loadMapAndSpawn` rebuilds too. `CollisionSystem::isAreaBlocked` takes
  the index and stops at the first solid overlap; item pickups query it (hits gathered, then picked up, picked-up
  items dropped from the index); `InteractionSystem::Update` takes the index and picks the nearest. D39.
- Behaviour change: with several interactables in reach, the nearest (box centres) wins, ties to the lower id;
  before, the first in pool order did. Several items overlapping the player at once are picked up in ascending id
  order. Blocking is unchanged (same answer as the brute-force scan). Not split.
- Tests: `SpatialIndexTests` (10), `SessionSpatialTests` (4), `CollisionSystemTests` (4: seeded random scenes, 5
  seeds x 200 entities x 1000 queries, and 20 rounds of moves + re-index, all equal to the brute-force scan; self and
  triggers; destroyed since the rebuild), `InteractionSystemTests` (4: nearest whatever the creation order, tie to the
  lower id, no press / out of reach / not interactable, reach margin edge), `SessionScheduleTests` +2 (the index holds
  the moved player / creature at its new box after a step) and its order table (+`SpatialIndex`, 15 systems).
  `SessionNavigationTests` and the schedule fixture pass the index (the blocking case rebuilds it first). ctest: Debug
  374 = 164 + 208 + 2, Release 373 = 164 + 208 + 1. Mutation check: no removal of the old cells on re-insert failed the
  3 move/re-index tests; querying only the first cell failed 5 (both brute-force tests, 2 interaction, order); "first
  wins" failed the nearest test; last-on-tie failed the tie test; no player re-index failed the player schedule test;
  no creature re-index failed only the creature schedule test (added after this mutation first passed unnoticed).
- Verified: both builds no warnings, boundary OK (103 files), layers OK (121 files: +4). Debug smoke run with the
  window in front: Enter, F5 held (map 2 `viridian_forest_small`), F5 tap (map 1), Escape twice, I twice, exit 0; no
  `[WARN ]`/`[ERROR]`/`[FATAL]`, no assertion; schedule logged with `SpatialIndex` first; 7 `ResourceCache: loaded`
  lines, one per path; `129 draws submitted, 5 culled` on map 1 as before, `64 / 0` on map 2. Not verified (needs
  eyes): walking and collisions feeling identical, creature wandering/animation, E gift dialogue + potion, "+N HP"
  popup fade and destroy, item pickup (no shipped map places pickups). Owner verified the smoke test afterwards
  (2026-12-08): passed.
- Follow-ups: D39 added. ARCHITECTURE §5.2 diagram node, §5.3 FixedUpdate row and §9 row, game-ecs.md
  (`isAreaBlocked`, `InteractionSystem`, order-dependence note) and game-core.md updated. The S27 "no early exit"
  issue is reworded (no caller needs it now).

### 2026-12-08 — S28 Sparse-set component storage — done
- Changed: `ComponentPool<T>` is a sparse set: dense `std::vector<T>` + dense `std::vector<EntityID>`, sparse index in
  4096-entry pages (`id.index >> 12`, allocated on first add), tombstone entries, generation checked against the dense
  id, swap-and-pop `remove`. Same interface as S27, so `Registry` keeps its code; `each` now walks the driver pool's
  dense id array. Debug-only each guard: `IterationScope` counts on every queried pool during `each` (and in
  `forEachId`), and `add`/`remove` check `ENGINE_ASSERT_DEBUG(iterating_ == 0)`; nothing of it exists under `NDEBUG`.
  New `ecs_benchmark` executable (not in ctest). One comment in `ItemEffectHandlers.cpp` moved to the line that can
  move the Position pool. D38. Not split (owner's choice).
- Behaviour change: none intended. Iteration order is dense order (insertion order, reshuffled by swap-and-pop)
  instead of hash order; both are unspecified. Debug builds abort on add/remove/destroy touching a pool that `each`
  is walking (no current caller does: Debug ctest and the Debug smoke run hit no assertion).
- Pointer audit (every `get`/`add` holding a `T*`/`T&`, and every `add`/`remove`/`destroy` site): no pointer is held
  across a structural change of its own pool.
  - `SessionSchedule.cpp` `itemPickups`: `playerPos`/`playerCol` are read only to build `playerBox`, before the
    `collect` loop; in the loop `itemPos`/`itemCol` are used before `ItemPickupSystem::pickup` destroys the item, and
    are fetched again for the next id. Safe (verified, as the S27 docs guessed).
  - `ItemPickupSystem::pickup`: copies `itemId`/`quantity` before `grant` and `destroy`. Safe.
  - `LifetimeSystem`: `lifetime` is used before `destroy(id)` only. Safe.
  - `ItemEffectHandlers` (heal): `health` is used before `spawnHealPopup`; the popup reads `userPos` into `x`/`y` before
    adding Position/TextRender/Lifetime/FloatingText to the new entity, and never touches Health. Safe. Its comment
    sat on `create()` (which touches no pool) and now sits on `add<PositionComponent>`.
  - `InventoryService::use`: `inv` (InventoryComponent) is held while effect handlers run; they add other types only
    and `inv` isn't used after them. Safe.
  - Factories (`EntityFactory::populate`, `GameEntityFactory` pmdAnimation builder, `PlayerFactory`,
    `WildPokemonFactory`, `MapSpawner`): references from `add` are used in the same statement
    (`add<WanderAIComponent>(id).wanderSpeed = ...`, `add<AnimationComponent>(id).clipSet = ...`) or before the next
    add; `takePlayerCarryOver` copies values. `GameSession::loadMapAndSpawn` holds `cam` (Camera) across a `get<Position>`
    only. Safe.
  - Systems that hold pointers (`MovementSystem`, `CreatureAISystem`, `InteractionSystem`, `FloatingTextSystem`,
    `CameraSystem` step, `GameplayState::Render`) do no structural change while holding them. Safe.
- Tests: `tests/engine/ComponentPoolTests.cpp` (11 cases: add/get/has/remove, replace, re-add after remove,
  swap-and-pop keeps others' values, removing an absent id, stale generation misses after reuse, newer generation
  misses, paging across 4096 and an unallocated page between, null id, `forEachId` once each + size over three
  pages, const pool). `registry_each_guard_death_test` (Debug only): `add<Vel>` inside `each<Pos, Vel>` (Vel is the
  non-driving pool) must print `Assertion failed: iterating_ == 0`. The 18 Registry tests and every system test are
  unchanged and pass, so none depended on hash order. ctest: Debug 350 = 164 + 184 + 2, Release 349 = 164 + 184 + 1.
  Mutation check (each case run alone): no generation check failed the 2 generation pool tests and the Registry
  stale-id test; no page lookup (always page 0) failed the paging and `forEachId` tests; no sparse fix-up after the
  swap failed the swap-and-pop test; no guard in `add` failed only the guard death test. Restored from a backup.
- Benchmark (`build-release/tests/ecs_benchmark.exe`, Release, 10k entities with 3 components after churning a third
  of them, `each<A, B, C>`, median of 2000 passes, two runs): before (unordered_map pools, same walk-the-smallest
  algorithm) 390 µs/pass = 39.0 ns/entity; after (Registry::each over sparse sets) 88.5–110 µs/pass =
  8.9–11.0 ns/entity; 3.6–4.4× faster.
- Verified: both builds no warnings, boundary OK (103 files), layers OK (117 files), ctest 350/350 Debug and 349/349
  Release. Debug smoke run: the game window could not be brought to the foreground (Windows refused focus twice), so
  no keys were sent; the run itself entered gameplay on map 1 with creatures moving (each guard active), no
  `[WARN ]`/`[ERROR]`/`[FATAL]`, no assertion, 7 `ResourceCache: loaded` lines (one per path), `129 draws submitted,
  5 culled` as in S26/S27, clean exit. Not verified: map changes (F5), pause/inventory overlays, and everything that
  needs eyes (walking, collisions, creature wandering/animation, E gift dialogue + potion, "+N HP" popup fade and
  destroy, item pickup). Owner verified the smoke test afterwards (2026-12-08): passed.
- Follow-ups: D38 added. ARCHITECTURE §4.4 Storage/Queries rows and §9 row, engine-ecs.md (ComponentPool row,
  ownership note, §7 trade-off) and the skill's pointer pitfall updated. No `view` range added (D38).

### 2026-12-08 — S27 ECS API cleanup — done
- Changed: `Registry::each<Ts...>(fn)` (no allocation, walks the smallest pool, passes references) and
  `collect<Ts...>()` (snapshot vector); `view` deleted. Const `get` (→ `const T*`), `has`, `each`, `collect`.
  `add<T>` asserts `alive(id)`. `ComponentPool` gained const `get` and `forEachId`, lost `begin`/`end`, and
  `static_assert`s non-polymorphic `T`. `engine/ecs/Component.h` deleted; 16 components lost the base. Every system and
  `GameplayState::Render` use `each`; `LifetimeSystem` and the session's item pickups (both destroy) use `collect`.
  `InteractionSystem` picks the hit inside `each` and publishes after the loop. D37.
- Behaviour change: adding a component to a dead or null id aborts (FATAL + `std::abort`, every build) instead of
  creating an orphan component. Systems no longer allocate a vector per frame to iterate. `InteractionRequested` is
  published after the scan instead of from inside it (same target: Interactable is the smaller pool, so iteration
  order is unchanged). `PlayerControlComponent`, `InventoryComponent` and `MovementStateComponent` are aggregates now
  (their `{}` means the same).
- Tests: 338 ctest cases = 153 engine + 184 game doctest cases + 1 death test (engine +5: the `should_fail` case is
  gone, 6 new `each`/`collect`/const tests). The 3 `view` cases were renamed to `collect` and the other `view` calls in
  Registry, InventoryService and MapSpawner tests became `collect` (same checks). Death test (owner's choice, D37):
  `registry_death_test` executable, ctest passes only on `Assertion failed: alive\(id\)` and fails on its "returned"
  line. Mutation check: no membership filter in `each` failed 3 Registry tests; `collect` dropping one id failed 5;
  no assert failed only the death test; InteractionSystem never hitting failed the 6 interaction tests (game). Walking
  the first pool instead of the smallest failed nothing: it changes cost, not results, and no test observes it.
  System behaviour is covered by the unchanged MovementSystem, CreatureAI, ItemPickup, InventorySystem, GameSession
  and SessionSchedule tests.
- Verified: both builds no warnings, boundary OK (103 files: `Component.h` gone), layers OK (117 files), ctest 338/338
  in Debug and Release. `grep` for `collect<`/`view<` in engine/src/include: only `LifetimeSystem.h` and
  `SessionSchedule.cpp` item pickups, both destroy (PLAN's "no system allocates per frame for iteration"). Debug exe
  with the window in front: Enter, F5 held (map 2), F5 tap (map 1), Escape twice, I twice, exit 0, no
  `[WARN ]`/`[ERROR]`/`[FATAL]`, expected OnEnter/OnExit and map lines, 8 `ResourceCache: loaded` lines, one per path
  (a creature walk texture was used this run), stats `129 draws submitted, 5 culled` on map 1 as in S26. Not verified
  (needs eyes): walking, collisions, creature wandering/animation, E gift dialogue + potion, "+N HP" popup fade and
  destroy, item pickup. Owner verified the smoke test afterwards (2026-12-08): passed.
- Follow-ups: D37 added; D20's read-access note annotated. Discovered issues: const `GameSession::world()`, `each`
  has no early exit. The S01 dead-id issue is closed.

### 2026-12-08 — S26 Render sort keys + culling — done
- Changed: `RenderSystem` queues POD `DrawCommand{key, index, kind}` with payloads in per-kind vectors and sorts by a
  64-bit `SortKey` (`engine/render/SortKey.h`: pass|layer|z|texture); debug rects are pass 1 of the same list.
  `IRenderer::drawEntity(ResolvedSprite, RenderAnchor)` → `drawSprite(const SpriteDraw&)` (`DrawCommands.h`, POD,
  `bounds()`). `submit` culls world sprites outside the camera view + one tile; `Culling::visibleTiles`
  (`engine/render/Culling.h`) limits `GameplayState::Render`'s tile loop to the view ± 1 tile.
  `lastFrameStats()` + a DEBUG log line every 5 s in Debug builds. D36.
- Behaviour change: none on screen intended. Within one (pass, layer, z), untextured draws come first, then by
  texture, then submission order (no current call site depends on the old order). Off-screen tiles and sprites are
  no longer submitted or drawn. Debug builds log `RenderSystem: N draws submitted, M culled (last frame)` every 5 s.
- Tests: 332 ctest cases = 148 engine + 184 game doctest cases (+8). New `SortKeyTests` (3: key order matches the
  old (layer, z, submission) order for a fixed set, z monotonic, field precedence + saturation), `CullingTests` (3:
  view rect, a 33x26 map centred view submits 88 of 858 tiles, clamping/no camera); `RenderSystemTests` +2 (calls
  reach the backend sorted: world, debug, screen; culling with margin, screen space never culled, stats). Fakes use
  `drawSprite`. Mutation check: unmapped float bits, no margin, no sort and no tile margin each failed exactly their
  tests. Still 1 `should_fail` (S27). The tile-loop change in `GameplayState` has no unit test (presentation); the
  smoke log covers it.
- Verified: both builds no warnings, boundary OK (104 files), layers OK (117 files), ctest 332/332 in Debug and
  Release. Debug exe with the window in front: Enter, F5 held (map 2), F5 tap (map 1), Escape twice, I twice, exit 0,
  no `[WARN ]`/`[ERROR]`/`[FATAL]`, 7 `ResourceCache: loaded` lines (one per file), stats lines e.g. `129 draws
  submitted, 5 culled` on map 1. Not verified: that output is identical on map 1 (PLAN's "done when", needs eyes),
  and steam_caves in the game (not in the manifest; owner item), so its "done when" is covered by `CullingTests` only.
- Follow-ups: D36 added. No new discovered issues.

### 2026-12-08 — S25 Event-driven input and actions — done
- Changed: owner answered the ⚑ API questions first (D35). Engine: `engine/input/Key.h` (engine `Key` subset),
  `WindowEvent.h` (Closed, Focus Lost/Gained, Key Pressed/Released, MouseMoved, Resized); `InputManager` builds key
  state from events (`beginFrame`, `handleEvent`; no SFML); `IRenderer::pollEvent` returns `WindowEvent`, translated
  by the engine-private `engine/src/input/SfmlInput` in `SFMLRenderer` (key repeat off); `RenderSystem::pollEvent`
  removed; `Application` pumps the backend through a non-owning `window_`. `check_engine_boundary` covers
  `engine/include/engine/input/**` and D34's `sf::Event` exception is deleted. Game: `GameplayIntent` +
  `GameplayBindings::makeDefault()`; Escape, I and (Debug) F5 are bindings, `GameplayState` reads no key directly.
- Behaviour change: keys typed while the window is unfocused don't reach the game, and focus loss releases held keys.
  A tap pressed and released within one frame counts as pressed and down for that frame (was missed). OS key repeat no
  longer re-triggers presses. `MousePosition` is window pixels from move events (was desktop position; no callers).
  Key bindings and what they do are unchanged.
- Tests: 324 ctest cases = 140 engine + 184 game doctest cases (+16). New `InputManagerTests` (7: hold, tap within a
  frame, repeat, focus loss, unknown keys, quit, mouse), `KeyBindingsTests` (3), `SfmlInputTests` (2: every engine key
  mapped from exactly one SFML key, event translation; `engine_tests` gets `engine/src` as a PRIVATE include dir),
  `GameplayBindingsTests` (4: Escape/I, movement/sprint/jump/interact, F5 in Debug only, rebinding). Fakes in
  `RenderSystemTests`/`StateMachineTests` updated. Boundary rule checked by planting `sf::` and an `<SFML/...>`
  include in `engine/include/engine/input/` (both reported). Mutation check: a tap not reading as down, no release on
  focus loss, counting repeats, no Escape binding and a wrong F5 mapping each failed exactly their tests. Still 1
  `should_fail` (S27).
- Verified: both builds no warnings, boundary OK (100 files), layers OK (117 files), ctest 324/324 in Debug and
  Release. Debug exe with the game window in front (checked): Enter, F5 held (map 2), F5 tapped for 5 ms (map 1),
  Escape twice (pause in/out), I twice (inventory in/out), exit 0, no `[WARN ]`/`[ERROR]`/`[FATAL]`, each texture/font
  path loaded once. Not verified: that typing in another window doesn't move the player, and that a quick tap moves or
  interacts (PLAN's "done when"; walking can't be seen from here): for the owner.
  Owner verified the smoke test afterwards (2026-12-08): passed, typing in another window doesn't move the
  player, Escape/I open pause/inventory, and a quick tap moves or interacts.
- Follow-ups: D35 added. No new discovered issues.

### 2026-12-08 — S24 Engine render value types — done
- Changed: owner answered the ⚑ API questions first (D34). New `engine/math/Vec2.h`, `Rect.h`, `engine/render/Color.h`,
  `ResolvedText.h`. Part (a): metadata rects, `SpriteFrameComponent`, `AnimationClip`, `CameraSystem` bounds,
  `SpriteRegion` (unused fields dropped), game vectors/rects. Part (b): `IRenderer`/`RenderSystem` take `Color`,
  `Vec2f`, `FontHandle`; text is queued as `ResolvedText`; `submit` resolves sprite paths to handles.
  `SFMLRenderer.h` and the cache's SFML objects (`ResourceStorage`) are engine-private (`engine/src`, a PRIVATE include
  dir); `ResourceCache::get()` replaced by `textureSize()` + backend-only `storage()`. `check_engine_boundary` fails on
  SFML in public render/ecs/assets/resources/math headers (`sf::Event` allowed until S25). The input header's unused
  flat `Vec2` became `Vec2f`. Root `CMakeLists.txt` declares `freetype INTERFACE harfbuzz` (SFML packaging gap that
  broke the test link once tests stopped shaping text; D34).
- Behaviour change: none on screen intended. `drawDebugRect` draws all 4 rings (Debug only). `sf::Text` is built per
  draw in the backend, so queued text no longer borrows a font. `submitText` asserts on an invalid font handle.
- Tests: 308 ctest cases = 128 engine + 180 game doctest cases (+9). New `Vec2Tests` (3), `RectTests` (4);
  `RenderSystemTests` +2 (a sprite's path reaches the backend as the cache's handle; text and rects arrive as data
  with font handle and colour). Fakes in `RenderSystemTests`/`StateMachineTests` and `ResourceCacheTests` updated.
  The boundary rule was checked by planting `sf::` and an `<SFML/...>` include in public headers (both reported).
  Mutation check: not resolving sprite paths, dropping the text colour and an inclusive `contains` edge each failed
  exactly their test. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK (96 files), layers OK (114 files), ctest 308/308 in Debug and
  Release. Debug exe: Enter, F5 twice (maps 1, 2, 1), exit 0, no `[WARN ]`/`[ERROR]`/`[FATAL]`, each texture/font
  path loaded once. Not verified: that the game looks identical (PLAN's "done when": tiles, sprites, dialogue/menu
  text, "+N HP" popup, pause dim) and the 4 debug rings: for the owner.
  Owner verified the smoke test afterwards (2026-12-08): passed, tiles, sprites, text colours, "+N HP" popup,
  pause dim and the 4 debug rings all look right.
- Follow-ups: D34 added. Discovered issues: the `drawDebugRect` and stale `Game.cpp` comment rows are resolved;
  the UI pixel-size row now points at a UI step only.

### 2026-12-08 — S23 Engine ResourceCache — done
- Changed: new `engine/resources/` (`ResourceCache`, `TextureHandle`/`FontHandle` = slot index + 1), owned by
  `Application` after `assets_` (on its resolver), in `EngineServices::resources`. `SFMLRenderer` lost its texture
  map, placeholder and warned set and draws through the cache; `Atlas`/`TileAtlas` hold the tile sheet's handle and
  tile sprites carry it (`ResolvedSprite::texture`). `UIFont` deleted; overlays fetch a `FontHandle` at first
  `Render`, `GameplayState` in `OnEnter` (`sf::Font font_`/`fontLoaded_` gone). D33.
- Behaviour change: the tile sheet is read once (was twice: atlas + renderer). Load logging is one INFO line per file,
  `ResourceCache: loaded texture|font <path>` (the atlas INFO lines and the renderer's DEBUG line are gone). A failed
  texture or font logs one ERROR (a font failure was a WARN) and maps to one shared placeholder (missing textures no
  longer get a copy each). A tile sheet that doesn't load still throws `AssetLoadException`. Nothing on screen changes.
- Tests: 299 ctest cases = 119 engine + 180 game doctest cases (+8). New `ResourceCacheTests` (6: loaded once, three
  spellings of one file share a slot, different files, missing texture placeholder not re-read, missing font, default
  handles); `RenderSystemTests` +2 (tile sheet loaded once through the cache, a missing sheet throws). Fixtures in
  `StateMachineTests`/`StateStackPresenterTests` build a cache. Mutation check: always reading the file in
  `texture()` failed exactly the shared-slot test; not throwing on a placeholder sheet failed exactly the missing-sheet
  test. Still 1 `should_fail` (S27). No font file is loaded by a unit test (no engine-owned font); the smoke log covers it.
- Verified: both builds no warnings, boundary OK (91 files), layers OK (114 files), ctest 299/299 in Debug and
  Release. Debug exe: Enter, F5 twice (maps 1, 2, 1), exit 0, no `[WARN ]`/`[ERROR]`/`[FATAL]` in `game.log`; each of
  the 6 texture paths and the font path has exactly one `ResourceCache: loaded` line. Not verified: that tiles, sprites,
  dialogue/menu text and the "+N HP" popup still render (needs eyes on the window): for the owner.
  Owner verified the smoke test afterwards (2026-12-08): passed, text and tiles render fine.
- Follow-ups: D33 added. The S20 resolver issue (reject `..`, check texture files at validation) is re-targeted to
  S30 or a content-validation step.

### 2026-12-08 — S22 Item effects registry — done
- Changed: `ItemMetadata::healAmount`/`interactionId` replaced by `effects` (`content/metadata/ItemEffects.h`: `heal`,
  `interaction`), parsed and validated by `ItemEffectRegistry`; `InventoryService::use` applies them in order through
  `ItemEffectHandlers` (`domain/items/`; the heal popup moved there). `StepRegistry` and `ItemEffectRegistry` now share
  `TypeRegistry<TBase>` (S21 messages unchanged). `registerSections(assets, steps, effects)`. D32.
- Behaviour change: an item's `interaction` effect now starts its script (a request with the user as actor, untracked,
  so it runs on every use). A heal must be >= 1 (`effect <i> (heal): amount must be >= 1`). The old keys still load,
  with a deprecation WARN; either one with `effects` is a parse error. Owner approved migrating
  `assets/metadata/items.json` (potion: `"effects": [{"type": "heal", "amount": 10}]`), so nothing on screen changes.
- Tests: 291 ctest cases = 111 engine + 180 game doctest cases (+10). New `ItemEffectRegistryTests` (3),
  `ItemMetadataTests` (3: effects, legacy keys, legacy + effects rejected); `InventoryServiceTests` +3 (effects in
  order, interaction request, a test-only effect type and one without a handler); `GameSessionTests` +1 (an item
  starts its script, PLAN's "done when"). `GameAssetsTests` messages updated deliberately (`negativeHeal`,
  `badUse` now in `effects`). Fixtures: `items.json` (`doubleHeal`, `giftBox`, potion as effects), `custom_effects.json`,
  `broken/items.json`, `broken/links.json`. Mutation check: no publish in the interaction handler, ignoring legacy
  `healAmount`, and allowing a heal of 0 each failed exactly their tests. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, layers OK (115 files), ctest 291/291 in Debug and Release. Debug exe:
  Enter, F5 twice (maps 1, 2, 1), exit 0, no `[WARN ]`/`[ERROR]`/`[FATAL]` and no deprecation line in `game.log`.
  Not verified: using a potion from the inventory menu (keyboard navigation in the menu can't be checked from here).
  Owner verified the smoke test afterwards (2026-12-08): passed, the potion heals and interactions run once only.
- Follow-ups: D32 added. Discovered issues: remove the legacy item keys; an item's script request is dropped while
  another script runs. The S04 use-feedback issue now points at a UI step.

### 2026-12-08 — S21 Interaction steps as types + once-by-default — done
- Changed: `InteractionStepData`/`InteractionStepType` replaced by step structs (`content/metadata/InteractionSteps.h`)
  parsed and validated by a `StepRegistry` keyed by `"type"` (`registerSections(assets, steps)`), and run by
  `StepHandlers` (domain, keyed by C++ type) through `StepContext` (`done()`, `finishAfter()`), so the director has no
  per-type code (D31, D8 superseded). `InteractionAssetMetadata::repeatable`. `InteractionFlags` owned by `GameSession`;
  `MapSpawner` gives every placed interactable a `targetKey` (`1/wild_pokemon/0`), carried by `InteractionRequested`.
- Behaviour change: an interaction that isn't `"repeatable"` runs once per map placement per session; E on a completed
  target does nothing (TRACE). On map 1 the banner and the wild creature each give one potion, also after F5 there and
  back. An interaction aborted by a map change isn't completed. Validation messages are unchanged.
  No shipped interaction needs `"repeatable"` (only `route1_wild_gift` is placed), so no content was edited.
- Tests: 281 ctest cases = 111 engine + 170 game doctest cases (+17). `InteractionDirectorTests` +8 (one-shot,
  per target, repeatable, untracked, completed at the end, abort + MapLoaded, a test step type with no director change,
  a step without a handler), new `StepRegistryTests` (5) and `InteractionAssetMetadataTests` (2), `MapSpawnerTests` +1
  (target keys), `GameSessionTests` +1 (completion survives a map change and back; the request test checks
  `targetKey`). Fixtures: `repeatableGift` in `items.json`, `custom_steps.json`, `broken/custom_steps.json`,
  `TestSteps.h`. Mutation check: ignoring the flags failed exactly the 3 one-shot tests; recording repeatables failed
  exactly the repeatable test; a constant spawner index failed exactly the target key test. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, layers OK, ctest 281/281 in Debug and Release. Debug exe started,
  Enter and F5 sent: map 1, then map 2 loaded, exit 0, no `[WARN ]`/`[ERROR]`/`[FATAL]` in `game.log`. Not verified:
  the gift itself (walking and E can't be driven), so smoke item 4 is for the owner: E on the banner or the wild
  creature gives one potion, E again does nothing, the other target gives one more, and after F5 twice neither gives
  another.
  Owner verified the smoke test afterwards (2026-12-08): passed, the gift works once.
- Follow-ups: D31 added. Discovered issues: target keys depend on list order (save step); `animationId`/`trainerId`
  linking moved to a future battle/animation step.

### 2026-12-08 — S20 Content manifest + asset resolver — done
- Changed: owner decisions first (D30): D10 accepted, `/assets/` tracked in git (ignore rule removed), the folder
  restructured into `metadata/`, `maps/`, `textures/{tiles,characters,creatures}/`, `fonts/`, `_archive/` (backup of the
  old folder outside the repo), metadata texture paths rewritten to `assets://textures/...` (114 strings, backslashes
  gone), map 3 not listed, `textures/characters/pokemon.jpeg` restored from `39ae325^` (still referenced by `player`,
  `species1`, `species4`; it had only survived in a stale build copy). Engine: `IAssetResolver`,
  `FileSystemAssetResolver`, `EngineConfig::assetRoot`, `AssetDatabase::resolver()` (Render/Animation textures resolved
  at parse), `executableDir()`. Game: `core/ContentManifest`, `content/ContentManifestLoader` (all problems in one
  exception), `assets/manifest.json`, `registerAndLoad(assets, manifest)` (PMD textures resolved), `PokemonGame(assetRoot)`,
  `GameContext::content` (UI font), `SessionDeps::maps` → `MapCatalog` (scan removed), `app/LaunchOptions` + `main`
  (`--assets`, `POKEMON_ASSETS`, `--log`). `AssetPaths.h` and the `PROJECT_ROOT` define are gone; `copy_assets` copies
  `assets/` next to the exe on every build.
- Behaviour change: the exe runs from any working directory; content and the log are found next to the exe (or via the
  options); a missing or broken manifest stops startup with every problem listed; a bad command-line argument exits 2.
  Maps are found by the manifest's id, not the id inside the file. Nothing changes on screen.
- Tests: 264 ctest cases = 111 engine + 153 game doctest cases (+13). New `FileSystemAssetResolverTests` (5),
  `ContentManifestLoaderTests` (3; fixtures `content/` and `broken/manifest/`), `LaunchOptionsTests` (4);
  `AssetDatabaseTests` +1 (textures resolved), `GameAssetsTests` +1 (manifest load, PMD backslash path),
  `PokemonGameTests` +1 (tile sheet and root from the manifest; the others construct the game on `fixtures/content`).
  `MapCatalogTests` rewritten for lists (4 → 2); `fixtures/catalog/` deleted. Mutation check: ignoring `POKEMON_ASSETS`
  failed exactly its test. Removing the backslash replacement failed nothing: on Windows `std::filesystem` already
  splits on `\`, so that line only matters on POSIX, which wasn't tested. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, layers OK, ctest 264/264 in Debug and Release. Debug and Release exes
  started from `%TEMP%` with `_archive/object_metadatav3.json` deleted from the build copy: exit 0, log next to the exe
  (none in the cwd), no `[WARN ]`/`[ERROR]`/`[FATAL]`; Debug F5 ×2 → maps 1 → 2 → 1. `--assets <source assets> --log
  <temp>` ran clean; `--bogus` exited 2 with the message on stderr. Not verified: smoke items 2–5 (walking, the
  creature, the gift, the inventory) need the owner.
- Follow-ups: D30 added. ARCHITECTURE §2/§4.5/§5/§9 and module notes updated; PLAN's smoke-test note no longer says
  "run from build-debug/". New *Discovered issues*: resolver doesn't confine or check paths (S23), the 9 MB copy per
  build (CMake 3.26), unlisted content in the build copy.

### 2026-12-08 — S19 AssetHandle + link phase — done
- Changed: engine `AssetHandle<T>` (new header); `ComponentAssetRepository` stores `std::vector<T>` in id order plus
  `id → index`, with `handle`/`get`/`size`; `AssetDatabase::handle<T>`/`get<T>`. `finalize()` parses every section,
  then validates every section with an `AssetLookup`, so validators call `ValidationContext::require<T>(id, field)`
  (`unknown <type> '<id>' in field '<f>'`). Archetypes check `render`/`collision`/`animation` (clip set prefix) and
  every field registered with the new `registerArchetypeField`; other fields are errors. Game: `content/ArchetypeFields.h`
  names `interaction`/`pmdAnimation`, registered with their checks in `GameAssets::registerSections` and used by the
  field builders; `Item::validate` links `interactionId`, `Interaction::validate` links `steps[i].itemId`.
  `AnimationComponent::clipSet` (set by `animation` and `pmdAnimation`) is the set `AnimationSystem` resolves clips in,
  so `PmdClipResolver` uses the archetype's PMD set. `InteractionDirector::active_` is an `AssetHandle`.
- Behaviour change: a broken cross-reference or an unregistered archetype field now stops startup with every error
  listed (shipped content passes: the only odd value, `fox`'s `animation: "fox"`, is a clip set with `fox_idle`/
  `fox_walk`). Clips resolve in the archetype's `pmdAnimation`/`animation` set rather than the sprite id (same values
  in shipped content). Validation and link errors now come after all parse errors (D29).
- Tests: 251 ctest cases = 105 engine + 146 game doctest cases (+8). `AssetDatabaseTests` +5 (handle/get, `require`
  message, parse-failed target not reported twice, archetype engine-field typos, registered vs unknown archetype
  field), `AnimationSystemTests` +1 (clip set before sprite id), `GameAssetsTests` +1 (`fixtures/broken/links.json`:
  all 6 messages incl. `giftInteraction`), new `GameEntityFactoryTests` (pmdAnimation plays `walker` for sprite
  `statue`, fixture `pmd_archetype.json`, also added to the "fixtures pass validation" set). Mutation check: dropping
  the unknown-field error + the pmd builder's `clipSet` failed exactly the 3 matching tests; `AnimationSystem` ignoring
  `clipSet` + dropping the Item link failed exactly the 3 matching tests. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, layers OK, ctest 251/251 in Debug and Release. Game started from
  `build-debug/` (PowerShell) with the shipped content: finalize (now with the link phase) passed, Enter, F5 ×2 →
  maps 1 → 2 → 1, exit 0, no `[WARN ]`/`[ERROR]`/`[FATAL]`. A typo in each kind of cross-reference is shown by
  `GameAssetsTests` through the same `finalize()`; the game binary was not started on broken content. Not verified:
  walking, the creature's animation on screen, the E gift dialogue/potion and the inventory (smoke items 2–5): the
  owner needs to run the smoke test. Owner verified the smoke test afterwards (2026-12-08): passed, animation looks
  the same.
- Follow-ups: D29 added. ARCHITECTURE §9 row and §4.5 sketch, `engine-assets`/`engine-ecs`/`game-assets` notes updated.
  The S16 `giftInteraction` issue is replaced by three S19 rows in *Discovered issues* (v3 content, map files not
  linked, step `animationId`/`trainerId`).

### 2026-12-08 — S18 Asset validation phase — done
- Changed: engine `ValidationContext` (new header); `AssetDatabase` records each entry's source file,
  `registerSection<T>(name, parser, validator[, defaults])` (the old overloads register none), and `finalize()`
  parses all entries (parser exceptions become errors), validates all, and throws one `AssetLoadException` listing
  every `<file>:<id>: <Section>: <message>` before building any repository. `ComponentAssetRepository` takes
  already-parsed entries. Static `validate` next to `fromJson` for Render, Collision, Animation (engine) and Item,
  Interaction, PmdAnimation (game, new `PmdAnimationSetMetadata.cpp`; a PMD parse error names the clip), registered
  in the engine ctor and `GameAssets::registerSections`. Duplicate-id WARN names both files. D13 decided (D28):
  the S03 runtime guards stay as cheap checks.
- Behaviour change: content that breaks a rule (D28) now stops startup with every error listed, where it used to
  load and be guarded at runtime. Shipped content passes.
- Tests: 243 ctest cases = 99 engine + 144 game doctest cases (+10). New `AssetDatabaseTests` (8: valid content,
  every engine validator message in order, packed strip with `frame_duration` 0 rejected (moved from
  `AnimationSystemTests`, −1 there), parse errors converted, file per entry, duplicate keeps the first
  unvalidated, custom validator vs none, custom parser throwing) and `GameAssetsTests` (3: the shared fixtures
  validate, the `fixtures/broken/` set gives all 13 messages in one exception, parse errors listed with validation
  errors). Fixtures: `items.json` lost `zeroStack`/`negativeStack`, `pmd.json` is now a valid `walker`; the broken
  entries moved to `fixtures/broken/` (`items.json`, `pmd.json`, `interactions.json`, `parse_errors.json`). The
  guard tests in `InventorySystemTests` and `PmdClipResolverTests` load `broken/` through the new
  `TestUnvalidatedAssets.h` (validators left out). Mutation check: skipping the validator call failed exactly the 5
  engine validation tests and the 2 game broken-set tests; `maxStack < 0` instead of `< 1` failed exactly the 2 game
  tests. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, layers OK, ctest 243/243 in Debug and Release. Game started from
  `build-debug/` (PowerShell) with the shipped content: finalize passed, Enter, F5 ×2 → maps 1 → 2 → 1, exit 0, no
  `[WARN ]`/`[ERROR]`/`[FATAL]`. "Startup with a broken fixture lists every error" is shown by `GameAssetsTests`
  through the same `finalize()`; the game binary itself was not started on broken content. Owner verified the
  smoke test afterwards (2026-12-08): passed.
- Follow-ups: D28 added, D13 marked decided. ARCHITECTURE §9 row, skill §6 recipe, `engine-assets`/`game-assets`
  notes updated. Unknown archetype fields (`giftInteraction`) left for S19 as planned.

### 2026-12-08 — S17 check_layers + header diet — done
- Changed: `game/assets` → `game/content` (`git mv`, includes replaced byte-wise, re-grep for `game/assets/` empty);
  `PokemonGame` → `game/app/` (it was the only violation: `core` including `content` and `state`). New
  `tools/check_layers.cmake` (§3.2 table; unknown folders and `../` includes also fail) and a `check_layers` target
  (`ALL`, dependency of `game`). Header diet: `PlayerFactory`/`WildPokemonFactory` defined in new `.cpp` files
  (duplicate includes gone); `GameSession.h` forward-declares `PlayerCarryOver`/`MapDescription`;
  `InteractionDirector.h` forward-declares `InteractionRequested` (no `GameEvents.h`); `GameplayState.h`
  forward-declares `GameSession` (out-of-line destructor, two constructors instead of an `AssetPaths` default);
  `PauseState.h` drops an unused `GameEvents.h`; `StateFactory.h` includes `EntityID.h`, not `Registry.h`.
  `GameAssets::registerSections` split out of `registerAndLoad`; `TestAssets` calls it instead of copying it.
- Behaviour change: none.
- Tests: 233 ctest cases = 92 engine + 141 game doctest cases (unchanged); `InteractionDirectorTests` includes
  `GameEvents.h` itself. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, "Game layers OK (98 files scanned)", ctest 233/233 in Debug and
  Release. Bad-include check: adding `#include "game/session/GameSession.h"` to `world/Map.h` and a file in an
  unknown `game/misc/` folder failed with `include/game/world/Map.h:2: ... (world may not include session)` and
  `'misc' is not a layer`; reverted, check passes. Objects recompiled after `touch` (`ninja -n`, Debug, game lib +
  tests): `GameEvents.h` 13 → 9, `ItemMetadata.h` 16 → 5, `InteractionAssetMetadata.h` 16 → 5,
  `PmdAnimationSetMetadata.h` 13 → 3, `GameSession.h` 4 → 3. Game started from `build-debug/` (PowerShell):
  Enter, F5 ×2 → maps 1 → 2 → 1, exit 0, `OnExit` ran, no `[WARN ]`/`[ERROR]`/`[FATAL]`.
  Owner verified the smoke test afterwards (2026-12-08): passed. The inventory opening during the scripted run was
  a manual key press by the owner, not the game.
- Follow-ups: D27 added. ARCHITECTURE §9 row, skill §3/§4/§6 and `game-assets`/`game-core`/`game-ecs` notes updated.

### 2026-12-08 — S16 MapParser / MapDescription / MapSpawner — done
- Changed: `MapLoader` deleted. New in `world/`: `MapDescription.h` (plain structs: size, tile ids, spawn, objects,
  creatures, items, each with an optional `interaction`), `MapParser::parseFile` (`Result<MapDescription,
  AssetError>`: FileNotFound, ParseFailure, SchemaMismatch, all naming the file), `MapCatalog` (id → file via a SAX
  scan for the top-level `"id"`; sorted, duplicate ids keep the first). New in `session/`: `MapSpawner::buildMap`
  (tiles) and `spawnEntities` (objects, wild creatures, items; every kind honours `interaction`/`giftInteraction`,
  checked against the asset database). `World` is now `Registry` + `Map` with `replaceMap(Map)`; `World.cpp` deleted.
  `GameSession` owns the catalog and runs catalog → parse → replace → spawn (D26). `Map::spawn()` → `MapDescription::spawn`.
- Behaviour change: (1) The blue banner on map 1 now gets its `route1_wild_gift` interaction (was dropped). (2) An
  unknown map id or bad map file throws before the registry and map are cleared (still fatal). (3) "Map loaded" is
  logged after the entities spawn. (4) Map discovery skips metadata JSON without building a tree, and logs
  malformed JSON only when the error comes before `"id"`; a duplicate id logs a WARN. (5) A placed entity's
  interaction id is checked; an unknown one is logged and the archetype's kept.
- Tests: 233 ctest cases = 92 engine + 141 game doctest cases (+10). `MapLoaderTests` (11) replaced by
  `MapParserTests` (8: valid map, placements and interactions, level defaults, spawn, FileNotFound/ParseFailure,
  missing key, each schema rule, tile count message), `MapCatalogTests` (4), `MapSpawnerTests` (8: tiles and walls,
  object interaction override vs archetype's, creatures and items honour interaction, unknown interaction id,
  unknown archetype skipped, item fields, creature fields, seeded levels). `GameSessionTests` +1 (unknown map id
  leaves the world untouched). New fixtures: `maps/` 909, 912, 913, `malformed.json`; `catalog/`; `session.json`
  gains a `wall` tile and a `sign` archetype (interaction `dialogueThenGift`). Mutation check: dropping the object
  interaction and accepting nested ids each failed exactly their test. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 233/233 in Debug and Release. `grep` for `game/(ecs|session|
  domain|state|ui|app)` includes under `game/world`: empty. Nothing under `game/ecs`/`game/domain` includes
  `session|state|ui|app`. Game started from `build-debug/` (PowerShell): maps 1 → 2 → 1 with F5, "Map loaded" after
  each load, no `MapSpawner` error (so `route1_wild_gift` resolved), exit 0, no `[WARN ]`/`[ERROR]`/`[FATAL]`.
  Owner verified the smoke test afterwards (2026-12-08): talking to the blue banner (E) runs the gift script.
- Follow-ups: D26 added. Discovered issues: S03 row (log before spawn, partial state) closed; new rows for the
  archetype-level `giftInteraction` and `MapId`.

### 2026-12-08 — S15 Navigation port and Traversal — done
- Changed: `ecs/movement/MovementMode.h` → `world/Traversal.h` (enum `Traversal`, no alias; `Tile`, `Map`,
  `MovementCapabilityComponent`, `MovementSystem` updated). New port `world/INavigationQuery.h` (`inBounds`,
  `isPassable`, `isBlocked`), implemented by `session/SessionNavigation` over World's `Map` + `Registry` +
  `CollisionSystem::isAreaBlocked` (D25, owner's choice), owned by `GameSession` after `world_` and passed as
  `SessionContext::navigation`. `MovementSystem::update(Registry&, EntityID, const INavigationQuery&, dt, input)`: no
  `Map.h` include, no `std::function`. `MovementSystem::mapBoundsCheck` → `Map::inBounds`. `CreatureAISystem`
  unchanged (owner). `SessionSchedule.cpp` no longer includes `CollisionSystem.h`; system order unchanged.
- Behaviour change: none. (`SessionNavigation::isPassable` is false out of bounds instead of asserting; no caller
  reached that before.)
- Tests: 223 ctest cases = 92 engine + 131 game doctest cases (+12). `MovementSystemTests` rewritten against a fake
  `INavigationQuery` (7: AI moves, `isBlocked` gets self, blocked AI stays put and keeps velocity for each refusal, no
  tile query out of bounds, traversal from capability else walking, player moves at speed, blocked player zeroes
  velocity and idles). The 3 `mapBoundsCheck` cases moved to `MapTests` as `inBounds`. New `SessionNavigationTests`
  (5: bounds, passability per traversal, false out of bounds, `isBlocked` excludes self and ignores non-solid, sees
  the map replaced in place). `SessionScheduleTests` fixture builds a `SessionNavigation`. Mutation check: passing
  `NullEntity` as self and dropping the X-axis `inBounds` guard failed exactly the matching 3 tests. Still 1
  `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 223/223 in Debug and Release. Done-when grep: `game/ecs`
  includes under `game/world` are only `MapLoader.cpp` (S16); no `game/session|state|ui|app` includes under
  `game/ecs`, `game/domain` or `game/world`. Game started from `build-debug/` (PowerShell): Enter, D held 2 s, F5 ×2 →
  maps 1 → 2 → 1, exit, `OnExit` ran, no `[WARN ]`/`[ERROR]`/`[FATAL]`. Owner verified the smoke test afterwards
  (2026-12-08): collision (walls, NPCs, objects) and NPC wandering work.
- Follow-ups: D25 added. ARCHITECTURE §5.4 row and §9 row updated. No new discovered issues.

### 2026-12-08 — S14 Interaction port and InteractionDirector — done
- Changed: `InteractionManager` (header-only, `ecs/`) replaced by `InteractionDirector` (`domain/interaction/`, + .cpp),
  owned by `GameSession` after `InventoryService`, run as "InteractionDirector" in the schedule's Update stage
  (`SessionContext::interactions`). New port `IInteractionPresenter` (`showDialogue`, `startBattle`, each with
  `onDone`); `StateStackPresenter` (`state/`) implements it by pushing `DialogueState` (now takes `onDone`, public
  `finish()`) and stubbing battles. `GameplayState` owns the presenter (value, before `session_`) and passes it in
  `SessionDeps::presenter`; it no longer owns or updates interactions. The director grants through
  `InventoryService&` (D14), ignores requests from dead actors, and still aborts on `MapLoaded`. Events
  `DialogueFinished`/`BattleFinished` deleted (the callbacks replace them). No file under `game/ecs` or `game/domain`
  includes `game/state` or `game/ui`.
- Behaviour change: (1) Wait steps count the session's frame time, so they no longer advance while paused or under an
  overlay. (2) When a dialogue closes, the script's next dialogue appears in the same frame (was one frame later), and
  a grant between them runs inside `DialogueState::Update` (was in `OnFrameEnd`). (3) E and F5 in the same frame no
  longer start a script for the dead player (S13 issue). The first dialogue still opens one frame after E.
- Tests: 211 ctest cases = 92 engine + 119 game doctest cases (+10). `InteractionManagerTests` → `InteractionDirectorTests`
  (9: subscriptions, gift script through the presenter, synchronous battle, Wait on update time, re-trigger ignored,
  unknown id, `MapLoaded` abort, dead actor ignored, `onDone` after destruction). New `StateStackPresenterTests` (3).
  `GameSessionTests` +4 (Wait advances with tick, dialogue via `SessionDeps::presenter`, map change aborts, E+F5 starts
  nothing). `SessionScheduleTests`: Update stage is `InteractionDirector`, 14 systems. `PokemonGameTests` uses `ItemUsed`.
  `ItemPickupSystemTests` drives the director. New `tests/game/TestPresenter.h`; fixture script `waitThenGift`.
  Mutation check: removing the dead-actor guard fails exactly its two tests. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 211/211 in Debug and Release, `grep` for `game/state|game/ui`
  includes under `game/ecs` and `game/domain` empty, no `InteractionManager`/`DialogueFinished`/`BattleFinished` left in
  code. Game started from `build-debug/` (PowerShell): schedule log shows `Update: InteractionDirector`, F5 ×2 → maps
  1 → 2 → 1, exit 0, `OnExit` ran, no `[WARN ]`/`[ERROR]`/`[FATAL]`. Owner verified smoke item 4 afterwards
  (2026-12-08): the gift script (dialogue, potion, second dialogue) works.
- Follow-ups: D24 added. Discovered issues closed: `Wait` counting paused time (was S21), `InteractionManager`'s
  `ecs → state` edge (S04), E+F5 in one frame (S13).

### 2026-12-08 — S13 Map change flow — done
- Changed: `GameSession::changeMap` replaced by `requestMapChange(int, std::optional<SpawnPoint>)`, applied at the end
  of `tick` after `scheduler_.runFrame`: load, new player (with the old `InventoryComponent`/`HealthComponent`,
  `PlayerCarryOver` in `PlayerFactory.h`) and camera, drop unconsumed presses, publish the new fact
  `MapLoaded{mapId, player, camera}`. Added `mapId()`, `mapChangePending()`; the constructor's spawn is optional.
  `SpawnPoint` moved to `world/SpawnPoint.h` with `kFallbackSpawn` (200, 800); `Map::spawn()` is read by `MapLoader`
  from the optional `"spawn"` key. `InteractionManager` subscribes to `MapLoaded` and aborts its script.
  `GameplayState`: Debug-only F5 cycles maps 1 ⇄ 2; `kStartSpawn` removed.
- Behaviour change: map changes now happen (Debug F5 only). They keep the player's items and HP (owner's choice, D23).
  The start spawn is the map's `"spawn"` or the fallback; the shipped maps have no `"spawn"` (assets are untracked),
  so the start position is unchanged (200, 800). System order unchanged.
- Tests: 201 ctest cases = 92 engine + 109 game doctest cases (+9). `GameSessionTests`: the "changeMap reloads…"
  case is replaced by 7 cases (applied after the tick's systems ran, `MapLoaded` carries the current ids and the camera
  follows the new player, spawn order requested > map > fallback, inventory and health kept, an unconsumed press is
  dropped, the last request wins, an unknown id throws once). `MapLoaderTests` +2 (spawn read and replaced on reload,
  spawn without `y` throws; fixtures `with_spawn.json` 907, `spawn_without_y.json` 908). `InteractionManagerTests` +1
  (`MapLoaded` aborts the script, a later `DialogueFinished` doesn't resume it) and the subscription test counts
  `MapLoaded`. Session fixture map 911 has a `"spawn"`. Mutation check: removing the press reset or the abort fails
  exactly the matching test. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 201/201 in Debug and Release. Game started from `build-debug/`
  (PowerShell), F5 sent 3 times with `keybd_event`: log shows maps 1 → 2 → 1 → 2, each applied in one frame with new
  player/camera ids, exit 0 after `CloseMainWindow()`, `OnExit` ran, no `[WARN ]`/`[ERROR]`/`[FATAL]`.
  Owner checked afterwards (2026-12-08): the F5 cycle works in Debug and the full smoke test passes (S11–S13).
- Follow-ups: D23 added. One discovered issue (E and F5 in the same frame) assigned to S14.

### 2026-12-08 — S12 Migrate game events to EventBus — done
- Changed: `PokemonGame` owns `EventBus events_` (accessor `events()`), overrides `OnFrameEnd` to `dispatch()`;
  `GameContext::events`, `SessionDeps::events`, `SessionContext::events`, `InventoryService` and `InteractionSystem`
  take `EventBus&` and `publish`. `GameEvents.h` is plain structs with their producers documented: `InteractionRequested`,
  `DialogueFinished`, `BattleFinished`, `ItemGranted` (was `ItemPickedUp`), `ItemUsed` (was `ItemConsumed`).
  Deleted: the `GameEvent` variant, `PlayerJumped`, `InventoryOpened`, `GamePaused`, `GameResumed` (no producer),
  `GameplayEventHandler`, engine `EventQueue.h` and its 4 tests (no other user). `InteractionManager` subscribes to its
  three events in its constructor and owns the `Subscription`s (non-copyable); `GameplayState` no longer has
  `eventHandler_`. `GameSession` has no `subs_`: nothing in it subscribes yet (the director arrives in S14).
- Behaviour change: events are delivered in `PokemonGame::OnFrameEnd`, every frame, including while an overlay blocks
  gameplay (were drained only in `GameplayState::Update`). A dialogue's `DialogueFinished` advances the script in the
  same frame; the next dialogue still appears one frame later (stack pushes apply at the end of the next `Update`, as
  before). An interaction's first dialogue now opens one frame after the E press (the request is handled in
  `OnFrameEnd`, so its push applies at the end of the next `Update`; it was the same frame).
- Tests: 192 ctest cases = 92 engine + 100 game doctest cases (−4 `EventQueueTests`, +6). New `InteractionManagerTests`
  (5): subscribes and unsubscribes with its lifetime, `DialogueFinished` under an overlay advances the gift script in
  the same dispatch, the gift script in real frame order (dialogue, grant, dialogue), the battle stub's event in a later
  round of one dispatch, stray `DialogueFinished` ignored. `PokemonGameTests` (+1): an event published by a blocking
  overlay is delivered in that frame's `OnFrameEnd` while the state below stays frozen. `InventoryService`,
  `ItemPickupSystem`, `GameSession` and `SessionSchedule` tests moved to the bus (`TestEvents::drain<E>`).
  Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 192/192 in Debug and Release, `grep -r "GameEvent\b\|EventQueue"
  include src engine tests` empty. Game started from `build-debug/` (PowerShell), 311 frames, `CloseMainWindow()` →
  exit 0, `OnExit` at shutdown, no WARN/ERROR/FATAL. Owner ran the full smoke test afterwards (2026-12-08, covering
  S11–S13), including item 4 (the gift dialogue chain): all items pass.
- Follow-ups: D22 added. D1 and D5 implemented as written.

### 2026-12-07 — S11 Session schedule on SystemScheduler + fixed step — done
- Changed: new `game/session/SessionContext.h` (registry, active map, intent, player/camera ids, events, config, random,
  animation, grant) and `game/session/SessionSchedule` (`buildSessionSchedule`, `logSessionSchedule`, the systems as
  functions; item pickups moved here from `GameSession`). `GameSession` owns `intent_`, `grantItem_`, `scheduler_` and
  `ctx_` (last), builds and logs the schedule (DEBUG) in its constructor, and `tick` stores the input and calls
  `runFrame`; new `schedule()` accessor. `MovementSystem::kMaxFrameDt` and its clamp removed.
- Behaviour change (intended): simulation (movement, AI, facing, drift, pickups, interaction detection, lifetimes) runs
  `fixedSteps` times per frame with `fixedDt` = 1/60 s instead of once with the frame `dt`; speed no longer depends on
  frame rate. Order now follows ARCHITECTURE §5.3: AI movement before facing (was after), velocity integration and
  pickups after all movement (pickups/interaction were right after player movement), clip selection and floating text
  after the fixed steps. A press (E) acts in the first fixed step after it, once. Frames that run no fixed step move
  nothing but still animate and update the camera.
- Tests: 190 ctest cases = 96 engine + 94 game doctest cases (+7). New `SessionScheduleTests` (3): the §5.3 order per
  stage, every system on a registry with no player/camera, presses kept with 0 steps and cleared after one.
  `GameSessionTests` (+4): speed is the same at 60 fps (1 step/frame) and 30 fps (2 steps/frame) and equals
  `playerSpeed` px/s, a 0-step frame moves nothing but updates the camera, a press in a 0-step frame yields exactly one
  `InteractionRequested`, the session uses the shared schedule. Their frame helper now sets `fixedDt`/`fixedSteps`.
  Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 190/190 in Debug and Release. Game started from `build-debug/`
  (PowerShell), the DEBUG log shows the five stage orders once, 317 frames, `CloseMainWindow()` → exit 0, `OnExit` at
  shutdown, no WARN/ERROR/FATAL. Owner ran the full smoke test afterwards (2026-12-08, covering S11–S13): all items
  pass. The 30 fps cap check was not reported separately (speed equality is covered by the test above).
- Follow-ups: D21 added. Discovered issue: no render interpolation (S26). S05 row narrowed to `IDLE_TIMER_MAX_ADD` (S30).

### 2026-12-07 — S10 Extract GameSession — done
- Changed: new `game/session/GameSession` (`SessionDeps{assets, events, config, random, mapsDir}`, `SpawnPoint`;
  constructor loads the map and spawns player + camera; `tick(FrameTime, PlayerControlComponent)`; `world()`,
  `activeMap()`, `player()`, `camera()`, `inventory()`, `itemGrant()`, `changeMap(mapId, spawn)`). It owns the
  `EntityFactory`, `World`, `InventoryService` (after `world_`), `AnimationSystem`, `player_`, `camera_`; non-copyable,
  non-movable. `GameController` deleted; `PlayerFactory.h` is now included only by `GameSession.cpp`. `GameplayState`
  keeps bindings, overlay keys, font and rendering, owns `session_` (+ `interactions_`, `eventHandler_`), creates them in
  `OnEnter` and resets them in reverse in `OnExit`; `Update`/`Render` return early without a session. Start map 1 and
  spawn (200, 800) are constants in `GameplayState.cpp`, passed to the session. `World` gained a maps-folder overload.
  Stale `GameController` comments updated (`InventoryService.h`, `CreatureAISystem.h`, `PauseState.h`, `RenderSystem.h`).
- Behaviour change: none in play: `tick` runs the exact pre-S10 order (controller systems, then velocity integration,
  animation, camera), and `GameplayState` then drains events and updates interactions as before. `changeMap` (still no
  caller) now also respawns the camera following the new player (was left stale).
- Not moved (layering): `InteractionManager` pushes states and includes `state/`; owning it would make `session/` depend
  on the state machine. It and `GameplayEventHandler` stay in `GameplayState` until S14/S12, so the plan's "only
  `session_`" criterion is deferred there (noted in PLAN.md). No new wrong-way include.
- Tests: 183 ctest cases = 96 engine + 87 game doctest cases (+8, new `GameSessionTests` on fixtures `session.json`
  and `session_maps/` 910/911): construction (map, player at spawn, camera centred and following), unknown map throws,
  tick moves the player and the camera follows the same tick, item under the player granted during tick, interact
  queues `InteractionRequested` during tick, `itemGrant`, `changeMap` re-resolves player/camera and the service still
  works, destroy + rebuild starts fresh. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 183/183 in Debug and Release. Game started from `build-debug/`
  (PowerShell), map loaded, 315 frames, `CloseMainWindow()` → exit 0; the log ends with `Engine shutting down.` then
  `GameplayState::OnExit` "Exiting state" (session reset); no WARN/ERROR/FATAL.
  Owner ran the full smoke test afterwards (2026-12-07, covering S06–S10), including Pause → Quit: all items pass.
- Follow-ups: D20 added. S11 moves `tick` onto the scheduler. S13: `changeMap` still leaves `InteractionManager::actor_` stale.

### 2026-12-07 — S09 Engine EventBus with RAII subscriptions — done
- Changed: new `engine/events/EventBus.h` + `engine/src/events/EventBus.cpp` (added to the engine source list):
  `EventBus` (`subscribe<E>` → `[[nodiscard]] Subscription`, `publish<E>`, `dispatch(maxRounds = 4)`,
  `pendingCount`, `subscriberCount<E>`) and move-only `Subscription` (`reset`, `active`). Per-type channels,
  global publish order, bounded rounds with one WARNING when the cap is hit. `EventQueue` untouched (S12).
- Behaviour change: none (no game code touched).
- Tests: 175 ctest cases = 96 engine + 79 game doctest cases (+18, new `EventBusTests`): queue/deliver, publish
  order across types, multiple subscribers, no subscribers, RAII unsubscribe, move/reset/move-assign, unsubscribe
  self and others during dispatch, subscriber object destroyed mid-dispatch, subscribe during dispatch, publish
  during dispatch → next round, round cap (explicit and default 4), subscription outliving the bus, subscriber
  destroyed before the bus, throwing handler, payload by const ref. Still 1 `should_fail` (S27).
  (Two names first had `;` and were split by CMake into 0-assertion tests; caught by the ctest/doctest count check.)
- Verified: both builds no warnings, boundary OK, ctest 175/175 in Debug and Release. Game started from
  `build-debug/`, 258 frames, exit 0, no WARN/ERROR/FATAL. Owner ran the full smoke test afterwards (2026-12-07, covering S06–S10), including Pause → Quit: all items pass.
- Follow-ups: D19 added.

### 2026-12-07 — S08 Engine SystemScheduler — done
- Changed: new header-only `engine/ecs/SystemScheduler.h`: `Stage` (`Input`, `FixedUpdate`, `Update`, `PostUpdate`,
  `Presentation`), `stageName`, `SystemScheduler<Ctx>` with `add(stage, name, fn)`, `runFrame(ctx, FrameTime)`
  (FixedUpdate × `fixedSteps` with `fixedDt`, the rest once with `dt`), `order(stage)`, `size()`. Not used yet.
- Behaviour change: none (no game code touched).
- Tests: 157 ctest cases = 78 engine + 79 game doctest cases (+9, new `SystemSchedulerTests`): stage order,
  insertion order, fixed-step repetition count and dt (stage repeats as a unit), zero fixed steps, empty scheduler,
  `order`, one scheduler over two contexts, a throwing system leaves it usable, `stageName`. Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 157/157 in Debug and Release. Game started from
  `build-debug/`, 257 frames, exit 0, `OnExit` logged at shutdown, no WARN/ERROR/FATAL. Owner ran the full smoke test afterwards (2026-12-07, covering S06–S10), including Pause → Quit: all items pass.
- Follow-ups: D18 added.

### 2026-12-07 — S07 Application owns the game; frame and shutdown hooks — done
- Changed: `Application(std::unique_ptr<IGame>)` with `game_` as the first member (null → `EngineException`);
  `int Run()` returns the exit code; `main` is `Application app(std::make_unique<PokemonGame>()); return app.Run();`.
  `IGame::OnFrameEnd(const FrameTime&)` (after `states_.Update`, before render) and `IGame::OnShutdown()` (after the
  stack is drained), both default no-ops. `StateMachine::Clear()` (OnExit top → bottom, each state destroyed after
  its OnExit, queued ops discarded); `Run` ends with `Clear()` then `OnShutdown()`. `ApplyPendingOperations` swaps
  the queue out per round, at most `kMaxPendingRounds` (8); the rest waits a frame with one ERROR log. Lifetime
  comments in `IGame.h`, `EngineServices.h`, `PokemonGame.h` updated (the `Game` stale comment in `EngineServices.h` is gone).
- Behaviour change: `GameplayState::OnExit` (and any open overlay's, top first) now runs when the window closes or
  Quit is chosen, so the session is reset in `OnExit` order instead of member-destructor order. Stack operations
  queued from `OnEnter`/`OnExit` now apply in the same `Update` (were undefined behaviour; no state does this today).
- Tests: 148 ctest cases = 69 engine + 79 game doctest cases (+8, all `StateMachineTests`): `Clear` order and
  destruction, queued states discarded, push from `OnExit` during `Clear` dropped, `Clear` on empty, push and pop
  from `OnEnter`, push from `OnExit` during a `Pop`, endless pushes stop at the round cap and resume next `Update`.
  Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 148/148 in Debug and Release. Game started from
  `build-debug/` (PowerShell), ran 316 frames, `CloseMainWindow()` → exit 0; the log ends with `Engine shutting
  down.` then `GameplayState::OnExit` "Exiting state"; no WARN/ERROR/FATAL.
  Owner ran the full smoke test afterwards (2026-12-07, covering S06–S10), including Pause → Quit: all items pass.
- Follow-ups: D17 added. D9 implemented as written; D5's hook exists, dispatch moves there in S12. Skill pitfall
  "Before S07" updated (local file, not tracked).

### 2026-12-07 — S06 FrameTime and fixed step — done
- Changed: new `engine/time/FrameTime.h` (`dt`, `fixedDt`, `fixedSteps`, `alpha`, `total`, `frame`).
  `GameClock(fixedHz, maxFixedSteps)`: `BeginFrame` returns the `FrameTime`, consumes the accumulator (at most
  `maxFixedSteps`, excess whole steps dropped and counted, remainder kept) and sets `alpha`; negative/NaN deltas
  count as 0. Removed `EndFrame`, `ShouldRunFixedUpdate`, `ConsumeFixedStep`. `EngineConfig::fixedHz = 60`,
  `maxFixedSteps = 5`; `Application` builds the clock from them. `IGameState`/`StateMachine` `Update(const FrameTime&)`
  and `Render(RenderSystem&, const FrameTime&)`; the four states updated, `GameplayState` passes `float(ft.dt)` to its
  existing code. Removed the unused `Registry.h` include from `IGameState.h` (nothing relied on it).
- Behaviour change: none in play: states get the same `dt` as before. The fixed steps are computed but not run (S11).
  A negative or NaN wall-clock delta now gives `dt = 0` (was passed through; unreachable from `sf::Clock`).
- Tests: 140 ctest cases = 61 engine + 79 game doctest cases (+6). `GameClockTests`: the 2 old fixed-step tests
  replaced by 7 (FrameTime fields, defaults, time scale 0, 30/60/144 fps over 10 s give 599–600 steps and no drops,
  cap drops excess and keeps the remainder, accumulator stays below one step over 10 000 spike frames, negative/NaN
  deltas). `StateMachineTests` use `FrameTime{}`, +1 (every visited state gets the caller's `FrameTime`).
  Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 140/140 in Debug and Release. Game started from
  `build-debug/` (PowerShell): seed 1, 1024×576 window, map loaded, ran 317 frames, `CloseMainWindow()` → exit 0,
  no WARN/ERROR/FATAL.
  Owner ran the full smoke test afterwards (2026-12-07, covering S06–S10), including Pause → Quit: all items pass.
- Follow-ups: D16 added. D4 implemented as written. Closed the S01 negative-delta row in *Discovered issues*.

### 2026-12-07 — S05 Single source of truth: GameConfig and Random — done
- Changed: new `game/core/GameConfig.h` (resolution 1024×576, tile 128, speeds, frame rate, seed; derived visible
  tiles 8 × 4.5 and camera size) and `game/core/Random.h` (`mt19937`, `range`, `chance`, non-copyable). `PokemonGame`
  owns both, derives `EngineConfig`, and `GameContext` gains `config` and `random`. `GameConstants.h` deleted.
  `Map(width, height, tileSize)`; `MapLoader`/`World` take `const GameConfig&`, `loadInto`/`loadMap` take `Random&`;
  `CreatureAISystem::update(registry, config, random, dt)`; `GameController` takes `(…, config, random)`;
  `InventoryService` takes the tile size; `makePlayer` speed/sprint and `makeWildPokemon` wander speed are explicit.
  Engine: `IRenderer::viewportSize()`, `RenderSystem::viewportSize()`. `UILayoutResolver::Resolve` requires bounds;
  `UISystem` passes the viewport; `PauseState` sizes its dim and panel offset from it. Removed the commented-out old
  `InteractionSystem::Update` (it was the last `GameConstants::` reader).
- Behaviour change: window and camera are 1024×576 / 8 × 4.5 tiles (were 1024×512 / 8 × 4): 64 px more world
  visible vertically. UI positions move accordingly: pause panel y 319 (was 274), dialogue box y 406 (was 342),
  inventory panel y 138 (was 106). Random choices (wander targets, jump rolls, idle times, wild levels) come from a
  seeded `mt19937` instead of `std::rand`: still the same on every run (seed 1, D15), but a different sequence
  than before.
- Tests: 134 ctest cases = 55 engine + 79 game doctest cases (+26). New `RandomTests` (7), `GameConfigTests` (4),
  `PokemonGameTests` (1), `UILayoutResolverTests` (6), `RenderSystemTests` (1); `CreatureAISystemTests` use an
  injected `Random` (+2: same seed → identical wander path over 600 frames, injected tile size); `MapTests` (+1),
  `MovementSystemTests` (+1), `MapLoaderTests` (+2, fixture `maps/wild_levels.json`), `InventoryServiceTests` (+1, popup
  offset). Still 1 `should_fail` (S27).
- Verified: both builds no warnings, boundary OK, ctest 134/134 in Debug and Release, `grep -r "GameConstants::\|std::rand"
  src include` empty. Game started from `build-debug/`: log shows `random seed 1`, `Created SFML window: 1024x576`,
  map loaded, `CloseMainWindow()` → exit 0, no WARN/ERROR/FATAL. Owner ran the full smoke test afterwards
  (2026-12-07), including the 1024×576 pause, inventory and dialogue layouts and the camera: all items pass.
- Follow-ups: 2 rows in *Discovered issues*. D15 added. D2 implemented.

### 2026-12-07 — S04 InventoryService — done
- Changed: new `game/domain/inventory/InventoryService` (`grant → Result<int, InventoryError>`, `use → Result<UseOutcome,
  InventoryError>`, read-only `stacks`/`count`), owned by `GameController`. `InventorySystem::handleItemConsumed` removed
  (moved into `use`). `ItemPickupSystem::pickup` and the `GrantItem` step call `grant` through an injected `ItemGrantFn`
  (`ecs/inventory/ItemGrant.h`, D14: `ecs` may not include `domain`). `GameplayEventHandler` takes `(events,
  InteractionManager&)`; its `ItemPickedUp`/`ItemConsumed` handlers are empty. `InteractionManager` is now a
  `unique_ptr` created in `GameplayState::OnEnter` after the controller. `InventoryState` gets `InventoryService&` via
  `StateFactory::MakeInventory`, `UseItemCommand` holds an item id and calls `use`, and options refresh in the same frame.
- Behaviour change: a world pickup grants once (was twice); using an item spends it immediately and the menu count drops
  the same frame; using an item you no longer hold fails (logged at INFO) and does not heal; repeated confirms no longer
  queue unbounded heals; a failed pickup grant leaves the world item in place. `GrantItem` unchanged in effect (1 grant).
- Tests: 108 ctest cases = 54 + 54 doctest cases. New `InventoryServiceTests` (10); `ItemPickupSystemTests` rewritten
  (5, incl. a `GrantItem` script test); the 4 `handleItemConsumed` tests moved into `InventoryServiceTests` as `use`
  tests. Both S02 `should_fail` tests flipped. Fixture `items.json` gained interaction `giftPotion`. Fixed the three
  S01 test names containing `;` (ctest now runs them).
- Verified: both builds no warnings, boundary OK, ctest 108/108 in Debug and Release, no new `ecs`→`domain`/`state`
  includes. Game started from `build-debug/`, map loaded, closed with exit 0, `game.log` has no WARN/ERROR/FATAL.
  Owner ran the full smoke test afterwards (2026-12-07): all items pass.
- Follow-ups: 2 rows in *Discovered issues*. D14 added. D1 left Proposed (implemented as written).

### 2026-12-07 — S03 Hardening: nodiscard, data-driven hangs, JSON UB — done
- Changed: `Result` is `[[nodiscard]]` (only offender: `makePlayer`, now handles it). `EntityID{}` == `NullEntity`.
  Guards (D13): `AnimationSystem::advance` (duration ≤ 0 / NaN → one frame per update, warn once per clip; frame count < 1
  → 1), `AnimationAssetMetadata` (`directions` required → `AssetLoadException`; `frameRect` no `% 0`, no `down` throw),
  `PmdClipResolver` (bounds-checked durations), `InventorySystem::addItem` (`maxStack ≤ 0` → 1, warns per call),
  `MapLoader` (`at()` everywhere, `json::exception` → `EngineException` with map path, non-positive size rejected, new
  maps-dir constructor for tests). Overlay `Update`/`Render` logs → TRACE.
- Behaviour change: default `EntityID{}` no longer aliases entity 0 (`RegistryTests` characterization test replaced);
  bad content above no longer hangs/aborts/UB; a bad map key is now an `EngineException` naming the file (was UB or a
  raw `json::type_error`); a missing `directions` is an `AssetLoadException`; a failed `player` archetype still gets a
  `PositionComponent`; overlays no longer log INFO each frame.
- Tests: 103 ctest cases (+25: `AnimationSystemTests` 6, `AnimationAssetMetadataTests` 6, `PmdClipResolverTests` 4,
  `MapLoaderTests` 7, `InventorySystemTests` +2). Fixtures: `items.json` (+`zeroStack`, `negativeStack`), `pmd.json`,
  `maps/*.json`. `TestAssets::makeAssets({...})`, `makePmdAssets()`. Still 3 `should_fail` (S04 ×2, S27).
- Verified: both builds no warnings, boundary OK, ctest 103/103 in Debug and Release. Game started from `build-debug/`
  (PowerShell), map loaded via the new path, `CloseMainWindow()` → exit 0, `game.log` has no WARN/ERROR/FATAL.
  Owner ran the full smoke test afterwards (2026-12-07): all items pass.
- Follow-ups: 2 rows in *Discovered issues* (`;` in ctest names runs 0 assertions; MapLoader partial state/log order). D13 added.

### 2026-12-07 — S02 Game library + game test harness — done
- Changed: root `CMakeLists.txt` (`game` static library with all of `src/game/**`, PUBLIC `include/` and `PROJECT_ROOT` (D12);
  `PokemonProject` is `src/main.cpp` linking `game`); `tests/CMakeLists.txt` (shared `configure_test_target`, per-target
  CTest name prefix, `game_tests` with `GAME_TEST_FIXTURES_DIR`); `tests/game/` (fixtures, `TestAssets.h`, 5 test files).
- Behaviour change: none (no engine or game source touched).
- Tests: 78 ctest cases (45 engine, 33 game), all pass in Debug and Release. Covered: `InventorySystem` (stacking,
  `maxStack`, remove, `handleItemConsumed`), `ItemPickupSystem`, `Map::isPassable` (walls, water, flags, tile edges),
  `MovementSystem::mapBoundsCheck` (bounds; out-of-bounds `isPassable` asserts, so it isn't called directly),
  `CreatureAISystem` (all transitions; seeded `std::rand`, assertions hold for any sequence, so not flaky).
  `should_fail` for S04: double pickup (4 potions instead of 2) and healing with no item left (5 → 15 HP).
- Verified: both builds no warnings, boundary OK, exe started from `build-debug/`, 254 frames, closes with exit 0,
  no WARN/ERROR/FATAL in `game.log`. Full visual smoke test not re-run (owner ran it after S01; S02 doesn't change game sources).
- Follow-ups: S04 flips the two `should_fail` tests. Test names in ctest are now prefixed `engine_tests: ` / `game_tests: `.

### 2026-12-07 — S01 Engine test harness — done
- Changed: root `CMakeLists.txt` (`POKEMON_BUILD_TESTS` option, `enable_testing()`, `add_subdirectory(tests)`);
  new `tests/CMakeLists.txt` (doctest v2.5.3 via FetchContent, `engine_tests`, `doctest_discover_tests`);
  `tests/TestMain.cpp` and `tests/engine/{Registry,StateMachine,EventQueue,GameClock,Result}Tests.cpp`.
- Behaviour change: none (no engine or game source touched).
- Tests: 45 ctest cases, all pass in Debug and Release. `StateMachine` covers Update and Render: render order is
  checked through a real `RenderSystem` over a recording fake `IRenderer` and a 1×1 tile sheet written to the temp dir.
  One `should_fail` test documents a Registry bug (dead-id `add`).
- Verified: both builds have no warnings (tests build with `-Wall -Wextra`), boundary check OK, game started from
  `build-debug/` and ran 254 frames with `GameplayState` entered, closing the window exits 0, `game.log` has no
  WARN/ERROR/FATAL. Smoke items 1–5 (rendering, movement, AI, dialogue, inventory/pause) need a visual run by the owner.
- Follow-ups: 4 rows added to *Discovered issues*; D3 accepted; D11 added.

### 2026-12-07 — Planning — done
- Changed: rewrote `ARCHITECTURE.md` as the target architecture. Added `docs/refactor/{PLAN,PROGRESS,DECISIONS}.md` and the
  `rpg-engine-dev` skill (`.claude/skills/`, local only).
- Decisions: D2 accepted (16:9, 1024×576), D6 accepted (once by default, `repeatable` opt-in). The rest are Proposed.
- Baseline: `build-debug` and `build-release` build cleanly at `8c8e9d2`, and the boundary check passes. No tests exist yet.
- Follow-ups: start S01.
