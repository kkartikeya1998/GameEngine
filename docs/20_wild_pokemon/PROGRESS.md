# Wild Pokemon progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: WP04 and WP05, the new Pokemon looked at

On the branch `wild_pokemon`. WP03 is built; the owner still has to run its tests and look at the ten moves. Ask for both first. If a move's numbers or art change, change them in [POKEMON.md §6](POKEMON.md#6-new-moves) too.

**What.** Each of the 33 beside the player: its size, box, clips and how it uses its moves. The data is in since WP04a, so mostly the owner looks, and what they find is fixed. The two steps can be one.

- **None is on a map yet.** They can be tried with a copy of the assets outside the project: put another Pokemon in the place of `bulbasaur_1` in the copy's `scenes/route_1.scene.json` and start with `--assets <copy>`.
- **Moves that need a look** in the hands of an opponent: `bulldoze` (its tell is only the attack animation), `dragon_pulse` (85, as strong as Seed Bomb, which no opponent of the first maps may know, D171).

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| WP01 | The circle from the edges | done | `0130ba87` | 2026-12-21 | |
| WP02 | Sizes by height | done | `a83e005a` | 2026-12-21 | All 70 Pokemon. The flock's territory and the Politoed's field in `viridian_forest` moved down, for a Fearow and health bars that stay inside the map |
| WP03 | Moves | done, tests pending | `cec08394` | 2026-12-21 | Ten moves, 16 effects of the pack and one made from it. In 48 species files, in the order of POKEMON.md §4. No C++ |
| WP04a | The species data and the types | done | `2d746300` | 2026-12-21 | Brought forward by the owner. 58 species: 33 planned, 25 other stages. The last five (Spheal's and Sneasel's lines) followed after the owner had downloaded them |
| WP04 | Countryside and swamp: looked at | todo | | | After WP02 |
| WP05 | Frozen, cave and volcano: looked at | todo | | | After WP02 |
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
| WP02 | A large Pokemon at the top edge of a map is drawn past it, and so is its health bar: an Onix is 1.3 tiles tall. In the Politoed's field that is a matter of who the player is, once there is a team | WP06, WP12 |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-21 | WP03 | The ten moves and who knows them. Every effect was looked at first: three of the planned ones gave way to others, and Rock Throw's stone is cut out of `boulder-toss` (D221). Debug and Release build without warnings; the tests weren't run and the moves not yet seen in the game |
| 2026-12-21 | WP02 | The owner's tests pass for WP01 and WP04a. Spheal, Sneasel and their stages added. The scale's limit is a tanh (D220). Debug and Release build without warnings; the owner's tests pass and the sizes look good to them. `preview_scene.py --check`: everything can be reached in all 17 maps with the player's new box |
| 2026-12-21 | WP01, WP04a | The circle is measured between the bodies. Then the owner asked for the species data of the sprites they had downloaded: types, 53 species, the import. Debug and Release build without warnings; the tests weren't run. The shipped tests' rules on sprites, clips, boxes and references were checked with a script |
| 2026-12-21 | Planning | The owner agreed to the plan, with three swaps (Muk, Lapras, Dratini), and answered D213, D215 and D218. The import script reads Muk and Dratini too. WP01 looked up in the source and made smaller: only the fighters' circle changes |
| 2026-12-21 | Planning | Plan and list written from the source and PokeAPI. The import script was tried on copies of all 33 folders outside the project. No code changed, nothing built, no tests run |
