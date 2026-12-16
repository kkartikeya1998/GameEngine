# Experience and evolution

The player's Pokemon gains experience from every wild Pokemon it defeats, levels up, and evolves at its species'
evolution level, with the classic animation: the sprite turns white, swaps between its old and new silhouette a few
times, faster and faster, and fades back in as the evolved Pokemon. The nine Gen 1 starters (Bulbasaur to Blastoise) are
in the game, and the player is one of them instead of Politoed.

| Document | Role |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | The **target** design: content format, components, services, events, frame schedule, the evolution timeline, diagrams |
| [PLAN.md](PLAN.md) | Steps E01–E10: goal, *Do* list and *Done when* of each, the smoke test |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log, **next step** |
| [DECISIONS.md](../refactor/DECISIONS.md) | D64–D70 (shared log). D70 holds the owner's answers |

Branch: `exp_evo` (from `feature/battle-system` at `61c5501`). Before this: the [battle plan](../battle/PROGRESS.md)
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
| E01 | 6d5d725, b4f11e2, 640eea4 | `prefabs/forms/<id>` from `import_pokemon.py`; the nine starters; `types/flying`; the forest Charmander from its PMD sprite |
| E02 | 00fb3bb | The player is Squirtle, its look from `forms/squirtle` |
| E03 | 7885ebe | `Species`: `baseExp`, `growth`, `evolution`; `Experience` curves; chain and form checks; `SessionContent::forms` |
| E04 | 58f8a49 | `HealthService`: the one writer of HP; `BattleDirector` and `InventoryService` take it |
| E05 | 871c413 | `ProgressionService`, `ExperienceComponent`; exp from won wild battles, levels, popups; `BattleEnded` carries the opponent; Debug F7 |
| E06 | 9c9b436 | `PlayerHudRenderer`: name, level and exp bar at the bottom left; `game.json` `playerHud` |
| E07 | 762b3f3 | Sprite flash: `ResolvedSprite::flash`/`SpriteDraw::flash`, the shader in `SFMLRenderer`; `SpriteFlashComponent` |
| E08 | b3213f1, 294c87d | `EvolutionService`, `IEvolutionPresenter`, `EvolutionTimeline`; the evolution check after a win; evolved across warps; `game.json` `evolution`; engine `PrefabLibrary::apply`, `AssetDatabase::idOf` |
| E09 | c6c3404, 8dbbc61, f00b475, 0bccc85 | `EvolutionState`/`EvolutionAnimation`: the evolution screen, cancel with Escape or C; `FreeSpot`: an evolved form moves out of an overlap |
| E10 | 0f4423b, DOCS_COMMIT | A second wild Pokemon per map (the first evolution takes 3–4 wins); the module page [game-progression](../architecture/modules/game-progression.md); the docs checked against the code |
