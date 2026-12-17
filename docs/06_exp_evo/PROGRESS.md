# Experience and evolution progress

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Target: [ARCHITECTURE.md](ARCHITECTURE.md) ·
Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D64 onwards), shared with the refactor, asset and battle plans.
Before this: the [battle plan](../05_battle/PROGRESS.md) (B01–B12), finished.

## Next step

**None: the plan is finished** (E01–E10). All ten steps are done and their tests pass; the branch `exp_evo` is merged
into `main`. New work: ask the owner, then start a new plan folder (see the `rpg-engine-dev` skill).
**The owner runs the tests**: see *How to use this plan* in the plan.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → ENNa/ENNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| E01 | The starters' art: forms from the importer ⚑ | done | 9471ba6, 5fa3373, 268e251 | 2026-12-16 | D64, D70 Q4. Tests pass (after 5fa3373, a test bug); 1 new game test, 2 changed. 268e251: the Charmander had started inside the red banner. 10 forms; the forest Charmander is `pokemon/charmander`; sheet `pokemon` and `pokemon.jpeg` removed |
| E02 | The player is a starter | done | 7a5ae23 | 2026-12-16 | D64, D70 Q1. Tests pass; 1 new game test, 3 changed. Squirtle L5, 19 HP; collider, depth, bar from `forms/squirtle` |
| E03 | Species: growth, yield, evolution; the curves ⚑ | done | 1f3414b | 2026-12-16 | D65, D69, D70 Q2. Tests pass; 10 new game tests, 1 new engine test, 2 changed. Chains at 7 and 10; `SessionContent::forms`; `ComponentAssetRepository::forEach` |
| E04 | `HealthService`: one writer of HP | done | fc247be | 2026-12-16 | D66. Tests pass; 7 new game tests, 6 test files adapted to the constructors. `HealthComponent` lost `Heal`/`Damage` |
| E05 | Experience and levels | done | 9f5e582 | 2026-12-16 | D65, D68. Tests pass; 13 new game tests, 1 changed. `BattleEnded` carries the opponent ⚑; `Experience.h` moved to ecs/battle; F7 (Debug) |
| E06 | The player HUD | done | fe1a11d | 2026-12-16 | Tests pass; 7 new game tests, 0 changed. `PlayerHudRenderer`; `game.json` `playerHud` (`GameConfig::playerHud`); test manifests got the new field |
| E07 | Sprite flash (engine) ⚑ | done | a132e9a | 2026-12-16 | D67. Tests pass; 1 new engine test. `ResolvedSprite::flash`, `SpriteDraw::flash`; the shader in `SFMLRenderer`; `SpriteFlashComponent` (nothing adds it yet) |
| E08 | Evolution: the domain ⚑ | done | 4737e9a, 19bd90b | 2026-12-16 | D64, D69. Tests pass (after 19bd90b, a test bug: the session fixture has 5 prefabs); the owner saw the evolution in play. 16 new game tests, 2 new engine tests, 4 test files changed. `EvolutionService`, `IEvolutionPresenter` ⚑, `EvolutionTimeline`; `ProgressionService` takes both ⚑; `SessionDeps::evolutionPresenter` ⚑; `PrefabLibrary::apply`, `AssetDatabase::idOf` (engine); stage `EvolutionCheck`; `game.json` `evolution` |
| E09 | Evolution: the screen | done | eab4ad2, 6bc925c, 8ee3e58, 627c0ee | 2026-12-16 | D67, D70 Q3. Tests pass (after 627c0ee, a test bug: collider boxes as `resolve` builds them); the owner saw the evolution and the wrapped text in play. 15 new game tests, 1 test file changed. The stuck-collider fix first (owner): `FreeSpot`, settled in `GameSession::applyForm`. `EvolutionState`, `EvolutionAnimation`, `CancelEvolutionCommand`; `EvolutionService::token` |
| E10 | Content, and the docs refresh | done | 1d9741c, d438363 | 2026-12-16 | D70 Q2. Tests pass. 2 new game tests, 2 changed (ShippedContent). A second wild Pokemon per map (charmander_2 on route_1, bulbasaur_2 in viridian_forest, level 3–4); new module page game-progression; 9 docs checked against the code and fixed |

