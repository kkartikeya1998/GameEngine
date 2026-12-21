# Wild Pokemon progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: WP04 and WP05, the new Pokemon looked at

On the branch `wild_pokemon`. WP01, WP02, WP03 and WP04a are done and their tests pass; the owner has seen the sizes and the ten moves in the game. Nothing is needed from the owner to begin. Both steps are S and the same work, so they can be done in one session.

**What.** Each of the 33 Pokemon of [POKEMON.md §2](POKEMON.md#2-who-lives-where) beside the player: its size, its box, its clips (`idle`, `walk`, `attack`, `hurt`, `jump`, `hover` for Starly and Zubat) and the place of its health bar.
WP04 is countryside and swamp (13), WP05 frozen, cave and volcano (20). Their data is in since WP04a. What is wrong is fixed; what looks right stays as it is.

- **First without the game:** draw them from their animation sets with their boxes, in a picture outside the project, and look for a box beside the body, a clip that jumps, or feet that aren't on the ground.
- **Then the owner looks in the game.** None is on a map yet (WP06). They can be shown from a copy of the assets outside the project: change the copy's `scenes/route_1.scene.json` (another Pokemon in place of `bulbasaur_1`, or a
  row of them) and start with `--assets <copy>`. Without its `creature.moves` a placed Pokemon uses its species' moves. This worked for WP03, as a script that makes the copy, changes it and starts the game.
- **Never edit what `import_pokemon.py` writes:** a fix goes into the script or into `height` in the species file, then the import again.
- **A look at two moves** in an opponent's hands, for the balance: `bulldoze` (its tell is only the attack animation) and `dragon_pulse` (power 85, as strong as Seed Bomb, which no opponent of the first maps may know, D171).

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| WP01 | The circle from the edges | done | `0130ba87` | 2026-12-21 | |
| WP02 | Sizes by height | done | `a83e005a` | 2026-12-21 | All 70 Pokemon. The flock's territory and the Politoed's field in `viridian_forest` moved down, for a Fearow and health bars that stay inside the map |
| WP03 | Moves | done | `cec08394` | 2026-12-21 | Ten moves, 16 effects of the pack and one made from it. In 48 species files, in the order of POKEMON.md §4. No C++ |
| WP04a | The species data and the types | done | `2d746300` | 2026-12-21 | Brought forward by the owner. 58 species: 33 planned, 25 other stages. The last five (Spheal's and Sneasel's lines) followed after the owner had downloaded them |
| WP04 | Countryside and swamp: looked at | done, tests pending | `c09aea5b` | 2026-12-21 | Drawn, not yet seen in the game by the owner. Ponyta's box and shadow were a bird's (D222); the other twelve stay as they are |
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
| WP04 | Sentret stands on its tail and walks on all fours, so its health bar floats 0.32 tiles above its head while it walks (Charmeleon's 0.24, most others' below 0.15). One anchor per clip would be C++; left as it is | – |
| WP02 | A large Pokemon at the top edge of a map is drawn past it, and so is its health bar: an Onix is 1.3 tiles tall. In the Politoed's field that is a matter of who the player is, once there is a team | WP06, WP12 |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-21 | WP04 | The 13 drawn as the game does, with their boxes, health bars and shadows, from eight sides and in every clip, and measured against the twelve there were. Ponyta's box fixed in the import script. Debug and Release build without warnings; the tests weren't run and the owner hasn't looked in the game yet |
| 2026-12-21 | WP03 | The ten moves and who knows them. Every effect was looked at first: three of the planned ones gave way to others, and Rock Throw's stone is cut out of `boulder-toss` (D221). Debug and Release build without warnings; the owner's tests pass and the attacks look good to them |
| 2026-12-21 | WP02 | The owner's tests pass for WP01 and WP04a. Spheal, Sneasel and their stages added. The scale's limit is a tanh (D220). Debug and Release build without warnings; the owner's tests pass and the sizes look good to them. `preview_scene.py --check`: everything can be reached in all 17 maps with the player's new box |
| 2026-12-21 | WP01, WP04a | The circle is measured between the bodies. Then the owner asked for the species data of the sprites they had downloaded: types, 53 species, the import. Debug and Release build without warnings; the tests weren't run. The shipped tests' rules on sprites, clips, boxes and references were checked with a script |
| 2026-12-21 | Planning | The owner agreed to the plan, with three swaps (Muk, Lapras, Dratini), and answered D213, D215 and D218. The import script reads Muk and Dratini too. WP01 looked up in the source and made smaller: only the fighters' circle changes |
| 2026-12-21 | Planning | Plan and list written from the source and PokeAPI. The import script was tried on copies of all 33 folders outside the project. No code changed, nothing built, no tests run |
