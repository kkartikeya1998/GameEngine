# Wild Pokemon progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: WP06, they live in the biomes

On the branch `wild_pokemon`. WP01 to WP05 are done, their tests pass, and the owner has seen the new Pokemon in the game and asked for no change. Nothing is needed from the owner to begin; one question comes up on the way (the stairs, below).
Size M; split point after two biomes.

**What.** The seven Pokemon of each biome ([POKEMON.md §2](POKEMON.md#2-who-lives-where): who, on which maps, at which levels) take the place of the dummies in its three maps, and `make_sceneries.py` checks it (D211).

- **Where:** the `s.wild` and `s.flyer` lines in `games/pokemon_rpg/scripts/sceneries/<biome>.py`, no C++. Then `make_sceneries.py`, `import_tiled.py`, `preview_scene.py`. The two old maps, `route_1` and `viridian_forest`, stay as they are; shipped tests
  name who lives there.
- **How many:** four to six kinds a map, so four to nine Pokemon with a second one of some commons. An ultra rare has one placement, on a spot of its own. A few `ambush=1.5`, as the dummies have. The signposts and items stay.
- **Dummies that go:** all but Politoed in the swamp (`route_1` and `village`; levels 7–9, now 6–8) and Charizard in `volcano/route_2` (level 16, now 12–14). Politoed leaves `swamp/route_2`, the frozen land and the cave.
- **Flyers:** only Starly and Zubat, with `s.flyer`.
- **The table (D211):** in each blueprint, its seven with rarity and maps; `make_sceneries.py` stops with a clear message if the placements don't match. Tests in `ShippedContentTests`: seven in each biome, in as many maps as their rarity says, each ultra
  rare once.
- **A placement's point lies below the feet,** by `sortOffset` times the scale: an Onix stands 1.3 tiles above it, Snorlax and Goodra 0.7, most others 0.2 to 0.5. Best let `s.wild` take the place of the feet, or an ultra rare isn't on its spot.
- **Onix needs room:** its box is 0.6 tiles wide, but its picture reaches 1.3 tiles to either side, and it is 1.6 tall with its health bar.

**Ask the owner: large Pokemon can't climb the platforms.** Stairs are open for 0.4 tiles (`STAIRS` in `painter.py`), and a box is wider than that from about Lairon (0.44) up. So a Blastoise (0.53), which the player already is from level 10 on, can't reach the
13 items on the platforms of eight maps. Proposed: open the stairs for 0.75 tiles (`STAIRS = (5, 35)`), more than the widest box (Dragonair, 0.66), so a large one is drawn over the edge of the cliff a little. Tried on a copy: then all items can be reached, by an Onix and a Dragonair too.
Found with the walk of `preview_scene.py --check` and other boxes than the Squirtle's; `--check` should do that itself: for the player's and the widest one. It measures an item's distance from the position, not from the feet, which is wrong for large
ones. `ShippedContentTests` has the edge of a platform too ("a platform blocks where its edge is drawn...").

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| WP01 | The circle from the edges | done | `0130ba87` | 2026-12-21 | |
| WP02 | Sizes by height | done | `a83e005a` | 2026-12-21 | All 70 Pokemon. The flock's territory and the Politoed's field in `viridian_forest` moved down, for a Fearow and health bars that stay inside the map |
| WP03 | Moves | done | `cec08394` | 2026-12-21 | Ten moves, 16 effects of the pack and one made from it. In 48 species files, in the order of POKEMON.md §4. No C++ |
| WP04a | The species data and the types | done | `2d746300` | 2026-12-21 | Brought forward by the owner. 58 species: 33 planned, 25 other stages. The last five (Spheal's and Sneasel's lines) followed after the owner had downloaded them |
| WP04 | Countryside and swamp: looked at | done | `c09aea5b` | 2026-12-21 | Seen in the game by the owner. Ponyta's box and shadow were a bird's (D222); the other twelve stay as they are |
| WP05 | Frozen, cave and volcano: looked at | done | – | 2026-12-21 | Seen in the game by the owner. Nothing needed a change |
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
| WP05 | A box wider than 0.4 tiles doesn't fit on the stairs of the platforms, so a Blastoise can't reach the 13 items on them, in `countryside/route_1` and `route_2`, `frozen/route_1` and `route_2`, `swamp/route_1` and `route_2`, `volcano/route_1` and `village`. WP02 checked the maps with the Squirtle's box only | WP06 |
| WP05 | A Dragonair or an Onix as the player doesn't fit on some arrivals of the old `route_1` (`from_viridian_forest`) | WP07, WP12 |
| WP04 | Sentret stands on its tail and walks on all fours, so its health bar floats 0.32 tiles above its head while it walks (Charmeleon's 0.24, most others' below 0.15). One anchor per clip would be C++; left as it is | – |
| WP02 | A large Pokemon at the top edge of a map is drawn past it, and so is its health bar: an Onix is 1.3 tiles tall. In the Politoed's field that is a matter of who the player is, once there is a team | WP06, WP12 |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-21 | WP05 | The 20 drawn and measured as in WP04. Nothing changed: what stands out (Onix's head beyond its box, Zubat on the ground while it is hurt) is the pack's art |
| 2026-12-21 | WP04 | The 13 drawn as the game does, with their boxes, health bars and shadows, from eight sides and in every clip, and measured against the twelve there were. Ponyta's box fixed in the import script. Debug and Release build without warnings; the owner's tests pass and the Pokemon look good to them |
| 2026-12-21 | WP03 | The ten moves and who knows them. Every effect was looked at first: three of the planned ones gave way to others, and Rock Throw's stone is cut out of `boulder-toss` (D221). Debug and Release build without warnings; the owner's tests pass and the attacks look good to them |
| 2026-12-21 | WP02 | The owner's tests pass for WP01 and WP04a. Spheal, Sneasel and their stages added. The scale's limit is a tanh (D220). Debug and Release build without warnings; the owner's tests pass and the sizes look good to them. `preview_scene.py --check`: everything can be reached in all 17 maps with the player's new box |
| 2026-12-21 | WP01, WP04a | The circle is measured between the bodies. Then the owner asked for the species data of the sprites they had downloaded: types, 53 species, the import. Debug and Release build without warnings; the tests weren't run. The shipped tests' rules on sprites, clips, boxes and references were checked with a script |
| 2026-12-21 | Planning | The owner agreed to the plan, with three swaps (Muk, Lapras, Dratini), and answered D213, D215 and D218. The import script reads Muk and Dratini too. WP01 looked up in the source and made smaller: only the fighters' circle changes |
| 2026-12-21 | Planning | Plan and list written from the source and PokeAPI. The import script was tried on copies of all 33 folders outside the project. No code changed, nothing built, no tests run |
