# Wild Pokemon progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: WP07, the team as data ⚑

On the branch `wild_pokemon`. WP01 to WP06 are done, their tests pass, and the owner has seen the Pokemon in their biomes and asked for no change. WP07 is size M. It builds the team without a screen or a ball; F9 and F10 are there to try it.

**What** ([PLAN.md](PLAN.md#the-players-team), D215, D216). A `PartyComponent` on the player with the others as records, a `PartyService` as the only code that changes it (`add`, `lead`, `release`, at most six with the leader), the event `PartyChanged`, F9 (adds one) and F10 (next leader)
in Debug. `lead` changes the player's Pokemon and keeps the entity.

**Looked up in the source:**
- **A record needs its moves.** A creature is `CreatureComponent`, `ExperienceComponent`, `StatsComponent`, `HealthComponent` and `MovesetComponent`. `PlayerCarryOver` takes all but the moves: a new map gives the player those of the prefab, so of a Squirtle, whoever it is. Harmless while the
  player is one of its line, wrong for a Mareep. So the moves are carried from WP07 on, and `lastUsed` with them.
- **The look:** `GameSession::applyForm` puts a form on and calls `FreeSpot::settle`, within one tile. `EvolutionService` gets it as a `FormApplyFn`; `PartyService` can have the same one. `enterScene` puts the form on again when the species isn't the prefab's, which holds for any leader.
- **The numbers of a new one:** `spawnCreature` in `ecs/GameComponents.cpp` makes them from species and level. `add` needs the same without an entity: one function for both.
- **An evolution that waits:** `ProgressionService::pending_` holds entities, and the leader stays the same entity. `lead` drops the mark and has the check made again (PLAN.md, Risks); `markIfReady` is private.
- **Not carried or changed by `lead`:** the inventory belongs to the player, not to a Pokemon. `ElevationComponent` and `ActionComponent`: no change of leader in the air, in a battle or while a script runs (proposal).
- **An Onix as the leader** starts inside something at `default` of the old `route_1` too, and can't leave from there in the check; Snorlax, Goodra, Ampharos, Dragonite and Dragonair only on `from_viridian_forest`. `settle` should move them. Look at it with F10.

**To say to the owner before it is built:** what F9 adds (proposal: the species of `forms/`, one after the other, at the leader's level), and what `lead` does during a battle (proposal: nothing until WP12).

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
| WP06 | They live in the biomes | done | `dd273d05` | 2026-12-21 | 97 Pokemon in the 15 maps, 5 to 8 in each. The owner saw the maps as pictures and agreed. With the stairs (D223) and the ultra rares' spots (D224) |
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
| WP05 | A box wider than 0.4 tiles doesn't fit on the stairs of the platforms, so a Blastoise can't reach the 13 items on them, in `countryside/route_1` and `route_2`, `frozen/route_1` and `route_2`, `swamp/route_1` and `route_2`, `volcano/route_1` and `village`. WP02 checked the maps with the Squirtle's box only | Fixed in WP06 (D223) |
| WP05 | A Dragonair or an Onix as the player doesn't fit on some arrivals of the old `route_1` (`from_viridian_forest`). The game moves who doesn't fit to a free place within a tile; `preview_scene.py --check` says it without failing | WP07: look at it |
| WP04 | Sentret stands on its tail and walks on all fours, so its health bar floats 0.32 tiles above its head while it walks (Charmeleon's 0.24, most others' below 0.15). One anchor per clip would be C++; left as it is | – |
| WP02 | A large Pokemon at the top edge of a map is drawn past it, and so is its health bar: an Onix is 1.3 tiles tall. In the Politoed's field that is a matter of who the player is, once there is a team. No wild one starts near the edge | WP12 |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-21 | WP06 | All five biomes in one session, no split. Tables in the blueprints, checked by `sceneries/residents.py`; tried with broken tables on a copy. `s.wild` takes the place of the feet. `preview_scene.py --check` walks with two boxes, measures from box to box and takes a second. The owner's first run failed on two exits at the south edge, by a mistake in the new test: it kept the position on the map, where the game keeps the box. Fixed; Debug and Release build without warnings, the owner's tests pass, and the game looks good to them, with no errors in the log |
| 2026-12-21 | WP05 | The 20 drawn and measured as in WP04. Nothing changed: what stands out (Onix's head beyond its box, Zubat on the ground while it is hurt) is the pack's art |
| 2026-12-21 | WP04 | The 13 drawn as the game does, with their boxes, health bars and shadows, from eight sides and in every clip, and measured against the twelve there were. Ponyta's box fixed in the import script. Debug and Release build without warnings; the owner's tests pass and the Pokemon look good to them |
| 2026-12-21 | WP03 | The ten moves and who knows them. Every effect was looked at first: three of the planned ones gave way to others, and Rock Throw's stone is cut out of `boulder-toss` (D221). Debug and Release build without warnings; the owner's tests pass and the attacks look good to them |
| 2026-12-21 | WP02 | The owner's tests pass for WP01 and WP04a. Spheal, Sneasel and their stages added. The scale's limit is a tanh (D220). Debug and Release build without warnings; the owner's tests pass and the sizes look good to them. `preview_scene.py --check`: everything can be reached in all 17 maps with the player's new box |
| 2026-12-21 | WP01, WP04a | The circle is measured between the bodies. Then the owner asked for the species data of the sprites they had downloaded: types, 53 species, the import. Debug and Release build without warnings; the tests weren't run. The shipped tests' rules on sprites, clips, boxes and references were checked with a script |
| 2026-12-21 | Planning | The owner agreed to the plan, with three swaps (Muk, Lapras, Dratini), and answered D213, D215 and D218. The import script reads Muk and Dratini too. WP01 looked up in the source and made smaller: only the fighters' circle changes |
| 2026-12-21 | Planning | Plan and list written from the source and PokeAPI. The import script was tried on copies of all 33 folders outside the project. No code changed, nothing built, no tests run |
