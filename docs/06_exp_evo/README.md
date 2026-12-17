# Experience and evolution

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

The player's Pokemon gains experience from every wild Pokemon it defeats, levels up, and evolves at its species'
evolution level, with the classic animation: the sprite turns white, swaps between its old and new silhouette a few
times, faster and faster, and fades back in as the evolved Pokemon. The nine Gen 1 starters (Bulbasaur to Blastoise) are
in the game, and the player is one of them instead of Politoed.

| Document | Role |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | The **target** design: content format, components, services, events, frame schedule, the evolution timeline, diagrams |
| [PLAN.md](PLAN.md) | Steps E01–E10: goal, *Do* list and *Done when* of each, the smoke test |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log, **next step** |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D64–D70 (shared log). D70 holds the owner's answers |

Branch: `exp_evo` (from `feature/battle-system` at `dfd757a`). Before this: the [battle plan](../05_battle/PROGRESS.md)
(B01–B12), finished.

## The big picture

```mermaid
flowchart LR
    W["battle Won<br/>(wild opponent)"] --> P["ProgressionService:<br/>yield → exp"]
    P --> L{"exp past<br/>next level?"}
    L -->|yes| UP["level up: stats,<br/>max HP (HealthService)"]
    UP --> L
    L -->|no| E{"level ≥ species'<br/>evolution level?"}
    E -->|yes| PEND["evolution pending"]
    PEND -->|"no battle, no script"| SHOW["IEvolutionPresenter:<br/>dialogue → EvolutionState → dialogue"]
    SHOW --> EVO["EvolutionService:<br/>species, stats, form"]
```

## What changed

| Step | Commit | What the code gained |
|---|---|---|
| E01 | 9471ba6, 5fa3373, 268e251 | `prefabs/forms/<id>` from `import_pokemon.py`; the nine starters; `types/flying`; the forest Charmander from its PMD sprite |
| E02 | 7a5ae23 | The player is Squirtle, its look from `forms/squirtle` |
| E03 | 1f3414b | `Species`: `baseExp`, `growth`, `evolution`; `Experience` curves; chain and form checks; `SessionContent::forms` |
| E04 | fc247be | `HealthService`: the one writer of HP; `BattleDirector` and `InventoryService` take it |
| E05 | 9f5e582 | `ProgressionService`, `ExperienceComponent`; exp from won wild battles, levels, popups; `BattleEnded` carries the opponent; Debug F7 |
| E06 | fe1a11d | `PlayerHudRenderer`: name, level and exp bar at the bottom left; `game.json` `playerHud` |
| E07 | a132e9a | Sprite flash: `ResolvedSprite::flash`/`SpriteDraw::flash`, the shader in `SFMLRenderer`; `SpriteFlashComponent` |
| E08 | 4737e9a, 19bd90b | `EvolutionService`, `IEvolutionPresenter`, `EvolutionTimeline`; the evolution check after a win; evolved across warps; `game.json` `evolution`; engine `PrefabLibrary::apply`, `AssetDatabase::idOf` |
| E09 | eab4ad2, 6bc925c, 8ee3e58, 627c0ee | `EvolutionState`/`EvolutionAnimation`: the evolution screen, cancel with Escape or C; `FreeSpot`: an evolved form moves out of an overlap |
| E10 | 1d9741c, d438363 | A second wild Pokemon per map (the first evolution takes 3–4 wins); the module page [game-progression](../01_architecture/modules/game-progression.md); the docs checked against the code |
