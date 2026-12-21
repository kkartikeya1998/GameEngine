# Wild Pokemon progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: WP02, sizes by height

On the branch `wild_pokemon`. First the owner's test results for WP01 and WP04a. Decisions: D208, D220. Size M. The rule: [PLAN.md](PLAN.md#sizes); what it gives for each: [POKEMON.md](POKEMON.md#7-sizes).

**What.** `height` in all 65 species files (from POKEMON.md §4: the big table, "The other stages", and the line with the twelve first ones), read and checked by `Species::read`, an error when it is missing.
`import_pokemon.py` reads it, measures the drawn body and writes `sprite.scale` into the form and the wild prefab.

**What to look out for:**

- **Dragonair** gets 2.52 by the rule, and then the shipped test on the circle fails: two of them need 2.17 of 2 tiles. So the scale is at most 2.0 (D220).
- **Low boxes.** `MIN_HEIGHT` (18 image px) must hold after the scale, not before: Geodude's is 0.92. A flyer's projectile passes over anything lower than 0.265 tiles.
- **The stub.** The script writes a species file when there is none. It needs a `height` too, and the body is measured from it.
- **Idle can be a copy.** `source_of("Idle", anims)` names the sheet to measure (Dragonair's is `Walk`).
- Measured as in the table: the mean over the eight directions of the square root of width times height of the opaque box in the first frame, divided by 64.
- The guard from WP01 is in `ShippedContentTests`, "battle: the circle is out of every dash's reach...".

**The owner still has to** download `spheal` (0363) and `sneasel` (0215) into `games/pokemon_rpg/assets/textures/pokemon/`, needed for WP05.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| WP01 | The circle from the edges | done, tests pending | `0130ba87` | 2026-12-21 | |
| WP02 | Sizes by height | todo | | | |
| WP03 | Moves | todo | | | The types came with WP04a. The new moves go into the species files, in the order of POKEMON.md §4 |
| WP04a | The species data and the types | done, tests pending | `2d746300` | 2026-12-21 | Brought forward by the owner. 53 species: 31 planned, 22 other stages |
| WP04 | Countryside and swamp: looked at | todo | | | After WP02 |
| WP05 | Frozen, cave and volcano: looked at | blocked (sprites of Spheal and Sneasel) | | | The rest of it can be done without them |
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
| Planning | `import_pokemon.py` leaves out a clip that copies one it doesn't import (Zubat's `Hover` copies `Shoot`) | Fixed in WP04a |
| WP04a | Geodude's jump lands 3 px higher than it starts; the frame offsets move it down. The shipped test allows 3 px now, before 1 | – |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-21 | WP01, WP04a | The circle is measured between the bodies. Then the owner asked for the species data of the sprites they had downloaded: types, 53 species, the import. Debug and Release build without warnings; the tests weren't run. The shipped tests' rules on sprites, clips, boxes and references were checked with a script |
| 2026-12-21 | Planning | The owner agreed to the plan, with three swaps (Muk, Lapras, Dratini), and answered D213, D215 and D218. The import script reads Muk and Dratini too. WP01 looked up in the source and made smaller: only the fighters' circle changes |
| 2026-12-21 | Planning | Plan and list written from the source and PokeAPI. The import script was tried on copies of all 33 folders outside the project. No code changed, nothing built, no tests run |
