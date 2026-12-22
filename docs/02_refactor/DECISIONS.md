# Decisions

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Lightweight decision log for the refactor ([PLAN.md](PLAN.md)).

**Statuses:**
- `Open`: the owner must decide before the dependent step starts. Ask, don't assume.
- `Proposed`: the recommended default. A session may go ahead with it. The owner can veto it later.
- `Accepted`: settled.
- `Superseded by Dnn`: replaced by a later decision.

When a step makes a new non-obvious choice, add an entry here (numbered in sequence) and reference it in the commit body.

---

### D1: `ItemPickedUp`/`ItemGranted` is a fact, not a command · **Proposed** · S04, S12
Inventory changes only through `InventoryService::grant/use`. Events report what already happened. Handlers
never add or remove items. This fixes the double add, and it also fixes healing without consuming an item.
*Alternative:* the event is a command and `ItemPickupSystem` stops adding. Rejected because item use from a menu needs a
synchronous result.

### D2: Window aspect ratio is a real 16:9 · **Accepted** (owner, 2026-12-07) · S05
`TILES_VISIBLE_Y = 8 * 9 / 16` truncates to 4, which gives a 1024×512 (2:1) window, although the comment says 16:9.
**Decision: fix it.** Resolution 1024×576. The camera height is computed in pixels (`width * 9 / 16` in floating
point), not as whole tiles, so the view is 8 × 4.5 tiles. `GameConfig` stores the resolution and derives the visible
tile counts as floats. UI layouts need a visual check after the change.
*Rejected:* keeping 2:1, and 16:10 (1024×640).

### D3: Test framework is doctest via FetchContent · **Accepted** (owner, 2026-12-07) · S01
It's single-header and compiles fast, which suits a small project. *Alternative:* Catch2 v3 (heavier build, richer matchers).
Pinned to `v2.5.3` in `tests/CMakeLists.txt`; tests are registered per `TEST_CASE` with `doctest_discover_tests`.
Known bugs found by characterization tests are written as the desired behaviour and marked `* doctest::should_fail()`,
with a comment pointing at the *Discovered issues* row.

### D4: Fixed step 60 Hz, at most 5 steps per frame, excess dropped · **Proposed** · S06
These go in `EngineConfig::fixedHz` and `maxFixedSteps`. Variable `dt` stays clamped at 0.25 s for presentation.

### D5: The game dispatches its events in `IGame::OnFrameEnd` · **Proposed** · S07, S12
Events are delivered every frame, after all states update and before render, regardless of which overlay is
on top. *Alternative:* a state flag like `TicksWhileCovered`. Rejected because it ties domain delivery to UI states again.

### D6: Interactions run once by default; `"repeatable": true` opts in · **Accepted** (owner, 2026-12-07) · S21
Today the gift script gives a potion on every interaction. **Decision:** every interaction runs once per target by
default. An interaction marked `"repeatable": true` in content can run again. Completion is tracked per
`(target, interactionId)` in a session-scoped `InteractionFlags` set, which a future save system will persist. The
flag lives on the interaction asset. A per-placement override can be added later if content needs it.
After S21, interacting with a completed one-shot target does nothing. Logging it at TRACE is enough; no dialogue is needed.

### D7: Naming for new code · **Superseded by D73** · all
Types are `PascalCase`. New functions and methods are `camelCase`. Members use a `trailing_` underscore. Files have the same name as their main type.
Existing PascalCase engine APIs (`Push`, `Update`, `OnEnter`, …) are **not** renamed, except when a ⚑ step already
changes that signature.

### D8: Interaction step representation · **Superseded by D31** · S21
Use `std::variant` of step structs with a `StepRegistry` (type string → parser/validator) and `std::visit` in the director.
Prefer that over virtual `IInteractionStep`: the data is plain, it can be copied, and a missing handler is a compile error.

### D9: `OnExit` runs at shutdown · **Proposed** · S07
`Application` drains the stack with `StateMachine::Clear()` (top → bottom) before calling `IGame::OnShutdown()`.

### D10: Asset root resolution · **Accepted** (owner, 2026-12-08) · S20
The default root is `<exe dir>/assets`, overridable with `--assets <dir>` or the `POKEMON_ASSETS` env var. The build copies `assets/` at
build time (not configure time). The log file goes to `<exe dir>/game.log` unless `--log <path>` is given.

### D11: Test executables link the MinGW runtime statically · **Proposed** · S01
`doctest_discover_tests` runs the test exe during the build. In a shell whose `PATH` finds another toolchain's
`libstdc++-6.dll` first (Git Bash puts Git for Windows' `mingw64/bin` before `msys64/ucrt64/bin`), it fails with
`0xc0000139` and the build breaks. Test targets use `-static-libgcc -static-libstdc++ -static` under `MINGW`. The game
exe is unchanged, so it still needs the ucrt64 runtime first on `PATH`.
*Alternative:* copy the runtime DLLs next to the exe (fragile), or `DISCOVERY_MODE PRE_TEST` (moves the failure to ctest).

### D12: `PROJECT_ROOT` is PUBLIC on `game` until S20 · **Superseded by D30** · S02, S20
`game/assets/AssetPaths.h` `#error`s without it, and it is reachable from headers `game_tests` includes (e.g. through
`InteractionManager.h`); `main.cpp` also puts `game.log` under it. A PRIVATE define would force every consumer to redefine it.
S20's asset resolver removes the define. ARCHITECTURE.md §2 is updated to match.

### D13: S03 content guards: recover, warn, and never assert · **Proposed** · S03, S18
Bad content found at runtime is recovered locally. `ENGINE_ASSERT` aborts in Release, so it is never used for content.
- A clip frame duration that is not `> 0` (including NaN, and a PMD frame past the end of `frameDurations`, which reads as 0)
  advances one frame per update. `AnimationSystem` warns once per `<assetId>_<animation>` (member `warned` set).
- `InventorySystem::addItem` treats `maxStack <= 0` as 1 and warns **on each call**, not once: free-function systems keep
  no static state (skill rule 3), and `addItem` runs on pickups, not every frame.
- Missing required keys: `AnimationAssetMetadata` throws `AssetLoadException` (startup). `MapLoader` reads keys with `at()`
  and wraps `json::exception` as `EngineException` with the map path, so a bad map stays fatal, now with a message.
- `MapLoader` gained a constructor taking the maps directory (the old one uses `Assets::MAPS`), so tests load fixture maps.
S18 decides whether these become load-time validation errors with `ENGINE_ASSERT_DEBUG` at runtime.
*Decided in S18 (D28):* validation reports this content at load, and the guards stay as cheap runtime checks.

### D14: `ecs` code grants items through an injected `ItemGrantFn` · **Proposed** · S04, S14
`ItemPickupSystem` and `InteractionManager` live in `ecs/`, which may not include `domain/` (ARCHITECTURE §3.2), but
S04 requires both to call `InventoryService::grant`. They take `ItemGrantFn = std::function<bool(owner, itemId, qty)>`
(`ecs/inventory/ItemGrant.h`); `GameController::itemGrant()` binds it to its `InventoryService` and logs refusals at
DEBUG. `InventoryService::grant` returns `Ok(quantity added)`; `use` returns `UseOutcome{itemId, healed}`; errors are
`InventoryError{NoInventory | NotInInventory | InvalidQuantity, owner, itemId}`. Unknown item ids are still granted
(stack to 99) until S19's reference checks. When S14 moves the interaction code to `domain/`, the director may take
`InventoryService&` directly; `ItemPickupSystem` keeps the function (or moves to the session schedule in S11).
*Alternative:* move `ItemPickupSystem` to `domain/`. Rejected: it is a per-frame system that belongs in the schedule.

### D15: `GameConfig`/`Random` plumbing and a fixed default seed · **Proposed** · S05
- **Seed.** `GameConfig::seed` defaults to `1`, so every run makes the same random choices. That matches the
  pre-S05 behaviour (`std::rand()` was never seeded) and keeps bugs reproducible. `PokemonGame` logs the seed at
  startup. *Alternative:* seed from `std::random_device` when unset, and log it. Rejected for now: it changes
  behaviour, and there is no save/replay system that would need it. Change the default when variety matters.
- **`Random`** wraps `std::mt19937`: `range(lo, hi)` is inclusive and returns `lo` if `hi <= lo`; `chance(in)` is
  true one time in `in` (always for `in <= 1`). It is not copyable, so a sequence can't fork by accident.
  Sequences are reproducible per standard library only (`uniform_int_distribution` is implementation-defined).
- **Tile size lives on `Map`.** `Map(width, height, tileSize)` stores the size it was built with (from `GameConfig`
  through `MapLoader`), so `Map::isPassable` and `MovementSystem::mapBoundsCheck` need no extra argument and
  can't disagree with the map. Systems that don't get a `Map` take `const GameConfig&` (`CreatureAISystem`) or
  copy the one value they need (`InventoryService` and `MapLoader` hold `float`s, not references).
- **Speeds.** `makePlayer` takes speed and sprint multiplier as required arguments; `makeWildPokemon` takes
  `wanderSpeed`. `WanderAIComponent::wanderSpeed` defaults to 0, so a creature that skips the factory stands
  still instead of silently using a second copy of the constant.
- **Viewport.** `IRenderer::viewportSize()` returns the default view's size (SFML keeps it at the creation size
  when the window is resized, and stretches). `PauseState` sets its panel's y offset from it each `Render`,
  keeping the old "70 % down the free space" placement.

### D16: `FrameTime` details: what "excess dropped" means, no `EndFrame` · **Proposed** · S06
- **Dropping.** `GameClock::BeginFrame` runs at most `maxFixedSteps` whole steps. Further whole steps still due are
  dropped (counted in `DroppedFixedSteps()`), and only the sub-step remainder stays in the accumulator, so after
  every frame `0 <= accumulator < fixedDt` and `alpha` is in `[0, 1)`. Keeping the remainder keeps `alpha` smooth.
  *Alternative:* zero the accumulator when the cap is hit. Rejected: it makes `alpha` jump to 0 after every spike.
- **One computation per frame.** `BeginFrame` computes `fixedSteps` and `alpha` together and returns the
  `FrameTime`. `EndFrame`, `ShouldRunFixedUpdate` and `ConsumeFixedStep` are removed: nothing called them, and a
  second consumer of the accumulator could not agree with `fixedSteps`. The scheduler (S08/S11) runs
  `fixedSteps` steps with `fixedDt`.
- **Bad deltas.** Negative and NaN raw deltas count as 0 (spikes are still capped at 0.25 s). `fixedHz <= 0` and
  `maxFixedSteps < 1` are `ENGINE_ASSERT`s: they come from code (`EngineConfig`), not content.
- **Defaults.** `EngineConfig::fixedHz = 60`, `maxFixedSteps = 5` (D4). `GameConfig` doesn't override them, since no
  game code uses the fixed step before S11.
- **Precision.** `FrameTime` keeps `double`s. `GameplayState` casts `dt` to `float` for today's systems, exactly as
  `Application` did before.

### D17: Stack re-entrancy and shutdown details · **Proposed** · S07
- **Re-entrant operations.** `StateMachine::ApplyPendingOperations` swaps `pending_` out and applies it in rounds,
  so an operation queued from `OnEnter`/`OnExit` applies in the same `Update`, after the rest of its round. At most
  `kMaxPendingRounds = 8` rounds run. Anything still queued then waits for the next `Update`, and one ERROR is
  logged (a state that keeps pushing from `OnEnter` is a bug). *Alternatives:* assert (aborts the game for a code
  bug that can still be played around) or drop the remainder (silently loses a state). Rejected.
- **`Clear()`.** `OnExit` on each state from the top down, each destroyed right after its own `OnExit`, so a
  state's `OnExit` can still use the states below it. Queued operations are discarded before and after: a queued
  state was never entered, so it gets neither `OnEnter` nor `OnExit`.
- **Shutdown order.** `Application::Run` → `states_.Clear()` → `game_->OnShutdown()` → returns 0 → members destroyed
  in reverse, game last. If `Run` exits by exception, states are destroyed without `OnExit`: running game code while
  unwinding after a failure is riskier than skipping it.
- **Null game.** `Application(nullptr)` throws `EngineException` (a startup failure, ARCHITECTURE §8).
- **`OnFrameEnd`** is called every frame from S07, but `PokemonGame` doesn't override it until S12 moves event
  dispatch there (D5).

### D18: `SystemScheduler` details · **Proposed** · S08
- **FixedUpdate repeats as a stage.** Each fixed step runs every `FixedUpdate` system once, in order, before the next
  step starts (`move, ai, move, ai, …`), so a step sees a consistent simulation. Systems get `float dt`
  (`fixedDt` in FixedUpdate, the frame `dt` elsewhere), cast from `FrameTime`'s `double`s once per frame.
- **The table is fixed while it runs.** `add` during `runFrame`, re-entrant `runFrame`, an empty name, an empty
  function or a duplicate name (across all stages) are `ENGINE_ASSERT`s: schedules are code, not content. A system
  that throws leaves the scheduler usable (an RAII guard clears the running flag).
- **No per-frame state.** The scheduler holds only the table, so one instance can run against any `Ctx`.
  `order(stage)` returns `string_view`s valid until the next `add`. `stageName(Stage)` is for S11's DEBUG log.

### D19: `EventBus` delivery semantics · **Proposed** · S09
- **Publish order across types.** Events are stored per type (no central variant), but a round delivers them in
  the order they were published across all types, like `EventQueue` did. S12's interaction flow depends on order
  (e.g. a request followed by the dialogue it causes). *Alternative:* type by type. Rejected: the order would then
  depend on which type happened to be published first.
- **Rounds.** A round delivers what was queued before it began; events published by handlers go to the next round.
  `dispatch(maxRounds = 4)`: after the cap the rest waits for the next `dispatch`, with one WARNING per bus (same
  policy as D17). Dropping would lose facts silently. Re-entrant `dispatch` and `maxRounds < 1` assert.
- **Who receives.** The subscribers of the event's type at delivery time, in subscription order. A subscription made
  during dispatch receives events delivered after that point, including the rest of the current event's
  subscriber list. Unsubscribing (destroying or `reset()`ting a `Subscription`) takes effect at once, even for the
  current event; slot removal is deferred while that type is being delivered, so a handler may unsubscribe itself.
  Events of a type nobody subscribes to are dropped at delivery.
- **Lifetimes.** The bus keeps its state in a `shared_ptr`; a `Subscription` holds a `weak_ptr`, so one that outlives
  the bus is inert. Destroying the bus from inside its own handler is not supported. A throwing handler propagates
  the exception; the rest of that round is dropped and the bus stays usable.
- **Not thread-safe.** Single-threaded like the rest of the engine.

### D20: `GameSession` shape before S11–S14 · **Proposed** · S10
- **Deps.** `SessionDeps{assets, events, config, random, mapsDir}`, all owned outside the session and outliving every
  state. `mapsDir` empty means the game's maps folder; tests pass a fixture folder. The map id and `SpawnPoint` are
  constructor arguments, so `GameplayState` holds the start values and tests pick fixture maps.
- **Interaction stays outside until S14.** `InteractionManager` pushes states (it holds `GameContext` and includes
  `state/`), so the session does not own it: that would put the state machine in `SessionDeps` and a `state/` header
  behind a `session/` include. `GameplayState` creates it after the session from `session.itemGrant()` and resets it
  first. `GameplayEventHandler` goes with it (deleted in S12). *Alternative:* split `InteractionManager` into a .cpp so
  the header no longer includes `state/`, and let the session own it with a `GameContext`. Rejected: it hides the
  edge instead of removing it, and S14 replaces it with a presenter port anyway.
- **Read access.** `world()` is non-const because `Registry` has no const `view`/`get` until S27; callers outside the
  session only read. The session is non-copyable and non-movable (`itemGrant()` and `InventoryService` capture it).
  *S27:* `Registry` now has const `get`/`has`/`each`/`collect` (D37); making `world()` const is a follow-up.

### D21: Session schedule details · **Proposed** · S11
- **Presses survive frames without a fixed step.** `GameSession::tick` overwrites held input (`move`, `sprinting`) in the
  session's intent each frame but ORs presses (`interactRequested`, `jumpRequested`) in. `ConsumeInputPresses`, last in
  FixedUpdate, clears them. A press therefore acts in exactly one fixed step: the first one after it, even if its own
  frame ran none, and not again when a frame runs two. *Alternative:* clear presses after every `tick`. Rejected: at
  60 Hz some frames run 0 steps and the press would be lost.
- **`SessionContext` is a session member** holding references to the session's members (registry, active map, intent,
  ids, animation system, grant function) and its deps. The ids are `const EntityID&` to the session's `player_`/`camera_`,
  so a respawn is seen by every system without rebuilding the context. The map reference survives map loads because
  `World::loadMap` replaces the `Map` in place.
- **The schedule is a free function** (`buildSessionSchedule`), so tests check the table without a session and the
  session runs the same one. `logSessionSchedule` logs it at DEBUG once per session.
- **No render interpolation yet.** Positions change only in fixed steps; the camera and animation run once per frame.
  `FrameTime::alpha` is unused. If frames that run 0 or 2 steps cause visible jitter, interpolate in rendering (see
  *Discovered issues*).
- **`InteractionManager::Update` stays in `GameplayState`** after `tick` (D20), so the Update stage is empty until S14.

### D22: Event migration details · **Proposed** · S12
- **Subscribers own their subscriptions.** `InteractionManager` subscribes in its constructor and holds the
  `Subscription`s as its last member (ARCHITECTURE §7.6), so destroying it in `GameplayState::OnExit` ends delivery.
  The plan put `subs_` in `GameSession`, but the session has no subscriber until the director moves in (S14, D20).
- **`EventQueue` is deleted now** rather than in S30: nothing else in the engine used it.
- **One header of plain structs.** `game/events/GameEvents.h` keeps the five events, each with its producer in a
  comment. No variant, so adding an event no longer touches a central list.
- **`PokemonGame::events()`** is public so tests (and later the session wiring) can reach the bus without a window.
- **Leftover events at session end** stay queued and are dropped at the next dispatch if nobody subscribes, and stale
  `EntityID`s in them are harmless: no current handler uses an id from a previous session.

