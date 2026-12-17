# Restructure plan

Target: [ARCHITECTURE.md](ARCHITECTURE.md) · Progress: [PROGRESS.md](PROGRESS.md) ·
Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) D71–D77 (accepted).

Steps are `R01`–`R20`, one session each, committed as `[Restructure RNN] <summary>` on the branch `restructure`
(D77). Sizes: S (under an hour of diff), M, L (has a split point). ⚑ marks a step that changes a public API in a
way the owner should look at.

## Scope (owner, 2026-12-17)

After R07 the plan is cut to seven steps, for small code changes and a better design. Order: **R11, R10, R12, R13,
R14, R15, R19**. R12, R13 and R19 are reduced (their sections say how; the original text is kept below each, as the
record). R08, R09, R16, R17, R18 are rejected, and R20 is folded into R19. R14 was rejected later (owner,
2026-12-17), so six steps are carried out. Not done:

- No `engine::System` concept or schedule descriptors (D74): the scheduler already runs every system the same way;
  systems stay registered through lambdas.
- No engine `IRenderPass`/`RenderPipeline`: Flappy would be its only other user, with one pass. The gameplay
  renderer is a game class over the renderers that exist (R12).
- `GameplayState` loses its rendering (R12) and its event popups (R13), not its input and debug keys.
- No `GameSession` split (R14, §5.2): `SessionServices`, `SessionWorldIndex` and `SessionState` would each have one
  user, and the construction order would still rest on member order. The member list already writes it in one
  place; what doesn't check it is the library's missing `-Wall` (`-Wreorder`), a Discovered issue of R01.
- No reference-documentation pass and no `docs`/Doxygen target (D75): only headers that a step rewrites get `///`
  comments (*Leave it documented*).

## How to use this plan

- The general step rules of [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md) apply (one step per session, green build
  at each checkpoint, out-of-scope findings go to *Discovered issues*).
- **No behaviour change in any step.** Every step is a refactor. The tests are the proof: a step may change how a
  test reaches the code (an include, a name, a constructor), never what it asserts. A changed assertion is a
  finding to report.
- **The owner runs the tests.** Each session builds Debug and Release and hands over the test commands. Test names
  change in R03 (`game_tests` → `pokemon_rpg_tests`); check with `ctest -N` first.
- **Leave it documented.** A public header that a step rewrites gets its `///` comments in that step (format:
  ARCHITECTURE.md §7). R16–R18 are rejected, so nothing else documents the rest.
- Mechanical steps (moves, renames) are done by script, and the script goes in the commit body, so the diff can be
  checked by re-running it.

### Definition of done (every step)

