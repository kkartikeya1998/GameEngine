# Restructure progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Target: [ARCHITECTURE.md](ARCHITECTURE.md) ·
Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D71 onwards).
Before this: the [experience and evolution plan](../exp_evo/PROGRESS.md) (E01–E10), finished.

## Next step

**R07** (Headers: bodies out, events split), on the branch `restructure`, after the owner has run R06's tests. **The owner runs the tests**: see *How to use this plan* in the plan.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → RNNa/RNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| R01 | Repo hygiene | done | 332a030 | 2026-12-16 | Leftovers deleted; `docs/archive/`, `docs/pokemon_rpg/design/`; `cmake/ProjectHelpers.cmake` (4 helpers: `project_static_runtime` added) |
| R02 | Engine owns its tests | done | 93099be | 2026-12-16 | `engine/tests/` + `engine_test_support` (`TempFolder.h`); `cmake/doctest_main.cpp`; doctest fetched at the root; boundary check scans `engine/tests` |
| R03 | The RPG becomes `games/pokemon_rpg` ⚑ | split → R03a/R03b, done | | | |
| R03a | … code: `games/pokemon_rpg/{include/pokemon_rpg,src,app,tests}`, targets renamed | done | d4dba36 | 2026-12-16 | `pokemon_rpg`, `PokemonRPG` (build root), `pokemon_rpg_tests`; `games/pokemon_rpg/layers.cmake`; Flappy's table in `tools/flappy_layers.cmake` until R04 |
| R03b | … content: `assets/`, `maps/`, `scripts/` | done | beee1cc | 2026-12-16 | both importers' `--check` pass; Flappy's font copied from `games/pokemon_rpg/assets/fonts/` |
| R04 | Flappy becomes `games/flappy` | done | b40069f | 2026-12-16 | names unchanged; `Flappy` in the build root, `flappy_tests` in `<build>/games/flappy/tests/`; `check_layers` defaults every path from `-DGAME` |
| R05 | Namespaces ⚑ | split → R05a/R05b, done | | | |
| R05a | … `namespace engine`; the games build against it | done | 3445851 | 2026-12-16 | `engine::detail` (assert `Fail`, event-bus channels); game headers qualify, `.cpp` files `using engine::X;`; `check_engine_boundary` checks the namespace and `using namespace` |
| R05b | … `namespace pokemon_rpg`, `namespace flappy` | done | f916d5e | 2026-12-16 | `check_layers` gets the same two rules; `pokemon_rpg::Random`, `flappy::Random` |
| R06 | Names ⚑ | done, tests pending | (this commit) | 2026-12-16 | D73 in full (`Result::Ok`/`Err` excepted); `CollisionQuery`, `InventoryRules`, `ItemPickup` (files and test suites too); `PokemonGame::gameConfig()`; 28 test names follow |
| R07 | Headers: bodies out, events split | todo | | | |
| R08 | `engine::System` concept ⚑ | todo | | | |
| R09 | The schedules use descriptors | todo | | | |
| R10 | `TypeDispatcher` | todo | | | |
| R11 | `LifetimeToken`, `SubscriptionSet`, `engine::Random` | todo | | | |
| R12 | Render passes | todo | | | split a/b |
| R13 | `GameplayState` split | todo | | | |
| R14 | `GameSession` composition ⚑ | todo | | | |
| R15 | Headless platform ⚑ | todo | | | |
| R16 | The comment standard | todo | | | |
| R17 | Engine reference | todo | | | split a/b |
| R18 | `pokemon_rpg` reference | todo | | | split a–d |
| R19 | Flappy reference, narrative docs | todo | | | |
| R20 | Close-out | todo | | | |

## Discovered issues (not yet assigned to a step)