### D23: Map change details · **Proposed** · S13
- **The player keeps its inventory and health across a map change** (owner's choice, 2026-12-08). `makePlayer` still
  creates a new entity (the registry is cleared), but it is given the old player's `InventoryComponent` and
  `HealthComponent` (`PlayerCarryOver`, copied before the load). Everything else about the player is fresh.
  *Alternatives:* carry only the inventory, or reset both (the S10 behaviour). Rejected by the owner.
- **Spawn order:** the spawn passed to `requestMapChange` (or the constructor), else the map JSON's optional
  `"spawn": {"x", "y"}` in world pixels (`Map::spawn()`, read by `MapLoader`; `x` and `y` are required when `spawn`
  is present), else `kFallbackSpawn` (200, 800) in `world/SpawnPoint.h`. `GameplayState` no longer passes a start
  spawn. `SpawnPoint` moved from `session/` to `world/` so `Map` can hold one.
- **Applied once, at the end of `tick`, after the schedule ran.** The last request before a tick wins. The pending
  request is cleared before loading, so an unknown map id throws `EngineException` from that one tick (fatal, as at
  startup) instead of on every frame. Input presses not yet consumed (`interactRequested`, `jumpRequested`) are
  dropped: they were aimed at the old map.
- **`MapLoaded` is published only for a requested change**, not for the constructor's first load: every subscriber is
  created after the session and reads `player()`/`camera()` then. It is delivered in that frame's `OnFrameEnd`.
- **`InteractionManager` aborts on `MapLoaded`** (D20 keeps it in `GameplayState` until S14): it clears the script,
  actor, step and wait flag. A dialogue it already pushed stays open, and its `DialogueFinished` is ignored.
- **Map ids stay `int`.** No `MapId` type yet; S16 (map description) is the natural place to add one.
- **Debug F5** (`#ifdef ENGINE_DEBUG`, in `GameplayState`) cycles maps 1 ⇄ 2 via `GameSession::mapId()`. Map 3 is
  left out because it references content that isn't loaded (see *Discovered issues*).

### D24: Interaction director and presenter details · **Proposed** · S14
- **Ownership.** `GameSession` owns `InteractionDirector` by value, after `InventoryService` (it holds references to it
  and the registry). `GameplayState` owns `StateStackPresenter` by value, declared before `session_`, and passes it as
  `SessionDeps::presenter`; the session is destroyed first, so the reference never dangles. The director owns its
  `Subscription`s (D22); the session still subscribes to nothing itself.
- **Wait steps count session time.** The director runs in the schedule's Update stage and subtracts the frame `dt`, so
  a Wait does not advance while gameplay is frozen (pause, inventory, dialogue). *Alternative:* `const GameClock&`, as
  the plan allowed. Rejected: it counts paused time (a logged issue) and puts an engine service in `domain`.
- **Callbacks replace `DialogueFinished`/`BattleFinished`.** Both events are deleted (no other consumer).
  `IInteractionPresenter` calls `onDone` once; it may call it before returning (the battle stub). The director
  guards three cases: a synchronous `onDone` only clears the wait and the step loop moves on (no recursion); an
  `onDone` for an aborted script is ignored (run counter); an `onDone` after the director is destroyed does nothing
  (weak token).
- **`DialogueState::finish()`** pops, then runs `onDone`. A next dialogue pushed from it is applied in the same
  `StateMachine::Update`, so consecutive dialogues show without a gap frame, and the grant between them runs inside
  the overlay's `Update` rather than in `OnFrameEnd`. `finish()` is public so tests can stand in for the key press.
- **Requests from dead actors are ignored.** `InteractionRequested` from the tick that applied a map change is
  delivered after the registry was cleared; the director checks `registry.alive(actor)`. `MapLoaded` still aborts a
  running script.
- **`ItemGrantFn` stays for `ItemPickupSystem` only** (D14); the director calls `InventoryService::grant` and logs a
  refusal at WARN, as before.


### D25: Navigation port details · **Proposed** · S15
- **`SessionNavigation` in `session/` implements `INavigationQuery`** (owner's choice, 2026-12-08), not `World` as
  the plan and ARCHITECTURE §5.4 said. `isBlocked` needs `CollisionSystem::isAreaBlocked`, which is in `game/ecs`, and
  `world` may not include `ecs` (§3.2: world knows nothing about entities). The adapter holds `const Map&` (World's
  active map, replaced in place by `World::loadMap`) and `Registry&` (World's), and is a `GameSession` member after
  `world_`. `SessionContext` gains `const INavigationQuery &navigation`; it keeps `const Map &map` for the camera
  bounds. *Alternatives:* move the collision query into `world/` or `engine/` so `World` implements the whole port.
  Rejected by the owner: it would put entities into `world`.
- **`Map::inBounds(AABB)` replaces `MovementSystem::mapBoundsCheck`** (same arithmetic). `INavigationQuery::isPassable`
  returns false out of bounds (`SessionNavigation` checks `inBounds` first), so no caller can reach the `tile_at`
  assert through the port. `Map::isPassable` itself still requires an in-bounds box. `MovementSystem` keeps its
  order: `!isBlocked && inBounds && isPassable`.
- **`CreatureAISystem` keeps its signature** (owner's choice). It never reads the map today, and an unused
  `const INavigationQuery&` would be noise. It takes the port when AI first needs passability (e.g. choosing wander
  targets), which would be a behaviour change.
- **`MovementMode` is renamed `Traversal` everywhere**, with no `using` alias: it had 7 users. Member and accessor
  names (`MovementCapabilityComponent::flags`, `Tile::getMovementFlags`) are unchanged.

### D26: Map parsing and spawning details · **Proposed** · S16
- **Load order in `GameSession`:** `MapCatalog::find` → `MapParser::parseFile` → `World::replaceMap(MapSpawner::buildMap)`
  → `MapSpawner::spawnEntities` → player and camera. Everything that can fail runs before `replaceMap`, so an unknown
  id or a bad file throws `EngineException` (still fatal, as before) with the current map and entities untouched.
  Spawning never throws: unknown tiles, archetypes and interaction ids are logged (ERROR) and skipped.
- **`MapSpawner` has two functions.** `buildMap` returns a `Map` value (tiles need the asset database, so this is not
  in `world/`), and `World::replaceMap(Map)` clears the registry and assigns it in place, keeping the reference
  `SessionContext`/`SessionNavigation` hold. `World` has no constructor dependencies beyond the tile size.
- **`interaction` is the key; `giftInteraction` is still read** for every placed entity kind (shipped maps use it). An
  entry with both is a `SchemaMismatch`. The override is checked against the `Interaction` section like the
  archetype field builder does; an unknown id keeps the archetype's interaction. *Alternative:* rename the key in
  content and read only `interaction`. Not done: content edits are outside the step.
- **`MapCatalog` lives in `world/`, owned by `GameSession`.** It scans once per session (as before) and finds maps by a
  SAX scan that stops at the top-level `"id"`, so metadata JSON in the folder is tokenized but never built into a tree
  and needs no name-based skip. Files are scanned in sorted name order; a duplicate id keeps the first file (WARN). A
  syntax error after the id is reported by `MapParser` when that map loads; before it, the file is skipped (ERROR).
- **The spawn moved from `Map` to `MapDescription::spawn`** (D23 put it in `Map` "for now"); `Map::spawn()` is gone.
- **Map ids stay `int`.** A `MapId` type would touch `GameSession`, `GameplayState`, `MapLoaded` and the tests without
  changing behaviour; deferred (see *Discovered issues*).

### D27: Layer check and folder details · **Proposed** · S17
- **`check_layers` reads only `#include "game/<dir>/..."`.** A file's layer is its first folder under `include/game` or
  `src/game`. Same-layer includes are always allowed; `state` and `ui` may include each other (§3.2: "everything except
  `app`"). Engine, SFML, `external` and standard headers are not checked (that is `check_engine_boundary`'s side).
- **Unknown folders and `../` includes fail the check.** A new game folder must be added to the script's table (and
  §3.2) before it builds, so a file can't escape the rules by living in an unlisted folder.
- **`PokemonGame` moved to `app/`; `GameContext` stays in `core/`.** `PokemonGame` creates the first state and loads
  content, so it needs `state/` and `content/`. `GameContext` holds only engine services and core types, and every
  state takes it.
- **`GameAssets::registerSections` is shared with the tests.** `TestAssets` used to repeat the three
  `registerSection` calls; it now calls `registerSections`, so S18's validators are registered in one place, and
  `TestAssets.h` includes no metadata header.
- **`GameplayState` has two constructors** (game font; explicit path where empty means no font) instead of a default
  argument, so its header doesn't include `AssetPaths.h`. Its destructor is out of line because it holds
  `unique_ptr<GameSession>` to a forward-declared type.

### D28: Asset validation details; the S03 guards stay · **Proposed** · S18, D13
- **One error format:** `<file>:<id>: <Section>: <message>`, `file` being the path given to `loadFile`
  (`generic_string`, so forward slashes). `finalize()` parses every entry (any exception a parser throws, JSON ones
  included, becomes an error), then validates every parsed entry, and throws one `AssetLoadException`
  (`AssetDatabase: N content errors:` plus one indented line per error). Sections come in name order, ids in
  order, and within a section parse errors come before validation errors. After a throw the database is unusable;
  startup is fatal as before (`main` logs it at FATAL). A file that can't be read still throws from `loadFile` at once.
- **Validators sit next to `fromJson`** as static `validate(const T&, ValidationContext&)`, registered with
  `registerSection<T>(name, parser, validator[, defaults])`; the older overloads register no validator. The engine
  validates Render, Collision and Animation; the game Item, Interaction and PmdAnimation (one place:
  `GameAssets::registerSections`, D27). Archetypes have none yet: unknown fields and references are S19's link phase.
- **Rules:** Render `w`/`h` >= 0, `tile_size` and `scale` > 0; Collision `width`/`height` >= 0 (0×0 is shipped
  content: bushes, and render rects of animated entities); Animation `frame_duration`, frame size and `columns` > 0,
  a `down` strip, each strip `frame_count` > 0 and `start_index` >= 0; PMD per clip sizes and `frameCount` > 0, one
  duration per frame, each > 0 (a parse error names the clip); Item `maxStack` >= 1, `healAmount` >= 0; Interaction
  steps have their type's fields (`text`, `animationId`, `trainerId`, `waitSeconds` > 0, `itemId` and `quantity` >= 1).
  Whether referenced ids exist is S19.
- **Duplicate ids** keep the first entry (as before); the WARN names both files, and the dropped entry is neither
  parsed nor validated.
- **The D13 runtime guards stay as cheap checks** (not `ENGINE_ASSERT_DEBUG`). Metadata can still reach the systems
  without validation: a section registered without a validator, metadata built in code, and clip resolvers that
  aren't backed by the database. `ENGINE_ASSERT_DEBUG` would make Debug abort where Release recovers. Each guard costs
  one comparison. Their tests load `fixtures/broken/` with the validators left out (`TestUnvalidatedAssets.h`).
  *Alternative:* `ENGINE_ASSERT_DEBUG`. Rejected for the reasons above.

### D29: Handles and link phase details · **Proposed** · S19
- **Validators link.** There is no separate linker signature: `finalize()` parses every section first, then runs
  every section's validator, which may call `ValidationContext::require<T>(id, field)` against any section. An
  unknown id is `<file>:<id>: <Section>: unknown <type> '<id>' in field '<field>'`. A reference to an entry that
  failed to parse is not reported again (its parse error is). Error order: all parse errors (sections in name order),
  then all validation and link errors (sections in name order); within a section, ids in order (D28's per-section
  order otherwise holds). *Alternative:* a third pass with `link(T&, LinkContext&)` that writes handles into
  metadata. Rejected for now: nothing stores handles in metadata yet; add it when a consumer needs one.
- **Repositories** keep entries in a `std::vector<T>` in id order plus `id → index`; `AssetHandle<T>` is that index,
  valid for the database's lifetime. `require` returns the index the entry will get, so it equals the final handle.
- **Archetype fields are declared.** `AssetDatabase::registerArchetypeField(name, link)` registers a game field and its
  check; the engine checks `render`/`collision` (`require`) and `animation` (a clip set: some `Animation` id must start
  with `<value>_`; shipped `fox` → `fox_idle`/`fox_walk`). Any other string field fails the load as
  `unknown field '<f>'`. This settles the S16 `giftInteraction` item: no loaded archetype uses it
  (`object_metadatav3.json`, the only file with it in archetypes, isn't loaded), so the check rejects it if that file
  is ever loaded. Map placements keep reading `giftInteraction` (D26). Non-string fields are still skipped at parse
  (DEBUG), not checked.
- **Field names live in `content/ArchetypeFields.h`**, not next to the field builders: `GameAssets::registerSections`
  (content) registers the checks and may not include `ecs/` (§3.2), and the builders (`makeGameEntityFactory`, ecs)
  use the same constants. *Alternative:* a `registerGameArchetypeFields` in `ecs/factories` called from `app/` and
  `TestAssets`. Rejected: two registration calls that every loader must remember.
- **Clip sets.** `AnimationComponent::clipSet` (engine) names the set clips are resolved in; empty means the sprite's
  asset id (the old behaviour). The archetype's `animation` field and the game's `pmdAnimation` builder set it, so
  `PmdClipResolver` looks up the archetype's PMD set. In shipped content every value equals the render id, so nothing
  changes on screen. *Alternative:* a game `PmdAnimationRef` component. Rejected: the engine `AnimationSystem` calls
  the resolver and can't read a game component.
- **`InteractionDirector` holds `AssetHandle<InteractionAssetMetadata>`.** Other `find` call sites are transient
  lookups and stay. The database stays movable (`Application::LoadAssets` returns it): the archetype validator holds
  the field table through a `shared_ptr`, not `this`.
- **Runtime guards stay** (D28): `EntityFactory` and the field builders still log and skip unknown ids, for databases
  loaded without the game's checks.

### D30: Content manifest, resolver and asset layout · **Accepted** (owner, 2026-12-08) · S20, D10
- **The owner chose:** D10 as written; `/assets/` is tracked in git as a whole (the ignore rule is gone; 15 stale files
  were already tracked from `39ae325`); the folder is restructured (below); map 3 (`steam_caves.json`) is not listed.
- **Layout.** `assets/manifest.json`; `metadata/` (`objects`, `tileset`, `items`, `characters`, `species` `.json`,
  formerly the `v2`/`v21` files); `maps/`; `textures/tiles/`, `textures/characters/` (incl. `politoed/`),
  `textures/creatures/bulbasaur/`; `fonts/`; `_archive/` (unloaded old metadata, `tmp/`, `poke_species_gen1.h`: kept
  for reference, never listed). Texture references in metadata are `assets://textures/...` (backslashes gone). A copy
  of the old folder is at `C:\dev\PokemonProject-assets-backup-2026-12-08` (outside the repo).
- **References.** `IAssetResolver::resolve` accepts `assets://x` or a plain relative path, both under the root;
  backslashes are separators; absolute paths pass through; an empty root leaves relative paths relative (tests).
  The resolver doesn't check existence or reject `..`.
- **Who resolves.** `AssetDatabase` owns a `FileSystemAssetResolver(EngineConfig::assetRoot)` (`resolver()`), and
  Render/Animation texture paths are resolved in their parsers; the game resolves PMD clip textures in its
  `PmdAnimation` parser. Metadata keeps file paths from then on, so the renderer and atlases are unchanged until
  S23's `ResourceCache`. *Alternative:* resolve at texture load. Rejected: it would touch the renderer twice.
- **Manifest.** `ContentManifestLoader::load` reads `assets://manifest.json`, resolves every path, and throws one
  `AssetLoadException` listing every problem (missing key, wrong type, duplicate map id, missing file). It runs in the
  `PokemonGame` constructor (with its own resolver on the same root) because `Config()` needs the tile sheet before
  the database exists. `ContentManifest` is plain data in `core/` so `GameContext` (states: UI font) and
  `SessionDeps::maps` (session: `MapCatalog`) can carry it without a layer violation.
- **`MapCatalog`** takes the manifest's `{id, path}` list (no scan, the SAX id reader is gone). The id in a map file is
  no longer used to find it.
- **Launch.** `LaunchOptions::parse` (in `app/`): `--assets` > `POKEMON_ASSETS` > `<exe dir>/assets`; `--log` >
  `<exe dir>/game.log`; both made absolute. A bad argument prints to stderr and exits 2. `executableDir()` is an engine
  utility (`GetModuleFileNameW` on Windows, `/proc/self/exe` elsewhere).
- **Build copy.** A `copy_assets` target (`ALL`, a dependency of the exe) runs `cmake -E copy_directory` on every build.
  `copy_directory_if_different` needs CMake 3.26 and the project declares 3.20. Deleted files linger in the build copy
  until its `assets/` folder is removed; nothing reads unlisted files.

### D31: Interaction steps, handlers and once-per-target details · **Proposed** · S21, D6, D8
- **Steps are open types, not a `std::variant`** (supersedes D8). A closed variant can't meet S21's "done when" (a
  test adds a step type without touching the director): the test would have to edit the variant. Step data is a
  struct derived from `InteractionStep` (`content/metadata/InteractionSteps.h`: `DialogueStep`, `AnimationStep`,
  `BattleStep`, `WaitStep`, `GrantItemStep`), held as `shared_ptr<const InteractionStep>` (immutable; metadata is
  copied while loading). *Alternative:* a virtual `IInteractionStep::begin` on the data. Rejected: running a step needs
  domain services, and `content/` may not include `domain/` (§3.2).
- **Two registries, split by layer.** `StepRegistry` (content) maps the `"type"` string to a parser and an optional
  validator (`StepCheck`: `step <i> (<type>): <message>`, links as `steps[<i>].<field>`; wording unchanged from
  S18/S19). `StepHandlers` (domain) maps the C++ type (`typeid`) to `begin(step, StepContext&) → Done | Running`. A
  Running step ends when its `done()` callback runs (dialogue, battle) or after `finishAfter(seconds)` of update time
  (wait). The director implements `StepContext` (actor, inventory, presenter, `done`, `finishAfter`) and knows no step
  type; the D24 guards (synchronous `done`, run counter, weak token) are unchanged. A parsed step without a handler is
  skipped with one WARN per type. `GameAssets::registerSections(assets, steps)` and the director's constructor take
  the registries (defaults: `withBuiltinSteps()`); the Interaction parser and validator share one registry through a
  `shared_ptr` (the database is movable, D29).
- **The target is the placement, not the entity.** `MapSpawner` sets `InteractableComponent::targetKey` to
  `"<map id>/<list>/<index>"` (`map_objects`, `wild_pokemon`, `item_pickups`; e.g. `1/wild_pokemon/0`) on every
  placed entity that is interactable (from its archetype or its entry). The key is the same every time the map loads,
  so a respawned creature is the same target; `InteractionRequested::targetKey` carries it. No content or schema
  change. *Alternatives:* `EntityID` (forgets completion on every map load, D23), or a placement `"id"` in map files (a
  content change; worth it once a save system needs keys that survive reordering a map's lists). Reordering or
  inserting entries in a map's list changes later keys; flags are session-scoped, so today that only matters while
  editing content.
- **Completion.** `InteractionFlags` (domain; `(targetKey, interactionId)` pairs) is owned by `GameSession`, declared
  before the director, and is not cleared by map changes: it lasts the session (a new `GameplayState` starts a new
  one). A non-repeatable script is recorded when its last step ends; one aborted by `MapLoaded` is not completed and
  can run again. A request for a completed pair does nothing (TRACE). A request with an empty `targetKey` (an
  interactable not placed by a map: today only tests) is not tracked.
- **`"repeatable"`** is an optional boolean on the interaction asset (default false; a non-boolean is a parse error).
  No shipped interaction sets it: `route1_wild_gift` (banner and wild creature on map 1) is once per target as D6
  wants, and `item_pickup`, `oak_intro` and `cat_meow` are not placed anywhere.
- **Animation steps** stay a no-op (TRACE). `animationId` and `trainerId` are still not linked: no section holds script
  animations or trainers.

### D32: Item effects details · **Proposed** · S22, D31
- **Same shape as interaction steps (D31).** Effect data is a struct derived from `ItemEffect`
  (`content/metadata/ItemEffects.h`: `HealEffect{amount}`, `InteractionEffect{interactionId}`, JSON
  `{"type":"heal","amount":N}` / `{"type":"interaction","id":"x"}`), parsed and validated by `ItemEffectRegistry`
  (content) keyed by `"type"`, and applied by `ItemEffectHandlers` (domain, `domain/items/`) keyed by the C++ type
  through an `ItemUseContext` (user, item id, registry, events, tile size, `healed`). `InventoryService::use` applies
  an item's effects in order after removing it; an effect without a handler is skipped with one WARN per type. PLAN put
  the effect structs in `domain/items/`; they are in `content/` because `ItemMetadata` (content) holds them (§3.2).
  ARCHITECTURE's `IItemEffect::apply` is not used, for the reason D31 gives.
- **One registry template.** `TypeRegistry<TBase>` (`content/metadata/TypeRegistry.h`) holds the type-string → parser
  and validator map for both; `StepRegistry` and `ItemEffectRegistry` derive from it and only set the names
  (`step`/`steps`, `effect`/`effects`) used in messages. `StepCheck`/`EffectCheck` are `TypeCheck`. S21's messages are
  unchanged. Effect messages: `effect <i> (<type>): ...`, links in `effects[<i>].<field>`, unknown type
  `ItemMetadata: unknown effect type: <type>`. `registerSections(assets, steps, effects)`.
- **Validation.** A heal `amount` must be >= 1 (`healAmount` allowed 0 as "no heal"; an item without a heal now
  simply has no heal effect). An interaction `id` is required and linked to `Interaction`.
- **The interaction effect publishes `InteractionRequested{user, user, id}` with no target key**, the same request the
  interaction system makes, delivered in `OnFrameEnd`. An empty key is untracked (D31), so an item's script runs on
  every use: the item is spent each time. *Alternative:* a port into the director. Rejected: the director already
  holds `InventoryService`, so a direct call would be a construction cycle. If a script is already running the request
  is ignored and the item is still spent (today only reachable while a Wait step runs; logged in *Discovered issues*).
- **Legacy fields, for one step.** `"healAmount": N` (N != 0) and `"interactionId": "x"` are converted through the
  registry into the matching effects and logged at WARN (`'<id>' uses deprecated "<key>"; write "effects": [...]`);
  `healAmount: 0` adds nothing. Either one together with `"effects"` is a parse error. `ItemMetadata::healAmount` and
  `interactionId` are gone. Shipped content was migrated (owner, 2026-12-08: the potion's `healAmount` 10 became a heal
  effect). Removing the legacy parsing is logged in *Discovered issues*.
- **The heal popup moved** from `InventoryService` into the heal handler, unchanged (it still shows the effect's full
  amount even when the heal is clamped at max HP).

### D33: `ResourceCache` and resource handles · **Proposed** · S23, D30
- **Handles are slot indices.** `TextureHandle`/`FontHandle` (`engine/resources/ResourceHandles.h`) are a `uint32_t`
  id: slot index + 1, so a default handle (0) names nothing. The cache keeps every slot (`unique_ptr`, stable
  addresses) until it is destroyed, so a handle never dangles while the cache lives. `get(handle)` returns the SFML
  object (`const sf::Texture&`, `const sf::Font&`) and asserts on an invalid handle; the renderer and `submitText`
  still take SFML types until S24. *Alternative:* a pointer wrapper. Rejected: an index is plain data, hashes and
  compares cheaply and fits S26's 24-bit texture sort-key field.
- **Lookups take references.** `texture(ref)`/`font(ref)` accept `assets://x`, a path under the root or an absolute
  path and resolve it with the `AssetDatabase`'s resolver (D30), so metadata's already-resolved file paths and
  `assets://` references to one file share one slot. Two maps: reference as given → handle (the per-frame lookup,
  no resolve), resolved path → handle (one read per file).
- **Logging.** Each file read logs one INFO line, `ResourceCache: loaded texture <path>` / `loaded font <path>`, so
  the log shows each path once. A failed read logs one ERROR and maps the file to a shared placeholder (the
  magenta/black checkerboard moved from `SFMLRenderer`; for fonts an empty `sf::Font`, which draws nothing); it is not
  retried. `Atlas`'s INFO "Loading texture from", `TileAtlas`'s "Initializing atlas" and the renderer's DEBUG
  "Loaded texture" are gone.
- **The tile sheet stays mandatory.** `Atlas` gets its handle from the cache and throws `AssetLoadException` if it
  is the placeholder (`isPlaceholder`), as before; the ERROR comes from the cache. Other textures and fonts are never
  fatal.
- **Ownership.** `Application` declares `resources_` after `assets_` (it holds `const IAssetResolver&`, owned by the
  database through a `unique_ptr`, so moves don't move it) and before `input_`, `states_` and `renderSystem_`: states
  and queued text that borrow its fonts are destroyed first. `SFMLRenderer` and `RenderSystem` take `ResourceCache&`;
  `EngineServices::resources` is non-const (loading on first request). The cache is not thread-safe (main thread only).
- **Who asks.** Tiles: `ResolvedSprite::texture` carries the atlas's handle, and the renderer uses it directly.
  Entity sprites still carry `texturePath` (components hold paths until S24) and the renderer looks it up in the
  cache's reference map per draw, as its own map did before. Overlay states fetch the UI font handle at first
  `Render` (so tests that never render load nothing); `GameplayState` fetches it in `OnEnter` (an empty path still
  means no text). `UIFont` is deleted.
- **Not done here (S20's resolver issue).** The resolver still accepts `..` and doesn't check existence; a missing
  texture is a placeholder + one ERROR at first draw, not a load error. Checking texture/font files at validation is
  logged in *Discovered issues* (S30 or a new step).

### D34: Engine render value types and the SFML boundary · **Accepted** (owner, 2026-12-08) · S24, D33
- **The owner chose** (asked before S24 started): SFML-3-shaped templates for the math types; game code moves to
  them too; RenderSystem resolves sprite texture paths at submit; `sf::Event` allowlisted until S25 and the cache's
  SFML objects hidden from public headers.
- **Types.** `engine/math/Vec2.h`: `Vec2<T>{x, y}` (+, -, unary -, scalar *, ==, explicit converting constructor),
  `Vec2f`/`Vec2i`/`Vec2u`. `engine/math/Rect.h`: `Rect<T>{position, size}` with half-open `contains` and
  interior-overlap `intersects` (a negative size is empty, not normalised), `IntRect`/`FloatRect`.
  `engine/render/Color.h`: `Color{r, g, b, a = 255}` (`uint8_t`) with `Black`, `White`, `Red`, `Green`, `Blue`,
  `Yellow`, `Magenta`, `Transparent`. Same layout as SFML's, so call sites kept their shape. The input header's
  unused flat `Vec2` (`InputManager::MousePosition`) became `Vec2f`. `AABB` is unchanged.
  *Alternative:* flat non-template structs. Rejected by the owner (every rect call site would change).
- **Where they are used.** Metadata (`RenderData::textureRect`, `AnimationAssetMetadata::frameRect`, the game's
  PMD `frameRect`), `SpriteFrameComponent`, `AnimationClip::frameRectAt`, `CameraSystem::update` bounds,
  `ResolvedSprite`, `SpriteRegion` (its unused `tile_size` and `texture` pointer are gone), `RenderSystem`/`IRenderer`
  (`Color`, `Vec2f viewportSize()`), and game code: `PlayerControlComponent::move`, `MoveCommand`,
  `FloatingTextComponent::baseOffset`, `TextRenderComponent::color`, `UISystem`, `UILayoutResolver`, the session's
  map bounds. No `sf::` is left in `include/game` or `src/game`.
- **Text is data.** `submitText(layer, z, FontHandle, text, x, y, size, Color, screenSpace)` queues a
  `ResolvedText{font, text, position, characterSize, color}` (asserts the handle is valid); `IRenderer::drawText`
  takes it and `SFMLRenderer` builds the `sf::Text` at draw time from the cache's font. Queued text no longer borrows
  an `sf::Font`. `UISystem::Render` takes a `FontHandle`.
- **Sprites.** `RenderSystem::submit` fills `ResolvedSprite::texture` from `texturePath` through the cache when the
  caller gave no handle (components keep paths, as the owner chose), so the backend always gets a valid handle and S26
  can put it in the sort key. *Alternative:* handles in components, resolved at spawn. Rejected for now: it would pass
  the cache into the ECS and the factories.
- **Backend is engine-private.** `SFMLRenderer.h` moved to `engine/src/render/`; `engine/src` is a PRIVATE include
  directory of the engine (`"render/SFMLRenderer.h"`, `"resources/ResourceStorage.h"`). The cache's SFML objects live in
  `ResourceStorage` (engine-private; `ResourceCache::storage()` returns it, an incomplete type elsewhere), so the
  public `ResourceCache` has no SFML (`get()` is gone; `textureSize(handle) → Vec2u` replaces the tests' use of it).
  SFML graphics calls are made only by `SFMLRenderer.cpp` and `ResourceCache.cpp` (loading).
- **Boundary rule.** `check_engine_boundary` also fails on `sf::` or `#include <SFML/...>` in
  `engine/include/engine/{render,ecs,assets,resources,math}/**` (PLAN named render, ecs, assets; resources and math
  added). Lines naming `sf::Event` / `<SFML/Window/Event.hpp>` are allowed until S25 removes `pollEvent` from
  `IRenderer`/`RenderSystem`; S25 deletes the exception (done, D35). `input/` and `core/` (`Application.h`'s `sf::Clock`) are
  outside the rule.
- **`drawDebugRect`** draws all four rings (the loop stopped two short; logged since the analysis). Debug builds only.
- **Link fix (found in S24).** SFML 3.1's bundled static FreeType calls HarfBuzz, but SFML only gives the
  `freetype` target HarfBuzz's include dirs, so the link line is `harfbuzz freetype` with no second harfbuzz. It
  worked while every binary shaped text itself (`sf::Text` in `RenderSystem.cpp` pulled the `hb_*` objects in first);
  once text is built only in `SFMLRenderer`, the test binaries failed with undefined `hb_*` symbols (collect2 printed
  only "ld returned 5"). The root `CMakeLists.txt` now declares `freetype INTERFACE harfbuzz` after fetching SFML
  (guarded by `if(TARGET ...)`), so CMake repeats the cycle. No new dependency.

### D35: Event-driven input and the engine `Key` · **Accepted** (owner, 2026-12-08) · S25, D34
- **The owner chose** (asked before S25 started): a subset `Key` enum; a tap reads as held for its frame;
  `IRenderer::pollEvent` returns an engine `WindowEvent` (the window stays in the backend); F5 becomes a binding;
  `MousePosition` stays, event-driven.
- **`Key`** (`engine/input/Key.h`, `enum class Key : uint8_t`): `Unknown`, A–Z, `Num0`–`Num9`, arrows, `Enter`,
  `Escape`, `Space`, `Tab`, `Backspace`, L/R `Shift`/`Control`/`Alt`, F1–F12, `Count`. Same names as SFML's, so no
  binding call site changed. A key the backend can't map arrives as `Unknown` and is ignored. Adding a key = one
  enumerator + one mapping case (the mapping test checks every engine key is produced by exactly one SFML key).
  *Alternative:* a full mirror of SFML's ~100 keys. Rejected by the owner (a long table nobody uses yet).
- **`WindowEvent`** (`engine/input/WindowEvent.h`): a variant of `Closed`, `FocusLost`, `FocusGained`,
  `KeyPressed{Key}`, `KeyReleased{Key}`, `MouseMoved{Vec2i}` (window pixels), `Resized{Vec2u}`, with `is<T>()` /
  `getIf<T>()` like SFML's. It lives in `input/` because Input is its consumer; `IRenderer.h` includes it.
- **Event source.** The backend owns the window, so `IRenderer::pollEvent()` returns `std::optional<WindowEvent>`;
  `SFMLRenderer` translates with the engine-private `engine/src/input/SfmlInput` (`toKey`, `toWindowEvent`) and skips
  SFML events the engine doesn't use. Key repeat is disabled on the window. `RenderSystem::pollEvent` is gone, so
  states (which get `RenderSystem&`) can't pump events. `Application` keeps a non-owning `IRenderer *window_` to the
  backend it built (owned by `renderSystem_`, a member of the same object) and pumps it each frame.
  *Alternative:* an engine-private window/platform object owned by `Application`. Rejected by the owner (bigger change
  to `SFMLRenderer`/`Application` for no current need).
- **Key state.** Each frame `Application` calls `input.beginFrame()` (clears this frame's press edges), then
  `handleEvent()` for every pending event, then updates the states. `WasKeyPressed(k)`: a press of `k` arrived this
  frame (a press while already held is a repeat and doesn't count). `IsKeyDown(k)`: held, or pressed this frame, so a
  tap pressed and released between two frames reads as down for exactly that frame (the owner chose this: Hold
  bindings see taps too). `FocusLost` releases every key (their releases would go to another window). `Closed` sets
  the quit flag; `RequestQuit()` is unchanged. The new methods are camelCase (D7); `IsKeyDown`/`WasKeyPressed`/
  `ShouldQuit`/`RequestQuit`/`MousePosition` keep their names. `PollEvents`/`ProcessEvent(sf::Event)` are gone.
- **Mouse.** `MousePosition()` returns the last `MouseMoved` position in window pixels (was the desktop position via
  `sf::Mouse`). Still no callers.
- **Game.** `GameplayIntent` (`game/state/`) = `PlayerControlComponent control` + `openPause`, `openInventory`,
  `cycleDebugMap`; `GameplayBindings::makeDefault()` builds the keymap (Escape → pause, I → inventory, F5 → debug map
  cycle bound only under `ENGINE_DEBUG`), and the commands write the intent. `GameplayState` reads no key directly. The
  session still ticks with `PlayerControlComponent` (the intent's `control`): pause/inventory are presentation, not
  ECS data. Menu bindings are unchanged.
- **Boundary rule.** `check_engine_boundary` covers `engine/include/engine/input/**` too, and D34's `sf::Event`
  exception is deleted. `core/` (`Application.h`'s `sf::Clock`) is still outside the rule.
- **Tests.** `engine_tests` adds `engine/src` as a PRIVATE include directory (white-box `SfmlInputTests` only).

### D36: Draw commands, sort keys and culling · **Proposed** · S26, D34
- **Commands.** `RenderSystem` turns each submission into a POD `DrawCommand{key, index, kind}`; payloads live in
  per-kind vectors (`SpriteDraw`, rects, `ResolvedText`; text keeps its string there). `endFrame` stable-sorts the
  commands by key, so sorting moves 16-byte commands, never strings. Debug rects are commands too (pass 1), so one
  sorted list is drawn: world pass (camera view), debug overlay, then screen pass (default view).
- **Key** (`engine/render/SortKey.h`): `pass:2 | layer:6 | z:32 | texture:24`. `z` is the float mapped to an unsigned
  of the same order (`-0` = `+0`); the texture is the handle id (fonts: the font id; rects and debug rects: 0),
  saturating at 2^24 - 1. Equal keys keep submission order.
  *Consequence:* within one (pass, layer, z), untextured draws come first and textured draws group by texture, where
  the old sort kept submission order. Every current call site gives same-(layer, z) draws the same texture or submits
  the rect first (dialogue box: backdrop, then text), so nothing on screen changes. A caller that wants a rect over a
  sprite at the same (layer, z) must give it a higher z.
- **Backend.** `IRenderer::drawEntity(ResolvedSprite, RenderAnchor)` → `drawSprite(const SpriteDraw&)` (texture
  handle, rect, position, scale, anchor; `bounds()` applies the anchor). `RenderAnchor` moved to
  `engine/render/DrawCommands.h`. `ResolvedSprite` stays the submit type (callers may give a texture path).
- **Culling.** `RenderSystem::submit` drops world-space sprites (tiles included) whose bounds don't overlap the camera
  view grown by one tile (`EngineConfig::tileSize`) on each side; set the camera before submitting. No camera (zero
  size) culls nothing. World text and rects aren't culled (text has no measured bounds; rects are rare). Tiles are
  also culled before submission: `Culling::visibleTiles(view, tileSize, width, height, margin = 1)` gives the grid
  range `GameplayState::Render` loops over (game `GameConfig::tileSize`, the same value the engine gets).
  `GameplayState` still only sets the camera when the camera entity exists.
- **Stats.** `RenderSystem::lastFrameStats()` (`submitted`: every submission; `culled`: dropped world sprites).
  Debug builds log it at DEBUG every 5 s (`steady_clock`). PLAN called this a "debug overlay"; it is a log line only,
  no on-screen text.

### D37: ECS queries, plain components and the dead-id assert · **Accepted** (owner, 2026-12-08) · S27, D3
- **Queries.** `Registry::each<Ts...>(fn)` calls `fn(EntityID, Ts&...)` for every entity that has all of `Ts`,
  without allocating. It walks the smallest of the pools (the first listed on a tie, so a call site that lists the
  rarest type first keeps the old `view` order) and looks the others up. `fn` may read and write any component and
  call `get`/`has`, but must not create or destroy entities or add/remove components of the queried types.
  `collect<Ts...>()` returns the same entities as a `std::vector<EntityID>` snapshot, for loops that destroy
  (`LifetimeSystem`, the session's item pickups). A query over a type with no pool visits nothing and creates no pool.
  Pools expose `forEachId(fn)` and `size()` only, so S28's dense pools can drive `each` the same way.
- **`view` is deleted** (owner's choice) once every caller used `each`/`collect`, not kept as a deprecated alias.
  ARCHITECTURE's lightweight `view<A,B>()` range is left to S28, where dense arrays make it cheap.
- **Const API** (owner's choice): `get` (returning `const T*`), `has`, `each` (passing `const T&`) and `collect` work
  on a `const Registry`. `GameSession::world()` stays non-const in S27 (follow-up).
- **Plain components.** `engine/ecs/Component.h` is deleted; no component has a base class.
  `ComponentPool<T>` `static_assert`s `!std::is_polymorphic_v<T>`. `PlayerControlComponent`, `InventoryComponent` and
  `MovementStateComponent` became aggregates; every existing `T{}` / `T(args)` means the same.
- **Dead ids.** `add<T>` asserts `alive(id)` (`ENGINE_ASSERT_MSG`, every build). It is tested by a death test (owner's
  choice): `tests/engine/RegistryDeathTest.cpp` is its own executable, run by one ctest entry that passes only if the
  output matches `Assertion failed: alive\(id\)` and fails if the program says `add` returned. No engine hook was added.
  *Consequence:* ctest's total is `engine_tests --count` + `game_tests --count` + 1.
- **InteractionSystem** now finds the first overlapping interactable inside `each` and publishes
  `InteractionRequested` after the loop, so handlers never run mid-iteration.

### D38: Sparse-set component pools and the each guard · **Accepted** (owner, 2026-12-08) · S28, D37
- **Storage.** `ComponentPool<T>` is a sparse set: a dense `std::vector<T>`, a parallel dense `std::vector<EntityID>`
  and a sparse index of 4096-entry pages (owner's choice), indexed by `id.index >> 12` and allocated on the first add
  to that page. An entry holds a dense slot or a tombstone. Lookup reads the entry and then compares the dense
  `EntityID`, so a stale generation misses. Removal is swap-and-pop. The interface is the S27 one (`add` (insert or
  assign), `get`, `has`, `remove`, `forEachId`, `size`, D37), so `Registry` and its tests are unchanged.
  *Alternative:* one flat sparse vector sized to the largest index. Rejected: every pool would grow to the largest
  index any entity has.
- **One entry per entity index.** The registry removes an entity's components before reusing its index, so a pool
  never holds two generations of one index. `add` on an index held by another generation replaces it.
- **Pointer stability.** A `T*`/`T&` from `get`/`add` is invalidated by any `add` or `remove` in the **same pool**
  (vector growth, swap-and-pop), and by `destroy` of any entity that has a `T`, and by `clear()`. Other pools don't
  affect it. The S28 audit found no caller holding a pointer across such a change (PROGRESS, S28 entry).
- **The each guard** (owner's choice). While `Registry::each` runs, every queried pool counts an open
  `IterationScope` (`forEachId` opens one on its own pool too); `add` and `remove` on such a pool fail
  `ENGINE_ASSERT_DEBUG(iterating_ == 0)`. Since `Registry::destroy` calls `remove` on every pool, destroying any entity
  inside `each` asserts as well. Debug builds only: the counter and the check compile out under `NDEBUG`, so Release
  pays nothing. Tested by `registry_each_guard_death_test` (own executable, D37's pattern), built and registered only
  when `CMAKE_BUILD_TYPE` is `Debug`. *Consequence:* ctest's total is both `--count` values + 2 in Debug and + 1 in
  Release. *Alternatives:* the same check with `ENGINE_ASSERT` in every build, or a comment only. Rejected by the owner.
- **Iteration order** is dense order: insertion order until a removal moves the last entry into the gap. It was
  unspecified before (hash order) and still is; nothing may depend on it (S29 makes interaction pick the nearest).
- **No `view<A, B>()` range.** ARCHITECTURE §4.4 sketched one for S28, but PLAN's S28 doesn't ask for it and `each`
  covers every caller. Add it when a caller needs a range (for example, to break out early).
- **Benchmark.** `tests/engine/EcsBenchmark.cpp` builds `ecs_benchmark`, which ctest doesn't run. It times
  `each<A, B, C>` over 10k entities against a copy of the pre-S28 `unordered_map` pool. Results are in PROGRESS (S28).

### D39: Spatial index and nearest interactable · **Accepted** (owner, 2026-12-08) · S29, D25, D38
- **A broad phase only.** `world/SpatialIndex` is a uniform grid (one cell per tile, sized to the map) of
  `(EntityID, AABB)` entries; it knows no components. `query(box, fn)` reports every entity sharing a cell with `box`
  once, in ascending (index, generation) order, and `fn` returns true to stop early. Callers check the real overlap
  against the entity's **live** Position and Collision, so a destroyed entity (its id misses, D38) is skipped. Boxes
  off the grid are clamped to its border cells. Insert, remove or a nested query during a query asserts (every build).
- **Freshness** (owner's choice): `SessionSpatial::rebuild` runs first in each fixed step (`SpatialIndex` system);
  `PlayerMovement` and `AIMovement` call `SessionSpatial::reindex` right after `MovementSystem` moves an entity, so the
  next mover and the later detection systems see where it is now. `isBlocked` therefore gives exactly the old
  brute-force answer (tested on seeded random scenes, also after moves). `GameSession::loadMapAndSpawn` rebuilds
  too, so the index never describes the previous map. *Rule:* anything that moves an entity with a box during the
  fixed step must re-index it; today only `MovementSystem` does (`VelocityIntegration` moves popups, which have none).
  *Alternatives:* rebuild once per step (stale within the step) or before each phase. Rejected by the owner.
- **What is indexed:** every entity with Position + Collision (at `CollisionComponent::resolve`), and world items
  without a Collision box at a one-tile box, the box item pickups always used for them (`SessionSpatial::boxOf`).
- **Ownership.** `SpatialIndex spatial_` is a `GameSession` member declared before `navigation_`; `SessionNavigation`
  holds `const SpatialIndex&` and `SessionContext` holds `SpatialIndex&`. It is not in `World`: filling it needs
  components, which `world/` may not include.
- **Nearest interactable** (owner's choice): of the interactables whose box overlaps the player's reach box, the one
  whose box centre is closest to the player box's centre (squared distance) wins; ties go to the lower entity index,
  then generation. *Alternative:* the gap between the boxes. Rejected: it ties at 0 whenever several overlap.
- **Pickups** gather their hits during the query and pick up after it (pickup destroys the item and the index must
  not change mid-query); a picked-up item is dropped from the index. Several items overlapping at once are picked up
  in ascending id order (was pool order).

### D40: S30 cleanup and content-validation choices · **Proposed** · S30, D22, D26, D30, D33, D37
- **Removed item keys fail the parse.** `healAmount` and `interactionId` (deprecated in S22) are no longer read; an
  item that still has either is a parse error naming the key (`ItemMetadata::fromJson`), so old content can't load
  and silently lose its effect. *Alternative:* ignore unknown keys. Rejected: the item would do nothing, with no log.
- **`tbd/` is gone.** `HealthComponent` → `game/ecs/health/`, `LifetimeComponent` + `LifetimeSystem` →
  `game/ecs/lifetime/`: one folder per component area, like `inventory/`. Both stay in the `ecs` layer, so
  `check_layers` needs no change.
- **`GameSession::world()` has a const overload.** Game code outside the session reads the world through it
  (`GameplayState::Render` takes a `const Registry&`). The non-const overload stays for tests, which set up and
  inspect entities through it; that is a convention, not enforced by the type.
- **`ComponentAssetRepository` is built only from parsed entries.** Its JSON-section constructors (from before
  `AssetDatabase::finalize` parsed and validated sections) are deleted; tests build an empty repository from an empty
  map.
- **Content references must stay in the asset root and name a file** (S30b). `IAssetResolver::check` rejects a
  reference whose resolved path leaves the root (`..` out of it, an absolute path elsewhere) or names no file;
  `resolveChecked` throws it for parsers. The `Render`, `Animation` and `PmdAnimation` parsers resolve their textures
  through it, so a bad texture is a `file:id: Section: texture ...` content error and `finalize` fails; the manifest
  loader uses `check` too. It runs in the parse phase, not in the validators, because that is where references become
  paths. An empty root (unit tests that never touch files) checks nothing. Fonts and the tile sheet are manifest
  entries, already checked. `ResourceCache` keeps its placeholder + one ERROR (D33) for references built in code.
- **Maps are linked at startup** (S30b). `session/MapLinks::checkAll` parses every map the manifest lists, checks
  that the file's `id` is the listed id, and reports every tile render id, archetype, `species<id>` archetype, item id
  and `interaction` override that `MapSpawner` would log and skip, in one `AssetLoadException` ("MapLinks: N content
  errors"). `PokemonGame::CreateInitialState` calls it: the first hook with a finalized database, after the window is
  created. `MapSpawner` keeps its guards (D26) for maps built in code. *Alternatives:* a map section in the
  `AssetDatabase` (maps aren't metadata sections and the engine can't know game references), or an `IGame` hook after
  `finalize` (engine API for one caller). Unknown tile ids are reported once per id with a count.
- **`docs/01_architecture` describes the current code, with no change notes** (S30c). One page per module of the current
  layers, each with a class diagram and a flowchart or sequence diagram whose types all exist in the code. A step
  that makes a page wrong rewrites that part of the page instead of adding a "Changed in SNN" note. ARCHITECTURE.md
  stays the design document and marks what isn't implemented. `ECS_ARCHITECTURE.md` and `RESOURCE_MANAGEMENT.md` are
  folded into `docs/01_architecture` and deleted; `README.md` is the entry point (owner).

## Asset format (plan: docs/04_assets/PLAN.md)

### D41: Entities are prefabs, maps are scenes · **Accepted** (owner, 2026-12-15) · A02, A08
- A prefab is a set of registered components. A scene is tile layers and one list of prefab instances with component
  overrides. Everything shared (sheets, tilesets, animation sets, items, interactions) is a resource referred to by id.
  Format: [docs/04_assets/FORMAT.md](../04_assets/FORMAT.md).
- It replaces archetypes, the `Render`/`Collision`/`Animation`/`PmdAnimation` sections and the three map lists.
- The engine isn't restarted: only the content model and its loaders are replaced, beside the old path until A09.
- *A09:* the old path is deleted. `AssetDatabase` keeps `registerSection` and `loadFile` for Flappy's tuning file. File-level
  `defaults` and sections at the root of a file are gone with their last users.
- *A09:* the tests that compared old with new are deleted with the old loaders, and so are the fixture copies of the
  shipped content (owner, 2026-12-15). `ShippedContentTests` loads `assets/` itself and checks a few values. No other test
  reads `assets/`. *Alternative:* keep the copies with constants. Rejected: nothing would notice when they stop matching.
- *A09:* old content moved to `archive/assets/` (owner, 2026-12-15), with `steam_caves.json`, which is still in the old map
  format. Its tiles and objects are defined in the archived metadata, and its images are in `assets/textures/tiles/`.

### D42: Asset files are found by folder · **Accepted** (owner, 2026-12-15) · A06, D30
- D30 (accepted) says the manifest lists every file and an unlisted file is never read. With one file per asset, that
  list would have to change with every new prop.
- Files are found by folder and suffix, and names that start with `_` are skipped. This reverses that part of D30.
  Cost: a broken file anywhere in `assets/` stops startup, listed or not.
- *Alternative:* keep the list. Rejected: adding an asset is then always two edits, and a forgotten line looks like a missing file.
- *A06:* `registerFiles` takes a validator like `registerSection`, so files and sections can refer to each other. `read`
  also gets the id, which an interaction needs as its name and an item as its default name.
- *A06:* errors of these files are `<file>: <path>: <message>` from the validator too (`steps[1].item: unknown Item 'x'`).
- *A06:* items or interactions left in a metadata file are an error. Skipping them, as for an unregistered section, would
  lose content without a message.
- *A06:* `copy_assets` deletes the build's copy of `assets/` before copying. Otherwise a deleted or renamed file would stay
  there and still be loaded.
- *A06:* `TypeRegistry` reads and checks whole lists (`parseList`, `validateList`), which the nested step lists of A11
  (D46) can use. The special message for `healAmount` and `interactionId` (D40) is gone: they are unknown keys now.
- *A08b:* `game.json` replaces `manifest.json`. It has only `startScene`, `player` and `fonts`, and its struct is still
  called `ContentManifest`. No metadata file is loaded any more.
- *A08b:* content errors come in three stages (owner, 2026-12-15): resources, prefabs, then scenes and the ids in
  `game.json`. Each stage lists all of its errors. *Alternative:* one list. Rejected: a broken prefab would cause false
  errors in every scene that places it.

### D43: Units · **Proposed** · A03, A04, A05, A08
- Entity positions are in tiles. Frames, colliders and sort offsets are in pixels of the source image, scaled by
  `pixelsPerTile`, which belongs to the image and not to each object.
- *Alternative:* world pixels everywhere. Rejected: every file then depends on `GameConfig::tileSize`, which is how
  `steam_caves.json` ended up on a different grid.
- *A03:* a `Sheet` stores its scale, from `AssetDatabase::tileSize()`. `sprite.sortOffset` and a `collider` in pixels are
  also multiplied by `sprite.scale`. `collider.unit` is `pixels` (default) or `tiles`.
- *A03:* a collider must have a size above 0. A 0×0 one only ever existed to sort by, and blocked at one point.
- *A04:* an `AnimationSet` stores its scale like a `Sheet`. When an entity has an `animation`, the scale of its sprite,
  sort offset and collider is the set's, even if the sprite also names a sheet. A prop can then be extended into an
  animated one without removing its sheet.
- *A04:* both layouts are stored the same way (a grid with the first frame of each direction), so there is one frame
  lookup. All directions of a clip have the same number of frames. A direction without a strip plays `down`; the old fox
  froze on the first frame of `down` there.
- *A04:* a `copy` can't name another copy, which also rules out cycles.
- *A09:* the draw depth is the position plus `sortOffset`; the collider rule is gone (owner, 2026-12-15). No prefab ever
  used it, because `sortOffset` defaults to 0 and was always set.
- *A05:* `Tileset` and `TerrainType` are the game's, because ARCHITECTURE rules out a tilemap module in the engine. The
  engine only draws a rectangle of a texture at a grid cell.
- *A05:* a cell gets the strongest terrain of its layers: wall, then water, then ground. So a bridge over water isn't
  walkable yet; that needs a way to say that one layer overrides another.
- *A05:* `Map::addLayer` returns every bad cell and changes nothing on an error, so the scene loader (A08) can list them.
- *A05:* until A08b a map's old tile names become one tileset, with the image and scale of its first tile. A tile with
  another image or scale is an ERROR and stays blank. Before, it was drawn from the wrong image.
- *A05:* the manifest's `tileSheet` is gone with `EngineConfig::tileSheetPath`, its only reader. The image comes from the
  tiles' `Render` entries. One that exists but can't be decoded is now a placeholder and an ERROR when the map is first
  drawn, like every other texture, instead of a startup failure. A missing one still fails the load.

### D44: Scene and placement ids · **Proposed** · A08, D23, D26, D31
- Scene ids are strings from the file path (`route_1`). This replaces the `MapId` type set aside in S30.
- A placed entity may have an `id`, and must have one when it is interactable. One-shot completion is keyed
  `<scene>/<id>`, which replaces `<map>/<list>/<index>` from D31 and can be saved.
- *A08a:* an entity's `id` can't contain `/`. Scene ids can, so `town` + `house/door` and `town/house` + `door` would
  otherwise share a key.
- *A08a:* the scene loader is in `session/`, not in `world/` like `MapParser`: it needs the game's component definitions
  to know which entities are interactable.
- *A08a:* a `Scene` is compiled once, with its `Map` built and its overrides merged, and is played on a copy of the map.
  Entering a scene parses nothing and can't fail, so `SceneSpawner` has no "log and skip" guards like `MapSpawner`.
- *A08b:* map 1 is `route_1` and map 2 is `viridian_forest` (owner, 2026-12-15).
- *A08b:* the session and `requestMapChange` take a scene id and a spawn's name, `default` if left out (owner,
  2026-12-15), instead of a position in pixels. That is what a warp says (A10). An unknown one throws, as an unknown map
  id did (D23). `kFallbackSpawn` is gone: every scene has a `default` spawn.
- *A08b:* `SceneLibrary` replaces `MapCatalog`. `SessionContent` keeps it together with the `PrefabLibrary` it was parsed
  with and the player's compiled prefab, so the two can't be mixed up. `PokemonGame` owns it.
- *A08b:* a converted entity's `id` is its prefab's name and a number (`tree_medium_2`). Every one has an id, not only the
  interactable ones.
- *A08a:* a spawn outside the scene is an error. An entity outside it is allowed, e.g. a tree that hangs over the edge.

### D45: `ComponentRegistry` · **Proposed** · A01, A02, A07, D29
- The engine owns `ComponentRegistry` and `PrefabLibrary` and registers its own components. The game registers its own in
  `ecs/`, and `app/` connects them. A component's check and its spawn function are registered together, so
  `ArchetypeFields.h`, which exists only to keep the two apart (D29), goes away.
- What a file says (`CreatureDef`, with a level range) and the ECS component (`WildSpawnComponent`, with a level) are
  separate types. Runtime state can't be authored.
- Overrides follow JSON Merge Patch (RFC 7396), which the vendored JSON library implements.
- *A01:* every component has its own definition type, because `SpawnContext::def<TDef>()` finds a component by it. Reusing
  one asserts, like a duplicate name. Spawn functions run in registration order, whatever the order in the file.
- *A01:* `JsonReader` doesn't convert: `1.5` isn't an integer and `true` isn't a number (the JSON library accepts both).
  An integer is a valid float. A component with a read error isn't checked, so placeholder values cause no extra errors.
- *A02:* `PrefabLibrary::load` returns the library or the list of all errors, so a library with a broken prefab never exists
  and A08 can join the lists of every kind. A problem inherited through `extends` is listed for the parent only.
- *A02:* `template` isn't inherited. A template can't be spawned by id, only extended or compiled with a scene's override.
- *A03:* resources stay in `AssetDatabase`: `registerFiles<T>` adds a kind with one file per asset beside the old sections,
  with the same lookups. `ComponentCheck::require<T>` checks a reference, so the database must be finalized before prefabs
  are loaded.
- *A04:* `AnimationSystem` looks in the `AnimationSet`s first. If the entity's clip set is one, the game's resolver and the
  old packed strips aren't asked, so a missing clip is never filled from the old path.
- *A09:* `AnimationSystem` has no `ClipResolver`: clips come only from `AnimationSet`s. Its guards against durations of 0
  and clips without frames (S03, kept by D28 for other clip sources) are gone too (owner, 2026-12-15), because the set's
  reader rejects both. The reader now also rejects a copy whose `speed` is so high that its frames would last 0 s.
- *A02:* the library is given world pixels. The scene loader (A08) converts tiles (D43).
- *A07:* the prefabs written in A07 (player, wild base, Bulbasaur, Charmander, fox, pickup) are test fixtures in
  `tests/game/fixtures/creatures/`. The game loads every sheet and animation set it finds under `assets/`, so putting
  them there would already switch content over. A08b moves them.
- *A07:* the speeds and the player's health are in those prefabs, but `GameConfig::playerSpeed`,
  `playerSprintMultiplier`, `wildPokemonSpeed` and `makePlayer`'s `maxHP` stay while the old path reads them. A08b
  removes them.
- *A07:* `movement` and `wander` each add velocity, direction and movement state, so a file never names those. An entity
  with neither has no direction, and `AnimationSystem` treats that as down.
- *A07:* `interactable` without a `collider` is an error, because `InteractionSystem` finds its target by the collider.
  `worldItem` without one is allowed: its box is then one tile, as before.
- *A08b:* the speeds are gone from `GameConfig`. `makePlayer` and `makeWildPokemon` still take them, and `maxHP`, as
  arguments: only the tests that compare old and new call them, until A09.

### D46: Branches are nested step lists · **Accepted** (owner, 2026-12-15) · A11, D6, D31
- `choice` and `if` contain their step lists. The director runs a stack of lists.
- *Alternatives:* labels and jumps, or a separate interaction file per branch. Rejected: both scatter one
  conversation, and completion (D6) would have to be tracked across files.
- *A11, the stack:* frames of `(const StepList*, next)`. A step that branches calls `StepContext::enter(list)` (`if`,
  while its handler runs) or calls back through `enterOnDone()` (`choice`, once an option is picked). When the step
  ends, the director advances past it and then pushes the list, so a popped list resumes its parent at the right step.
  Callbacks are matched by a serial number per begun step, which replaces the run and step index of D31. The lists are
  asset data, which never moves after `finalize()`.
- *A11, parsing:* `TypeRegistry::addNested` gives a type's parser and validator the registry that reads it, so
  branches use the same step types, a test's included, and errors show the nesting (`steps[0].options[1].steps[0]`).
  Existing parsers are unchanged.
- *A11, the owner's choices:*
  - The choice is `ChoiceState`: the question in the dialogue box, 2 to 4 options in a list above it. Up/Down wrap,
    E or Enter picks, Escape picks the last option. `IInteractionPresenter::showChoice(text, labels, onChosen)`.
  - `if` has one condition, `hasItem {item, quantity = 1}`, written into its parser. A registry of conditions waits for
    a second kind. `then` needs a step; `else` is optional.
  - `take_item` is all or nothing (`InventoryService::take`, error `NotEnough`): too few takes nothing, logs a warning
    and the script goes on. No `ItemTaken` event: nothing would listen.
  - A one-shot script counts as done whichever branch it took (D6 unchanged). An offer the player may decline is
    `"repeatable": true`.
  - The trade of FORMAT §8.5 is `trades/potion_for_pokeball`, on the fox `trader_fox` in `viridian_forest`.

### D47: `flappy` is merged before A01 · **Accepted** (owner, 2026-12-15) · A01, A05
- Merged into `refactor/target-architecture` after the plan commit (369a0f0), so every step builds a second game on the
  engine. Flappy uses `AssetDatabase` sections and clears `EngineConfig::tileSheetPath`, which A05 removes.
- *Alternative:* merge after A09. Rejected: A05 and A06 would conflict with Flappy's engine change and have to be adapted later.

### D48: Warps and touch triggers · **Accepted** (owner, 2026-12-15) · A10, D23, D31, D39, D44, D45
- **The enter rule.** A warp or a `touch` interactable fires when the player's box starts to overlap its collider, and
  again only after the player has left it. Its component keeps a `TriggerContact` that starts unarmed and is armed in the
  first fixed step that sees the player outside. Every entity is new after a scene change, so a player who arrives on a
  trigger has to step off it first, with no session state. Each kind keeps its own state, so one entity can be both.
  Only the player triggers them. *Alternative:* a set of entered ids in the session. Rejected: every id dies on a scene
  change, so "arrived inside" would need special handling anyway.
- **While a script runs** (owner): an entered warp or touch trigger is ignored, and the player has to leave and come
  back. A warp therefore never aborts a script. `WarpSystem` gets `InteractionDirector::isRunning()` from the schedule as
  an input; a touch request is dropped by the director, as a press is. *Alternative:* fire once the script ends. Rejected:
  it needs a queue that remembers the missed entry.
- **`spawn` defaults to `"default"`** (owner), as in `requestMapChange` (D44). `scene` is required.
- **E doesn't start a `touch` interactable** (owner): `InteractionSystem::Update` considers `press` ones only.
- **A solid collider on a warp or a touch trigger is a load error** (owner), and so is a missing one, as for
  `interactable` (D45). To see the collider, `ComponentRegistry` now parses every component of an entity before the first
  check, and `ComponentCheck::def<TDef>()` finds another component's definition, as `SpawnContext::def` does. Errors keep
  their order: component by component, in registration order.
- **A warp's target is checked in `SessionContent::load`** (owner), after the scenes load and in the same "Scenes" list:
  a component check sees the asset database, not the scenes. It reads `WarpDef` from each `Scene::Entity`'s compiled
  definitions; entities are in file order, so errors read `<scene file>: entities[<i>].components.warp.scene`. Only
  placed warps are checked. `SceneLibrary` gained `forEach`; the scene parser, spawner and prefab library are unchanged
  (the plan's "done when").
- **Requests go through a function** (owner): `MapChangeFn` in `SessionContext`, bound by `GameSession` to
  `requestMapChange`, as `ItemGrantFn` is (D14), because `ecs/` may not include `session/`. The change still applies at
  the end of the tick (D23).
- **Schedule:** `Warp` after `ItemPickup` (every move of the step is done), `TouchDetect` after `InteractionDetect`, so a
  press and an entry in one step start the press. Of several triggers entered in one step, the lowest entity id fires.
  Neither system uses the spatial index: it visits every trigger, because a trigger is armed by *not* overlapping.
- **An entity with a warp and a `touch` interactable** is allowed: the warp runs first, and the script's request then
  reaches the director after the scene change with a dead actor, so it is ignored.
- **Content** (owner): `prefabs/triggers/warp` is a template, one tile, not solid, no picture. `route_1`'s warp is at
  the end of the path on the left edge, `viridian_forest`'s at the end of the path on the bottom edge. Each scene has an
  arrival spawn beside the warp that leads back (`from_viridian_forest`, `from_route_1`), not on it.

### D49: Scenes are painted in Tiled · **Accepted** (owner, 2026-12-15) · A12, D42, D43, D44
- `scripts/import_tiled.py` turns `maps/<id>.tmj` into `assets/scenes/<id>.scene.json`. From A12 the Tiled maps are the
  source of both shipped scenes; the scene files are generated and the README says not to edit them. `--check` fails
  if a scene differs from its map. It isn't run by ctest, so building and testing still need no Python.
- **`maps/` is at the root, not in `assets/`** (owner): `assets/` is copied into every build, and the Tiled files don't
  ship. Tilesets for Tiled are `maps/tilesets/<id>.tsj`, whose file name is the scene tileset's id; the image is the
  one in `assets/textures/tiles/`.
- **Both maps moved** (owner), so there is one way to edit a map. The first `.tmj` files were written by a one-off
  script from the scenes (not kept); the importer gives back the same data (one line is formatted differently).
- **What a map may hold** (owner): tile layers (one tileset each), point objects in the object layer `spawns`, and point
  objects in other object layers as entities: class → prefab, name → id, custom properties → overrides. Map tiles are
  256 px, the images' own size, so positions are pixels / 256 (every shipped position is a multiple of 1/256 tile).
  The map's only property is `name`. Everything else Tiled can express and the scene can't is an error, all listed
  together, and nothing is written.
- **Overrides are dotted property names** (owner): `warp.scene` = `"route_1"`. Numbers and booleans keep their Tiled
  type. A string starting with `[` or `{`, or exactly `null`, is JSON (`creature.level` = `[3, 5]`); the last two
  were added to the owner's choice because a scene can add a component with `{}` and remove one with `null`. No
  override today is free text, so a text value starting with `[` isn't expected. *Alternative:* one `components`
  property holding JSON. Rejected: worse to edit in Tiled.
- **Entities are dots in Tiled**, not pictures. Showing the art would need a Tiled tileset per prop image.
- The importer knows nothing about prefabs or components. The game's loader checks those at start, as for a
  hand-written scene.

## Battle system (plan: docs/05_battle/PLAN.md)

### D50: A battle is a session mode in the world, not a screen state · **Proposed**, its *Alternative* superseded by D179 · B06, B07
- The battle runs on the map with the normal camera, sprites and collision. `BattleDirector` (domain) is owned by
  `GameSession` by value, like `InteractionDirector`, and "in battle" means "the director is running". Health bars are
  drawn by `GameplayState` for entities with a `CombatantComponent`.
- *Alternative:* a `BattleState` (`IGameState`) pushed above gameplay. Rejected: an overlay freezes the session below it
  (the dash, the AI and the bars need it running), and overlays may not hold `Registry&` (ARCHITECTURE §7.2). A state
  that doesn't block updates would need its own access to the session's registry anyway.
- Pause and inventory stay overlays and freeze the battle with the session. A battle runs inside its script's `battle`
  step, so the director is running and warps, touch and proximity entries are ignored for its length (D48).

### D51: Hits are a buffer; only `BattleDirector` changes HP in a battle · **Proposed** · B08, B09
- Motion systems (ecs, pure) append `MoveHit{attacker, target, move}` to a `std::vector<MoveHit>` owned by the session
  and passed in; `BattleDirector::resolveHits` drains it in the same fixed step (`BattleResolve` right after
  `MoveMotion`). It computes damage (`DamageCalc`, pure), changes `HealthComponent` and publishes the facts
  `CombatantDamaged`, `CombatantFainted`, `BattleEnded`.
- *Alternative:* a `MoveHit` event on the bus. Rejected: the bus is dispatched at frame end, so the damage would land a
  frame late, and a hit is an intermediate result, not a fact. *Alternative:* an `std::function` in `SessionContext`
  (as `ItemGrantFn`). Rejected: damage would apply in the middle of the motion loop, while it walks the dashes.
- The heal item effect keeps writing `HealthComponent` too (PROGRESS issue).

### D52: Moves are data; motion is a registered type · **Proposed** · B03, B09
- `moves/<id>.move.json` holds name, type, category, power, cooldown and a typed `motion`, read by `MotionRegistry`
  (a `TypeRegistry<MoveMotion>`, D31). `MoveRunner` (domain) starts a motion by C++ type, as `StepHandlers` runs steps.
  B03/B09 add `dash` only; special attacks add `projectile` the same way, with no change to the director.
- The damage side reads only `category` (physical → Attack/Defense, special → Sp. Attack/Sp. Defense), `type` and
  `power`, so how a move looks and how much it hurts stay independent.
- **Tackle** dashes from the user's position along `normalize(aim − centre)`. The out leg is swept in sub-steps of at most
  half the box's smallest side; it stops at the first opposing combatant it touches (snapped to contact, one hit), at a
  wall (`INavigationQuery`), or at `range`; the way back ends exactly at the origin. While dashing, `MovementSystem`
  leaves the entity alone.

### D53: Several interactions in reach are picked from a menu; `proximity` is a trigger · **Proposed** · B04, B05
- `interactable` keeps its shorthand and gains `name` and `options`, each option with its own interaction, label and
  trigger. `InteractionRequested` carries every candidate (nearest entity first, then option order); the director
  drops completed one-shots and shows `showChoice` only when two or more are left, with `Cancel` last. While the menu
  is up the director counts as running. At most 3 candidates + Cancel (ChoiceState's 2–4 options).
- The choice stays in the director (domain) because only it knows which one-shots are completed; the ecs system can't
  see `InteractionFlags`.
- `trigger: "proximity"` with `radius` (tiles) fires on entering the collider inflated by the radius, with the A10 enter
  rule (D48): unarmed at spawn, ignored while a script runs. The collider may be solid.

### D54: Battle outcomes and the opponent · **Accepted** (owner, 2026-12-15) · B06, B11, D56
The battle is 1 player creature vs the interaction's target. `Won` destroys a wild
opponent (and the one-shot `battle` interaction is completed, so a non-wild opponent isn't fought again); `Lost`
restores the player's HP to max where they stand; `Fled` when the player is more than 6 tiles from the opponent
(`GameConfig::battle.fleeDistance`). The opponent (`BattleAISystem`) walks towards the player, tackles in range on its
cooldown + 0–0.5 s jitter from `Random`.

### D55: Attacks are keys 1–4 aimed at the mouse · **Accepted** (owner, 2026-12-15), its keys superseded by D233 · B01, B10, D35
- **Keys 1–4 use move slots 1–4** (owner): a creature has up to four moves, so each key is one slot. Slot 1 is Tackle for
  now. Each key is bound (Press) to an `AttackCommand(slot)`, an `ICommand<GameplayIntent>` like the other gameplay
  commands, which sets `attackRequested` and `attackSlot`. Which move a slot holds is data (`MovesetComponent`, from the
  species or `creature.moves`); which key fires a slot is a binding (D35). Either can be swapped without the other. A
  slot without a move does nothing. *Alternative:* left click for one attack. Rejected by the owner: it doesn't scale to
  several moves.
- **The aim is the mouse.** `InputManager::WindowSize()` keeps the last `Resized` size, seeded by `Application` with the
  size it created the window with; a zero side (a minimized window) is ignored. `windowToWorld(pixel, windowSize,
  CameraView)` is a pure engine function in `CameraView.h` that matches `SFMLRenderer::beginWorldView`: the world view
  fills the window and stretches on resize, with no letterbox. If the backend ever letterboxes, the function gains the
  viewport rectangle. `GameplayState` keeps the camera view of its last `Render` and fills `PlayerControlComponent::aim`
  in `Update`: one frame of lag, no render access in Update.
- **No mouse buttons in the engine yet** (B01): nothing uses them. They come with the first feature that does.
- The player's entity becomes a creature (`creature: {"species": "politoed"}`), so both sides use the same stats,
  moves and damage code (Q3).

### D56: Open questions for the battle plan · **Accepted** (owner, 2026-12-15) · B02, B04, B06, B10
The owner took the recommended answer of Q1–Q4, and changed Q5.
- **Q1 (B06) Movement during a battle:** real-time. The player walks freely and attacks on a cooldown.
- **Q2 (B06) Outcomes:** as in D54: a wild loser is removed, a player loss restores HP to max where they stand, the player
  flees beyond 6 tiles.
- **Q3 (B02) The player is Politoed** at level 5, with max HP from its species' stats (no `health: 100` override).
- **Q4 (B04) Menu labels:** `"<entity name>: <option label>"`, Cancel last, at most 3 candidates.
- **Q5 (B10) Attack input:** the number keys 1–4, one per move slot, aimed at the mouse; Tackle on 1; rebindable
  commands (D55).

### D57: The debug battle (F6) is a Debug-only `GameSession` command · **Done, removed in B12** · B07, B12
- B07 needs a battle on screen before content starts one (B12). `GameSession::startDebugBattle()`, compiled only under
  `ENGINE_DEBUG`, picks the nearest live entity with `CreatureComponent` + `HealthComponent` other than the player and
  calls `battles_.start({player, it}, {})`. F6 → `DebugBattleCommand` → `GameplayIntent::debugBattle`, acted on in
  `GameplayState::Update`, the same path as F5. All of it is removed in B12.
- `GameSession` keeps exposing only `battles() const`: no mutable director accessor and no test-only API in Release.
- The battle runs outside a script, so `InteractionDirector::isRunning()` is false and warps, touch and proximity entries
  are not blocked while it runs (D48). Accepted for a debug binding: a warp ends it as `Aborted` through `MapLoaded`.
- *Alternative:* a mutable `battles()` for `GameplayState`. Rejected: state/ would then start battles in Release too.

### D58: The health bars' look is content; where a bar sits is per prefab · **Accepted** (owner, 2026-12-15) · B07, D54
- **The look is in `game.json`** (owner): an optional `healthBar` section (`size`, `border`, `margin`, `easeRate`,
  `highAbove`, `midAbove`, `colors`), each key optional. `ContentManifestLoader` reads it into
  `ContentManifest::healthBar` (a `HealthBarConfig`); `PokemonGame` copies it into `GameConfig::battle.healthBar`, so
  systems and the renderer still read `GameConfig`. The `HealthBarConfig` defaults are the fallback for a key left out,
  and the shipped `game.json` lists every key. This narrows D54's "battle tuning is in `GameConfig`" for presentation;
  `fleeDistance` stays in code.
- **Where a bar sits is per prefab** (owner): the `healthBar` component's `offset`, image px above the position (up
  positive), adds `HealthBarAnchorComponent`; the renderer scales it by the sprite's render scale. PMD frames have
  empty space above the creature and differ in height per clip, so the frame's top put the bar too high and made it
  jump between idle and walk. Without the component the bar keeps the frame's top.
- *Alternative:* measure the opaque top of each frame at load. Rejected: per-frame image work for a value an author
  sets once, and the bar would still bob with the animation.

### D59: The player's attack goes through `CombatIntent`; the aim marker's look is content · **Proposed** · B10, D55, D58
- **One path for both sides.** `BattleCommands` copies the player's attack press (`attackRequested`, `attackSlot`,
  `aim`) into the player's `CombatantComponent::intent`; `BattleDirector::update` then uses every combatant's intent
  with `useMove`, the opponent's too once B11's AI sets it. Outside a battle the player has no `CombatantComponent`
  and the press is dropped. *Alternative:* call `useMove(player, slot, aim)` directly in `BattleCommands`. Rejected:
  B11 would add a second route for the opponent, and the director could not order moves against its own checks.
- **The order inside `update`:** cooldowns, end checks, then intents. A move is ready in the step its cooldown reaches 0
  (Tackle's 0.8 s is 48 steps), and no move starts in the step the battle ends.
- **A press is tried once.** The intent is cleared before `useMove`; a refusal (on cooldown, mid-dash, an empty slot)
  is `LOG_TRACE`d and dropped, never retried in a later step, so a key pressed early does not fire by itself later.
- **A press keeps its aim.** `GameSession::tick` copies `aim` and `attackSlot` only with a press, so the aim is where the
  mouse was when the key went down, even if the press waits for the next fixed step. Two presses before a step: the
  last wins.
- **The marker's look is in `game.json`** (`aimMarker`: `size`, `color`, each optional), read like `healthBar` (D58)
  into `ContentManifest::aimMarker` and copied into `GameConfig::battle.aimMarker`. `AimMarkerRenderer` draws it
  centred on the mouse, through the frame's own camera view (no lag on screen); `GameplayState::Update` computes the
  attack's aim with the last frame's view (ARCHITECTURE §9).

### D60: The camera ignores the dash; Tackle reaches 1 tile · **Accepted** (owner, 2026-12-15) · B10, D52
- **The camera stays put during a dash** (owner): the `Camera` entry follows `DashComponent::origin` while the player
  has one, so the view doesn't lurch out and back with each Tackle. Walking moves it as before.
- **Tackle's dash range is 1 tile** (owner), in `moves/tackle.move.json`. The test fixture's Tackle keeps 3 tiles, so
  the B09 motion tests are unchanged. B11's AI must close to within this range to hit.

### D61: The battle AI's reach, movement and jitter · **Proposed** · B11, D54, D59, D60
- **The reach comes from the director.** `BattleDirector::start` fills the opponent's `BattleAIComponent`:
  `preferredRange` is the slot-0 move's `DashMotion::range` × `GameConfig::tileSize` (world px), and `speed` is its
  `WanderAIComponent::wanderSpeed`. `BattleAISystem::update(registry, player, random, dt)` then reads no content and
  has the plan's signature. A slot 0 with no move, or a motion that isn't a dash, gives 0: that opponent stands still
  and never attacks (logged once at start, DEBUG). Only the dash exists; a new motion adds its reach here.
  *Alternative:* the system looks the move up itself. Rejected: it would need the `AssetDatabase` and the tile size.
- **"In reach" is a sweep, not a distance.** The dash aims from the box centre and stops at the first contact, so the AI
  sweeps its own box from where it stands towards the player's box centre by `REACH_FRACTION` (0.9) of the reach
  (`MoveMotionSystem::sweepEntry`, the dash's own test). If that touches the player's box, a dash started there reaches
  it; the 10 % is a margin for a player stepping back during the dash. A centre-to-centre distance would ignore the
  boxes: with Tackle's 1 tile (D60) and solid boxes, the AI would have to walk into the player to be "in range".
- **The AI walks through `AIMovement`.** It writes the opponent's velocity (towards the player's box centre at
  `speed`) and `MovementState` (`Walking`, `Idle` in reach, so the walk clip plays); `AIMovement` moves every
  `WanderAIComponent` entity and also any `BattleAIComponent` entity without one, so an opponent need not be a
  wanderer. It doesn't touch a dashing opponent. The end of a battle stops the opponent (velocity 0, Idle); a wander
  AI takes over from its kept state.
- **Cooldown + jitter.** The jitter is drawn when the AI attacks: `thinkTimer = random.range(0, 500) / 1000.f` (0–0.5 s
  in whole ms; `Random` has only integer draws). It counts down only while the combatant's cooldown is 0, so the wait
  between attacks is the move's cooldown + the jitter. The first attack in reach is at once (no draw before it). A
  refused intent (D59: dropped, not retried) is set again when the next jitter runs out. Randomness comes only from
  the `Random` passed in, and only at an attack, so a seed gives the same battle.
- **A dash into a solid target stops a hair short if it must.** `MoveMotionSystem` places a dasher exactly at contact
  and checks that spot with `INavigationQuery`. The player is solid, and an AI dashing from fractional positions can
  have its contact point rounded a hair into the player's box, which then blocks it: no hit. If the exact spot isn't
  free, the dash tries 0.01 px short of it along `dir` and hits from there. The exact spot is still tried first, so
  the B09 contact positions are unchanged.

### D62: The shipped battles are two shared scripts · **Proposed** · B12, D53, D54, D57
- **Shared, not per creature.** `interactions/wild_battle` (the battle, with a dialogue line for `won`, `lost` and
  `fled`) and `interactions/wild_ambush` (a line, then the same battle) name no creature: "The wild Pokemon fainted!".
  Any wild creature can use them. A line per species would be one script per creature for a word of difference.
- **Both are `repeatable`.** Completion is per target (D6): a one-shot battle the player fled or lost could never be
  fought again. A won battle can't repeat anyway, because the wild opponent is destroyed (D54).
- **The Bulbasaur of `route_1`** has `name: "Bulbasaur"` and the options `Battle` (`wild_battle`) and `Talk`
  (`route1/wild_gift`, its old gift), both on a press: the pick menu shows both, and once the one-shot gift is taken,
  a press starts the battle at once (D53).
- **The Charmander of `viridian_forest`** (new, level 3–5, at tile (7.5, 3.5), between the arrival from `route_1` and
  the fox) runs `wild_ambush` on a `proximity` trigger with a radius of 1.5 tiles. Its zone (its box grown by 192 px)
  ends about 40 px right of and above the player's box at the arrival spawn `from_route_1`, so arriving doesn't put
  the player inside it; walking towards the fox does. (At tile (7, 4) the arrival spawn was inside the zone, and the
  ambush would have fired on the first step out of it and back.)
- **F6 is gone** (D57): `GameSession::startDebugBattle`, `DebugBattleCommand` and `GameplayIntent::debugBattle` are
  deleted; the one test that used it starts its battle through the fixture's script instead.

### D63: A Pokemon is its downloaded sprite folder plus a species file · **Accepted** (owner, 2026-12-16) · D42, D43, D58
- **Layout** (owner): a PMD sprite folder goes unchanged into `assets/textures/pokemon/<id>/`; the folder name is the
  id of its animation set, its prefab `pokemon/<id>` and its species. Content kinds keep their own folders (D42).
  *Alternatives:* the game reading AnimData.xml at startup (rejected: an XML reader in C++ and pixel reads at load,
  errors at startup instead of import); one folder per Pokemon with sprites, species and prefab (rejected: breaks D42).
- **One script, `scripts/import_pokemon.py`**, writes `animations/<id>.anim.json` and `prefabs/pokemon/<id>.prefab.json`
  for every folder and owns both: they are regenerated, never edited; `--check` reports drift like `import_tiled.py`.
  It replaces `import_pmd_animation.py`. Every set gets `run` (walk at speed 2), so any Pokemon can be the player.
- **Placement from the art**, in image px from the bottom centre of the first `Idle` frame facing down: `sortOffset`
  is the shadow's centre (`Idle-Shadow.png`'s white pixel), the collider is the shadow ring of the folder's
  `ShadowSize` (green, red, blue), the health bar offset is the highest opaque pixel of any `Idle` frame. This replaces
  values tuned by eye; Bulbasaur's changed by a few pixels.
- **Species** (owner): the script writes a stub (`normal`, base stats 50, Tackle) only when the file is missing and
  never changes one; types and stats are filled in by hand. Generated wild prefabs live in `prefabs/pokemon/`, apart
  from the hand-written `prefabs/creatures/` (`wild_base`, the sheet-frame Charmander), so the script can't overwrite
  hand work. The player's prefab stays hand-written.

### D64: A form is the art part of a Pokemon, generated as `prefabs/forms/<id>` · **Proposed** · E01, E02, E08, D63
`import_pokemon.py` writes, for every sprite folder, a prefab with only the components that come from the art
(`sprite`, `animation`, `collider`, `healthBar`). Evolution spawns the new form's defs onto the existing entity
(`SpawnContext::add` replaces), and the player's prefab extends its starter's form, so no look is hand-tuned.
`pokemon/<id>` keeps extending `creatures/wild_base` and repeats the four components (both generated together).
*Alternatives:* reading the look out of `pokemon/<id>` at runtime (rejected: its defs can't be split from `wander` and
`wild`); appearance fields in the species file (rejected: species are hand data, the look is generated).

### D65: Experience follows the classic formulas · **Proposed** · E03, E05
Total exp per level from four growth curves (fast, medium fast, medium slow, slow); a win gives
`baseExp · level / 7` of the opponent, times `GameConfig::experience.scale`. Only wins against wild Pokemon count.
`BattleEnded` carries the opponent's species, level and wildness, read by `BattleDirector::finish` before it destroys
a defeated wild opponent (changed in E05: recording them at `BattleStarted` would miss a battle that starts and ends
before the queued event is delivered). The curves are in `ecs/battle/Experience.h`, beside `CreatureStats`, because
the `creature` spawn (ecs) needs them and ecs can't include domain.

### D66: `HealthService` is the one writer of HP · **Proposed** · E04
Progression is the third writer of `HealthComponent` (after item heals and battle damage), the threshold the battle
plan set for a service. Spawn and carry-over still create it.

### D67: The white flash is a generic engine sprite property drawn with a shader · **Proposed** · E07, E09
*Since wild_pokemon WP09 the colour is a property too, `flashColor`, white by default (D228).*
`SpriteDraw::flash` (0–1) mixes the texel colour towards white, alpha kept, in one fragment shader built into
`SFMLRenderer`. Without shader support the sprite is drawn plain (one WARN).
*Alternatives:* a CPU-made white silhouette texture per texture drawn over the sprite with alpha (rejected: a second
texture per sheet for one effect; kept as the fallback if a target machine has no shaders).

### D68: `game.json` `experience.scale` tunes the pace · **Proposed** · E05, E10
Default 1. It exists so the pace can be changed without editing every species.

### D69: One evolution per pending mark, shown after the battle's script · **Proposed** · E08
After a grant, the player's Pokemon is marked if its level is at or past its species' evolution level. The evolution
starts in the stage `EvolutionCheck` when no battle and no interaction script runs, so the `won` line shows first. A
Pokemon past two stages' levels evolves again after its next win, as in the games (evolution is checked after a battle).

### D70: Open questions for the experience and evolution plan · **Accepted** (owner, 2026-12-16) · E01, E02, E03, E09
The owner took the recommended answers of Q1, Q2 and Q4, and changed Q3.
- **Q1 (E02) The player is Squirtle** at level 5. Politoed stays as content nobody places.
- **Q2 (E03) Evolution levels 7 and 10** for now (the real 16 and 32/36 need about 70 wins against the shipped
  wild Pokemon); a data change once there are more. F7 (Debug) for testing.
- **Q3 (E09) The player can cancel an evolution** with Esc or C (rebindable commands, D55) while the animation runs:
  the old form fades back in, "Huh? <Name> stopped evolving!", no commit. The pending mark comes back after the next
  win (D69).
- **Q4 (E01) The stray `assets/textures/pokemon/AnimData.xml`** is deleted: it matches none of the sprite folders and
  nothing reads it.

## Restructure (plan: docs/07_restructure/PLAN.md)

### D71: Folder layout and target names · **Accepted** (owner, 2026-12-16) · R01–R04
Proposed: `engine/`, `games/pokemon_rpg/`, `games/flappy/`, each with `include/<name>/<layer>/`, `src/<layer>/`,
`tests/`, `CMakeLists.txt` (games also `app/main.cpp` and their content). Targets `pokemon_rpg` (lib), `PokemonRPG`
(exe), `pokemon_rpg_tests`. `pokemon_docs/` → `docs/09_pokemon_rpg/design/`, `archive/` → `docs/08_archive/`.
The owner took the proposal: `games/`, the exe `PokemonRPG`, and `archive/` kept as `docs/08_archive/`.

### D72: Namespaces · **Accepted** (owner, 2026-12-16) · R05
Proposed: `engine::`, `pokemon_rpg::`, `flappy::` and `detail`; no namespace per layer; no `using namespace` in
headers. The owner took `pokemon_rpg::` (not the shorter `rpg::`).

### D73: Uniform names; supersedes D7's "don't rename" · **Accepted** (owner, 2026-12-16) · R06
Proposed: all functions and methods `camelCase`, engine PascalCase APIs renamed in one mechanical step;
`XSystem` only for what runs each frame, `XQuery`/`XRules` for the rest (`CollisionSystem`, `InventorySystem`,
`ItemPickupSystem`). Alternative: keep D7 and rename only the game's outliers (`InteractionSystem::Update`, the three
non-systems). The owner took the full rename.
In R06 (owner, 2026-12-16): the rule covers every function and method, not only the plan's list (`GameClock`'s
accessors, `StateMachine::top/empty/findFirst`, `Logger`, the sinks, `Application`'s helpers, `MenuInput`,
`UISystem`, `UILayoutResolver::resolve`, ...). **One exception: `Result::Ok`/`Err` keep their names**, because
`Result` already has `bool ok() const` and a static `ok()` couldn't overload it. Two clashes were renamed:
`PokemonGame::config()` (its `GameConfig`) → `gameConfig()`, so `IGame::config()` keeps the plan's name, and the
test double's hooks in `StateMachineTests.cpp` → `onEnterHook`, `onExitHook`, `onUpdateHook`, `onDestroyHook`.
String literals (log text such as `"PlayState: OnEnter"`, the schedule's labels) are unchanged.

### D74: How systems share an interface · **Accepted** (owner, 2026-12-16) · R08, R09
Proposed: a C++20 concept `engine::System<S, Ctx>` (`kName`, `kStage`, static `run(Ctx&, float)`) with
`ConditionalSystem` (`shouldRun`), registered with `scheduler.add<S>()`; kernels stay pure free functions;
stateful owners register a member tick. Alternative: a virtual `ISystem<Ctx>` base owned by the scheduler as
`unique_ptr` (runtime registration, a vtable and a heap object per system). Render passes are a separate,
virtual `IRenderPass<View>` in both cases. The owner took the concept.
**Not carried out** (owner, 2026-12-17): R08 and R09 were rejected. Systems stay registered through lambdas.

### D75: API documentation format and tooling · **Accepted** (owner, 2026-12-16) · R16–R19
Proposed: `///` Doxygen-compatible comments on public headers only, stating contracts (preconditions, ownership,
invalidation, error channel); a `docs` target only when `find_package(Doxygen)` finds it, never in `ALL`. Doxygen
is a tool, not a library dependency, but it is new.
**Only the format is carried out** (owner, 2026-12-17): R16–R18 were rejected, so there is no `docs` target; the
`///` format applies to the headers that the restructure steps rewrite.

### D76: The RPG's content moves with it · **Accepted** (owner, 2026-12-16) · R03b
Proposed: `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`. The exe still reads `<exe dir>/assets`, so
nothing at run time changes; the scripts, the test asset path and the docs follow.

### D77: Branch and commits · **Accepted** (owner, 2026-12-16) · all R steps
Proposed: branch `restructure` from `main`; one commit per step, `[Restructure RNN] ...`; never pushed; merged by the owner.

### D78: Level-up line in the HUD; the ambush alerts instead of talking · **Accepted** (owner, 2026-12-17) · fixes on `feedback-fixes`
The "Lv. N!" popup over the creature overlapped "+N Exp": a level up of the player is now a line above the HUD's name
(`LevelUpNotice`, 1.5 s, rising and fading), and no world popup. The ambush's "A wild Pokemon attacks!" dialogue froze
the world: the new `alert` step publishes `Alerted` (a fact, through `StepContext::events()`), `FeedbackPopups` holds a
"!" over the target's head (`GameSession::mark`, a non-fading `FloatingTextSystem` marker), and the script waits its
`seconds` (1) on gameplay time, with no overlay. A presenter method was not used: the marker is a world entity, which
the session makes, not a screen.

### D79: z is a game `ElevationComponent`, absolute, with a floor under it · **Accepted** (owner, 2026-12-17) · height H03
z is world px above the map's ground, not above "the ground under the entity" (the first draft), which breaks once there
is a top to stand on. `ElevationComponent` (game, runtime only) holds z, the `Floor` under it, the mode
(`std::variant<Grounded, Airborne, Flying>`), the jump buffer and the recovery. The engine and Flappy stay 2D.
[docs/10_height/PLAN.md](../10_height/PLAN.md), *The model* 3.

### D80: A box's height is the third number of the engine collider's `offset` and `size` · **Accepted** (owner, 2026-12-17) · height H01
`"collider": {"offset": [x, y, z], "size": [width, depth, height]}`, the third numbers optional; without a height the
box has no top and blocks at every height (today's behaviour). The engine owns the `collider` key, so
`CollisionComponent` gets `offsetZ = 0` and `sizeZ = +inf`, parsed (`JsonReader::numbers`), scaled and stored, never
interpreted. One box stays one component, so no collision site can forget its height. The game's `Volume` (footprint +
`ZSpan`) is built only by `CollisionQuery::volumeOf`, and `INavigationQuery::isBlocked` takes it (the `Volume` constructor
from an `AABB` is explicit, so 2D call sites don't compile unchanged). "height" in docs now means the vertical size;
the footprint's y size is its depth (the message is "width and depth must be > 0").

### D81: The art follows the arc: clip offsets, frame offsets, driven clips · **Accepted** (owner, 2026-12-17) · height H02, H05
An `AnimationSet` clip may give `offset` (the whole clip; the importer sets it from each clip's `-Shadow.png` so every
clip stands where Idle stands) and `frameOffsets` (one per frame; the importer cancels the rise drawn into Hop). A clip
can be driven by a 0..1 progress instead of the clock; the jump clip is driven by the arc. z is the only truth about
the height.

### D82: Jump values are design values in `game.json`, one for every form · **Accepted** (owner, 2026-12-17) · height H03, H06
`"jump": {"height": 0.5, "airTime": 0.55, "low": 0.25, "buffer": 0.1, "recovery": 0.15}` (tiles, seconds). The ten PMD
Hops are one template (24 ticks, a rise of 21–28 px), so measuring them gives noise, and an evolution could lock the
player in. ShippedContent checks every finite solid top is ≤ `low` or ≥ `height`.

### D83: The player and the AI hop jump; `ElevationComponent` comes with `creature` · **Accepted** (owner, 2026-12-17) · height H03, H07
The player takes off from its Space press in `MovementSystem` (H03); a wanderer's idle hop takes off in
`CreatureAISystem` with the same `jump` (H07), only when grounded and out of recovery, leaving no press in the buffer.
The hop stays in place (velocity 0), so a wanderer never crosses a low top. Every creature gets an
`ElevationComponent` from the `creature` component's spawn, so every creature has a shadow and can fall.

### D84: Full steering in the air, with a jump buffer and a landing recovery · **Accepted** (owner, 2026-12-17) · height H03
A press in the air is kept for `jump.buffer` and jumps on landing; `jump.recovery` after a landing blocks the next
take-off.

*Clarified (owner, 2026-12-17, H03):* as written the two conflict (`buffer` 0.1 s is shorter than `recovery` 0.15 s,
so a kept press would always run out first). The kept press waits out the recovery: a press in the air counts if it
comes within `buffer` s of the landing; the buffer runs down only in the air, and once landed the press jumps the
moment the recovery ends. A press during the recovery also jumps when it ends. Every jump has at least `recovery` on
the ground, so no bunny-hopping past it. Rejected: a kept press that skips the recovery (chains jumps with no ground
time), and the literal rule with a larger buffer.

### D85: The dodge comes from a move's `reach` and `windup` · **Accepted** (owner, 2026-12-17) · height H08
A dash hits with its footprint × `[0, reach]` (tiles; absent = unbounded, today's behaviour), after `windup` seconds in
place (the tell). Tackle: `reach: 0.25`, `windup: 0.35`. An airborne user can't start a move (`BattleError::Airborne`,
dropped like a press on cooldown); a jump press while dashing is dropped; the opponent doesn't jump.

*Clarified (H08, 2026-12-17):* the hit span is `[z, z + reach]` from the dasher's own z, which is its floor's, as it
is grounded (on the map's ground, `[0, reach]`; on a low top it reaches as far above that). A target is hit when its
collider's span at its z overlaps it; spans that only touch don't overlap, so feet exactly at the reach are missed. A
given `reach` must be > 0 (a dash that can hit nothing has no use); a given `windup` must be ≥ 0 (0 is the same as
none, so a file can state it). The rest of the step in which the windup ends goes to the rush, so the rush starts
exactly `windup` s late.

### D86: Every solid box with a finite top can be stood on; creatures stay unbounded · **Accepted** (owner, 2026-12-17) · height H03
`MovementSystem` resolves x, y, then z: coming down over a box lands on its top, walking off a top falls. No `FreeSpot`
on landing. Creatures keep colliders without a height, so a jump never clears one and nobody lands on one.

*Clarified (owner, 2026-12-17, H06):* what gets a top. The low fence, `props/wooden_fence_low`, its art cut from the
horizontal fence by `scripts/make_low_fence.py` (rows of the posts taken out: its top 52 image px above its bottom against 76, so it reads
as lower; the owner's choice over drawing one or using a rock), placed once on route_1 in place of the middle segment of
the fence line north of the path. And the four low rocks, `rock_02` to `rock_05` (tops of 18–26 world px). Every other
prop stays unbounded, `rock_01` (44 world px, between `low` and `height`) and the old fences included. A top is the art's
height above the collider's bottom edge (the frame's height plus the collider's y offset, minus its top opaque row).

### D87: Shadows are always drawn for entities with an elevation · **Accepted** (owner, 2026-12-17) · height H04
At the floor under the entity, as wide as its footprint, smaller the higher it is: nothing pops in at take-off, and the
shadow shows where the jump lands. This changes the look of every creature.

*Clarified (H04, 2026-12-17):* the shadow is the frame `game.json` `"shadow"` names (`{"sheet", "frame"}`); the key is
optional, and without it nothing draws one (the test fixtures' manifests), so "always" holds for any `game.json` that
names a shadow, as the shipped one does. Its image is made from the PMD sprites' own `-Shadow.png` rings (the owner's
choice: the art is already there), by `scripts/make_shadow.py`, not drawn by hand.

### D88: Pickups, warps and triggers stay 2D · **Accepted** (owner, 2026-12-17) · height H03–H09
They fire in the air, as today (no step changed them; checked in H09: `ItemPickup`, `Warp`, `TouchDetect` and
`ProximityDetect` test footprints only). A script that starts mid-jump freezes the player in the air while its dialogue is up.

### D89: Elevation stays a physical variant; rising and falling are derived · **Accepted** (owner, 2026-12-17) · actor_state M07
`ElevationComponent::mode` keeps `Grounded | Airborne`: `Airborne`'s closed-form arc (z0, v0, t) exists only in the
air, keeps the jump exactly at `jump.height` and `airTime` whatever the step, and drives the jump clip; every
transition has a guard or a side effect (the take-off uses the buffer, the landing starts the recovery, walking off a
top starts a fall). It is physical state, not a behavioural machine: rising, falling and the apex stay derived
(`verticalSpeed`, `progress`), and the buffer and recovery stay its timers. Rejected: velocity plus a grounded flag
(the same two states, weaker typing, and the arc would drift with the step). `Flying` leaves the variant only in M07,
for a hover model chosen by locomotion. [docs/11_actor_state/PLAN.md](../11_actor_state/PLAN.md).

### D90: Two behavioural machines: action now, locomotion later; no talking or direction states · **Accepted** (owner, 2026-12-17) · actor_state
Action (`Ready | UsingMove`, later `Hurt`) and locomotion (`OnFoot | Surfing | Flying`, M06) are the deliberate modes.
Locomotion provides a profile (passability, speed, jump allowed, vertical model, clips) and does no physics. Not
states: facing (from velocity), talking and interacting (a `battle` step keeps its script running for the whole fight,
and the player walks during `alert`/`wait`, so an exclusive action would block every battle; dialogue already freezes
gameplay as an overlay), attack types (data: move files, `MotionRegistry`, `MoveRunner`).

### D91: A motion's runtime data is nested in `UsingMove`; `DashComponent` goes · **Accepted** (owner, 2026-12-17) · actor_state M02
`UsingMove { move, clip, MotionState motion }`, `MotionState = std::variant<DashState, ...>`. One source of truth, the
actions exclusive by construction, no add/remove when an action starts or ends (so no pointer invalidation, and
`MoveMotionSystem` can use `each`). Each motion type gives its own locks (`locksOf(const DashState &)`), so later
motions don't inherit the dash's. Rejected: a separate per-motion component beside the action (two truths to keep in
step). Cost: a new motion adds a variant alternative, in the same edit that already adds its C++ struct (D52).

### D92: One writer per state; `MoveRunner` handlers build state · **Accepted** (owner, 2026-12-17) · actor_state M02
`VerticalMotion` is the only writer of elevation, `ActorAction` (`start`, `finish`, later `interrupt`) of action,
`LocomotionRules` (M06) of locomotion. `MoveRunner` stays a `TypeDispatcher` over the motion's C++ type, but a handler
returns `std::optional<MotionState>` from a `const Registry &` and adds nothing; `BattleDirector::useMove` commits it
with `ActorAction::start`. A user without an `ActionComponent` is refused (`BattleError::CannotAct`).

### D93: `ActorRules`: pure permissions, evaluated where used · **Accepted** (owner, 2026-12-17) · actor_state M01
`ActorRules::constraintsOf(registry, id)` → `ActorConstraints { motionDriven, actionStart (None, Busy, Airborne) }`,
from the action and the elevation; later from locomotion, a stun or a script lock. It says whether an actor may try;
whether physics can do it now stays with the owner (`VerticalMotion` checks grounded and recovery). No cached
component: actions start and landings happen mid-step, so a cache would be stale. Presentation (camera, animation)
reads the action, not the rules. The battle cooldown stays the director's. Flags are added when a source needs them
(no `jumpAllowed` until an action leaves movement free but forbids jumping).

### D94: `ActionComponent` comes with `creature`; `ActorIntentComponent` with every mover · **Accepted** (owner, 2026-12-17) · actor_state M02, M03a
The `creature` spawn adds `ActionComponent` (Ready), as it adds `ElevationComponent` (D83), and `PlayerCarryOver`
re-adds it; it is not carried. The intent comes with `addMotion` (`"movement"`, `"wander"`): it is what
`MovementSystem` moves by, so every mover has one, a creature or not. (The review said "with `creature`" for both; the
intent follows the movers instead.)

### D95: The intent is a one-step request; the session keeps the frame bridge · **Accepted** (owner, 2026-12-17) · actor_state M03a, M03b
`ActorIntentComponent { move, sprint, jump, attack {slot, aim}, interact }` for the player and the AI alike; no brain
writes velocity, z or action state. `GameSession::intent_` stays the bridge from frames to fixed steps (it survives a
map change's `registry.clear()`); the `PlayerIntent` stage copies it to the player. Presses are cleared at the end of
every step; a refused request lives on only in its acceptor's buffer (the jump buffer, the kept attack).

### D96: The fixed step keeps its order; `PlayerIntent` is added · **Accepted** (owner, 2026-12-17) · actor_state M03a
Intents are collected per group (the player, then the AI), not all first: BattleAI aims at the player's position after
it moved, and each mover re-indexes before the next collides. Actions start after movement (`BattleCommands`), so the
flee check sees both final positions and a dash moves in the step of its press. `ConsumeInputPresses` clears every
intent's presses.

### D97: A wanderer's speed is a `FreeMovementComponent` · **Accepted** (owner, 2026-12-17) · actor_state M03a
The `wander` spawn adds `FreeMovementComponent{speed, 1}` (no sprint); `WanderAIComponent::wanderSpeed` and
`BattleAIComponent::speed` go. The content key `wander.speed` keeps its meaning. A prefab with both `movement` and
`wander` is a load error. Rejected: a speed carried in the intent (the intent would hold a result, not a request).

### D98: A blocked AI stops on the blocked axis · **Accepted** (owner, 2026-12-17) · actor_state M03a
With one movement path, every mover's blocked axis is zeroed and its gait written by `MovementSystem`, as the
player's already are. Against a wall a wanderer now faces along the free axis and plays idle instead of walking in
place. Its `MOVING_TIMEOUT` still ends the attempt.

### D99: An attack press refused for a moment is kept · **Accepted** (owner, 2026-12-17) · actor_state M04
A press refused because the user is busy, on cooldown or in the air is kept in `ActionComponent::kept` for
`battle.attackBuffer` s (`game.json`; 0.25 proposed, to be confirmed in M04), with the aim of its press; a newer press
replaces it, any other refusal drops it, the battle's end clears it.
*Settled in M04 (owner, 2026-12-17, the recommendations of the M04 timing in docs/11_actor_state/PLAN.md):* 0.25 s, in a
new optional `game.json` section `"battle": {"attackBuffer"}` (> 0). The rules hold for both sides. A fresh press
replaces the kept one before the try, so at most one is tried a step and a press never fires twice. The time counts
from the press, and a repeated refusal doesn't restart it. With Tackle (cooldown 0.8 s, dash about 0.5 s) a press
made during the dash still runs out; the buffer catches the end of the cooldown and the landing.

### D100: Branch and commits · **Accepted** (owner, 2026-12-17) · all M steps
Branch `actor_state` from `height` (`b360fde`); one commit per step, `[Actor MNN] <summary>`; never pushed; merged by
the owner.

### D101: Hurt is a timed stop, one `game.json` value, no knockback · **Accepted** (owner, 2026-12-17) · actor_state M05b
`struct Hurt { float left; }`, a third `ActionState` alternative. Its length is `game.json` `battle.hurtTime` (s, > 0;
0.2, the owner's choice over the proposed 0.3, for a smoother open-world fight): a design value for every move, as the
jump's are (D82). 0.2 s is well under Tackle's cooldown less its windup, so the hurt side is free before the hitter
can strike again; it is just longer than the `hurt` clip (about 0.17 s), which then holds its last frame; and it is
shorter than the attack buffer (0.25 s), so a press made while hurt lasts to its end. No knockback: Hurt stops the actor where the hit leaves it. *Alternatives:* a
`hitstun` key per move (no second move to differ yet; it can override the `game.json` value later), the clip's length
(gameplay timed by art); a knockback motion inside Hurt (needs its own collision, like the dash's `isFree`; later, as
`Hurt { left, std::optional<KnockbackState> }`). [docs/11_actor_state/PLAN.md](../11_actor_state/PLAN.md) *M05*.

*Amended (D240, 2026-12-22):* a hit may push its target while the Hurt lasts, by its move's `knockback`.

### D102: No interrupt policy on the move yet: every move is interruptible in every phase · **Accepted** (owner, 2026-12-17) · actor_state M05
A hit interrupts whatever move the target is using. The policy key waits for a move that needs another one, as D93
waits for a source before adding a flag: with Tackle `always` is right (hit in its windup: the counter; on its legs:
only in a trade, where both are hit anyway). The shape when it comes: `"interrupt": "always" | "windup" | "never"`,
absent = always; `never` takes the damage without Hurt (armour). D85's dodge is unchanged: a jump at the tell means no
hit, so no Hurt. *Alternatives:* a bool `interruptible` now, or the enum now (a format key nothing sets).

### D103: An interrupted motion says where it leaves its actor: the dash at its origin · **Accepted** (owner, 2026-12-17) · actor_state M05a
`ActorAction::interrupt(action, reason)` ends the move and returns the point its motion chose, through an overload
per motion type (`restOf(const DashState &, InterruptReason)`, as `locksOf`), so a motion without one doesn't compile.
The dash returns its origin for both reasons, as the battle's end does today. The common case, a hit in the windup,
is at the origin already; the origin is where the camera held (D60). The director places the actor and stops it; the
session's battle-stage wrapper re-indexes the combatants (the director has no `SpatialIndex`). *Alternatives:* the
`Back` leg (the actor would move while hurt: Hurt would have to carry a motion); stopping where it is (the `Back` leg
isn't collision-checked, so that spot may overlap a body).

### D104: The battle's end is `interrupt(BattleEnded)`, called by `release` · **Accepted** (owner, 2026-12-17) · actor_state M05a
The dasher snaps in the step the battle ends. Behaviour change: after a faint (in `BattleResolve`) one step earlier,
so `Warp`, `ItemPickup` and interaction in that step see it at its origin, and it walks from the next step; an end in
`BattleCommands` (flee, HP checks) is snapped in the same step as today. `MoveMotionSystem`'s no-combatant path stays
as a fallback through the same call (unreachable from the director). *Alternative:* keep the snap in
`MoveMotionSystem` (no behaviour change, but two ways to end a move early).

### D105: Hurt locks movement, not the elevation; a press while hurt is kept · **Accepted** (owner, 2026-12-17) · actor_state M05b
A new `ActorConstraints::moveLocked`: `MovementSystem` sets velocity 0, takes no jump, writes Idle, and still steps
z, so a target hit in the air falls and lands. Hurt is not `motionDriven`: that skips `VerticalMotion::step`, and an
airborne target would hang. `BattleAISystem` skips a `moveLocked` combatant (no walk, no press). No separate
`jumpAllowed`: no source yet leaves walking free but forbids jumping (D93). `ActionRefusal::Hurt` →
`BattleError::Hurt`, checked after Busy (an actor is never both) and before OnCooldown, and momentary: the press is
kept (D99) and fires in the step Hurt ends, which runs down in `BattleCommands` before the presses.

### D106: A hit hurts its target unless it faints; hits of a step are simultaneous · **Accepted** (owner, 2026-12-17) · actor_state M05b
Every applied hit (opposing sides, both alive; `apply`'s checks) hurts its target, the player or the opponent. A
target brought to 0 HP faints and is not hurt: the battle ends and interrupts it (D104). A target in the air below the
reach is hit and hurt (D85 decides the reach; its arc goes on, D105). A hit on a hurt target restarts its Hurt. Every
hit of a step is applied, also one by an attacker an earlier hit of the step interrupted, so a trade hurts both and
pool order decides nothing.

### D107: A move interrupted by a hit gives its cooldown back · **Accepted** (owner, 2026-12-17) · actor_state M05b
Kept, the side that started later is still on cooldown when its Hurt ends and the first mover strikes again in its
next tell: a lock that only a jump at the tell breaks, and the opponent never jumps (D85). Given back, the hurt side is
free to answer when its Hurt ends, and who goes first next is a race (with the AI's jitter, D54). *Alternative:* keep
it (the counter is punished harder). Timelines E1 and E2 in PLAN *M05 timing*.

### D108: Hurt plays the `hurt` clip once; the camera follows · **Accepted** (owner, 2026-12-17) · actor_state M05b
`MovementAnimationSystem` plays `hurt` once per Hurt (not restarted while it lasts), or `idle` if the set has none
(`animations/fox`, the test sets). The clip is chosen by presentation, not stored in Hurt. `homeOf(Hurt)` is none: the
camera follows the position, where it already held. The `faint` clip is not used here (a defeated wild opponent is
destroyed at once).

### D109: Locomotion is a component and a profile; `traversal` goes · **Accepted** (owner, 2026-12-17) · actor_state M06
`LocomotionComponent { variant<OnFoot, Flying> mode }` (Flying from M07a; Surfing only with surfing) comes with every
mover (`addMotion`). `LocomotionRules::profileOf` gives `LocomotionProfile { passable, jumpAllowed, vertical, clips }`;
read by `MovementSystem`, the dash's `isFree`, `FreeSpot::settle`, `ActorRules` (jumpAllowed) and
`MovementAnimationSystem` (clips). No speed scale until surfing (no source differs in speed). No writer function in M06;
the first run-time transition (M07b's take-off and landing, D110) brings `LocomotionRules::request`, the only one (D92). `MovementCapabilityComponent` and
the `"traversal"` key go (no shipped prefab uses it): the profile is the one source of what an actor may cross.
The unlock (the modes an actor may enter) moves to `locomotion.modes` (D110). *Alternative:* keep `traversal` as
the unlock.

### D110: A flyer takes off and lands; its modes are the unlock · **Accepted** (owner, 2026-12-17: take-off and landing now, over the proposed "always flying") · actor_state M07a, M07b
`"locomotion": {"mode": "onFoot" | "flying", "modes": [...]}`: the start mode and the kinds it may enter (the unlock
that replaces `traversal`, D109; `modes` defaults to `[mode]`, absent: onFoot only; needs `movement` or `wander`). A
brain asks through its intent (`ActorIntentComponent::locomotion`, a one-step request, D95); `MovementSystem` accepts it
through `LocomotionRules::request`, the only writer of the mode (D92): a kind not in `modes` is refused; a take-off
only from the ground (not mid-jump), then it rises; a landing is `Flying{landing}`, easing down without the bob, and
OnFoot at touchdown (`LocomotionRules::touchDown`); refused where a walker couldn't stand (water). Not while
motion-driven or move-locked. The wander AI of a creature with both kinds, at the end of an idle, asks for the other
mode with a chance of 1 in 4, so a Spearow lands, hop-walks and takes off again; only such creatures roll, so other
wanderers' random choices are unchanged. *Rejected:* flying always from a prefab key (the recommendation: no
transitions until a player's Fly).

### D111: The hover is an elevation mode, `Hovering`, with `game.json` values · **Accepted** (owner, 2026-12-17) · actor_state M07a
`ElevationMode`'s placeholder `Flying` becomes `Hovering { base, t }`, written only by `VerticalMotion::hover`: `base`
eases to `floor.z + height` (`1 − e^(−ease·dt)` a step, so it rises over a low top and never jumps), `z = base +
bob·sin(2π t / bobPeriod)`, never below the floor. The profile's `VerticalModel` (Ballistic or Hover) picks `step` or
`hover`. `game.json` `"flight": {"height": 0.75, "battleHeight": 0.1, "ease": 6, "bob": 0.04, "bobPeriod": 1.2}` (tiles,
1/s, seconds), one for every flyer as the jump is (D82). The bob is in z (z is the only truth about height, D81).
Supersedes D89's "Flying leaves the variant": the mode stays physical state, the profile only chooses the model.
*Alternatives:* Flying out of `ElevationMode` (then a hoverer is neither Grounded nor Airborne, and every `grounded()`
reader needs a third answer from elsewhere); per-prefab values (no flyer differs yet; a prefab override can come later).

### D112: A flyer crosses ground and water, over low tops, and is blocked by bodies · **Accepted** (owner, 2026-12-17) · actor_state M07a
Flying's `passable` is `Walking | Flying`: ground (every tile's flag is Walking) and water, never walls; `Map` doesn't
change. Its collider keeps no height, so its span is `[z, +inf)`: it passes over a finite top below it (the low rocks;
its goal rises with the floor) and is blocked by every unbounded box (trees, houses, other creatures, the player), as
D86 keeps them. No ledges exist. *Alternative:* give tall props tops so flyers cross them (content work, D86's rule).

### D113: No jump while flying: `ActorConstraints::jumpAllowed` · **Accepted** (owner, 2026-12-17) · actor_state M07a
The first source D93 waited for. `jumpAllowed` is false when motion-driven, move-locked or the profile forbids it;
`MovementSystem` takes off only when it holds, and `CreatureAISystem::canHop` asks it, so a flyer's hop roll idles
again (as a creature that can't hop does today).

### D114: In a battle a flyer comes down within reach and fights in the air · **Accepted** (owner, 2026-12-17) · actor_state M07c
A combatant flyer hovers at `flight.battleHeight` (0.1 tile ± bob: inside Tackle's 0.25 reach), back to `height` when
the battle ends. It may start a move while hovering (`Airborne` refuses only a ballistic arc); its dash keeps its z
(the hover pauses while motion-driven), hitting `[z, z + reach]`, so the player's jump clears it for ~0.26 s of 0.55 s
(against ~0.39 s for a grounded Tackle). Hurt, it hovers on (D105). ShippedContent checks `battleHeight + bob` is below
every dash's reach. With `ease` 6 it is in reach ~0.3 s after the start, before a Tackle pressed at once connects
(PLAN *M07 heights and timing*). *Alternatives:* it lands for the battle (OnFoot, then takes off again: needs the
transitions of D110); the reach rule changes for flyers (a move hits any height: the dodge goes); flyers can't be
battled.

### D115: A flyer plays `hover`; shadow, depth and camera unchanged · **Accepted** (owner, 2026-12-17) · actor_state M07a, M07d
`import_pokemon.py` imports PMD `Hover` as `hover` (looping); Flying's clips are `hover` standing and moving (Spearow's
`Walk` is a hop on the ground), each the OnFoot clip when the set has none. Attack and hurt clips as on foot. The
shadow stays at the floor, half size above the jump's height (D87); draw depth stays position + sortOffset against the
floor's (H04), so a flyer behind a tree is drawn behind it; the health bar is raised by z as for a jump; the camera
follows the player only.

### D116: Pickups, warps and triggers stay 2D for a flyer · **Accepted** (owner, 2026-12-17) · actor_state M07d
D88 holds: a proximity ambush measures footprints, so a Spearow overhead ambushes as one on the ground would.

### D117: Spearow and Fearow, a flock in viridian_forest · **Accepted** (owner, 2026-12-17) · actor_state M07d
Their species from the canon base stats (Spearow 40/60/30/31/31/70, baseExp 52; Fearow 65/90/65/61/61/100, baseExp
155; both normal/flying, mediumFast, Tackle). Four Spearow ambush (radius 1.25, levels 3–5) and wander in one block of
tiles (`wander.allowedTiles`), so they stay together; one Fearow (`wild_battle`, levels 6–8) apart. `locomotion` is set
in the map's placements (the wild prefabs are generated). No flocking AI (cohesion, a leader): each wanders on its own
inside the block. *Alternative:* a `flock` behaviour in `CreatureAISystem` (followers pick targets near a leader), a
step of its own.

### D118: A swarm is its own map object that names its leader and members · **Accepted** (owner, 2026-12-18) · swarm W01
`"swarm": {"leader", "members", "roam", "spread", "spacing"}` on an entity of its own (`swarms/flock`); `SceneSpawner`
turns the ids into `EntityID`s. One leader at most by construction, one place for the tuning, the shared state and the
territory. *Alternative:* `swarm: {id, leader}` on each member: no extra map object and nothing to keep in step when a
bird is added, but two can claim to lead and the tuning is copied to each.

### D119: A swarm decides where, the wander AI how; no steering forces · **Proposed** · swarm W02
`SwarmSystem` writes only the swarm's focus; `CreatureAISystem` picks a member's targets around it and stays the only
brain that writes its intent (D95). *Rejected:* boids (forces each step): constant motion and tuning against idling,
hops, landings and tile collision, for a group of five. Once accepted, this replaces D117's "no flocking AI".

### D120: The focus is the leader's target, or a shared place without a leader · **Proposed** · swarm W02, W03
Led: the leader's target while it walks, else its position, so the members leave with it. Leaderless: a random tile
within 2 tiles of the last focus every 6–10 s. *Alternatives:* following the leader's position (they trail it); the
members' centre (a group that only holds together hardly travels).

### D121: When the leader faints, the next member leads · **Accepted** (owner, 2026-12-18: the next bird leads, over the proposed "goes on leaderless") · swarm W02
The next living member in the order of `members` becomes the leader and leaves the list, so a led swarm stays led down
to its last member, and a swarm is leaderless only if its map object names no leader. While the leader is only in a
battle it keeps the lead and the focus stays where it was. Entering the scene again restores the authored leader.
*Rejected:* the swarm goes on leaderless; it breaks up and each member wanders alone.

### D122: Spread 1 tile, spacing 0.6, one territory box, no catch-up sprint · **Proposed** · swarm W01, W02
Defaults in the `swarm` component, set per swarm. `roam` (tiles to each side of the swarm's position) replaces the
members' copied `allowedTiles`. Reasons and simulated results: swarm PLAN *The numbers*.

### D123: A swarm walk gives up by its distance, others keep 2 s · **Proposed** · swarm W02
`distance / speed × 1.5 + 0.5` s for the leader and the members, so a 2-tile walk (4.3 s at 60 px/s) can finish.
*Alternative:* the same for every wanderer: more natural, but it changes every wild Pokemon.

### D124: A swarm lands and takes off together · **Accepted** (owner, 2026-12-18) · swarm W05
Only the leader (or a leaderless swarm as a whole) rolls D110's 1 in 4; members ask for the same mode, within
0.4 s rather than at the end of their idle. A take-off may start a walk; a landing waits until the member is with its
swarm and stands. *Alternative:* each rolls for itself, as today: a mix of flying and walking birds.

### D125: The Fearow leads the Spearow of viridian_forest · **Accepted** (owner, 2026-12-18) · swarm W04
It moves from (1.5, 2) into their block, so reaching it means passing their ambushes. *Alternative:* the swarm's
territory covers the north-west too, so the birds roam past the Bulbasaur; or the Spearow are leaderless and the Fearow
stays apart.

### D126: A battle stays one against one; members don't join or keep clear · **Superseded by D127** (2026-12-18) · swarm
It held until the group battle plan ([docs/13_group_battle/PLAN.md](../13_group_battle/PLAN.md)). It stays true for a
swarm without `battle` (D132).

### D127: A swarm fights three at a time; the next joins when one faints, the leader last · **Accepted** (owner, 2026-12-18: a limit with replacements, over the proposed "the whole swarm") · group_battle G02, G04, G05
The joining order is fixed when the battle starts: the starter, the other members by their distance to the player, the
leader. A leader that starts the battle is in from the first moment. *Alternatives:* the whole swarm at once; only
members near enough; the leader first, or without a special place.

### D128: Any member's battle starts the swarm's; the Fearow stays press-only · **Accepted** (owner, 2026-12-18) · group_battle G04
By ambush or by press. A Spearow's ambush brings the Fearow too, so the press next to its shadow is no longer needed to
fight it. *Alternatives:* the Fearow ambushes too; only the leader brings the others.

### D129: Opponents take turns: one attacks, the others circle · **Accepted** (owner, 2026-12-18) · group_battle G03
The longest waiting gets the turn. It ends with the move, with a hit that cuts it short, or after 3 s. The attacker then
stands for 1 s (`battle.linger`), so a dodge can be answered. The others circle at 1.5 tiles (`battle.circle`). While no
more fight than may attack (`battle.attackers`, 1), all have the turn: one opponent behaves as before. *Rejected:* two
or all attacking. In a simulation every play style lost within 4–10 s, as each hit interrupts the player's move (D101;
group_battle PLAN *The numbers*).

### D130: Won when all have fainted, Fled from the nearest, survivors keep their damage · **Accepted** (owner, 2026-12-18) · group_battle G02
Extends D54. Fled: every fighting opponent is more than `fleeDistance` away; those still waiting don't count. Lost
restores the player, as before. An opponent removed by other code leaves and is replaced; if it was the last, the battle
is Aborted. *Alternatives:* survivors back to full HP, or healing slowly.

### D131: Exp comes as each opponent faints · **Accepted** (owner, 2026-12-18) · group_battle G01
Changes D65, which gave it for a `Won` battle: now it is kept after fleeing or losing. A new fact
`OpponentDefeated {player, opponent, species, level, wild}` carries it, and `BattleEnded` becomes `{player, outcome}`.
With one opponent nothing changes: the defeat is the win. *Alternatives:* at the end, for a win only, or always.

### D132: A swarm says that it fights together: `swarm.battle.atOnce` · **Accepted** (owner, 2026-12-18) · group_battle G04
Without `battle` its members fight one by one, and wild Pokemon without a swarm don't change. With it every member needs
a `creature`. *Alternatives:* a key on the `battle` step (every bird needs the right script); both (two places can
disagree).

### D133: The flock's levels: Spearow 2–4, Fearow 6–7 · **Accepted** (owner, 2026-12-18) · group_battle G05
Changes D117's 3–5 and 6–8. They stay below levels 5 and 8, where the damage formula jumps (a level 5 Spearow hits twice
as hard as a level 4 one). Simulated at player level 7: a masher beats 3.0 of 5 before losing, about as many as one by
one today.

### D134: The HUD lists the opponents, and shows the player's HP · **Accepted** (owner, 2026-12-18) · group_battle G06, G07
Bottom right: name, level and HP bar of each opponent in joining order, those still waiting dimmed, one entry against
one opponent. Bottom left: an HP bar between the name and the exp bar, also outside battles. Both show
the real HP without easing, and the bars over the heads stay. *Alternatives:* only the bars over the heads; a counter.

### D135: The flock has its own scripts and lines · **Accepted** (owner, 2026-12-18) · group_battle G05
`swarm_ambush` and `swarm_battle`: "The flock is beaten!", "You ran back to safety...", "You got away from the flock!".
*Alternative:* the lines of `wild_ambush`, which also read as a plural.

### D136: The director holds one roster in joining order; the party comes from a query · **Accepted** (owner, 2026-12-18) · group_battle G02, G04
`BattleSetup {player, opponents, atOnce}`. `BattleDirector::setupAgainst(player, target)` asks `SwarmQuery::partyOf`
(ecs, pure) and gives the target alone if there is no party. A trainer's party fits later as a roster with `atOnce` 1.
*Alternative:* the step's handler collects the swarm: it has no registry.

### D137: A waiting opponent circles at 2 tiles, can't be hit and doesn't attack · **Accepted** (owner, 2026-12-18) · group_battle G02, G03
It has a `ReserveComponent` and isn't a combatant, so it flies at its normal height. `BattleAISystem` steers it, the
wander AI doesn't. *Alternative:* it goes on wandering near the fight: its body would block the player's dash.

### D138: Branch and commits · **Accepted** (owner, 2026-12-18) · all G steps
`main` fast-forwarded to `swarm`, then `group_battle` from `main`. One commit per step, `[Group GNN] <summary>`; never
pushed; merged by the owner.

### D139: The battle's area is a circle that goes with the player · **Accepted** (owner, 2026-12-18, for fights in the open world; trainer battles: D141) · group_battle G08
`BattleDirector::area()`: centred on the player's position (on its dash's origin during a dash, as the camera), the
reserves' circle plus `battle.areaMargin` (0.2) in radius, so it goes round everyone and all of it is in view. The same
against one opponent. It shows the battle and changes no rule: fleeing is still `fleeDistance` from the nearest fighting
opponent. *Alternatives:* a circle that stays where the battle began (the opponents follow the player, so the fight
would leave it, unless its edge stops the player or counts as fleeing: a change of the rules); one that grows to
everyone's distance (it would leave the view as the player runs); only for a flock.

### D140: Where the area is and how it looks are separate; one ring primitive draws it · **Proposed** (session, 2026-12-18) · group_battle G08
The domain gives a `BattleArea {center, radius}` with `contains(point)`; `BattleAreaRenderer` (state/) draws it with the
look of `game.json` `battleArea`: `line`, `fill` and `outside`, a colour each. All three are rings (`submitRing`, new in
the engine): a thin one, one without a hole, one from the edge to beyond the view. So dimming the rest of the game is
a colour, and a rule or a renderer that shows something only inside asks `contains`. *Alternatives:* a texture (no art,
and it can't dim the rest); a shader (more control, such as a soft edge, later if wanted); many small rects.

### D141: A battle can be given a fixed area, a circle or a rectangle · **Accepted** (owner, 2026-12-18: trainer battles get a fixed rectangle) · group_battle G09
`BattleSetup::area`, an optional `BattleArea`: given, it never moves; without one the circle of D139 goes with the
player. `BattleArea` has a shape, and `contains` and the renderer take both. Nothing in content sets it yet. For the
trainer battles' plan: how content names the field (a rectangle in the map, or a size around the two sides), and the
edge (D142). Today the edge does nothing: the player can walk out, and opponents circle the player, also beyond it.

### D142: A fixed field's edge stops both sides, and keeps everything else out · **Accepted** (owner, 2026-12-18) · trainer_battle ([plan](../14_trainer_battle/PLAN.md))
Nobody in the battle leaves the field, by walking or by a dash, and nothing from outside comes in while the battle runs.
The circle that goes with the player (D139) stays without an edge. Not built yet. Every walk and dash asks
`INavigationQuery`, so `SessionNavigation` is the place. Who already stands inside: D144. Fleeing: D143.

### D143: No running from a trainer battle · **Accepted** (owner, 2026-12-18) · trainer_battle ([plan](../14_trainer_battle/PLAN.md))
It ends by winning or losing. The flee distance (D54, D130) doesn't count in it. Fights in the open world keep it.

### D144: Bystanders in a trainer's field disappear while the battle runs · **Accepted** (owner, 2026-12-18) · trainer_battle ([plan](../14_trainer_battle/PLAN.md))
A wild Pokemon or NPC that stands in the field when the battle starts is gone until it ends, then back as it was.
*Alternative:* it may walk out but not back in (the session's proposal).

### D145: A trainer's field is a rectangle drawn in the Tiled map, beside the trainer · **Accepted** (owner, 2026-12-18) · trainer_battle ([plan](../14_trainer_battle/PLAN.md))
So every trainer can have their own. *Alternative:* a size around the two sides.

### D146: A battle isn't a screen state; it gets phases inside the session, open to a separate battlefield · **Superseded by D179** (2026-12-19; the phases stay) · trainer_battle T01, T06
Keeps D50. Intro, fighting, sending out the next one, outro; one place that enters and one that leaves. *Alternative:* an
`IGameState` on the stack: it would have to run the world itself, or share the input with the state below.

### D147: The director decides the rules, a stage the world around them · **Proposed** (session, 2026-12-18) · trainer_battle T01, T06
`BattleVenue` (data) says where, `IBattleStage` (a port, implemented in session/) makes room and restores it. Without a venue
the stage isn't called and there is only the fighting phase, so the open world doesn't change. A separate battlefield is a
venue with a map and more to do in the stage. `BattleSetup::venue` replaces `area` (D141).
Settled in T06a: the port has a sixth call, `takeOut`, for a beaten opponent, in the step of its defeat and for every
one in a battle with a venue. *Alternative:* the stage listens to `OpponentDefeated`: delivered at the frame's end, so the
beaten one would stand there meanwhile. `setupAgainst` isn't const any more, as it has the stage make the team. Everyone in
the setup leaves their place in `enter`, so it would do for a flock in a field too. `GameSession` calls `forget` as it enters
a scene: at `MapLoaded` it is too late for an evolved player's form, which asks the navigation before.
Settled in T06b: `BattleDirector::atVenue()` says whether `area()` is a venue's, from `enter` to `leave`; the camera and the
drawing ask it. `OpponentSentOut` is published for each who joins in a `SendOut`, so only with a venue and not for who
begins. *Alternatives:* going by the area's shape (a round field would count as the open world); the notice
watching `opponents()`: it would have to guess who is new.

### D148: Who disappears keeps everything but its position · **Proposed** (session, 2026-12-18) · trainer_battle T02
`AwayComponent` holds the `PositionComponent` meanwhile. Every system that draws, moves, hits or triggers needs a position,
so none needs a check. Also used for a party that isn't sent out yet. Away are creatures and those with the new marker
`npc`; props and items stay. *Alternatives:* destroy and spawn again (level, HP and swarm lost); a flag (every system would check it).
Settled in T02: one who is away can't fight in its swarm (`SwarmQuery::partyOf` asks for a position, the one check needed:
it would join unseen and out of reach). The "!" over someone goes as they leave; a popup finishes where it was, as over one
that fainted, so the damage that beats a trainer's Pokemon is still seen. Only a solid one looks for a free spot, at its own
height (a flyer stays over a low top); with none near enough it is back at its place.

### D149: The edge asks who you are · **Proposed** (session, 2026-12-18) · trainer_battle T03
`SessionNavigation::isBlocked`: a fighter's box stays wholly inside the area, every other one wholly outside.
Settled in T03: touching the edge is allowed on both sides, it reaches every height (no jumping or flying over it), and a
free spot (`FreeSpot`) respects it too, so who is sent out lands inside. The answer is `BattleBounds`'s (area, fighters).

### D150: A scene has named areas, rectangles in Tiled's object layer `areas` · **Proposed** (session, 2026-12-18) · trainer_battle T04
The trainer names one (D145). *Alternative:* the rectangle in the trainer's own properties: not drawn in Tiled.
Settled in T04: `"areas": {name: {at, size}}` in tiles, optional, and written by the importer only if the map has any.
An area is only a named rectangle; who names one decides what it is for. At least 3 wide and 2 high, so a tall field is
3 wide too. It may touch the scene's edge and overlap another, with the same 1e-3 tiles of slack as a swarm's territory.
A class or a custom property on one is an error of the importer, as it would be lost. (A spawn's is still ignored.) Two
with one name are only seen by the importer: the JSON parser keeps the last of two equal keys.

### D151: A trainer is a component with a field and a party · **Proposed** (session, 2026-12-18) · trainer_battle T05
`trainer {field, party: [{species, level, moves?}]}` on an NPC with a script. The party is made for each battle and gone after
it. *Alternative:* a file per trainer: worth it once one trainer appears in several places.
Settled in T05, as `team {field, members}` on the leader (D157): the leader needs `creature`, `interactable` and
`movement`, as one that neither wanders nor has `movement` couldn't walk in its battle; with `movement` it can't
`wander`. Not `wild`. Its box may touch the field but not reach into it. `TeamComponent` holds the field in world px, from
`SceneSpawner`. The members are compiled at load into `SessionContent::teams`, by the leader's target key: the template
`creatures/trained_base` with the creature; to make one is to spawn it and apply its species' form, as an evolution does.
*Alternative:* the members inside `TeamComponent`: every leader in the world would carry definitions only the stage reads.

### D152: A fade, then both sides at their places; afterwards the player is back where they stood · **Proposed** (session, 2026-12-18) · trainer_battle T06
The places follow from the field. *Alternative:* walking there: needs scripted walking around obstacles.
Settled in T06a, `BattleVenue::inField`: along the field's longer side, each a quarter of it from its edge, the opponents on the leader's side. A
square field takes the axis on which the leader is farther from the middle, sideways if neither. With a leader level with the
middle the opponents are on the right, or at the top, as in the classic games. Everyone starts on the ground. Back they have the
facing and the height they had, so a jump goes on and a low rock is still under them. Someone who stands in their place by
then stays: they come back beside it, at most 2 tiles away.
Settled in T06b: the fade is black for the middle fifth of its phase, so the jump is hidden also when the frame with it is drawn
some steps late; it covers the HUD, and a menu opened meanwhile covers it. Health bars, the aim marker and
the opponents' list wait for the field, although the battle has begun. The camera rests on the middle of a field that fits the view, kept in the map; it
follows the player in a larger one, also if that is only too wide or only too high. The line at the next Pokemon is at the top, centred, for
2 s: the HUD and the list are at the bottom, the starting places in the middle. `game.json` `battle.fade` (0 or more) and
`battle.sendOut` (above 0).

### D153: A trainer's Pokemon give exp as wild ones do · **Proposed** (session, 2026-12-18) · trainer_battle T06
As each faints (D131). *Alternative:* half as much again, as in the original games.
Settled in T06a: `OpponentDefeated::team`, from `BattleSetup::team`, says that it fought in a led team; `ProgressionService` gives exp for `wild`
or `team`. The leader counts too, and again in each battle. *Alternatives:* calling them `wild`: that also
decides who is destroyed; a flag `givesExp`: the event says what happened, the rule is `ProgressionService`'s.

### D154: After a loss the trainer fights again, after a win not · **Proposed** (session, 2026-12-18) · trainer_battle T07
A beaten trainer is remembered for the session; the script asks with the `if` condition `beaten`. *Alternative:* the
one-shot flag of a script: it is set after a loss too.
Settled in T07: `InteractionFlags` keeps the target keys beaten, beside the completed one-shots and not counted in its `size()`. The
`battle` step marks its target on `Won`, before the `won` list, so an `if` later in the same script sees it. Only a leader
counts (`BattleSetup::team`): a wild Pokemon is a new one each time its scene is loaded, and a flock is wild. *Alternative:*
whoever was beaten, which would make a respawned wild one "beaten". A target without a key is never beaten. `"beaten": false` holds
while it isn't beaten; an `if` has exactly one condition (D46), so `beaten` with `hasItem` is a load error. *Alternative:* only
`true`, with `else` for the rest: then `false` would be a value to reject. A map change before the end of the Outro
aborts battle and script, so a battle won by then doesn't count and the leader fights again. Nothing is saved to
disk. After a loss who was beaten before it gives its exp again in the next battle (the owner, 2026-12-19).

### D155: Branch and commits · **Proposed** (session, 2026-12-18) · all T steps
Branch `trainer_battle` from `group_battle` (or from `main` once the owner has merged that). `[Trainer TNN] <summary>`, one
commit per step, never pushed.

### D156: A "trainer" is a Pokemon that leads a team; no people in the game · **Accepted** (owner, 2026-12-18: "not actual trainers but a group battle, like a team of Pokemon represented by a leader"; no people "at least for now") · trainer_battle, from T05
So a trainer battle is a kind of group battle: where D141–D155 say "trainer", read the leader, and where they say "a
trainer's party", its team. The rules of those decisions (a fixed field, no running, bystanders gone, phases) don't change.
The fox stays: an animal that trades. The plan, its branch and its commits keep their name.

### D157: The leader fights first, and only the active fighters are on the field · **Accepted** (owner, 2026-12-18) · trainer_battle T05, T06a
The owner: "the leader fights first" and "only the active fighters from both sides on the field". So
who waits its turn isn't in the world, whichever side it is on. A flock is different: its leader joins last (D127).

The leader is a creature in the map, not `wild`, with a script and the
component `team {field, members: [{species, level, moves?}]}` (instead of D151's `trainer`, and no NPC carries it). The
leader opens the fight, as it is; the members are made for the battle and come in after it, one at a time. Afterwards it is back in its
place with full HP, as it isn't wild and so not destroyed. *Alternatives:* the leader last, as
a flock's (the session's proposal); a leader that only sends others; a team that stands
around it, as a flock that fights in a field; several at a time (`atOnce` is there).
Settled in T06a: the leader stays in its place until the screen is black. Beaten it is away, not destroyed. `BattleStage::leave` heals
whoever has a `TeamComponent`; the members it made are destroyed, so each battle is against a new, whole team.

### D158: One against one for now, any number per side later · **Accepted** (owner, 2026-12-18: "could be 1-2 or 2-2 or any number in the future") · trainer_battle, from T05
A led battle has `atOnce` 1. That stays a number in the setup, never an assumption, and the stage and the edge treat both
sides as lists. The opponents' side can do it today (`atOnce`, D132). The player's side can't: `BattleSetup::player` is one, and
a team for the player is a plan of its own. The rules are in the [plan](../14_trainer_battle/PLAN.md), *More than one per side, later*.
*Alternative:* sides with several on the player's side in `BattleSetup` now: an API that nothing uses or tests.

### D159: The first team stands left of a field without props, in the meadow of viridian_forest · **Proposed** (session, 2026-12-19) · trainer_battle T08
Who leads whom is the owner's (Q5): `politoed_1` (level 7), then a Charmander (5) and a Bulbasaur (6). It stands at (0.5, 1.6875)
tiles and its `meadow_field` is 4 × 2.25 at (1, 0.5625): the opponents start at (2, 1.6875), the player at (4, 1.6875).
- 4 wide, not the plan's 4.25, so that the chest at its right isn't in it: nothing blocks in the field, as opponents don't walk
  round props.
- Its top at 0.5625, not 0.5: a Politoed at the upper edge still has its health bar in view, which it just touches.
- The leader stands level with the field's middle and half a tile to its left, 5.5 tiles from the flock's territory. *Alternative:* (6, 2),
  FORMAT's example: there the flock ambushes whoever comes to talk.
- The script is the leader's own, `teams/politoed_battle`, with the plan's lines. *Alternative:* a shared one, as `wild_battle`: the lines
  would have to fit every leader.
`ShippedContentTests` checks the place by these rules, with the starting places from `BattleVenue::inField`. Levels and exp are as
the plan has them; they are the owner's to judge in play.

### D160: Directional effects rotate on the right side and are mirrored for the left · **Accepted** (owner, 2026-12-19) · move_effects
The pack's art points right. It rotates with the aim from straight up (-90°) to straight down (90°); an aim to the left is drawn as
the mirror image of the same aim to the right, around the effect's pivot. Straight up and down count as the right side. *Alternatives:* a
full turn, which puts the art upside down on the left; Surf only mirrored and upright for up and down (the session's proposal).

### D161: The effects' own timing leads; a move's data comes from the Pokemon games · **Accepted** (owner, 2026-12-19) · move_effects
Clips play at the pack's speed, and windup and travel are set to match; the balance is tuned later. Type, category and power are those
of the games. Cooldown, range, speed and size have no counterpart there and stay ours. *Alternative:* faster clips that fit
today's windups (the session's proposal).

### D162: Opponents will use the new moves, but not yet · **Accepted** (owner, 2026-12-19) · move_effects, later
Until then they use a dash from slot 1. A new motion treats its user as any combatant, never as the player.

### D163: A wave always breaks; a cast that is broken off vanishes · **Accepted** (owner, 2026-12-19) · move_effects step 2
Surf gets `water/water-cast`, so its windup is 0.42 s (it was 0.25; D161). The wave's end plays however the wave ended: at its range, at
the edge of the field or map, or because its user stopped fighting. It is art only and hits nobody. A cast effect vanishes when its
user is hit, faints or leaves the battle during the windup; after a move was let go it plays to its end. *Alternatives:* an end only at
full range; a cast that always plays out, whose burst would then announce a move that doesn't come.

### D164: A projectile ends at the first thing it meets, and its impact always plays · **Accepted** (owner, 2026-12-19) · move_effects step 3
Ember, Water Gun and Acid (special, 40) and Seed Bomb (physical, 80) fly straight, 0.25 tiles above their user's feet, and end at the
first opponent, wall, solid prop, edge of the field or map, or at their range. A jump clears them. The impact plays once wherever that is
and stands in for `effects.hit`; it is mirrored with the way but not turned, as water and acid run down. *Alternatives:* through
everything, like Surf; an impact only on a target; an impact turned with the aim. Debug F8 gives the player all four, as only the fire and grass
lines learn three of them.

### D165: The impact of a steep shot is two mirrored halves · **Accepted** (owner, 2026-12-19) · move_effects step 3b, amends D164
The impacts are drawn for a hit from the left, so after a shot straight up or down they hung off to one side. Now the steeper the shot
(`s = |dir.y|`), the thinner the impact on the side the shot came from (width 1 at `s` = 0, 0.6 at 1), and from `s` = 0.35 its mirror image
plays with it on the other side, 0.6 `s` wide, so both are equal straight up and down. Below 0.35 the second would be a sliver.
Heights stay, and neither copy is turned (D164). One rule for all projectiles, with no key in the move file. *Alternatives:* two copies at 0.75 or full
width; only for some of the four moves. The hit boxes of all moves are drawn in Debug builds only, in magenta (they were
Surf's alone, in every build).

### D166: A burst goes off around its user or at the aim, a cone walks with its user, and walls protect from both · **Accepted** (owner, 2026-12-19) · move_effects step 4
Two motions, three moves. `burst`: Lava Plume (special, 80) around the user, for the Charmander line, though the games' lists don't show it
learning the move; Whirlpool (special, 35) at the mouse, at most 2.5 tiles away, for the Squirtle line. `cone`: Flamethrower (special, 90), for
the Charmander line. Its user walks while it blows (0.72 s), and the jet goes with it and turns to the point it was aimed at. Each opponent is hit once
per use, and a jump clears all three. A wall, or a solid prop as high as the move, protects whoever is behind it, though the art is drawn over it. A hit on the user
stops a cone, not a burst that has gone off. After the battle neither hits anybody, and the art plays out. *Alternatives:* a cone whose user stands, or that
follows the mouse; nothing blocks, as for Surf; Gust as the cone (its art draws dust on a level floor, which can't be turned).
Proposed by the session and built so: an aim nearer than the cone's range is moved out to the range when the jet starts, or a user who walks past it
would swing the jet around; a cone cut short before it is all the way out just vanishes, as its end shows a full jet.

### D167: A burst hits in an ellipse, and its ring is drawn in two halves · **Accepted** (owner, 2026-12-19, seen in the game) · move_effects step 4
The pack draws rings on a floor in perspective, about three times as wide as high, and our footprints are flat in the same way. So a burst hits in an
ellipse with the art's two radii (`radius`, `radiusY`), which grows as the ring does. A sprite has one depth, so the ring is two one-shots of the same clip, cut along
a level line half of `radiusY` above the middle: what is above sorts at the back of the ellipse, what is below at its front, and whoever
stands inside is between them. The sizes were halved or cut by a quarter to a third after the owner found the art too big and too coarse. `fire/flame-ring` is kept as an alternate art for Lava Plume (docs/15_move_effects §11). *Alternatives:* a circle, which would hit people well above and below the ring; one sprite behind or before everybody.

### D168: An opponent draws its next move at random and walks to where that one reaches · **Accepted** (owner, 2026-12-19) · move_effects step 5, amends D61, D162
All the moves it knows are equally likely. It draws on its first turn and after each attack, so it walks up to the distance of the move it will use, and doesn't back off if it is closer. One
that knows a single move draws nothing, so it fights as before. "In reach" is worked out per motion (`AIMoves`, `BattleAISystem`) with the margin of D61. It stands while it uses a move, also through a Flamethrower, so the player
can step out of the way. *Later* (owner): a state machine that makes a move, rests for a time, and then picks from the available moves by a probability distribution, with constraints such as a
cooldown per move. *Alternatives:* only among the moves in reach, which would nearly always be the long ones; by power and type; weights in the content.
Proposed by the session and built so: after 6 s out of the chosen move's reach it draws again. It walks half a tile a second, so otherwise a player who keeps away would never be attacked by one that drew Tackle.

### D169: An opponent doesn't shoot at a wall · **Accepted** (owner, 2026-12-19) · move_effects step 5
With a wall, or a prop as high as the move, between it and its aim, it holds a projectile, a burst or a cone back and goes on walking towards the player until the way is free. It keeps the move it has
drawn. Tackle and Surf aren't checked: a dash just tries, and a wave goes through walls. It still finds no way round; in a group it passes its turn on after 3 s. *Alternatives:* draw another move;
no check.

### D170: Opponents aim ahead of a walking player from level 7 on · **Accepted** (owner: only from a higher level; the level is the session's, 2026-12-19) · move_effects step 5
Below it they aim at the player's middle, as it is when the windup begins, so walking on is enough to dodge. From `game.json` `battle.aimAheadLevel` (7) on, a projectile and Whirlpool are aimed where the player will be
if they walk on, and changing direction or jumping dodges them. Not if that is behind a wall or past the opponent itself; not for the other moves. 7 makes the Politoed the first that does it: the wild ones and its team are below,
and the Fearow (6 to 7) only tackles. *Alternatives:* always at the middle; always ahead.

### D171: The first Bulbasaurs don't know Seed Bomb, and Politoed learns Water Gun and Whirlpool · **Accepted** (owner, 2026-12-19) · move_effects step 5
Seed Bomb is strong against the player's Squirtle and does 12 to 21 of its 19 HP at levels 3 to 6; every other move of the opponents there does 9 at most. So the two wild Bulbasaurs and the one in the Politoed's team get
`creature.moves` (`moves` in the team) with Tackle and Acid. The species keeps it. Politoed's water moves do less to a Squirtle than its Tackle, but reach farther. *Alternatives:* moves learnt by level, a feature of its own that would change the player's Pokemon too;
a longer wait after strong moves, which doesn't make one hit weaker; Surf for Politoed as well.

### D172: One state machine per opponent: waiting, approaching, attacking, resting · **Accepted** (owner, 2026-12-19) · move_effects step 6a, replaces D129's and D168's bookkeeping
`AIState`, a `std::variant` in `BattleAIComponent` as `ActionState` is (D91), takes the place of `BattleTurn`, `chosen`, `thinkTimer` and `struck`. An opponent has the turn of D129 while it approaches or attacks; against
a single one a turn is always free, so it needs no case of its own. Drawing a move is the way out of waiting, not a state. Hurt isn't one either: it is the `ActionComponent`'s. A turn given up after 3 s gives up its move too.
*Alternatives:* two machines, one for the turn and one for the attack, of which most pairs can't happen; flags as before.

### D173: An opponent rests for 1 to 1.5 s after each move · **Accepted** (owner, 2026-12-19) · move_effects step 6a, amends D54, D61, D129
`game.json` `battle.rest`, one range for all, drawn each time. It takes the place of `battle.linger` and of the jitter after the cooldown. A move that a hit cut short is followed by the same rest, and still gets its cooldown back (D107). Half of
the rests the opponent stands, else it walks round the player, either way, at the distance it is at: it neither follows nor backs off, so it can be answered. There is no rest before the first attack.
So a lone opponent, Tackle-only ones included, attacks less often: with Tackle about every 1.75 s instead of 1.05 s. In a rough simulation (one opponent, always in reach) a player who attacks without a pause keeps 86 % of their HP
instead of 67 %. The flock's attacks don't come more often, as the rest is never shorter than `linger` was.
*Alternatives:* no rest after a cut move, about as hard as before for one opponent; half a rest after it, in which a player who only attacks cuts every move short; 0.5 to 1 s for all, too short to jump, land and answer.

### D174: Every move has its own cooldown, for the player too · **Accepted** (owner, 2026-12-19) · move_effects step 6b, changes D54, amends D107
`CombatantComponent::cooldowns`, one per slot, in place of one for the combatant. An opponent draws only among the moves that are off cooldown and rests on while none is; `isAvailable` in `BattleAISystem` is the place for later rules against a move.
A hit that cuts a move short gives back that move's cooldown only. The player can let another move follow as soon as one is over, so they attack more often than before if they know several; they have no rest.
Opponents' strong moves (2.2 to 2.5 s) hardly ever come twice in a row now, the others may. *Alternative* (the session's proposal): only for opponents, which would have left the player's controls and the balance as they were.

### D175: The odds of a move belong to its slot: 40, 30, 20, 10, and a placed Pokemon can have its own · **Accepted** (owner, 2026-12-19) · move_effects step 6c, changes D168
`game.json` `battle.slotWeights`, the same for every opponent. Only the moves available at that moment count, so two moves come 57 to 43. Which move is in which slot is the order of `moves`, of the species or the placed creature.
`creature.slotWeights`, also for a member of a team, replaces them for one Pokemon: one weight per move, each at least 1, else the start stops; to never use a move, leave it out. The distance doesn't change the odds, and a move may come twice in a row.
Proposed by the session and built so: a move given up after 6 s out of reach (D168) isn't drawn again right then if there is another. *Alternatives:* weights on the move or the species; odds worked out from distance, power or type.

### D176: A beaten opponent is seen hurt, blinks three times and is then gone; the rules don't wait for it · **Accepted** (owner, 2026-12-19) · move_effects step 7b, changes D108
It leaves the battle in the step of the faint, as before (exp, `Won`, the next one joining), and a picture of it stays: its sprite, facing, height and shadow,
without a collider or anything a rule looks for (`FaintEffect`). `hurt` for `battle.hurtTime` (0.2 s), then three times hidden and shown, `game.json` `battle.faintBlink`
(0.12 s) each, 0.92 s in all; that there are three is a constant. One that flew stays in the air. Not the `faint` clip, which some Pokemon lack. Only for one that leaves the world, so not for
a tame one beaten without a venue, and not for the player. *Alternatives:* the real one stays until it has blinked, so that every rule would have to leave it out; all times as constants, or the number of blinks in the content too.

### D177: The win's dialogue and the Outro's fade wait until the last faint is over · **Amended by D186** (2026-12-19: the battle itself goes on until then, after a loss too, and nobody walks) · **Accepted** (owner, 2026-12-19) · move_effects step 7b, amends D152
The facts don't: `BattleEnded` in the open world, the exp everywhere, come at once. Only the script's next step (`won`) begins 0.92 s later, so the player can walk meanwhile and an evolution waits, as for any running script. With a venue the
Outro begins at once (it is decided, nobody moves) but stays clear for that long. After a loss or a flight nothing waits in the open world: one that still blinks does so under the dialogue. In a team the next one
comes 1 s after a faint (`battle.sendOut`), so just after the blink, which `ShippedContentTests` checks. *Alternatives:* the dialogue at once, with the blink behind it; a fade that covers the faint.

### D178: Whirlpool hits only who stands on the map's ground · **Accepted** (owner, 2026-12-19) · move_effects step 7a, changes D166 and D167 for Whirlpool
A whirlpool goes down into the ground, so it does nothing to anybody above it. The burst motion has a key `groundOnly` (default false), set for Whirlpool only: it hits feet at most 1 px
(`BurstSystem::kGroundTolerance`) above the map's ground, z 0. So a hoverer is immune until it has landed (in a battle its feet are never below about 8 px, which `ShippedContentTests` checks), and so is whoever stands on a rock or
a box. The player's Whirlpool does nothing to the flock, and a jump dodges it for nearly all of its 0.55 s, until now for about 0.35 s.
The pool lies on the map's ground, its art too, also when its user stands on a rock; only its way to the aim is at the user's height, or that rock would block it. `height` still says which walls and props are in the way.
Opponents have no rule against using it while the player stands on something: only the Politoed has it, and its field has no props. If that changes, `isAvailable` in `BattleAISystem.cpp` is the place.
*Alternatives:* a hover at `battleHeight` counts as ground; a negative or empty span, which would hit nobody, as `ZSpan::overlaps` is strict.

## Battle state (plan: docs/16_battle_state/PLAN.md)

### D179: A battle is a screen state of its own, above a gameplay state that goes on updating · **Accepted** (owner, 2026-12-19) · battle_state BS05, BS06, replaces D146 and the *Alternative* of D50
`BattleState` has the battle's controls, menus and HUD. The rest of D50 and D146 stays: the battle is on the map, `BattleDirector` in the session runs its rules and phases,
and pause, inventory and dialogues freeze all of it. Which battles have a transition doesn't change either: only those with a venue (D152).
*Alternative* (the session's proposal): `BattleState` runs the session with systems of its own, and everyone else freezes. The owner wants the world to go on.

### D180: `GameplayState` ticks the session, always; the controls come from the state on top · **Proposed** (session, 2026-12-19) · battle_state BS04, BS05
That answers D146's objection: one ticker, and only the input changes hands (`GameSession::steer`). How the systems are divided: D184.
`BattleState` holds a `GameSession &`, the one exception to "overlays get services": the session is `GameplayState`'s, which is below it and so outlives it. *Alternative:* both tick, each its own systems: their order inside a fixed step would break.
Settled in BS04: the view for the aim is `GameSession::cameraView()`, which the drawing uses too, so either state can aim without having drawn. It is the view of the last frame: only a tick or
entering a scene changes it, and a draw follows every update.

### D181: Who isn't in a battle goes on living, but leaves its circle and stays out of it · **Accepted** (owner, 2026-12-19: no freezing, no taking part, no interfering; they leave and stay outside); how is **Proposed** (session) · battle_state BS03
A battle system, `KeepClear`, turns the wanderers' move intents: out of the circle (D139), and never into it. The circle goes with the player, who is faster than they are, so it can run over one: until it is out, it and the fighters walk and
dash through each other, as projectiles pass it already. Props and NPCs without an elevation (the fox) block as before. In a team's field D142 and D144 hold.
One that hops or lands as the circle reaches it does that first, standing: walking on, a hop could cross a low top and a landing end on water.
*Alternatives:* only walking through each other; an edge as a field has: who is inside couldn't move; away, as in a team's field: they would vanish before your eyes.

### D182: The stack follows the director: `GameplayState` opens and closes `BattleState` · **Proposed** (session, 2026-12-19) · battle_state BS01, BS05
It asks `BattleDirector::isRunning()` before and after its tick, and takes the state off with the new `StateMachine::remove(state)`. Not `pop`: a loss opens its dialogue in the tick that ends the battle, and `pop` would close that one.
*Alternative:* a port like `IInteractionPresenter`: the domain would know of the screen, and every test of a battle would need a presenter.
Settled in BS05: whether `BattleState` has steered this frame is asked before the first `followBattle`, so in the frame it is pushed exploration's keys still count, and in the frame after a map change the battle's.
`GameplayState::session()` is new, for the tests of the two states.
Since state_cleanup SC05 (D199) it is `followMode`, which swaps `BattleState` with `ExplorationState` by `StateMachine::replace(which, state)`, in place of a push and a `remove`.
Settled in BS06: `BattleHudRenderer` draws nothing without a running battle, so neither frame behind shows. The line at the next Pokemon goes with `BattleState`. With the shipped times it is over before that
(2 s, but 1.5 s of `Ending` and 0.6 s of `Outro` follow the last faint); after a map change it doesn't go on over the new map any more.

### D183: Branch and commits · **Proposed** (session, 2026-12-19) · all BS steps
Branch `battle_state` from `move_effects`, which `main` equals. `[BattleState BSNN] <summary>`, one commit per step, never pushed.

### D184: Every system belongs to the world, to exploration or to the battle · **Accepted** (owner, 2026-12-19: each state has only the systems it needs); how is **Proposed** (session) · battle_state BS02
One list in one order, as the order inside a fixed step matters, but three groups; the battle's run only while one runs, exploration's only while none does. The session switches them by `BattleDirector::isRunning()`, not the states, which may be a frame behind.
What a battle leaves in the air is ended by one exploration system, `BattleAftermath`. It is for clearer code: the battle's systems had nothing to do outside one, so nothing gets faster that could be noticed.
*Alternative* (the session's first default): no groups.

### D185: In a battle only what a beaten Pokemon dropped can be picked up · **Accepted** (owner, 2026-12-19); how is **Proposed** (session) · battle_state BS03, BS07
A drop carries a `DroppedComponent`; what lies on the map already waits until the battle is over. Drops are new with BS07: D187.

### D186: A battle won or lost ends when its effects do, and nobody moves from the last faint until the next state · **Accepted** (owner, 2026-12-19; a flight has no such ending and stops nobody); how is **Proposed** (session) · battle_state BS02b, amends D177
Only another state, a dialogue or an evolution, may follow a battle's effects. So a phase `Ending` comes after every `Won` and `Lost`: at least `game.json` `battle.ending` (1.5 s, longer than the 1.2 s of a popup), and as long as a move
is in the air, its art plays or a faint is seen. It is decided: moves are interrupted (D104), what flies hits nobody, and the exp came with the faint (D131). `BattleEnded` and the script's next step come after it, and with a venue the Outro.
A lost player's HP is back as the Ending begins, as before, so that a map change can't carry 0 HP over: the bar fills while it stands there.
*Alternatives:* the state stays open after the battle is over: the stack would no longer follow the director (D182); a fixed time only: a slow move could outlast it.

### D187: A wild Pokemon and a team's leader may drop an item, a team's other members coins · **Accepted** (owner, 2026-12-19); how is **Proposed** (session) · battle_state BS07
The owner's answers to Q4–Q6: a potion in 25 % for every species; "only the lead drops items, others drop money/coins", as many as its level, in 50 %; a drop stays until the map changes. It comes as each faints, so a team that comes
back after a loss drops again, as it gives exp again (accepted too).
Coins are an item, `coin`, in the inventory like any other. *Alternative:* a money counter with its place in the HUD: worth it once something can be bought.
Species list their `drops`; the members' is one rule for all, `game.json` `teamDrops`. The session read "the lead" as a led team's leader: a flock is wild, and each of it drops what its species does.
`DropService` in `domain/items/` listens to `OpponentDefeated`, which now has the position and `leader`. A drop lies where the player can walk to, at most 2 tiles away, or there is none. One prefab per item, `prefabs/items/<item>`, checked at load.
*Alternative:* one prefab for all, with one picture: you couldn't see what lies there.

### D188: An item got is shown as "+1 Potion" over the player · **Accepted** (owner, 2026-12-19) · battle_state BS07
`FeedbackPopups` on `ItemGranted`, so also for what a script gives. Pale yellow, beside the red and blue of hits and exp.

### D189: A projectile that hits ends on the middle of its target · **Accepted** (owner, 2026-12-19) · effect_improvements EI01, amends D164
Its impact was drawn where its cube touched the box, which left a gap to the body. The art's pivot goes on the middle of the footprint, at the projectile's height kept within the body. What it hits, and when, stays.
*Alternative:* also moving the art, so that the burst itself is centred (`"centre"` in `clips.json`): the owner preferred the pivot. It stays possible for a single effect.

### D190: A hit flashes its target white once, worked out from its `Hurt` · **Accepted** (owner, 2026-12-19); how is **Proposed** (session) · effect_improvements EI02
A pure function of how long it has been hurt; the renderer takes the larger of it and `SpriteFlashComponent` (the evolution's).
*Alternative:* a system that writes `SpriteFlashComponent`: a second writer beside `EvolutionService`, and a flash could be left over when a battle ends.

### D191: The camera shakes by the share of health the player lost, and only what is drawn moves · **Accepted** (owner, 2026-12-19); how is **Proposed** (session) · effect_improvements EI03
`GameplayState` owns the shake. `GameSession::cameraView()` stays still, so an attack goes where the mouse points.
What a battle draws in the world (the aim marker, the area) takes its view from the new `RenderSystem::cameraView()`, the one this frame is drawn with: so the marker stays under the mouse, and `BattleState` needn't know of the shake.
A new hit starts the shake again, as strong as itself or as what is left of the one before, whichever is more.

### D192: A popup's decorators are functions by value in one list · **Accepted** (owner, 2026-12-19: whatever fits the design); how is **Proposed** (session) · effect_improvements EI04
Each takes a popup and gives back one with what it knows added. The wording: "Super effective!", "Not very effective", and "No effect" in grey (owner).
Damage popups have a 1 px border, by a decorator of its own, `withBorder` (owner, 2026-12-19). It takes the place of the shadow, which the other popups have. The engine draws it: `TextOutline` in `ResolvedText`.
Popups are drawn 1.4 times as wide as the font, at the same height (owner, 2026-12-19: too thin, 1.25 to 1.5 times): `ResolvedText::stretchX`, `FloatingTextSystem::kPopupStretch`.
A damage popup starts just above the target's health bar, and every popup is drawn over the bars (owner, 2026-12-19: it was behind the bar until it faded). `CombatantDamaged::head` says how high the bar was, as a beaten target is gone by then.
*Alternative for the border:* the text eight times in dark under itself, without a change to the engine: the copies add up, so a fading text would turn dark.
*Alternative:* the classic chain of classes, each owning the one inside: worth it for behaviour wrapped at run time, but a popup is a few values made once.

### D193: A move without effect is a fact of its own, and doesn't hurt · **Accepted** (owner, 2026-12-19: only who flies, not who dodged; and the details below) · effect_improvements EI05, amends D178
`MoveHadNoEffect` with its reason, for a flyer over a `groundOnly` burst and for a type that does nothing (×0). It interrupts nobody. One who jumped or stands on a rock dodged the move: no event.
Who flies is who is in the mode `Flying`, so also one that is landing, until it touches down, and one still higher than the burst. The move's hit effect isn't played. `MoveHit::noEffect` is an optional reason, the event's own
enum: no reason is a hit, so no system that only hits had to change. The same flyer is told once per burst.

### D194: Surf is a thin front that turns with its aim, drawn as two lines of foam · **Accepted** (owner, 2026-12-19); the numbers are **Proposed** (session) · effect_improvements EI06, EI07
The motion `wave` has `width` and `depth` in place of `size`: 1.3 by 0.25 tiles, 2.75 tiles at 4.5 tiles/s, so it reaches as far as before, 3 tiles. Its back starts at its user's middle, and it hits when it arrives, the nearest first.
The sheet is made by a script from the pack's `shoreline-foam` (0.10, CC0): two lines, recoloured, the second the mirror image of the first (owner). A jump over it gets much easier.
The script also turns the foam by a quarter, so it points right like all art, and D160 holds for waves too. The plan had the game turn a wave's art by 90° more: an exception in the code for what the sheet can say.
*Alternatives:* the side view of `tidal-wave`, which stands on its side when aimed up or down; the foam as it is, nearly black on grass.

### D195: A dropped item bounces, and can be picked up from its first landing on · **Accepted** (owner, 2026-12-19); how is **Proposed** (session) · effect_improvements EI08, adds to D187
Only its drawing is raised; its place is fixed from the start. Items of the map and from scripts lie still.
The bounces follow one gravity, so `game.json` `dropBounce` needs only the first arc, how many bounces and the share of the speed a landing keeps: 0.4 tiles in 0.4 s, then 0.14 and 0.05.
While it bounces it has a shadow as wide as its picture, not as its collider, which is twice that; lying still it has none, like the items of the map.

### D196: A state is given only what it uses · **Accepted** (owner, 2026-12-20); how is **Proposed** (session) · state_cleanup SC01
The overlays get a `UiContext` (input, states, resources, the UI font) and their own service, not the whole `GameContext`. `GameplayState` keeps that, as it makes the session.
*Alternative:* leave `GameContext`: shorter to pass, but no constructor says what its state can change.

### D197: `BattleState` reads the session and steers the player, no more · **Accepted** (owner, 2026-12-20); how is **Proposed** (session) · state_cleanup SC02, amends D180
It holds a `const GameSession &`, a `PlayerInput &` and the `InventoryService &`, so it can't tick the world or change it. `PlayerInput` is the session's, and `GameSession::steer` forwards to it.
*Alternative:* an interface with `steer`, implemented by `GameSession`: a virtual call for one implementation.

### D198: One table says when a system runs: in exploration, in a battle, under an overlay · **Accepted** (owner, 2026-12-20); how is **Proposed** (session) · state_cleanup SC03, amends D184
`RunsIn` is a set, in place of the three groups. `GameSession::playOutEffects`, a second list by hand, becomes `tickUnderOverlay`, which runs the same table. Battle or exploration is still asked of the director at each system.
Lifetimes then run in fixed steps under an overlay too.
*Alternative:* a second scheduler for the overlay: two lists again.

### D199: An overlay says how much it freezes, and the player's controls outside a battle are a state too · **Accepted** (owner, 2026-12-20; `ExplorationState` confirmed before SC05); how is **Proposed** (session) · state_cleanup SC04, SC05, amends D180 and D182
`IGameState::stillsBelow()`: a menu holds the effects below it, a dialogue lets them play out. `GameplayState` needn't remember who opened what.
`BattleState` answers true too in the frame it opens a menu: it blocks in that frame, as the menu isn't on the stack yet (SC04). So does `ExplorationState` (SC05).
`ExplorationState` or `BattleState` is right above `GameplayState`, which keeps the session, the tick and the world's drawing. They are swapped where they stand, with a new `StateMachine::replace(which, state)`: a loss pushes its dialogue in the
tick that ends the battle, and a pushed state would land above it.
*Alternative:* a plain class for the exploration controls in `GameplayState`: the fallback, without a change of the engine.

### D200: The systems that look redundant stay · **Accepted** (owner, 2026-12-20) · state_cleanup
`VelocityIntegration` finds nothing to move in the RPG: whoever has a velocity has a `MovementStateComponent` too. No shipped map has a `touch` trigger, which `TouchDetect` looks for. `WaveRenderer` draws a wave without art, and Surf has some.
They cost next to nothing, and content or code to come may use them.
*Alternative* (the session's proposal): remove the first and the last, and merge `TouchDetect` with `ProximityDetect`.

### D201: The biomes' art keeps its 40 px a tile, and each biome has its folder of props · **Proposed** (session) · sceneries SN01
`pixelsPerTile` is 40, so a tile is drawn 3.2 times as large; the older art is scaled down from 256 px. 12 names are there twice, so `props/<biome>/<name>`.
*Alternative:* the art at 128 px a tile, enlarged beforehand: the same picture, only larger files.

### D202: A blueprint paints the Tiled map, which stays the source of the scene · **Proposed** (session) · sceneries SN02, adds to D49
Fifteen scenes, changed after feedback, are quicker and more alike as text: the edges of paths and water, the trees and the walls follow from it. A scenery is edited in its blueprint for as long as it has one.
Tiles that the art lacks are composed from it by a script, `make_junction_tiles.py`.
*Alternative:* painting each map by hand in Tiled: possible at any time, by taking it out of the blueprint.

### D203: Water and lava block whoever walks, ice doesn't, only its hole · **Proposed** (session) · sceneries SN01
Lava is `water` for the engine: flyers cross it. The frozen lake is drawn as solid ice, so it can be walked on. To change that is a matter of `frozen.tileset.json`.

### D204: Under a bridge lies the same picture from a tileset without terrain · **Proposed** (session) · sceneries SN01
The strongest terrain of all layers counts, so nothing laid over water makes it walkable. `<biome>_crossing` is the same image with nothing in `tiles`, used for the cells under a bridge.
*Alternatives:* a `bridge` terrain in the engine that beats water: C++ for what content can say; copies of the water tiles in the image.

### D205: Edges drawn inside a tile are walls of their own, not terrain · **Accepted** (owner, 2026-12-21: nothing invisible may block); how is **Proposed** (session) · sceneries SN03
A tile blocks as a whole, so the cliff's tiles also stopped the player on the grass above it. The cliffs are `ground` now, and the painter puts `props/blocker` boxes along the drawn edge, with steps at the round corners. A forest's wall follows the feet of its trees.
*Alternative:* a collision shape for each tile in the tileset and the engine: better for maps painted by hand, but C++ for what boxes can say.

### D206: A signpost says the scene's name and what lies which way, written by the painter · **Accepted** (owner, 2026-12-21: what it says); how is **Proposed** (session) · sceneries SN10
Every signpost of a scenery runs `signs/<scene>`, one interaction for each scene, which `make_sceneries.py` writes from the names and the exits. So it can't differ from the way the exits lead. With four exits it has two pages, as the box holds four lines.
*Alternative:* a text for each signpost by hand: they could say different things, but 34 of them to keep right when an exit moves.

### D207: The new objects of a biome go into the image it has, not into one of their own · **Accepted** (owner, 2026-12-21); how is **Proposed** (session) · sceneries SN11
`make_scenery_objects.py` draws them and writes them below the owner's art in `<Biome>_Objects.png`, with their frames and prefabs. The owner's part of the image is never touched.
*Alternative:* an extension pack for each biome (a second image and sheet): the owner prefers one place for all.

### D208: A Pokemon is drawn, and blocks, by its real height · **Accepted** (owner, 2026-12-21: by the actual size); the rule is **Proposed** (session) · wild_pokemon WP02
The body is `0.5 * height^0.6` tiles, from 0.28 to 1.5; `import_pokemon.py` writes the `sprite.scale` that gives it, from the species' `height` and the body drawn in the `Idle` frames. The picture files stay as they are.
*Alternatives:* true to scale: an Onix would be 29 times a Spearow; a size for each Pokemon by hand: nothing would keep them consistent.

### D209: Opponents circle at a distance from edge to edge · **Proposed** (session) · wild_pokemon WP01, changes D129
`battle.circle` is 1.25 tiles between the bodies, each taken as half the diagonal of its box, in place of 1.5 between the middles, and never farther than `reserveCircle`. So a large one is out of every dash's reach too. The reserves' circle and the battle's area (D139) stay.
*Alternative:* 1.5 made larger for all: small ones would circle too far away, and the reserves out of the view.

### D210: Seven Pokemon live in each biome, in four rarities · **Accepted** (owner, 2026-12-21) · wild_pokemon WP04–WP06
Common in all three maps, uncommon in two, rare in one, ultra rare one at one spot. Who: [POKEMON.md](../20_wild_pokemon/POKEMON.md); the owner put Muk for Quagsire, Lapras for Piloswine and Dratini for Lapras.

### D211: A biome's rarities are in its blueprint, which checks them · **Accepted** (owner, 2026-12-21) · wild_pokemon WP06
The table `WILD` has each species' rarity, levels and maps. `make_sceneries.py` stops, and paints nothing, if the placements don't match. The game has no use for them yet.
*Alternative:* an asset kind of its own: for a game that shows or rolls rarities.

### D212: Caught and beaten Pokemon come back when the map is entered again · **Proposed** (session) · wild_pokemon WP06
All, the ultra rare too, as beaten ones do today.

### D213: A throw uses up a Pokeball, and every ball bounces on the ground · **Accepted** (owner, 2026-12-21) · wild_pokemon WP08, WP09
Ten at the start (from the fox, D226). The ball bounces whether it hit a Pokemon or not; one that caught nobody lies there and can be picked up again.

### D214: One can throw at Pokemon that walk about and in a battle · **Proposed** (session) · wild_pokemon WP08, WP10
Not during a dialogue. Only wild ones can be caught.

### D215: A team has six, with the one that is played · **Accepted** (owner, 2026-12-21) · wild_pokemon WP07, WP11
With a full team no ball is thrown until one is released.

### D216: The player's entity changes its Pokemon; the others are records on it · **Proposed** (session) · wild_pokemon WP07
So the camera, the inventory, the input and the battle keep the id they know.
*Alternative:* an entity for each, as in the opponents' teams: every place that holds the player's id would have to follow it.

### D217: The exp goes to who fights when the opponent faints · **Proposed** (session) · wild_pokemon WP12

### D218: After a battle that was won, the fainted stand up with 1 HP · **Accepted** (owner, 2026-12-21) · wild_pokemon WP12
Nothing can revive yet. The leader leads again. When all have fainted the battle is lost, and all are healed, as the one is today.

### D219: The other stages the owner downloaded are there to evolve into · **Proposed** (session) · wild_pokemon WP04a, adds to D210
25 species that live in no biome. Those that evolve by a stone, a trade or a move in the original games do so by level here, as every evolution does. The levels: [POKEMON.md](../20_wild_pokemon/POKEMON.md#evolutions).

### D220: `sprite.scale` bends towards 2 and never reaches it · **Accepted** (owner, 2026-12-21: a limit of 2 by a tanh); where it starts is **Proposed** (session) · wild_pokemon WP02, amends D208
Up to 1 the scale is what the height asks for, above it `1 + tanh(s - 1)`: smooth at 1, so what is hardly enlarged stays exact. Dragonair gets 1.91 in place of 2.52, Onix 1.76 in place of 2.01.
*Alternative:* `2 * tanh(s / 2)` for all: it makes the small ones smaller than they are today, a Spearow by 6 %.

### D221: The ten moves of the wild Pokemon: the games' power, our times and distances, and art that fits from every side · the art **Accepted** (owner, 2026-12-21, seen in the game); the numbers **Proposed** (session) · wild_pokemon WP03
Power, type and category are the original games' (D161). Cooldown goes with power beside the moves there were: 1.2 s for a projectile of 40, 1.4 for 50, 2.4 for 85; a dash of 50 takes 1 s and one of 60 1.2, against Tackle's 0.8. All five dashes keep
Tackle's tell and dodge, and the longest, Wing Attack (1.15 tiles), stays below `battle.circle` (1.25). Bulldoze is wider than Lava Plume but weaker, and misses who flies or jumps. The numbers: [POKEMON.md](../20_wild_pokemon/POKEMON.md#6-new-moves).
A dash's `hit` is never mirrored, so two effects that point to the right gave way to others: `palm-strike-burst` to `pommel-stun` for Force Palm, `air-burst` to `wind-gust` for Wing Attack. Metal Claw has `x-slash`, for its colour. Rock Throw's stone is cut out of
the pack's `boulder-toss` by a script, and `clips.json` can now move a clip's pivot.
*Alternative:* mirror `hit` with the dash's direction, in C++: then `palm-strike-burst` would do. Not needed for one move.

### D222: Ponyta's box comes from the medium shadow, not from the small one of its folder · **Accepted** (owner, 2026-12-21, seen in the game) · wild_pokemon WP04, amends D64
The folder's `ShadowSize` is small, as a Spearow's, so a horse of 1 m had a box 0.19 tiles wide, narrower than a Squirtle's (0.24), and a shadow as narrow. A move could go past where its body is drawn. `SHADOW_SIZES` in `import_pokemon.py`
names the Pokemon whose folder is overruled: only Ponyta, now 0.33 wide. The other small ones (Oddish, Starly, Spearow, Zubat) are small.
*Alternative:* the box from the width of the body for all: it would change every Pokemon there is.

### D223: The stairs of a platform are open for 0.75 tiles · **Accepted** (owner, 2026-12-21) · wild_pokemon WP06, changes the 0.4 of SN03
Wider than the widest Pokemon (Dragonair, 0.66), as the player may become one: from about a Lairon up (0.44) nobody fitted, and 13 items on eight maps couldn't be reached. The steps are still drawn 0.4 wide, so a large one is drawn over the cliff beside them.
`preview_scene.py --check` walks every map with the player's box and with the widest one.
*Alternative:* wider steps in the art of five biomes.

### D224: An ultra rare Pokemon stays within a tile of its spot · **Accepted** (owner, 2026-12-21) · wild_pokemon WP06, adds to D210
By `wander.allowedTiles`, the nine tiles around its place. A wanderer goes up to two tiles at a time from wherever it is, so it would leave its spot within minutes. The others wander as before.
*Alternative:* it wanders too, and "one spot" is only where it starts.

### D225: A new leader changes places with the old one, and not in a battle, a script or a jump · not in a battle **Accepted** (owner, 2026-12-21); the rest **Proposed** (session) · wild_pokemon WP07, adds to D216
The old leader waits where the new one waited, so the others keep their order, and leading again with the same place undoes it. The battle's part ends with WP12, where the team fights. An evolution belongs to
its Pokemon: one that waits is asked for again when that Pokemon leads again, also if it was cancelled.
*Alternative:* the old leader goes to the end: then the order changes with every change, and after a battle the old one would have to be looked for.

### D226: The first ten Pokeballs are a gift of the fox in `viridian_forest` · **Accepted** (owner, 2026-12-22); how it is given **Proposed** (session) · wild_pokemon WP08, amends D213
The script `gifts/first_pokeballs`, once. It starts by itself when the player first comes within 0.75 tiles of the fox, as an ambush does. The fox has a "Talk" too, for the same script: a proximity that is met during a battle or another script is lost until one leaves and
comes back. Once given, "Talk" is gone and the trade is left. The fox in `countryside/village` only trades, as before.
*Alternative:* a list of items in the player's prefab or in `game.json`: then nobody tells the player that there are balls, or which key throws one.

### D227: How a ball flies and where it lies · that it lies at the nearest free spot **Accepted** (owner, 2026-12-22); the rest **Proposed** (session) · wild_pokemon WP08, adds to D213 and D214
- **The aim** is the mouse, at most 4 tiles away. On a Pokemon's picture it means that Pokemon, the foremost of several, at the middle of its body: so one hits who flies, and a click on the head doesn't go over it.
- **What stops it:** the body of any Pokemon but the thrower, at its height; walls and solid things as high as it flies; in a battle with a field, the edge of the field. It flies over what is lower, and over water.
- **Where it lies:** the nearest place the player can walk to, within two tiles, as a drop (D187). From the middle of a lake that is too far, so it is looked for on the way back to where it was thrown. No ball is lost.
- **When:** also in a jump, and in a battle, but not while the player uses a move or is hurt. A press that comes too early isn't kept, as an attack's is (D99). One ball is in the air at a time; it can be picked up once it lies still.
- **Without a ball**, or with a full team (D215), nothing is thrown and a line over the player says why.
*Alternatives:* several balls at once: with every throw a catch, a few quick presses would empty a flock. The ball gone where it can't be reached: the owner chose the free spot.

### D228: Who is caught is red for half a second and goes into the ball, which is used up · the red and its time **Accepted** (owner, 2026-12-22); the rest **Proposed** (session) · wild_pokemon WP09, adds to D213
- **Red, not white** as first planned: a silhouette in one red for `capture.flash` (0.5 s). Meanwhile it shrinks into the ball, slowly at first, so that it is seen in its size. The ball waits in the air, then falls and bounces as any other.
- **The ball** lies there for half a second more and is gone. It is no item from the catch on, so nobody picks it up.
- **Decided at the hit:** the Pokemon is in the team and out of the world in that step, with the HP and moves it has. A map change or a dialogue can't lose it. A script that was about to start a battle with it ends without one.
- **Who isn't caught:** one without `wild`, the leader of a team, and who is in a battle (until WP10, D229). One that walks about beside a battle can be. If the team is full by the time the ball hits, it falls off.
*Alternative:* the whole picture tinted instead of one red: the shape stands out less on red Pokemon, and the flash shader has the silhouette already.

### D229: A wild Pokemon can be caught in a battle, also one that waits in reserve · the line and the reserve **Accepted** (owner, 2026-12-22); the rest **Proposed** (session) · wild_pokemon WP10, adds to D54, D186 and D214
- **It leaves without a defeat:** no exp and no drops. Who waits in reserve joins, as after a faint.
- **The end:** if it was the last one the battle ends as `Caught`, and the script says "Gotcha! Mareep has joined your team.": the name is `{caught}` in the text. If others were caught and the last one faints, the battle is won.
- **Nobody moves until the ball lies still**, as after the last faint (D186), and then the line comes.
- **Who isn't caught:** any Pokemon of a team, and nobody once the battle is decided, so a ball in the air when the player loses falls off.
*Alternative:* the exp of a defeat for a catch too, as in the newer games: then catching is always the better choice.

### D230: Who waits first in the team comes in first, and the team's screen opens in a jump too · **Accepted** (owner, 2026-12-22); the rest **Proposed** (session) · wild_pokemon WP11, adds to D215 and D225
- **The order** is that of the fight: when the leader faints, the first who waits comes in (WP12). Until then it changes nothing else.
- **T** opens the screen outside a battle, in a jump and while hurt too. "Make leader" then says why it can't be done now; moving and releasing can.
- **The leader** can't be moved or released: another has to be made the leader first, and the two change places (D225).
- **Releasing** asks first, with "No" chosen, and is for good.
*Alternative:* the screen stays shut while the leader can't change: then a key does nothing, and nobody says why.

### D231: The next of the team comes in where the last one fell, a second later · **Proposed** (session, 2026-12-22), its "can't change by choice" superseded by D233 · wild_pokemon WP12, adds to D146, D217, D218 and D230
- **The pause** is `battle.sendOut` (1 s), in the open world too. The one that fainted blinks and is gone; the opponents wait; then "Go, Mareep!". The new one has no cooldowns.
- **Who:** the first who waits with HP left. The player isn't asked, and can't change by choice in a battle.
- **After the battle** the leader leads again and the others wait in their old places, those caught meanwhile behind them. Who fainted has 1 HP. After a lost battle all have full HP.
- **Exp** goes to who fights as the opponent faints, all of it. One that reaches its evolution's level while it stands in evolves once it is made the leader: the evolution's screen is about the player's Pokemon.
- **Both faint in one step:** with the last opponent the battle is won, and the player has 1 HP.
- **"Make leader"** needs no rule for one with 0 HP, as nobody has 0 HP outside a battle.
- **The inventory** stays shut during the pause, as nothing can revive.
- **The HUD** shows "Team 2/3" in a battle, for a team of more than one.
*Alternatives:* a menu to choose who comes in: it stops an action battle, and the order in the team's screen says it already (D230). The one that stood in goes on leading: against D218.

### D232: Under the map's top edge the health bar and the damage lie over the head · **Proposed** (session, 2026-12-22) · wild_pokemon WP13, adds to D134 and D208
- **The bar** and the numbers of a hit never go above the map, so they can be read wherever one stands. Before, they were outside the picture for a tall Pokemon near the top: an Onix's by up to 1.5 tiles.
- **The head** is still cut off there: the camera shows nothing beyond the map, and there is no ground to show. It happens in `route_1` and `viridian_forest`, which have open ground up to the edge, and on the paths that leave three other maps at the top.
*Alternatives:* a wall along the top of the two old maps: it takes a fifth of their height for the sake of a few Pokemon. The camera goes past the edge: black above the map.

### D233: In a battle the mouse, E and Q attack, and 1–6 switch the Pokemon · **Accepted** (owner, 2026-12-22; tested and seen in the game) · changes D55 and D231
- **Attacks:** left click, right click, E and Q use move slots 1 to 4, aimed at the mouse. "The last move again" has no key any more.
- **Outside a battle** a left click interacts, as E does (owner, 2026-12-22): with who the player stands before, wherever the mouse is. It also goes on in a dialogue.
- **1–6** are the places of the team as before the battle, 1 being who led: a number means the same Pokemon all through the battle.
- **The switch is at once**, in the same place, without the pause after a faint. Each keeps its own HP.
- **The cooldowns stay**, slot by slot, so switching to and fro doesn't make a move ready sooner.
- **Not** in a move, while hurt, in the air, in a pause, or to one that has fainted. A press refused does nothing and isn't kept.
- **Known:** a projectile already in the air hits with the stats of who is out as it lands.
*Alternatives:* a pause as after a faint: the opponents would wait too, so a switch would be a break from the fight. Cooldowns for each Pokemon: more to keep, and six times the moves.

### D234: The engine gets a physics toolkit, not a physics engine, and Mover is the likely next change · **Accepted** (owner, 2026-12-22); how is **Proposed** (session) · physics PH01–PH06
`engine/physics` holds functions and value types: boxes, sweeps, shapes, arcs, the spatial grid. It has no world, no step and no rules. Mover ("move this body and stop at what blocks it", with the game's rules handed in) gets a plan of its own afterwards.
The analysis is in [docs/21_physics](../21_physics/README.md).
*Alternatives:* Mover at once: too much changes in one go. A rigid-body simulation, own or Box2D: neither game has mass or forces, and it would break the order in which the Pokemon move (D39, D96).

### D235: The engine understands a box's height, but is handed everybody's z · **Accepted** (owner, 2026-12-22) · physics PH01, PH03, amends D79 and D80
A box is x, y and an optional vertical span. `Volume`, `ZSpan` and `volumeOf` go into the engine, which until now only stored a collider's height. z stays in the RPG's `ElevationComponent`, read through `ElevationQuery::zOf`. Flappy never mentions a height.
*Alternatives:* x and y only: the RPG's jumps couldn't use it. z in `PositionComponent`: 59 source files name it, and everybody would carry one. A height component in the engine: nothing there would read it.

### D236: The engine has one law of falling, in two forms · **Accepted** (owner, 2026-12-22) · physics PH05, PH07, amends D234, keeps D79 and D82
- **By the time:** `Ballistics::heightAt`, for an arc known from its start. The RPG's jump, unchanged (PH05).
- **By the step:** `Ballistics::step` moves a height and a speed on by `dt`, for a speed that can change in mid-air. Flappy, and a third game (PH07). It goes by the average of the speed before and after, so it gives the same curve as `heightAt`.
- **The engine still moves nothing by itself:** `step` is a function of what it is given. Take-off, landing and hovering stay with each game.
- **Flappy's `flapSpeed` goes from 560 to 552.5** (`gravity / 120 / 2` less). At its 120 steps/s the flap is the one of today, 84.8 px high, to about 0.01 px. Only the fall before the first flap differs: about 4 px less after half a second.

It replaces the proposal "Falling stays each game's own", under which the engine had no gravity and a third game would have written its own.
*Alternatives:* the RPG steps too: its `Airborne` and the jump clip's progress would be rewritten for the same curve; it can still change when something needs it, such as an upward knockback. Flappy's present way for both: the RPG's jump would be about 6% lower. A jump multiplier for Flappy: a second setting for what `flapSpeed` sets.

### D237: Who is a mover, who passes whom and what can be stood on are named rules, apart from the geometry · **Accepted** (owner, 2026-12-22) · physics PH02, adds to D86 and D181
`BodyRules` in place of checks for an `ElevationComponent`. The search for what is underneath gives the entity and its top; `SessionNavigation` adds the draw depth.
*Alternative:* a tag component for movers: a second thing to add wherever an elevation is added.

### D238: `SpatialIndex` goes into the engine although only the RPG uses it · **Proposed** (session, 2026-12-22) · physics PH06, amends D39
Mover has to find who is near. The index knows no components, so it moves as it is. What is indexed, and when, stays with `SessionSpatial`.
*Alternative:* leave it until a second game needs it, as with the tile map (ARCHITECTURE §10): right only if Mover isn't coming.

### D239: Mover is a function that slides a step, not a `BodyMover` with a policy · **Accepted** (owner, 2026-12-22) · mover MV02, MV03, replaces the outline of D234, keeps D25 and D39
`engine::Slide::move(from, delta, isFree)` tries x, then y from where that ended, and gives back the place and which axis was blocked. It knows no registry, index, height or rule. The RPG's question "is this step free?" gets one place, `StepRules::isFree`, over the `INavigationQuery` it has.
The dash asks the same question but keeps its own loop: it stops on its line, and a slide would leave it.
*Alternatives:* `BodyMover` with `BodyPolicy`: its policy would live in `session`, which `ecs` may not include, and it treats a walk and a dash alike. An engine query for bodies with a filter: sound, when a second game has solid bodies. A sweep to the exact contact: it changes where everybody stops.
`SpatialIndex` stays in the engine (D238), although this Mover doesn't need it.

### D240: A hit can push its target, by how far each move says · **Accepted** (owner, 2026-12-22); how is **Proposed** (session) · mover MV04, amends D101 and D105
`"knockback"` in a move, in tiles, 0 if left out. `Hurt` carries it as a velocity, and `MovementSystem` moves the hurt one by it in its own turn: walls, water, a battle's edge and falling hold as in a walk. It keeps its facing.
The push goes from the attacker's middle to the target's, evenly, for as long as the Hurt lasts; a new hit replaces it. The pushes of a step's hits are worked out before the first is applied, as that may put a dasher back at its origin: the order decides no direction (D106; owner, 2026-12-22). At a wall it slides along. It may take the player onto a warp or past the flee distance, as walking may. The content check allows at most 480 px/s, so nobody is pushed through something thin.
*Alternatives:* one value for every move, as `hurtTime`: a Tackle and an Ember would push alike. A motion of its own, as D101 expected: Hurt goes through `MovementSystem` already (D105), so it would be a second collision. Stopping dead at a wall: more code for a stiffer look.
