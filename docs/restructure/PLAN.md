# Restructure plan

Target: [ARCHITECTURE.md](ARCHITECTURE.md) · Progress: [PROGRESS.md](PROGRESS.md) ·
Decisions: [DECISIONS.md](../refactor/DECISIONS.md) D71–D77 (accepted).

Steps are `R01`–`R20`, one session each, committed as `[Restructure RNN] <summary>` on the branch `restructure`
(D77). Sizes: S (under an hour of diff), M, L (has a split point). ⚑ marks a step that changes a public API in a
way the owner should look at.

## How to use this plan

- The general step rules of [docs/refactor/PLAN.md](../refactor/PLAN.md) apply (one step per session, green build
  at each checkpoint, out-of-scope findings go to *Discovered issues*).
- **No behaviour change in any step.** Every step is a refactor. The tests are the proof: a step may change how a
  test reaches the code (an include, a name, a constructor), never what it asserts. A changed assertion is a
  finding to report.
- **The owner runs the tests.** Each session builds Debug and Release and hands over the test commands. Test names
  change in R03 (`game_tests` → `pokemon_rpg_tests`); check with `ctest -N` first.
- **Leave it documented.** A public header that a step rewrites gets its `///` comments in that step (format: R16),
  so R17–R19 only cover what nothing else touched.
- Mechanical steps (moves, renames) are done by script, and the script goes in the commit body, so the diff can be
  checked by re-running it.

### Definition of done (every step)