1. Debug and Release build with no new warnings; `check_engine_boundary` and `check_layers` pass.
2. Tests pass (owner). No assertion changed.
3. Smoke test ([refactor PLAN](../02_refactor/PLAN.md#smoke-test), with the new exe name from R03), or the parts not
   run are stated. Flappy starts and plays (from R04).
4. PROGRESS.md row, session log and *Next step*; affected `docs/01_architecture/**` pages; the skill files
   (`.claude/skills/rpg-engine-dev/SKILL.md`) where a path or name they give changed.

---

## Phase 1 — Layout, namespaces, names (mechanical)

### R01 Repo hygiene · S
- Delete the in-source CMake leftovers at the root (`CMakeFiles/`, `build.ninja`, `cmake_install.cmake`, `game.log`):
  all ignored, none tracked; check with `git ls-files` first.
- `pokemon_docs/` → `docs/09_pokemon_rpg/design/`. Decide what `archive/` is (D71): keep it, as `docs/08_archive/`.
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

### R08 `engine::System` concept and scheduler registration · M ⚑ — **rejected** (owner, 2026-12-17)
- `System<S, Ctx>`, `ConditionalSystem<S, Ctx>` (D74). `SystemScheduler::add<S>()`, `add(stage, name, owner, &T::tick)`;
  the lambda overload stays. Optional `kOrder` (`First`/`Last` in a stage), asserted at `add`.
- Engine tests: concept satisfaction (static_assert), `shouldRun` false skips the run, `order()` unchanged,
  `First`/`Last` violations assert (death test).

### R09 The schedules use descriptors · M — **rejected** (owner, 2026-12-17)
- `pokemon_rpg/session/systems/*.h`: one descriptor per schedule entry, grouped by area (movement, battle,
  interaction, presentation). `buildSessionSchedule` becomes a list of `s.add<X>()` lines, in today's order.
  `SessionScheduleTests` pins the same order. Same for `buildFlappySchedule`.
- The conditions that are now inside kernels stay there in this step (no behaviour change). Moving them into
  `shouldRun` is listed per system in *Discovered issues* for a later step.
- ARCHITECTURE.md §5.3 table: names unchanged.

### R10 `TypeDispatcher` · M (second, after R11)
- `engine/utility/TypeDispatcher.h` (§4.1 of the target). `StepHandlers`, `ItemEffectHandlers`, `MoveRunner`
  become thin wrappers or aliases with their `withBuiltin…()` factories unchanged. A test per wrapper that
  `missing()` is empty for the built-ins.

### R11 Small engine helpers · S
- `engine::LifetimeToken` (four sites), `engine::SubscriptionSet` (five sites), `engine::Random` (both games'
  copies deleted; merged API, same `std::mt19937` sequence, so seeded tests don't change).

### R12 Gameplay renderer · M (reduced, owner 2026-12-17)
- `pokemon_rpg::GameplayRenderer` (layer `state`) draws a gameplay frame: what `GameplayState::render` does today
  (culling, tiles, sprites, debug boxes, health bars, aim marker, text, HUD), in today's order, by calling the
  existing `MapRenderer`, `HealthBarRenderer`, `AimMarkerRenderer` and `PlayerHudRenderer`. `GameplayState::render`
  calls it. No engine pass interface, no class per pass, Flappy unchanged. A recording-renderer test pins the order.

*Original (L, split a/b), not carried out:*
- **a:** `engine::IRenderPass<View>`, `engine::RenderPipeline<View>` and their tests. Flappy's `ShapePass`.
  *Split point.*
- **b:** `pokemon_rpg::WorldView`, the seven passes (§3.2), `GameplayRenderer`. `GameplayState::render` calls it.
  The draw order is today's; `RenderSystemTests`-style recording checks pin it.

### R13 `FeedbackPopups` out of `GameplayState` · S (reduced, owner 2026-12-17)
- `FeedbackPopups` (layer `state`): the subscriptions to `CombatantDamaged`, `ExperienceGained` and `LeveledUp`
  and the popups they make, held in an `engine::SubscriptionSet` (R11). `GameplayState` owns one. A test with a bus
  and a session. Input and the debug keys stay in `GameplayState`.

*Original, not carried out:*
- `GameplayInput`, `IGameplayCommands` (implemented by `GameplayState`), `DebugCommands` (Debug only), and
  `FeedbackPopups` (event reactor). `GameplayState` becomes lifecycle and wiring. New tests for each part.

### R14 `GameSession` composition · M ⚑ — **rejected** (owner, 2026-12-17)
*Not carried out: see Scope. The original text is the record.*
- `SessionServices`, `SessionWorldIndex`, `SessionState` (§5.2). `SessionDeps` built from `GameContext` plus the
  presenters. The public accessors on `GameSession` stay (or forward), so tests and states change only where they
  build a session.

### R15 Headless platform · M ⚑ (after R13; R14 rejected)
- `Application(unique_ptr<IGame>, PlatformFactory = makeSfmlPlatform)`; `HeadlessRenderer` in the engine's test
  support. `Application::runFrames(n)` (or a quit after N frames in the headless backend).
- New tests: the RPG and Flappy start, run frames, quit, and every state's `onExit` runs.

## Phase 3 — Documentation

### R16 The comment standard · S — **rejected** (owner, 2026-12-17)
- The format (§7 of the target) written down in `docs/CONTRIBUTING.md` and the skill; an example header converted
  (`SystemScheduler.h`). The optional `docs` target and a `Doxyfile` (D75).

### R17 Engine reference · L — **rejected** (owner, 2026-12-17)
- `///` on every public engine header, by module: **a** core, state, time, ecs, events; **b** assets, render,
  resources, input, logging, math, utility.

### R18 `pokemon_rpg` reference · L — **rejected** (owner, 2026-12-17)
- By layer: **a** core, events, content, world; **b** ecs; **c** domain, session; **d** state, ui, app.

### R19 Narrative docs and close-out · M (reduced, owner 2026-12-17; takes in R20)
- Root `ARCHITECTURE.md` rewritten for the new layout and abstractions; every `docs/01_architecture/modules/*.md`
  checked against the code; ARCHITECTURE §9 gets rows for R03–R15. No Flappy reference comments.
- Close-out: `PROGRESS.md` finished, README status, the skill's sources-of-truth table points at the next plan (or
  none); `main` merge prepared for the owner.

*Original, not carried out as written:*
- Flappy headers. `ARCHITECTURE.md` (root) rewritten for the new layout and the new abstractions; every
  `docs/01_architecture/modules/*.md` checked against the code; ARCHITECTURE §9 gets rows for R03–R15.

### R20 Close-out · S — **folded into R19** (owner, 2026-12-17)
- `docs/07_restructure/PROGRESS.md` finished; the skill's sources-of-truth table points at the next plan (or none);
  `main` merge prepared for the owner.

---

## Order and dependencies

```mermaid
flowchart LR
    R01 --> R02 --> R03 --> R04 --> R05 --> R06 --> R07
    R07 --> R11 --> R10 --> R12 --> R13 --> R15 --> R19
    R11 --> R13
```

Scope of (owner, 2026-12-17). Only R13 has a real dependency (R11's `SubscriptionSet`, R12's renderer out of the same class);
the rest is the planned order. The rejected R14 sat between R13 and R15. The rejected R08, R09, R16, R17 and R18 had `R07 → R08 → R09` and
`R09 & … → R16 → R17 → R18 → R19`.

Phase 1 goes first because every later diff is smaller and easier to review on the final paths and names.
Phase 2 steps were independent of each other after R07, except R13 (above).