## Discovered issues (not yet assigned to a step)

| Found in | Issue | Proposed step |
|---|---|---|
| planning | A defeated wild Pokemon is destroyed, and only re-entering its scene brings it back. The chains evolve at 7 and 10 for now (D70 Q2); the real levels need many more wild Pokemon, or wild ones that come back | partly done in E10 (two per map, 3–4 wins to level 7); the rest is later content |
| planning, checked in E08 | An evolved form's collider may be larger, or offset differently (wartortle's sits 4 px higher than squirtle's; the third stages are 22×8, not 14×6), and overlap a solid collider or an impassable tile where the player stands. Checked against the code: `MovementSystem` tests the moved box, and a box that already overlaps stays overlapping after a 1–2 px step, so **every move is refused and the player is stuck**. Not fixed in E08 (outside its scope). Fix proposal: when the current box is already blocked, allow a move whose box overlaps no blocker the current box doesn't (or push the evolved form out on commit) | done in E09 (eab4ad2): `FreeSpot::settle` moves the creature to the nearest free spot within a tile after a form change |
| planning | `BattleEnded` is published after a defeated wild opponent is destroyed, so its data is gone | done in E05: `BattleEnded` carries the opponent's species, level and wildness |

## Session log

Newest first. One entry per session.

```
### YYYY-MM-DD — ENN <title> — <done | done, tests pending | partial | split>
- Changed: <files/areas, 1–3 bullets>
- Behaviour change: <none | describe>
- Tests: <command, new test names>
- Not verified: <what and why>
- Next: <step>
```

