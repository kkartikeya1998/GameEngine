# Wild Pokemon progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: WP01, the circle from the edges

On the branch `wild_pokemon`. Nothing is needed from the owner. Decision: D209. Size S.

**Why.** Opponents that wait for their turn circle the player at `battle.circle`, 1.5 tiles from middle to middle, so that Tackle (1 tile) can't reach across. WP02 makes bodies up to twice as large:
between two Venusaur only 0.79 tiles would be left. WP01 makes room for them first, while all sizes are still as they were.

**What.** `battle.circle` becomes the room between two bodies:

```
distance of the middles = min(circle + radius of the opponent + radius of the player, reserveCircle)
radius                  = half the diagonal of the footprint box, as the shipped test already takes it
```

`circle` goes from 1.5 to 1.25: two boxes of 14 x 6 px, the usual ones, have 0.24 tiles between them, so they circle at 1.49. A Spearow around the Squirtle comes about 8 px nearer. `reserveCircle` (2) and
`areaMargin` (0.2) don't change, nor does `BattleDirector::area()`.

| Where | Change |
|---|---|
| `src/ecs/battle/BattleAISystem.cpp`, `steer`, the call `circle(..., scene.tuning.circle, ...)` for `AIWaiting` | The distance above, from `*box` and `scene.playerBox`. The other two calls stay: resting keeps its distance, reserves use `reserveCircle` |
| `include/pokemon_rpg/ecs/battle/BattleAISystem.h` | The comments on the circle and on `Tuning::circle` |
| `include/pokemon_rpg/core/GameConfig.h` | `circle = 1.25f`, and its comment, which says centre to centre |
| `assets/game.json` | `"circle": 1.25` |
| `docs/04_assets/FORMAT.md` | The example at line 95 and "Both are measured from box centre to box centre" at line 143 |
| `docs/01_architecture/modules/game-battle.md`, `game-ecs.md` | Where they say how far out the circle is |

The paths in the first four rows are under `games/pokemon_rpg/`. The loader's check that `reserveCircle` is more than `circle` stays as it is.

**Tests** (in `games/pokemon_rpg/tests/`):

- `BattleAISystemTests`: the fixture's circle is 90 px between the middles of 16 x 16 boxes, so 67.4 px between the bodies keeps every test's places. Line 638 then compares with 90 again, not with `tuning.circle`.
  The test of `tuningOf` expects 192 px (line 730); it becomes 160. New: a large opponent circles farther out than a small one, by the difference of their radii; two very large bodies stop at `reserveCircle`.
- `ShippedContentTests`: "battle: the circle is out of every dash's reach..." subtracts the bodies from the circle (line 529). Now the circle alone must be longer than every dash, and the two largest forms must still
  circle inside `reserveCircle`. This one guards WP02: with the planned sizes the largest pair, two Onix, comes to 1.98 of 2 tiles.
- `ContentManifestLoaderTests`: the default 1.5 (line 391) becomes 1.25. That is also what `fixtures/battle/game.json` sets (line 406), so give the fixture another value, or the test no longer shows that it is read.

**The owner tries:** the flock in `viridian_forest`. The Spearow circle as before, and their Tackle doesn't reach while they wait. Tests:
`build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe`

**Then** WP02. Meanwhile the owner downloads the 33 sprite folders in [POKEMON.md](POKEMON.md#3-to-download), needed from WP04 on.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| WP01 | The circle from the edges | todo | | | |
| WP02 | Sizes by height | todo | | | |
| WP03 | Types and moves | todo | | | |
| WP04 | Countryside and swamp: 13 species | blocked (sprites) | | | |
| WP05 | Frozen, cave and volcano: 20 species | blocked (sprites) | | | |
| WP06 | They live in the biomes | todo | | | |
| WP07 | The team as data ⚑ | todo | | | |
| WP08 | The throw | todo | | | |
| WP09 | Catching outside a battle | todo | | | |
| WP10 | Catching in a battle ⚑ | todo | | | |
| WP11 | The team screen | todo | | | |
| WP12 | The team fights ⚑ | todo | | | |
| WP13 | The whole way | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, then `[Docs] WPNN done`, without attribution, on the branch `wild_pokemon`. Never push.
- Never edit what `import_pokemon.py`, `make_sceneries.py` or `import_tiled.py` writes.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | `import_pokemon.py` leaves out a clip that copies one it doesn't import (Zubat's `Hover` copies `Shoot`) | WP04 |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-21 | Planning | The owner agreed to the plan, with three swaps (Muk, Lapras, Dratini), and answered D213, D215 and D218. The import script reads Muk and Dratini too. WP01 looked up in the source and made smaller: only the fighters' circle changes |
| 2026-12-21 | Planning | Plan and list written from the source and PokeAPI. The import script was tried on copies of all 33 folders outside the project. No code changed, nothing built, no tests run |