| Found in | Issue | Proposed step |
|---|---|---|
| planning | Both games define a global `class Random` (`include/game/core/Random.h`, `include/flappy/core/Random.h`). It is safe only because they never link into one binary. From R05b they are `pokemon_rpg::Random` and `flappy::Random` | R11 (merged) |
| planning | Conditions inside kernels that could be `shouldRun` (battle-only systems, Flappy's alive checks) | after R09, one per system |
| R01 | The libraries (`engine`, `pokemon_rpg`, `flappy`) and the two game executables build without `-Wall -Wextra`; only the test executables have it. `project_warnings` on them may show new warnings | owner (a step of its own, after R04) |

## Session log

| Date | Step | Summary |
|---|---|---|
| 2026-12-16 | — | Draft plan written (README, ARCHITECTURE, PLAN, PROGRESS), D71–D77 added as Open. Nothing built or changed in code |
| 2026-12-16 | — | The owner accepted the recommended answers of D71–D77 (D7 superseded by D73). Branch `restructure` from `main` |
| 2026-12-16 | R01 | Deleted the stale in-source build at the root (`CMakeFiles/`, `build.ninja`, `cmake_install.cmake`, `.ninja_deps`, `.ninja_log`, `game.log`; untracked, ignored). `git mv` `pokemon_docs/` → `docs/pokemon_rpg/design/`, `archive/` → `docs/archive/`; links in README, docs/architecture, the skill. `cmake/ProjectHelpers.cmake`: `project_warnings`, `project_static_runtime`, `add_project_tests`, `copy_assets_next_to`, used by the root and `tests/CMakeLists.txt`. Target names, flags and the CTest list unchanged (no object recompiled or relinked; `ctest -N` identical, 761 Debug / 760 Release). Tests pending (owner) |
| 2026-12-16 | R01 | Tests passed (owner). History rewritten on every local branch to drop the `Co-Authored-By: Claude` trailer (176 commits; trees and dates unchanged, so every commit id before this one changed; R01 is now 332a030). Backup: `../PokemonProject-before-coauthor-removal.bundle`. Not pushed |
| 2026-12-16 | R02 | `git mv` `tests/engine/*` → `engine/tests/` (`TempFolder.h` → `engine/tests/support/`, as the interface target `engine_test_support`, which `game_tests` links: five `"../engine/TempFolder.h"` includes became `"TempFolder.h"`), `tests/TestMain.cpp` → `cmake/doctest_main.cpp` (added by `add_project_tests`). `engine/tests/CMakeLists.txt` defines `engine_tests`, both death tests and `ecs_benchmark`, behind `ENGINE_BUILD_TESTS` (set from `POKEMON_BUILD_TESTS`). doctest is fetched in the root before `add_subdirectory(engine)`. `check_engine_boundary` also scans `engine/tests` (137 files). Same CTest names (761 Debug / 760 Release, compared sorted); the engine exes are now in `<build>/engine/tests/`. Tests pending (owner) |
| 2026-12-16 | R02 | Tests passed (owner) |
| 2026-12-16 | R03a | Plan of the public changes shown to and approved by the owner. By script (in the commit body): `git mv` `include/game` → `games/pokemon_rpg/include/pokemon_rpg`, `src/game` → `games/pokemon_rpg/src`, `src/main.cpp` → `games/pokemon_rpg/app/main.cpp`, `tests/game` → `games/pokemon_rpg/tests`; `game/<layer>/` → `pokemon_rpg/<layer>/` in includes and header comments (792 lines, one for one). `games/pokemon_rpg/CMakeLists.txt` (`pokemon_rpg`, `PokemonRPG` with `RUNTIME_OUTPUT_DIRECTORY` = build root, `copy_assets`) and `tests/CMakeLists.txt` (`pokemon_rpg_tests`). `check_layers.cmake` generic (`-DGAME -DINCLUDE_DIR -DSRC_DIR -DLAYERS`; default the RPG); tables `games/pokemon_rpg/layers.cmake`, `tools/flappy_layers.cmake`; checked to still report a wrong layer, another game and `../`. `check_engine_boundary` also rejects `"pokemon_rpg/`. Current docs and the skill rewritten by script, finished plans got a "paths before R03" note. Debug and Release build with no warnings; `ctest -N` 761 / 760, identical to the baseline after `game_tests:` → `pokemon_rpg_tests:` (sorted). Assets still at the root. Tests pending (owner) |
| 2026-12-16 | R03a | Tests passed (owner) |
| 2026-12-16 | R03b | By script (in the commit body): `git mv` `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/` (759 files, no content change; the maps' `../../assets/` tileset images and the scripts' `Path(__file__).parent.parent` still resolve). The asset copy, `GAME_ASSETS_DIR` and Flappy's font copy follow; the importers' usage lines name the new path. `import_pokemon.py --check` (10 Pokemon) and `import_tiled.py --check` (2 scenes) pass, from the repo root and from `games/pokemon_rpg/`. The build's `assets/` copies match the source (`diff -r`). Debug and Release build with no warnings; `ctest -N` unchanged (761 / 760). Current docs rewritten by script (the asset root's tree in FORMAT §2 and the history rows kept). `.gitignore` names none of the three folders: unchanged. Tests pending (owner) |
| 2026-12-16 | R03b | Tests passed (owner) |
| 2026-12-16 | R04 | By script (in the commit body): `git mv` `include/flappy` → `games/flappy/include/flappy`, `src/flappy` → `games/flappy/src`, `src/flappy_main.cpp` → `games/flappy/app/main.cpp`, `tests/flappy` → `games/flappy/tests`, `flappy_assets` → `games/flappy/assets`, `tools/flappy_layers.cmake` → `games/flappy/layers.cmake`; `tests/CMakeLists.txt` removed (no file content changed: Flappy's includes were already `"flappy/..."`). `games/flappy/CMakeLists.txt` and `tests/CMakeLists.txt`; `Flappy` built into the build root; the copy still lands in `<exe dir>/flappy_assets` (FlappyLaunch's default, asserted by FlappyAppTests). The root is options, FetchContent, the checks and `add_subdirectory` × 3. `check_layers.cmake` derives `INCLUDE_DIR`, `SRC_DIR` and `LAYERS` from `GAME_DIR` (default `games/<GAME>`); re-checked that it reports a wrong layer and the other game for Flappy. Current docs by script, history notes extended to Flappy. Debug and Release build with no warnings; `ctest -N` unchanged (761 / 760, 35 Flappy). Tests pending (owner) |
| 2026-12-16 | R04 | Tests passed (owner) |
| 2026-12-16 | R05a | Plan of the public changes shown to and approved by the owner. By script (in the commit body): every file in `engine/include`, `engine/src` and `engine/tests` (137) wrapped in `namespace engine` after its includes (not re-indented; `namespace sf` forward declarations stay global); the three test programs' `main()` becomes `engine::run()` with a global `main()` calling it. `AssertDetail` and `EventBusDetail` → `engine::detail`; `LOG_*` and `ENGINE_ASSERT*` expand to `::engine::` names. Game headers (100) qualify engine names (`engine::Registry&`), the 53 forward declarations become `namespace engine { class X; }`; game `.cpp` files (111) get `using engine::X;` lines after their includes (655; a namespace alias for `SortKey`, `Culling`, ... ), bodies unchanged. `toString(Direction)` is left to ADL (the RPG has its own `toString`). `TempFolder` is `engine::TempFolder`. `check_engine_boundary`: every header in `engine/include` and `engine/src` opens `namespace engine` and has no `using namespace`; checked that it reports both. The `Random` classes are untouched (global, one per game). Debug and Release build with no warnings; `ctest -N` identical (761 / 760); no assertion line changed. Tests pending (owner) |
| 2026-12-16 | R05a | Tests passed (owner) |
| 2026-12-16 | R05b | By script (in the commit body): every file in `games/<game>/{include,src,tests}` (pokemon_rpg and flappy) wrapped in `namespace pokemon_rpg` / `namespace flappy` after its includes, not re-indented; a `.cpp` file's `using engine::X;` lines are now inside it; the forward declarations of engine types (`namespace engine { class X; }`) move ahead of it. Both `main()`s stay global and add `using <game>::X;` for what they name. The two `Random` classes are `pokemon_rpg::Random` and `flappy::Random`. `check_layers`: every header in `include/<game>` and `src` opens `namespace <game>` and has no `using namespace`; checked on a broken copy of Flappy that it reports both (and not a `.cpp`). Type names in two assert messages (`AssetDatabase`, `ValidationContext`: no repository/section) and in `Registry`'s TRACE lines now carry the namespace (`typeid(T).name()`); no test asserts them. Debug and Release build with no warnings; `ctest -N` identical (761 / 760); no line of a test removed. Tests pending (owner) |
| 2026-12-16 | R05b | Tests passed (owner) |
| 2026-12-16 | R06 | Plan of the public changes shown to and approved by the owner (D73 in full, `Result::Ok`/`Err` kept, test names follow, both R06 issues fixed). By script (`r06.py` and `r06_fixups.py`, in the commit body): about 75 functions and methods → camelCase in code, `#define`s and test names (`Stage::Update`, `Operation::Push/Pop/Replace`, `VerticalAnchor::Top` and every other string literal untouched); comments and the current docs follow (generic words only as `X::Name` or `Name(`, then by hand where a bare word is the method; ARCHITECTURE §9's old column kept). `git mv` `CollisionSystem` → `CollisionQuery`, `InventorySystem` → `InventoryRules`, `ItemPickupSystem` → `ItemPickup` (`.h`, `.cpp`, tests, `TEST_SUITE`). Clashes found by the build, renamed with the owner: `PokemonGame::config()` (GameConfig) → `gameConfig()`; the StateMachine test double's four hooks → `…Hook`. The R03a/R03b issues: the bad-command-line prefix is `PokemonRPG: `, and the two content errors say `(run games/pokemon_rpg/scripts/import_pokemon.py)`; this changes 3 expected strings in `SessionContentTests.cpp` (owner approved), no other assertion. Debug and Release build with no warnings; `ctest -N` 761 / 760, equal to the baseline with the same renames applied (28 names changed). Re-running both scripts on HEAD reproduces the tree. Tests pending (owner) |