### 2026-12-16 — E10 Content, and the docs refresh (1d9741c, d438363) — done, tests pending
- First: E09 marked `done` (406e9f1; the owner ran the tests and played the evolution).
- Changed (content, 1d9741c): `maps/route_1.tmj` gets `charmander_2` (`pokemon/charmander`, level [3, 4],
  `wild_ambush` within 1.5 tiles, open ground north-east); `maps/viridian_forest.tmj` gets `bulbasaur_2`
  (`pokemon/bulbasaur`, level [3, 4], `wild_battle` on a press, open ground north-west); scenes regenerated with
  `import_tiled.py` (`--check` matches). From level 5 (135 exp) to 7 (236) takes 101 exp: a win at level 4 gives
  35–36, at level 3 26–27, at level 5 44–45, so 3–4 wins (the four of one round trip give 106–160; 1d9741c's message says 170, a slip).
- Changed (docs): new `docs/01_architecture/modules/game-progression.md` (the curves, both services, the port, the
  timeline, forms and `FreeSpot`, the carry over, the screen flow, the events); docs/01_architecture README; module pages
  game-battle, game-domain, game-ecs, game-events, game-session, game-state-ui, engine-render; ARCHITECTURE.md §5.2,
  §5.4 (HealthService, ProgressionService, EvolutionService, IEvolutionPresenter), §5.6, §9 (two rows);
  FORMAT.md (`creature` adds `ExperienceComponent`, the shipped battles); the skill (no plan running; recipes "Add a
  Pokemon" with forms, new "Add an evolution chain"); this folder's README.
- Found wrong in the docs (against the code): game-domain listed neither `health/` nor `progression/` and said the
  heal effect writes `HealthComponent` (it calls `HealthService::heal`); game-events had no `ExperienceGained`,
  `LeveledUp`, `Evolved`, and `BattleEnded` lacked the opponent's species, level and wildness and its subscriber
  (`ProgressionService`); game-ecs's `PlayerCarryOver` lacked creature, exp and stats; game-state-ui lacked F7
  (`DebugLevelUpCommand`, `GameplayIntent::debugLevelUp`), `MakeEvolution`, the exp and level popups, the flash and
  the dialogue wrap; engine-render's `RenderSystem` row lacked `viewportSize` and `textWidth`; game-battle's assets row
  and HP note were before E05/E08; ARCHITECTURE §5.4 had no row for the E04–E08 services; FORMAT's `creature` row
  lacked `ExperienceComponent`. §5.3 (`EvolutionCheck` first in PostUpdate) and FORMAT's `game.json` sections,
  species and forms were right.
- Behaviour change: two more wild Pokemon; the first evolution takes 3–4 wins without F7.
- Tests: `build-debug\tests\game_tests.exe -ts=ShippedContent`. New: "each map has a wild Bulbasaur and a wild
  Charmander, the starters the player isn't", "the wins of one round trip take the starting Squirtle to its first
  evolution"; changed: the entity counts (39, 8).
- Not verified: ctest and the game (the owner runs them). In the game: from a fresh start, win the battles of both
  maps (warp back to bring the defeated ones back) until level 7: the evolution screen without F7; `game.log` has no
  ERROR or FATAL.
- Next: none, the plan is finished.

### 2026-12-16 — E09 Evolution: the screen (eab4ad2, 6bc925c) — done, tests pending
- Changed: first (eab4ad2, the owner's request) the stuck evolved collider: `ecs/movement/FreeSpot` (`nearest`,
  `settle`); `GameSession::applyForm` settles the creature within a tile after a form, then re-indexes it, and
  `enterScene` applies a carried evolved form after the spatial rebuild. Then the screen: `state/EvolutionAnimation`
  (the timeline through a `Driver`: fade, swaps, hold, fade back, `commit` once; a cancel before the commit shows the
  old form and fades the white out over `fadeOut`, then `cancel`), `state/EvolutionState` (overlay: Escape and C →
  `CancelEvolutionCommand`, rebindable through `defaultBindings()`; pops and calls `onDone(evolved)`),
  `StateFactory::MakeEvolution`, `StateStackPresenter::showEvolution` ("What? X is evolving!" → screen →
  "Congratulations! Your X evolved into Y!" / "Huh? X stopped evolving!" → `onDone`). `EvolutionService::token()`
  (the screen checks it before every call). `DialogueState::text()`. The player faces down: `start` applies the old
  form, whose `sprite` spawn writes the first down frame. Module pages game-state-ui, game-ecs, game-session,
  game-domain.
- Behaviour change: an evolution plays its animation between the two lines and can be cancelled with Escape or C
  until the commit; a cancelled one comes back after the next win (ProgressionService's mark, E08 test "a cancelled
  evolution comes back after the next grant"). A creature whose new box overlaps something moves the few pixels out.
- Tests: `build-debug\tests\game_tests.exe -ts=EvolutionAnimation,StateStackPresenter,FreeSpot,GameSession,ProgressionService`.
  New: EvolutionAnimation (5: the full run with 5 swaps and one commit; an update after the end; a cancel mid-swap;
  a cancel in the fade in; a cancel after the commit), StateStackPresenter (3: the commit path with its lines and
  onDone, the cancel path, Escape and C), FreeSpot (6), GameSession "an evolved form whose collider overlaps a solid
  moves to the nearest free spot and can walk". Changed: StateStackPresenter's fixture loads the evolving species.
- Not verified: ctest and the game (the owner runs them). In the game (F7 from level 5 twice): "What? Squirtle is
  evolving!", then the player turns white, swaps 5 times faster and faster, fades in as Wartortle,
  "Congratulations! ..."; a second try with Escape or C mid-animation: Squirtle again, "Huh? Squirtle stopped
  evolving!", and the next win (or F7) asks again. Without shader support the forms swap without the white (one WARN).
- Follow-up (owner, after playing it: the evolution works, the long line ran out of the dialogue box): dialogue text
  wraps by words. Engine `ResourceCache::textWidth` / `RenderSystem::textWidth` (SFML's shaped glyphs); game
  `ui/TextWrap::lines` (pure); `UISystem::Render(DialogueBoxData)` draws the wrapped lines 30 px apart. Tests:
  `build-debug\tests\game_tests.exe -ts=TextWrap,ShippedContent` (TextWrap 4 cases; ShippedContent "the UI font
  measures text, and the longest evolution line wraps inside the dialogue box") and
  `build-debug\tests\engine_tests.exe -ts=ResourceCache` ("textWidth is 0 for an invalid handle...").
- Test fix (owner's run: 5 FreeSpot/GameSession cases failed): the tests built their boxes as if a collider's offset
  were its top-left corner. `CollisionComponent::resolve` centres the box on x with its bottom at y and then adds the
  offset (the code was right). FreeSpot's test collider now has no offset; the GameSession case uses the real form
  boxes (moth x 608–640, y 320–352 at (640, 384)) with a rock at x 600–616, y 330–346: the moth moves 8 px right.
- Next: E10.

### 2026-12-16 — E08 Evolution: the domain (4737e9a) — done, tests pending
- Changed: `domain/progression`: `EvolutionService` (`prepare`, `setWhite`, `showForm`, `commit`, `cancel`; the only
  writer of a creature's species), the port `IEvolutionPresenter` ⚑, `EvolutionTimeline` (pure, `at`, `duration`).
  `ProgressionService` takes the service and the port ⚑, marks a creature that can evolve after a grant, and
  `update(busy)` shows one mark at a time in the new stage `EvolutionCheck` (first in PostUpdate) when no battle or
  script runs. Event `Evolved`. `GameSession` owns `evolution_` (before `progression_`), binds `FormApplyFn` over
  `SessionContent::forms` with the new engine `PrefabLibrary::apply`, and `enterScene` re-applies a carried evolved
  species' form; `SessionDeps::evolutionPresenter` ⚑, `SessionContext::progression`. Engine `AssetDatabase::idOf`
  (`ComponentAssetRepository::idOf`). `StateStackPresenter::showEvolution` commits at once (the screen is E09).
  `GameConfig::evolution` from `game.json` `evolution`; the shipped file states the built-in values. Applying a form
  sets the sprite frame at once: the `sprite` spawn already writes the first frame of the animation's initial clip
  (no change needed). Docs: FORMAT §2, ARCHITECTURE §5.3 table, module pages game-domain, game-session,
  game-state-ui, engine-ecs, engine-assets.
- Behaviour change: at level 7 (and 10) the player evolves after the win's script ends: species, stats, types, max HP
  (damage kept) and look change at once, with no animation yet; it stays evolved across warps.
- Tests: `build-debug\tests\game_tests.exe -ts=EvolutionService,EvolutionTimeline,ProgressionService,SessionSchedule,GameSession,ContentManifestLoader,SessionContent,ShippedContent`
  and `build-debug\tests\engine_tests.exe -ts=PrefabLibrary,AssetDatabase`. New: EvolutionService (4),
  EvolutionTimeline (3), ProgressionService (4: the mark and one show per mark, waiting while busy, no mark below
  the level or without a chain, a cancelled evolution and a destroyed creature), SessionSchedule "EvolutionCheck
  waits for a running battle...", GameSession (2: waits for the running script then commits with the form; still
  evolved after a map change), ContentManifestLoader (2: the evolution section, a broken one), PrefabLibrary "apply
  replaces...", AssetDatabase "idOf...". Changed: SessionSchedule order (24 systems), the fixtures of
  ProgressionService, SessionSchedule and GameSession (`TestSession(kEvolutions)` loads fixtures/evolving/; forms
  larva and moth in fixtures/session), test manifests got one more `{}`.
- Not verified: ctest and the game (the owner runs them). In the game: win against wild Pokemon until level 7 (or F7
  twice in Debug from level 5); after the "won" dialogue Squirtle becomes Wartortle at once (its art, collider and
  bar height); the HUD says "Wartortle  Lv. 7"; warp and come back: still Wartortle. `game.log`:
  "EvolutionService: Squirtle evolved into Wartortle". Known risk: see *Discovered issues* (stuck if the new
  collider overlaps something).
- Follow-up (19bd90b): the owner's run failed SessionContent "the prefabs, the scenes and the player are loaded from
  the asset root" (5 prefabs, expected 3): the two forms added to fixtures/session. Test bug; the count is 5 now.
- Next: E09.

### 2026-12-16 — E07 Sprite flash (engine) (a132e9a) — done, tests pending
- Changed: engine `ResolvedSprite::flash` and `SpriteDraw::flash` (0–1, default 0) ⚑; `RenderSystem::submit` clamps
  and copies it; `SFMLRenderer` builds a fragment shader from a string after the window opens (texel × vertex colour,
  rgb mixed towards white by `flash`, alpha kept) and draws a sprite with `flash > 0` with it; without shader support,
  or if it doesn't compile, one WARN and the sprite is drawn plain. Game: `ecs/graphics/SpriteFlashComponent{white}`
  (runtime only, no content definition); `GameplayState::Render` copies it into the sprite. Module pages
  engine-render, game-ecs, game-state-ui.
- Behaviour change: none in play (nothing adds `SpriteFlashComponent` until E08/E09). The log may gain one WARN at
  start on a machine without shaders.
- Tests: `build-debug\tests\engine_tests.exe -ts=RenderSystem`. New: "a sprite's flash reaches the backend, 0 by
  default and clamped to 0..1".
- Not verified: ctest and the game (the owner runs them); the shader itself is only exercised in E09 (no test draws
  through SFML). In the game: everything draws as before, and `game.log` has no shader WARN.
- Next: E08.

### 2026-12-16 — E06 The player HUD (fe1a11d) — done, tests pending
- Changed: `state/PlayerHudRenderer` (`expFraction`, `label`, `layout` pure; `submit` called at the end of
  `GameplayState::Render`): screen space, bottom left, on `ScreenOverlay`: "<species name>  Lv. N" and an exp bar (the
  way from `Experience::at(level)` to `at(level + 1)`, full at 100). `PlayerHudConfig` in `GameConfig.h`;
  `game.json` `playerHud` (margin, textSize, gap, barSize, border, colors), read by `ContentManifestLoader`, copied by
  `PokemonGame`; the shipped `game.json` states the built-in values. FORMAT §2, module page game-state-ui.
- Behaviour change: the HUD shows at the bottom left during play; the pause menu's dim covers it.
- Tests: `build-debug\tests\game_tests.exe -ts=PlayerHud,ContentManifestLoader,SessionContent,ShippedContent`.
  New: PlayerHud (4: the bar fraction, the label, the layout, submit draws the bar in screen space and nothing
  without a creature); ContentManifestLoader (3: no section, a section, a broken section). `ContentManifest` in
  TestSession.h and SessionContentTests.cpp got one more `{}`.
- Not verified: ctest and the game (the owner runs them). In the game: "Squirtle  Lv. 5" and an empty bar at the
  bottom left; it fills after a win against the route_1 Bulbasaur; F7 (Debug) raises the level and the bar starts
  again from empty.
- Next: E07.

### 2026-12-16 — E05 Experience and levels (9f5e582) — done, tests pending
- Changed: `ExperienceComponent` (added by the `creature` spawn at the start of its level); `ProgressionService`
  (domain/progression, owned by `GameSession`): a `BattleEnded` `Won` against a wild opponent grants the yield ×
  `experience.scale`; `grant` raises levels, stats and max HP (`HealthService::setMax`), publishes `ExperienceGained`
  and `LeveledUp`. `BattleEnded` carries the opponent's species, level and wildness ⚑ (instead of recording them at
  `BattleStarted`, which could miss a short battle: D65 updated). `Experience.h` moved from domain/progression to
  ecs/battle (the spawn needs it; ecs can't include domain). `PlayerCarryOver` carries creature, exp and stats.
  `game.json` `experience.scale` (`GameConfig::experience`). `GameplayState`: "+N Exp" and "Lv. N!" popups; Debug F7
  grants the exp to the next level. FORMAT §2, DECISIONS D65, module pages game-domain and game-ecs.
- Behaviour change: winning a wild battle gives exp; levels raise stats and max HP (the damage taken is kept); level
  and exp survive a warp.
- Tests: `build-debug\tests\game_tests.exe -ts=ProgressionService,BattleDirector,GameComponents,GameSession,ContentManifestLoader` and `build-debug\tests\game_tests.exe -tc="GameplayBindings*"`.
  New: ProgressionService (8 cases); BattleDirector "BattleEnded says what the opponent was..."; GameComponents
  "creature starts with the exp of the start of its level..."; GameSession "a map change keeps the player's level, exp
  and stats"; ContentManifestLoader (2: the scale, a broken section); GameplayBindings "F7 levels the player up only in
  Debug builds". Changed: BattleDirector "a non-wild opponent at 0 HP is kept..." (not wild in the event). Test
  manifests got the new `experience` field.
- Not verified: ctest and the game (the owner runs them). In the game: beat the route_1 Bulbasaur: "+N Exp" over
  Squirtle after the battle (about 26–45 at level 3–5); a few wins give "Lv. 6!"; F7 (Debug) gives a level at once;
  warp and come back: the level stays (the HUD is E06; the log has "ProgressionService: entity N reached level L").
- Next: E06.

### 2026-12-16 — E04 `HealthService`: one writer of HP (fc247be) — done, tests pending
- Changed: new `domain/health/HealthService` (`damage`, `heal`, `restore`, `setMax`), owned by `GameSession` before
  `inventory_` and `battles_`; `BattleDirector` (damage, the loss restore) and the heal effect (through
  `ItemUseContext::health`) use it; `InventoryService` and `BattleDirector` take it in their constructors ⚑.
  `HealthComponent` is plain data (its `Heal`/`Damage` are gone, so nothing else can change HP by accident).
  Docs: game-domain, game-battle; the battle plan's "two writers" issue is closed.
- Behaviour change: none.
- Tests: `build-debug\tests\game_tests.exe -ts=HealthService,BattleDirector,InventoryService,ItemPickupSystem,InteractionDirector,SessionSchedule`.
  New: HealthService (7 cases). The others only build their services with a `HealthService`.
- Not verified: ctest and the game (the owner runs them). In the game: a potion still heals with its "+N HP" popup,
  damage still drains the bars, a loss still restores the player's HP.
- Next: E05.

### 2026-12-16 — E03 Species: growth, yield, evolution; the curves (1f3414b) — done, tests pending
- Changed: `Species` reads `baseExp`, `growth` (enum `Growth`), optional `evolution {into, level}` and checks them;
  `domain/progression/Experience.h` (`at`, `levelFor`, `yield`, header only); `SessionContent::checkEvolutions` (a
  chain that comes back, a missing form on either end: stage "Evolutions") and `SessionContent::forms` (stage
  "Forms"); engine `ComponentAssetRepository::forEach` (the check needs every species with its id). Content: the ten
  species get `baseExp`, `growth: mediumSlow`, the chains at 7 and 10. The importer's species stub has the two new
  keys. FORMAT §4, §5.1.
- Behaviour change: none in play (nothing reads exp yet). A species without `baseExp` or `growth` no longer loads:
  every fixture species got them.
- Tests: `build-debug\tests\game_tests.exe -ts=Experience,Species,SessionContent,ShippedContent` and
  `build-debug\tests\engine_tests.exe -ts=AssetDatabase`. New: Experience (6 cases); Species "a species reads its
  growth and its evolution"; SessionContent "a species' form is kept by species id...", "an evolution chain that comes
  back, and an evolution without a form on either end, are errors"; ShippedContent "the starters evolve at 7 and 10,
  level on the medium slow curve, and every species has a form"; AssetDatabase "a repository's forEach visits every
  entry once, in id order, with its id". Changed: Species "broken types and species..." (16 errors, 6 new),
  "types and species load...".
- Not verified: ctest and the game (the owner runs them). The game should start as before; `game.log` now says
  "SessionContent: ... prefabs, 2 scenes, 10 forms".
- Next: E04.

### 2026-12-16 — E02 The player is a starter (7a5ae23) — done, tests pending
- Changed: `characters/player` extends `forms/squirtle` and keeps only movement, control, inventory and
  `creature: squirtle, level 5`. FORMAT §5.1. E01 follow-up (268e251): the forest Charmander moved to (8.5, 2.5) tiles;
  at its old spot its new collider overlapped the red banner's, so it could never move.
- Behaviour change: the player is Squirtle (19 HP at level 5, was Politoed with 24). Its collider (28×12 world px,
  was 20×16), draw depth and health bar anchor (32, was 60) come from Squirtle's art.
- Tests: `build-debug\tests\game_tests.exe -ts=ShippedContent`: new "no wild Pokemon starts inside another solid
  collider" (the Charmander regression); changed "the player is a level 5 Squirtle, with its HP from the species and
  its look from its form", "game.json sets the health bars' look...", "the sets of things that move have the clips
  movement plays".
- Not verified: ctest and the game (the owner runs them). Look at: the player walks, runs (Shift) and battles as
  Squirtle; it fits through the same gaps as before; the bar sits above its head; the forest Charmander wanders.
- Next: E03.

### 2026-12-16 — E01 The starters' art: forms from the importer (9471ba6) — done, tests pending
- Changed: `import_pokemon.py` writes `prefabs/forms/<id>` (and reports orphaned forms); the seven new sprite folders,
  their sets, forms, Pokemon prefabs and filled species; `types/flying`, `grass` weak against `flying`;
  `maps/viridian_forest.tmj` places `pokemon/charmander`. Removed: the stray `textures/pokemon/AnimData.xml`,
  `prefabs/creatures/charmander`, `sheets/pokemon.sheet.json`, `textures/characters/pokemon.jpeg` (nothing else used
  them). FORMAT §5.1.
- Behaviour change: the forest Charmander is drawn from its PMD sprite, animated, with the collider and health bar
  anchor from its art (it was a still frame of a sheet). The generated files of Bulbasaur and Politoed are unchanged.
- Tests: `build-debug\tests\game_tests.exe -ts=ShippedContent`: new "the nine starters have
  their types, and Charizard flies"; changed "every Pokemon sprite folder has its animation set, a wild prefab
  pokemon/<id>, a form forms/<id> and a species" (forms match the wild prefab's look) and "the pickup is a template..."
  (its sprite is now a `summer_objects` frame).
- Not verified: ctest and the game (the owner runs them). Look at the Charmander in viridian_forest: where it stands,
  its ambush radius, its health bar in the battle.
- Next: E02.

### 2026-12-16 — planning — done
- Changed: `docs/06_exp_evo/` (README, ARCHITECTURE, PLAN, PROGRESS); D64–D70 in DECISIONS.md; the `rpg-engine-dev`
  skill points at this plan.
- Behaviour change: none.
- Tests: none (docs only).
- Not verified: nothing built; the plan was checked against the code (BattleDirector::finish, PlayerCarryOver,
  SessionContent, SpawnContext::add replacing, SFMLRenderer::drawSprite).
- Next: E01, after the owner answers D70.
