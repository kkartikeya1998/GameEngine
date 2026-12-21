# Wild Pokemon progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: WP06, they live in the biomes

On the branch `wild_pokemon`. WP04 and WP05 are built. First ask the owner for the tests of WP04 (`ShippedContent`), and what they saw of the new Pokemon in the game: they have a script for it, `C:\dev\pokemon-look\look.py`, outside the
repository. What they find is fixed in `import_pokemon.py` or in `height` of the species file, then the import again.

**What.** The table of each biome and its check in `make_sceneries.py`; the 15 maps with four to nine Pokemon each, as [POKEMON.md §2](POKEMON.md#2-who-lives-where) says; an own spot for each ultra rare. The signposts and items stay.
`preview_scene.py --check` for the largest body too, as the player may be one. Size M, split point after two biomes. The details: [PLAN.md](PLAN.md#part-2-the-biomes).

- **A placement's point lies below the feet,** by `sortOffset` times the scale: an Onix stands 1.3 tiles above it, Snorlax and Goodra 0.7, most others 0.2 to 0.5. So place by the feet (`s.wild` and `s.flyer` take the point), or an ultra rare isn't on
  its spot.
- **Onix needs room:** its box is 0.6 tiles wide, but its picture reaches 1.3 tiles to either side, and it is 1.6 tall with its health bar.
- **Balance,** if the owner says so after looking: Bulldoze and Dragon Pulse. Dragon Pulse does 12 to 15 of a level 9 Wartortle's 29 HP (Dratini, level 11) and 20 to 24 of a level 11 Blastoise's 38 (Goodra, level 13).

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| WP01 | The circle from the edges | done | `0130ba87` | 2026-12-21 | |
| WP02 | Sizes by height | done | `a83e005a` | 2026-12-21 | All 70 Pokemon. The flock's territory and the Politoed's field in `viridian_forest` moved down, for a Fearow and health bars that stay inside the map |
| WP03 | Moves | done | `cec08394` | 2026-12-21 | Ten moves, 16 effects of the pack and one made from it. In 48 species files, in the order of POKEMON.md §4. No C++ |
| WP04a | The species data and the types | done | `2d746300` | 2026-12-21 | Brought forward by the owner. 58 species: 33 planned, 25 other stages. The last five (Spheal's and Sneasel's lines) followed after the owner had downloaded them |
| WP04 | Countryside and swamp: looked at | done, tests pending | `c09aea5b` | 2026-12-21 | Drawn, not yet seen in the game by the owner. Ponyta's box and shadow were a bird's (D222); the other twelve stay as they are |
| WP05 | Frozen, cave and volcano: looked at | done, tests pending | – | 2026-12-21 | Drawn, not yet seen in the game by the owner. Nothing needed a change |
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
| WP04 | Sentret stands on its tail and walks on all fours, so its health bar floats 0.32 tiles above its head while it walks (Charmeleon's 0.24, most others' below 0.15). One anchor per clip would be C++; left as it is | – |
| WP02 | A large Pokemon at the top edge of a map is drawn past it, and so is its health bar: an Onix is 1.3 tiles tall. In the Politoed's field that is a matter of who the player is, once there is a team | WP06, WP12 |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-21 | WP05 | The 20 drawn and measured as in WP04. Nothing changed: what stands out (Onix's head beyond its box, Zubat on the ground while it is hurt) is the pack's art |
| 2026-12-21 | WP04 | The 13 drawn as the game does, with their boxes, health bars and shadows, from eight sides and in every clip, and measured against the twelve there were. Ponyta's box fixed in the import script. Debug and Release build without warnings; the tests weren't run and the owner hasn't looked in the game yet |
| 2026-12-21 | WP03 | The ten moves and who knows them. Every effect was looked at first: three of the planned ones gave way to others, and Rock Throw's stone is cut out of `boulder-toss` (D221). Debug and Release build without warnings; the owner's tests pass and the attacks look good to them |
| 2026-12-21 | WP02 | The owner's tests pass for WP01 and WP04a. Spheal, Sneasel and their stages added. The scale's limit is a tanh (D220). Debug and Release build without warnings; the owner's tests pass and the sizes look good to them. `preview_scene.py --check`: everything can be reached in all 17 maps with the player's new box |
| 2026-12-21 | WP01, WP04a | The circle is measured between the bodies. Then the owner asked for the species data of the sprites they had downloaded: types, 53 species, the import. Debug and Release build without warnings; the tests weren't run. The shipped tests' rules on sprites, clips, boxes and references were checked with a script |
| 2026-12-21 | Planning | The owner agreed to the plan, with three swaps (Muk, Lapras, Dratini), and answered D213, D215 and D218. The import script reads Muk and Dratini too. WP01 looked up in the source and made smaller: only the fighters' circle changes |
| 2026-12-21 | Planning | Plan and list written from the source and PokeAPI. The import script was tried on copies of all 33 folders outside the project. No code changed, nothing built, no tests run |