1. Debug and Release build with no new warnings; `check_engine_boundary` and `check_layers` pass.
2. Tests pass (owner). No assertion changed.
3. Smoke test ([refactor PLAN](../refactor/PLAN.md#smoke-test), with the new exe name from R03), or the parts not
   run are stated. Flappy starts and plays (from R04).
4. PROGRESS.md row, session log and *Next step*; affected `docs/architecture/**` pages; the skill files
   (`.claude/skills/rpg-engine-dev/SKILL.md`) where a path or name they give changed.

---

## Phase 1 — Layout, namespaces, names (mechanical)

### R01 Repo hygiene · S
- Delete the in-source CMake leftovers at the root (`CMakeFiles/`, `build.ninja`, `cmake_install.cmake`, `game.log`):
  all ignored, none tracked; check with `git ls-files` first.
- `pokemon_docs/` → `docs/pokemon_rpg/design/`. Decide what `archive/` is (D71): keep it, as `docs/archive/`.
- `cmake/` helpers: `project_warnings(target)`, `add_project_tests(target ...)`, `copy_assets_next_to(target dir)`.
  The root `CMakeLists.txt` uses them; the targets don't change yet.

### R02 Engine owns its tests · S
- `tests/engine/**` → `engine/tests/`; `engine_tests` defined in `engine/CMakeLists.txt`. `TestMain.cpp` is shared:
  it moves to `cmake/doctest_main.cpp` (or each project gets a one-line copy).

### R03 The RPG becomes `games/pokemon_rpg` · L ⚑
- **a (code):** `include/game/**` → `games/pokemon_rpg/include/pokemon_rpg/**`, `src/game/**` →
  `games/pokemon_rpg/src/**`, `src/main.cpp` → `games/pokemon_rpg/app/main.cpp`, `tests/game/**` →
  `games/pokemon_rpg/tests/**`. Includes `"game/` → `"pokemon_rpg/`. Targets `pokemon_rpg`, `PokemonRPG`,
  `pokemon_rpg_tests` (D71). `tools/check_layers.cmake` reads `games/<g>/layers.cmake`; the RPG's table moves there
  unchanged. *Split point: build green, assets still at the root.*
- **b (content):** `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`. Fix the paths in `import_pokemon.py`,
  `import_tiled.py`, `GAME_ASSETS_DIR`, the asset copy, `.gitignore`, `README.md`. Both scripts' `--check` pass.
- Docs: global path replacement in `docs/**`, `ARCHITECTURE.md`, the skill. Old plan folders keep their text
  (they are history) with one note at the top: "paths before R03".

### R04 Flappy becomes `games/flappy` · M
- Same moves as R03 for `include/flappy`, `src/flappy`, `src/flappy_main.cpp`, `tests/flappy`, `flappy_assets/`
  (→ `games/flappy/assets/`). The shared font: copied from `games/pokemon_rpg/assets/fonts/` as today.
- The root `CMakeLists.txt` is now options, FetchContent, the checks and three `add_subdirectory` calls.

### R05 Namespaces · L ⚑
- **a:** `namespace engine` across `engine/**` and its tests. The games add `using namespace engine;` in **no
  header**; they qualify (`engine::Registry`) or alias per file in `.cpp`. *Split point.*
- **b:** `namespace pokemon_rpg` and `namespace flappy`. Each game's `Random` is now distinct by name (R11 then
  merges them).
- `check_engine_boundary` gains a check that every engine header opens `namespace engine`.

### R06 Names (if D73 is accepted) · M ⚑
- Engine: `IGameState::OnEnter/OnExit/Update/Render/BlocksUpdateBelow/BlocksRenderBelow`,
  `StateMachine::Push/Pop/Replace/Clear/Update/Render`, `IGame::Config/RegisterAssets/CreateInitialState/OnFrameEnd/OnShutdown`,
  `Application::Run`, `InputManager::WasKeyPressed/IsKeyDown/MousePosition/WindowSize/ShouldQuit/RequestQuit`,
  `GameClock::BeginFrame`, `Logger::SetFrameNumber/AddSink` → `camelCase`.
- Games: `InteractionSystem::Update/UpdateTouch/UpdateProximity` → `update/updateTouch/updateProximity`;
  `CollisionSystem` → `CollisionQuery`, `InventorySystem` → `InventoryRules`, `ItemPickupSystem` → `ItemPickup`;
  `StateFactory::MakeX` → `makeX`. File names follow their types.
- D7 is superseded by the D73 table.

### R07 Headers: bodies out, events split · S
- Move the bodies of `CreatureAISystem.h` (176 lines), `InteractionSystem.h` (164), and any other header-only system
  over ~40 lines into `.cpp` files. Small inline kernels (`DirectionSystem`, `LifetimeSystem`) stay.
- `events/GameEvents.h` → `BattleEvents.h`, `ProgressionEvents.h`, `InteractionEvents.h`, `InventoryEvents.h`,
  `WorldEvents.h`. Includes narrowed.

## Phase 2 — Abstractions

### R08 `engine::System` concept and scheduler registration · M ⚑
- `System<S, Ctx>`, `ConditionalSystem<S, Ctx>` (D74). `SystemScheduler::add<S>()`, `add(stage, name, owner, &T::tick)`;
  the lambda overload stays. Optional `kOrder` (`First`/`Last` in a stage), asserted at `add`.
- Engine tests: concept satisfaction (static_assert), `shouldRun` false skips the run, `order()` unchanged,
  `First`/`Last` violations assert (death test).

### R09 The schedules use descriptors · M
- `pokemon_rpg/session/systems/*.h`: one descriptor per schedule entry, grouped by area (movement, battle,
  interaction, presentation). `buildSessionSchedule` becomes a list of `s.add<X>()` lines, in today's order.
  `SessionScheduleTests` pins the same order. Same for `buildFlappySchedule`.
- The conditions that are now inside kernels stay there in this step (no behaviour change). Moving them into
  `shouldRun` is listed per system in *Discovered issues* for a later step.
- ARCHITECTURE.md §5.3 table: names unchanged.

### R10 `TypeDispatcher` · M
- `engine/utility/TypeDispatcher.h` (§4.1 of the target). `StepHandlers`, `ItemEffectHandlers`, `MoveRunner`
  become thin wrappers or aliases with their `withBuiltin…()` factories unchanged. A test per wrapper that
  `missing()` is empty for the built-ins.

### R11 Small engine helpers · S
- `engine::LifetimeToken` (four sites), `engine::SubscriptionSet` (five sites), `engine::Random` (both games'
  copies deleted; merged API, same `std::mt19937` sequence, so seeded tests don't change).

### R12 Render passes · L
- **a:** `engine::IRenderPass<View>`, `engine::RenderPipeline<View>` and their tests. Flappy's `ShapePass`.
  *Split point.*
- **b:** `pokemon_rpg::WorldView`, the seven passes (§3.2), `GameplayRenderer`. `GameplayState::render` calls it.
  The draw order is today's; `RenderSystemTests`-style recording checks pin it.

### R13 `GameplayState` split · M
- `GameplayInput`, `IGameplayCommands` (implemented by `GameplayState`), `DebugCommands` (Debug only), and
  `FeedbackPopups` (event reactor). `GameplayState` becomes lifecycle and wiring. New tests for each part.

### R14 `GameSession` composition · M ⚑
- `SessionServices`, `SessionWorldIndex`, `SessionState` (§5.2). `SessionDeps` built from `GameContext` plus the
  presenters. The public accessors on `GameSession` stay (or forward), so tests and states change only where they
  build a session.

### R15 Headless platform · M ⚑
- `Application(unique_ptr<IGame>, PlatformFactory = makeSfmlPlatform)`; `HeadlessRenderer` in the engine's test
  support. `Application::runFrames(n)` (or a quit after N frames in the headless backend).
- New tests: the RPG and Flappy start, run frames, quit, and every state's `onExit` runs.

## Phase 3 — Documentation

### R16 The comment standard · S
- The format (§7 of the target) written down in `docs/CONTRIBUTING.md` and the skill; an example header converted
  (`SystemScheduler.h`). The optional `docs` target and a `Doxyfile` (D75).

### R17 Engine reference · L
- `///` on every public engine header, by module: **a** core, state, time, ecs, events; **b** assets, render,
  resources, input, logging, math, utility.

### R18 `pokemon_rpg` reference · L
- By layer: **a** core, events, content, world; **b** ecs; **c** domain, session; **d** state, ui, app.

### R19 Flappy reference, and the narrative docs · M
- Flappy headers. `ARCHITECTURE.md` (root) rewritten for the new layout and the new abstractions; every
  `docs/architecture/modules/*.md` checked against the code; ARCHITECTURE §9 gets rows for R03–R15.

### R20 Close-out · S
- `docs/restructure/PROGRESS.md` finished; the skill's sources-of-truth table points at the next plan (or none);
  `main` merge prepared for the owner.

---

## Order and dependencies

```mermaid
flowchart LR
    R01 --> R02 --> R03 --> R04 --> R05 --> R06 --> R07
    R07 --> R08 --> R09
    R07 --> R10
    R07 --> R11
    R07 --> R12 --> R13
    R11 --> R13
    R07 --> R14
    R07 --> R15
    R09 & R10 & R13 & R14 & R15 --> R16 --> R17 --> R18 --> R19 --> R20
```

Phase 1 goes first because every later diff is smaller and easier to review on the final paths and names.
Phase 2 steps are independent of each other after R07, so their order can follow what the owner wants first.
