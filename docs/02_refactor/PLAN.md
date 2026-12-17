# Refactor plan: current → target architecture

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Target design: [ARCHITECTURE.md](../../ARCHITECTURE.md). Status: [PROGRESS.md](PROGRESS.md).
Decisions: [DECISIONS.md](DECISIONS.md). Current code reference: [docs/01_architecture/](../01_architecture/README.md).

## How to use this plan

- **One step per session.** Each step is sized to finish in one working session: build green, tests green,
  game playable, committed. If a step grows past that, stop at a green point, split the step into `SNNa`/`SNNb` in
  this file, and record the split in PROGRESS.md.
- **Do steps in order** unless a step's *Depends on* says otherwise. Steps in the same phase with no dependency
  on each other may be swapped.
- **⚑ = public API change.** Read the step's DECISIONS entries first. If any is `Open`, ask the owner before
  starting.
- **Size:** S ≈ 1–2 h, M ≈ 2–4 h, L ≈ a full session. L steps list a split point.
- Commit message: `[Arch SNN] <one-line summary>`, with a body listing what changed and any follow-ups.

### Definition of done (every step)

1. `cmake --build build-debug` and `cmake --build build-release` succeed with no new warnings.
2. `ctest --test-dir build-debug --output-on-failure` passes (from S01 on).
3. `check_engine_boundary` passes (and `check_layers` from S17 on). Both run as part of the build.
4. **Smoke test** ([SMOKE_TEST](#smoke-test)) passes, and `game.log` has no new `ERROR`/`FATAL` lines.
5. Behaviour is unchanged unless the step says otherwise. Any intended change is listed in the commit body.
6. Docs updated: the step's row in PROGRESS.md, the "Current → target mapping" row in ARCHITECTURE.md if the
   step finishes it, and the affected `docs/01_architecture/modules/*.md` sections if the step makes them wrong
   (a short "Changed in SNN" note is enough. The full refresh is S30).

### Smoke test

Run `build-debug/PokemonProject.exe` from any directory (from S20 it reads `<exe dir>/assets` and logs to `<exe dir>/game.log`):

1. The game starts and the map renders, centred on the player.
2. Walk with WASD and the arrows, sprint with Shift. The player collides with solid map objects and stops at the map edges.
3. The wild creature wanders and animates.
4. Walk up to the wild creature and press **E**. The gift dialogue opens. Enter advances it. You receive a potion, and a
   second dialogue follows.
5. **I** opens the inventory, which lists the potion. Use it, then close. **Escape** opens pause. Continue resumes, and Quit exits.
6. Closing the window exits cleanly (exit code 0).

---

## Phase 0: Safety net and correctness

### S01: Engine test harness `[M]`
**Goal:** Engine refactors can be verified by tests, not only by playing.
**Depends on:** none.
**Do:**
- Add doctest with `FetchContent` (pin a release tag), `enable_testing()`, and a `tests/engine/` target `engine_tests`
  registered with CTest (`doctest_discover_tests` or one `add_test`).
- Write tests for current behaviour (characterization):
  - `Registry`: create/destroy/generations, `clear()` invalidates ids, `view` snapshot is safe while destroying.
  - `StateMachine`: deferred push/pop/replace, update blocking, render order bottom-up (use a fake state and a
    fake or real `RenderSystem`. If `RenderSystem` makes this hard, test only `Update` and note it).
  - `EventQueue`: events pushed during `Drain` arrive in the next `Drain`.
  - `GameClock`: spike clamp, time scale, frame counter.
  - `Result`: Ok/Err/valueOr.
**Files:** `CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/engine/*.cpp`.
**Done when:** `ctest` runs at least 15 test cases, all passing. Adding a test needs no CMake change beyond listing the file.

### S02: Game library + game test harness `[M]`
**Goal:** Game logic can be unit-tested.
**Depends on:** S01.
**Do:**
- Split the executable: a `game` static library with all of `src/game/**`, and `PokemonProject` containing only `src/main.cpp`.
  `PROJECT_ROOT` stays a PRIVATE define on `game` (the tests need it too, so make it PUBLIC on `game` for now and
  record the reason).
- Add a `game_tests` target with fixtures in `tests/game/fixtures/`.
- Characterization tests:
  - `InventorySystem::addItem` (stacking, `maxStack`), `removeItem`.
  - `Map::isPassable` (wall, bounds).
  - `CreatureAISystem` state transitions with a fixed seed (skip if `std::rand` makes it flaky, and note it for S05).
  - Mark known bugs with `doctest::should_fail` and link the step that fixes them (S04).
**Files:** `CMakeLists.txt`, `tests/game/**`.
**Done when:** The exe still runs, both test targets pass, and the known-bug tests are marked.

### S03: Hardening: `[[nodiscard]]`, data-driven hangs, JSON UB `[M]`
**Goal:** Bad data or ignored failures can't hang or crash mid-frame. These are local guards. Load-time
validation replaces most of them in S18.
**Depends on:** S01.
**Do:**
- Mark `Result` `[[nodiscard]]`. Fix every warning, starting with `makePlayer` ignoring `populate`: log the error and continue
  (as `makeWildPokemon` does).
- `AnimationSystem::advance`: guard against frame duration ≤ 0 (treat as one frame per tick and log once).
- `AnimationAssetMetadata`: `at("directions")`. Make `frameRect` avoid `% 0` and the missing-`down` throw.
- `InventorySystem::addItem`: `maxStack <= 0` is treated as 1, logged once.
- `PmdClipResolver`: bounds-check `frameDurations[frame]`.
- `MapLoader`: replace `operator[]` on `const json` with `at()`/`value()`, and wrap errors as `EngineException` with
  map path context.
- `EntityID{}` becomes `NullEntity`. Check `GameplayState::cameraEntity_` and `CameraComponent::followTarget`.
- Add tests for each guard.
**Done when:** Tests cover a zero duration, `maxStack` 0, a short durations array and a missing map key, and none of them hang or abort.

### S04: `InventoryService`: fix double pickup and repeated healing ⚑ `[M]`
**Goal:** One owner for inventory mutation. Item use is synchronous.
**Depends on:** S02. **Decisions:** D1.
**Do:**
- Create `include/game/domain/inventory/InventoryService.h` (+ `.cpp`): constructed from `Registry&`,
  `const AssetDatabase&`, `EventQueue<GameEvent>&` (the bus arrives in S12).
  - `grant(owner, itemId, qty) → Result<int, InventoryError>`: adds, then pushes the `ItemPickedUp` fact.
  - `use(owner, itemId) → Result<UseOutcome, InventoryError>`: removes 1 **first**, fails if none, applies
    heal, spawns the popup, then pushes the `ItemConsumed` fact.
- `ItemPickupSystem` and the interaction `GrantItem` step call `grant`. `GameplayEventHandler` no longer adds items
  on `ItemPickedUp`, and `ItemConsumed` no longer triggers healing (it's now a fact).
- `InventoryState` receives `InventoryService&` (through `StateFactory::MakeInventory`) instead of `Registry&` and
  calls `use` directly, then refreshes its options right away.
- Temporary owner of the service: `GameController` (it moves to `GameSession` in S10).
- Flip the S02 `should_fail` tests to normal tests.
**Done when:** Potion count drops immediately in the menu, using the last potion fails with feedback (log or menu
label), and a pickup grants exactly once (test).

---

## Phase 1: Engine foundations

### S05: Single source of truth: `GameConfig` and `Random` `[M]`
**Goal:** Remove duplicated constants and hidden global RNG.
**Depends on:** S02. **Decisions:** D2.
**Do:**
- Add `game/core/GameConfig.h`: tile size, visible tiles, resolution, speeds and seed, built once by `PokemonGame`.
  `PokemonGame::Config()` derives `EngineConfig` from it. `GameContext` gains `const GameConfig& config`.
- Replace reads of `GameConstants::TILE_SIZE` / `GAME_RESOLUTION_*` in `GameplayState`, `Map`, `MovementSystem`,
  `CreatureAISystem` and `UILayoutResolver` with the injected config (pass it explicitly to free-function systems).
  Delete `GameConstants.h`, or reduce it to defaults used only by `GameConfig`.
- Apply D2: real 16:9 at 1024×576. Camera height = `width * 9 / 16` in pixels (8 × 4.5 tiles). Visually check the pause,
  inventory and dialogue layouts.
- Add `game/core/Random.h`, a seeded `std::mt19937` wrapper (`range(int,int)`, `chance(int in)`), owned by `PokemonGame` and
  passed through `GameContext`. Replace `std::rand()` in `CreatureAISystem` and `MapLoader`.
- Add `RenderSystem::viewportSize()`. `UILayoutResolver` resolves against it.
**Done when:** `grep -r "GameConstants::\|std::rand" src include` finds nothing outside `GameConfig`, and a seed set in config
gives identical wander paths across runs.

### S06: `FrameTime` and fixed step ⚑ `[M]`
**Goal:** Use the fixed-step accumulator that is already there, and give states one time value.
**Depends on:** S01. **Decisions:** D4.
**Do:**
- Add `engine/time/FrameTime.h` (see ARCHITECTURE §4.1). `GameClock::BeginFrame` computes `fixedSteps` (consuming
  the accumulator, capped at `EngineConfig::maxFixedSteps`, with the excess dropped) and `alpha`.
- `IGameState::Update(const FrameTime&)` and `Render(RenderSystem&, const FrameTime&)`. Update `StateMachine` and the four
  states mechanically. `GameplayState` still passes `ft.dt` to its existing code (the schedule moves in S11).
- Remove the unused `Registry.h` include from `IGameState.h`.
- Tests: accumulator never grows without bound, step count at 30/60/144 fps, cap behaviour.
**Done when:** The game plays the same as before, and the `GameClock` tests cover the fixed-step logic.

### S07: `Application` owns the game; frame and shutdown hooks ⚑ `[M]`
**Goal:** The game's lifetime is guaranteed by its type. Shutdown is orderly.
**Depends on:** S06. **Decisions:** D5, D9.
**Do:**
- `Application(std::unique_ptr<IGame>)`, declared as the first member. `main` becomes
  `Application app(std::make_unique<PokemonGame>()); return app.Run();`. Remove the lifetime comment in `IGame.h`.
- `IGame::OnFrameEnd(const FrameTime&)` is called after `states_.Update`. `IGame::OnShutdown()` is called after the stack is drained.
- `StateMachine::Clear()` calls `OnExit` top→bottom and then destroys. `Application::Run` calls it on exit.
- Fix the re-entrancy UB in `ApplyPendingOperations`: swap the pending vector out and loop until empty, with a bounded number of rounds.
- Tests: `Clear` calls `OnExit` in order, and a state that pushes in `OnEnter` is handled.
**Done when:** `GameplayState::OnExit` runs on window close (visible in the log), and the S01 tests are still green.

### S08: Engine `SystemScheduler` `[S]`
**Goal:** A named, staged, testable system order. Added unused.
**Depends on:** S06.
**Do:** Implement `engine/ecs/SystemScheduler.h` (ARCHITECTURE §4.2): `add`, `runFrame` (FixedUpdate runs
`fixedSteps` times with `fixedDt`), `order(stage)`. Header-only template.
**Tests:** stage order, insertion order within a stage, fixed-step repetition count and dt, zero fixed steps.
**Done when:** Tests pass. No game changes.

### S09: Engine `EventBus` with RAII subscriptions `[M]`
**Goal:** Typed publish/subscribe that replaces the central variant. Added unused.
**Depends on:** S01.
**Do:** Implement `engine/events/EventBus.h` (+ `.cpp` if needed) as in ARCHITECTURE §4.3:
type-erased queue per type, `Subscription` (move-only, unsubscribes in its destructor, safe to destroy during dispatch),
bounded dispatch rounds (log a warning when the cap is hit).
**Tests:** delivery order, multiple subscribers, unsubscribe during dispatch, publish during dispatch goes to the
next round, round cap, subscriber destroyed before the bus.
**Done when:** Tests pass. No game changes.

---

## Phase 2: The gameplay session

### S10: Extract `GameSession` `[L]`
**Goal:** One RAII object owns a gameplay session. `GameplayState` becomes presentation only.
**Depends on:** S04, S07.
**Do:**
- Create `include/game/session/GameSession.h` / `src/game/session/GameSession.cpp`. Fold in
  `GameController` (factory, world, player, `checkItemPickups`), the camera entity, `GameplayEventHandler`,
  `InteractionManager`, `AnimationSystem` and `InventoryService`. The constructor does what `OnEnter` +
  `GameController` did. `tick(const FrameTime&, const PlayerControlComponent&)` runs today's exact order.
- `GameplayState` keeps bindings, the overlay keys and rendering. `OnEnter` creates `session_`, `OnExit` resets it,
  and `Render` returns early if there is no session.
- Expose read access for rendering: `session.world()`, `session.camera()`, `session.inventory()`, `session.player()`.
- Delete `GameController`. Move `PlayerFactory.h` out of public headers that don't need it.
- *Split point if long:* (a) introduce `GameSession` wrapping `GameController` unchanged, (b) fold `GameController` in.
**Done when:** `GameplayState.h` has no `unique_ptr` other than `session_`, behaviour is identical, and the docs for game-core are noted.
*As done (one commit, no split needed):* `InteractionManager` and `GameplayEventHandler` stay `unique_ptr`s in
`GameplayState`. `InteractionManager` pushes states (holds `GameContext`, includes `state/`), so owning it would make the
session depend on the state machine. S14 moves it into the session as `InteractionDirector` behind
`IInteractionPresenter`; S12 deletes `GameplayEventHandler`. The "only `session_`" criterion completes there.

### S11: Session schedule on `SystemScheduler` + fixed step `[M]`
**Goal:** The frame order is one table, and simulation runs on a fixed dt.
**Depends on:** S08, S10.
**Do:**
- Add `SessionContext` (registry, world, map, intent, services). Register every system in the stages from
  ARCHITECTURE §5.3. Remove the hand-written order from `GameSession::tick`.
- Remove `MovementSystem`'s private `dt` clamp.
- Log `order(stage)` once at session start (DEBUG).
- Test: a session-free test that builds the schedule against a registry and asserts the order (guards against accidental reordering).
**Done when:** The smoke test passes. Movement feels the same at 60 fps, and at a 30 fps cap (temporarily set) speed is unchanged.

### S12: Migrate game events to `EventBus` ⚑ `[M]`
**Goal:** Events are delivered every frame, including while overlays are open. No central handler.
**Depends on:** S09, S10. **Decisions:** D1, D5.
**Do:**
- `PokemonGame` owns `EventBus` and dispatches it in `OnFrameEnd`. `GameContext::events` becomes `EventBus&`.
- Rename the facts to the past tense (`ItemGranted`, `ItemUsed`, `InteractionRequested` stays as a request event from detection
  to the director). Delete `PlayerJumped`, `InventoryOpened`, `GamePaused`, `GameResumed` (they have no producer) and the
  `GameEvent` variant.
- `GameSession` subscribes (`std::vector<Subscription> subs_`). Delete `GameplayEventHandler` and remove
  `EventQueue` from the game (it stays in the engine until S30, or is deleted here if unused).
- Test: a `DialogueFinished`-style event published while an overlay is on top is delivered the same frame.
**Done when:** `grep -r "GameEvent\b\|EventQueue" include src` finds nothing in the game, and the gift script advances
without waiting for the overlay to pop.

### S13: Map change flow `[M]`
**Goal:** `changeMap` works without stale ids.
**Depends on:** S12.
**Do:**
- `GameSession::requestMapChange(MapId, std::optional<SpawnPoint>)` is deferred to the end of `tick`: reload, respawn the
  player and camera, then publish `MapLoaded{mapId, player, camera}`. The interaction director aborts the active
  script on `MapLoaded`.
- Spawn point: the map JSON's optional `"spawn": {"x","y"}` (fallback 200,800), recorded in D-log.
- Add a debug-only binding (`F5` → next map id, `#ifdef ENGINE_DEBUG`) to exercise the flow.
- Test: after a map change, the camera follows the new player id and no subscriber holds an old id.
**Done when:** In Debug, F5 cycles map 1 ⇄ 2 and the camera and interaction keep working.

---

## Phase 3: Layering

### S14: Interaction port and `InteractionDirector` `[M]`
**Goal:** Remove the `ecs → state` dependency.
**Depends on:** S12.
**Do:**
- Move `InteractionManager` to `include/game/domain/interaction/InteractionDirector.h` (+ `.cpp`).
- Declare `IInteractionPresenter` in `domain/interaction/`. Implement `StateStackPresenter` in `state/`, which pushes
  `DialogueState` with an `onDone` callback (the callback replaces the `DialogueFinished` round-trip).
- The director gets the presenter, `InventoryService&` (for GrantItem) and `const GameClock&` (or `FrameTime`) by
  constructor. It must not include anything from `state/` or `ui/`.
- `GameplayState` owns the presenter and passes it into `GameSession` through `SessionDeps`.
**Done when:** No file under `game/ecs` or `game/domain` includes `game/state` or `game/ui`, and the gift script works.

### S15: Navigation port and `Traversal` `[S]`
**Goal:** Remove the `ecs ⇄ world` cycle on the movement side.
**Depends on:** S11.
**Do:**
- Move `MovementMode` to `world/Traversal.h` (rename the enum to `Traversal`, keeping a `using` alias for one step if that helps).
- Declare `INavigationQuery` in `world/` (`inBounds`, `isPassable`, `isBlocked`). `World` implements it, combining
  the map and `CollisionSystem::isAreaBlocked`.
- `MovementSystem` and `CreatureAISystem` take `const INavigationQuery&`. Remove the `Map.h` include and the
  `isBlocked` `std::function`.
**Done when:** `game/world` includes nothing from `game/ecs`, except `MapLoader` (fixed in S16).

### S16: `MapParser` / `MapDescription` / `MapSpawner` `[L]`
**Goal:** Map loading is pure parsing plus a separate spawning pass. Content that is ignored today works.
**Depends on:** S13, S15.
**Do:**
- `world/MapDescription.h`: plain structs for size, tile ids, objects, creatures, items, optional spawn and
  optional `interaction` per placed entity.
- `world/MapParser`: path → `Result<MapDescription, AssetError>`. All the friendly errors live here.
- `session/MapSpawner`: `MapDescription` → tiles in `Map` + entities. Every entity kind honours
  `giftInteraction`/`interaction` (fixes the ignored banner interaction).
- Delete `MapLoader`. `World` keeps `Registry` + `Map` and no factory.
- Map discovery stays as-is until S20, but it moves into a small `MapCatalog` and skips non-map JSON without parsing
  (check the `"id"` key cheaply, or keep the catalog list in code until S20).
- Tests: parser on fixtures (valid, missing keys, wrong tile count), spawner on a fixture with a fake registry.
- *Split point:* (a) parser + description with spawner = old code path, (b) spawner + delete `MapLoader`.
**Done when:** `game/world` includes nothing from `game/ecs` or `game/session`, and the banner interaction works.

### S17: Enforce layers + header diet `[M]`
**Goal:** Layering can't regress.
**Depends on:** S14, S16.
**Do:**
- Move the remaining files into the target folders (`app/`, `core/`, `content/` (rename of `assets/`), `domain/`,
  `session/`), using `git mv`.
- Add `tools/check_layers.cmake` implementing the ARCHITECTURE §3.2 table (parse `#include "game/<dir>/`), and a
  `check_layers` target (`ALL`, dependency of `game`). Same output style as `check_engine_boundary`.
- Header diet: forward-declare in `GameplayState.h`, `GameSession.h` and the state headers. Move header-only factories
  (`PlayerFactory.h`, `WildPokemonFactory.h`) to `.cpp`.
**Done when:** `check_layers` passes, an intentionally bad include fails it (try it once, then revert), and rebuilding after touching
`GameEvents`/content headers recompiles visibly fewer files.

---

## Phase 4: Content and assets

### S18: Asset validation phase with `file:id` errors `[M]`
**Goal:** Bad content fails at startup with every problem listed.
**Depends on:** S03.
**Do:**
- `AssetDatabase` records the source file per accumulated entry.
- `registerSection<T>(name, parser, validator)`, where the validator is `void(const T&, ValidationContext&)`. `finalize()` =
  parse all → validate all → throw one `AssetLoadException` listing every `file:id: message` (parse exceptions are caught
  and converted).
- Validators: Animation (durations > 0, frame counts > 0, `down` present), PMD (`frameCount ==
  frameDurations.size()`, sizes > 0), Item (`maxStack ≥ 1`, `healAmount ≥ 0`), Interaction (step-specific required
  fields), Render/Collision (non-negative sizes).
- Downgrade the S03 runtime guards to `ENGINE_ASSERT_DEBUG`, or keep them as cheap checks, and record the choice.
**Tests:** a broken fixture set produces all expected messages in one exception.
**Done when:** Startup with a broken fixture lists every error, and the shipped content loads cleanly.

### S19: `AssetHandle<T>` and the link phase `[L]`
**Goal:** References between assets are checked at load time. Long-lived pointers become handles.
**Depends on:** S18.
**Do:**
- Repositories store `std::vector<T>` + `id → index`. Add `handle<T>(id)`, `get<T>(handle)`, keeping `find<T>(id)`.
- Link phase: `ValidationContext::require<T>(id, field)`. Archetype `render`/`collision`/`animation`, the
  `interaction`/`pmdAnimation` fields (via game-registered link hooks next to the field builders), Interaction
  `itemId`, Item `interactionId`.
- `pmdAnimation` value is used for resolution (`PmdClipResolver` looks up the archetype's PMD set, not the sprite id).
  Add `PmdAnimationRef` to the entity (component) if needed.
- `InteractionDirector` holds an `AssetHandle<InteractionAssetMetadata>`.
- *Split point:* (a) handles + repository change, (b) link phase + game hooks.
**Done when:** A typo in any cross-reference fails startup with `file:id: unknown <type> '<id>' in field '<f>'`.

### S20: Content manifest + asset resolver ⚑ `[M]`
**Goal:** One asset root, no hard-coded file lists, no folder scanning, a relocatable binary.
**Depends on:** S16, S18. **Decisions:** D10.
**Do:**
- `assets/manifest.json`: `{ "metadata": [...files in load order...], "maps": [{"id":1,"path":"maps/simple_summer.json"}], "tileSheet": "...", "fonts": {...} }`.
- Engine `IAssetResolver` + `FileSystemAssetResolver(root)`: `resolve("assets://x")`, which normalizes `\` → `/`. The root
  defaults to `<exe dir>/assets` (overridable by command-line argument or env var).
- `GameAssets` reads the manifest. `MapCatalog` comes from the manifest. Texture paths in render and PMD metadata are
  resolved through the resolver (the renderer gets the resolved path, and S23 moves this into `ResourceCache`).
- Remove `AssetPaths.h` and the `PROJECT_ROOT` define from runtime code (the log path moves next to the exe or to a CLI option).
- Make the CMake asset copy a build-time step (`add_custom_command` + `copy_directory`), so edits don't need a reconfigure.
**Done when:** The exe runs from any working directory. Deleting `object_metadatav3.json` (unlisted) changes nothing.

### S21: Interaction steps as types + once-by-default `[M]`
**Goal:** New interaction steps are added without editing the director.
**Depends on:** S14, S19. **Decisions:** D6.
**Do:**
- Replace `InteractionStepData` with `using InteractionStep = std::variant<DialogueStep, WaitStep, GrantItemStep, BattleStep, AnimationStep>`
  (or `IInteractionStep` + `StepRegistry`, recorded in DECISIONS). Each type has its own parser and validator, and the registry
  is keyed by the `"type"` string.
- The director becomes a small state machine with `begin(step)` → `Running`/`Done` → `onEvent`/`update`.
- Per D6, interactions run **once per target by default**, and `"repeatable": true` on the interaction asset opts in.
  Completion is tracked per `(target, interactionId)` in a session-scoped `InteractionFlags` set. A completed one-shot
  does nothing on E (TRACE log). Decide per shipped interaction whether it needs `repeatable` (the gift: no).
- Tests: script runs; a one-shot doesn't rerun; a repeatable reruns; unknown type rejected at load time.
**Done when:** Adding a fake step type in a test needs no change to the director.

### S22: Item effects registry `[S]`
**Goal:** Item behaviour is data-driven.
**Depends on:** S04, S19.
**Do:** `domain/items/ItemEffect.h` (`heal{amount}`, `interaction{id}`), `ItemEffectRegistry` keyed by `"type"`.
`ItemMetadata::effects` is parsed and validated (S18/S19). Migrate `healAmount` in JSON to `effects`, with the parser
accepting the legacy field for one step and logging a deprecation. `InventoryService::use` applies the effects.
`category/icon/description` stay as data.
**Done when:** A potion heals through the registry, and an item with an `interaction` effect starts its script.

---

## Phase 5: Engine hardening

### S23: Engine `ResourceCache` `[M]`
**Goal:** Each texture and font is loaded once, with an owner.
**Depends on:** S20.
**Do:**
- `engine/resources/ResourceCache` (owned by `Application`, in `EngineServices::resources`): `texture(uri) → TextureHandle`,
  `font(uri) → FontHandle`, placeholder on failure, log once.
- `SFMLRenderer` uses the cache instead of its own map. `Atlas`/`TileAtlas` hold a `TextureHandle` (removing the double load).
- Delete `UIFont` and `GameplayState::font_`. States and the UI fetch a `FontHandle` from the cache.
**Done when:** The log shows each texture or font path loaded exactly once.

### S24: Engine render value types (SFML out of the public render API) ⚑ `[L]`
**Goal:** The engine render API is backend-neutral.
**Depends on:** S23.
**Do:**
- Add `engine/math/{Vec2,Rect}.h` and `engine/render/Color.h`. `SpriteFrameComponent::textureRect`, `RenderData`, `AnimationClip`,
  `CameraSystem` bounds and `RenderSystem::submit*` use them. `submitText(layer, z, FontHandle, text, pos, size, color, space)`
  stores data, not `sf::Text`.
- `IRenderer` speaks only engine types. `SFMLRenderer` converts.
- Add `tools/check_engine_boundary.cmake`: fail on `sf::` in `engine/include/engine/render/**`, `ecs/**` and `assets/**`
  (input is handled in S25).
- *Split point:* (a) math/color types + components + assets, (b) RenderSystem/IRenderer + text.
**Done when:** The boundary check passes with the new rule, and the game looks identical.

### S25: Event-driven input and actions ⚑ `[M]`
**Goal:** Focus-aware input that doesn't miss taps. Every key can be rebound.
**Depends on:** S07.
**Do:**
- `InputManager` updates key state from window events (pressed, released, focus lost → clear), keeps
  `WasKeyPressed` edge semantics, and uses an engine `Key` enum (mapped from SFML in the `.cpp`).
- `Application` pumps the platform events internally. `RenderSystem::pollEvent` / `sf::Event` leave the public API.
- `GameplayState`'s Escape and I become bindings (`OpenPause`, `OpenInventory` fields in the intent context).
- Extend the boundary check to `engine/include/engine/input/**`.
**Done when:** Typing in another window doesn't move the player, and a quick tap during a frame hitch still registers.

### S26: Render sort keys + culling `[M]`
**Goal:** Cheap per-frame rendering as maps grow.
**Depends on:** S24.
**Do:**
- Draw commands become POD, with a 64-bit key `(pass:2 | layer:6 | z:32 | texture:24)`. Sort keys with indices and
  draw in that order.
- `GameplayState::Render` submits only tiles in the camera rect ± 1 tile. `RenderSystem` drops world-space
  sprites outside the view rect + margin.
- Debug overlay (ENGINE_DEBUG): count of submitted/culled draws, logged every 5 s at DEBUG.
- Test: key ordering matches the old `(layer, z, submission)` ordering for a fixed set of commands.
**Done when:** Output is identical on map 1, and `steam_caves` (33×26) submits roughly the visible tiles only.

### S27: ECS API cleanup `[M]`
**Goal:** Safer, allocation-free iteration. Plain components.
**Depends on:** S11.
**Do:**
- Add `Registry::each<Ts...>(fn)` (iterates the smallest pool, passes references) and `collect<Ts...>()` (today's snapshot
  vector). `view` stays as a deprecated alias of `collect` until callers are migrated.
- Migrate systems that don't destroy entities to `each`. Systems that destroy keep `collect`.
- Remove the `Component` base from every component. `static_assert(!std::is_polymorphic_v<T>)` in `ComponentPool`.
- `add<T>` asserts `alive(id)`.
- Tests: `each` correctness, adding to a dead id asserts (death test or debug-only).
**Done when:** No component derives from `Component` (the file is deleted), and no system allocates per frame for iteration.

### S28: Sparse-set component storage `[L]`
**Goal:** Cache-friendly pools.
**Depends on:** S27.
**Do:**
- Replace `ComponentPool<T>`'s `unordered_map` with a sparse set (dense `T` array, dense `EntityID` array, sparse
  index paged by entity index). Swap-and-pop removal, generation check on lookup.
- Document the new pointer-stability rule: pointers are invalidated by add/remove *in the same pool*. Audit the callers
  that hold `T*` across structural changes (the docs list `checkItemPickups`'s `playerPos`).
- Run all S01 Registry tests unchanged, and add a removal-during-`each`-forbidden test (assert in debug).
- *Split point:* (a) new pool behind the same interface + tests, (b) audit + `each` over dense arrays.
**Done when:** All tests pass and the smoke test passes. A quick benchmark test (10k entities, 3 components) shows faster iteration (record the numbers in PROGRESS).

### S29: Spatial index + nearest interactable `[M]`
**Goal:** Collision and interaction queries don't scan every entity.
**Depends on:** S15, S27.
**Do:**
- `world/SpatialIndex`: uniform grid (cell = tile size), rebuilt or incrementally updated once per fixed step
  from `Position`+`Collision`. `INavigationQuery::isBlocked` and pickup/interaction detection query it.
- Interaction picks the **nearest** overlapping interactable (deterministic), not the first one in iteration order.
- Tests: blocked queries match the brute-force result on random scenes (seeded), and nearest selection works.
**Done when:** The tests pass and movement/collision feel identical.

### S30: Documentation refresh and cleanup `[M]`
**Goal:** The docs describe the code as it now is.
**Depends on:** all previous steps (or run after any phase as a checkpoint).
**Do:**
- Regenerate `docs/01_architecture/**` (use the `cpp-architecture-docs` skill), and remove the "Changed in SNN" notes.
- Update `ECS_ARCHITECTURE.md`, `RESOURCE_MANAGEMENT.md` and `README.md`, or fold them into `docs/01_architecture` and delete them.
- Delete leftovers: unused `EventQueue` (if any), deprecated `view`, stale comments listed in the old docs, `tbd/`
  folder (move `Health`/`Lifetime` to proper folders), unreferenced asset files (ask first).
- Rename ARCHITECTURE.md's title from "target" to "current" where it is now true.
**Done when:** A docs review finds no statement contradicted by the code.

**Split (owner, 2026-12-08): code first, so the docs describe the final paths.**
- **S30a: Cleanup.** `tbd/` → `ecs/health`, `ecs/lifetime`; stale comments; leftover code (the JSON-section
  constructors of `ComponentAssetRepository`); the small discovered issues the owner picked: `IDLE_TIMER_MAX_ADD`
  (S05), the removed item keys `healAmount`/`interactionId` (S22), const `GameSession::world()` (S27).
- **S30b: Content validation.** The owner also picked: the resolver rejects references that leave the root and
  texture/font files must exist at validation (S20), and the manifest's maps are linked at load (S19). `MapId` (S16)
  goes to a later step. Unreferenced asset files stay (owner).
- **S30c: Docs.** Regenerate `docs/01_architecture/**` to the current layers with Mermaid diagrams, fold
  `ECS_ARCHITECTURE.md` and `RESOURCE_MANAGEMENT.md` into it and delete them, rewrite `README.md` as the entry point
  (owner), retitle ARCHITECTURE.md where true, and write the docs review into PROGRESS.

---

## Dependency overview

```mermaid
flowchart LR
    S01 --> S02 --> S04 --> S10
    S01 --> S03 --> S18 --> S19 --> S21
    S02 --> S05
    S01 --> S06 --> S07 --> S10
    S06 --> S08 --> S11
    S01 --> S09 --> S12
    S10 --> S11 --> S15
    S10 --> S12 --> S13 --> S16
    S12 --> S14 --> S17
    S15 --> S16 --> S17
    S16 --> S20
    S18 --> S20 --> S23 --> S24 --> S26
    S14 --> S21
    S19 --> S22
    S04 --> S22
    S07 --> S25
    S11 --> S27 --> S28
    S15 --> S29
    S27 --> S29
```
