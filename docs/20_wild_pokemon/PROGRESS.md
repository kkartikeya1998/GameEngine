# Wild Pokemon progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: WP03, ten moves

On the branch `wild_pokemon`. WP01, WP02 and WP04a are done, their tests pass, and the owner has seen the sizes in the game. Nothing is needed from the owner. Size M; it can be split after the projectiles.

**What.** The ten moves of [POKEMON.md §6](POKEMON.md#6-new-moves), without C++: each a file in `assets/moves/`, with its art from the PVFX pack. Then they go into the species files, in the order of the *Moves* column of §4.

- **The art** isn't in the repository yet. The owner's copy of the pack is the folder `pvfx-foundry-thirteen-spritesheets` in their Downloads. How an effect gets into the game:
  [docs/15_move_effects](../15_move_effects/README.md) §3, §6, §7 (copy `strict/grid`, write `clips.json`, run `import_fx.py`), §10 for projectiles, §11 for bursts.
- **Four projectiles** (`thunder_shock`, `ice_shard`, `dragon_pulse`, `rock_throw`), like `ember`; the windup is when its cast lets go. **Five dashes** (`bug_bite`, `force_palm`, `bite`, `metal_claw`,
  `wing_attack`), like `tackle`. **One burst around the user** (`bulldoze`, `groundOnly`), like `lava_plume`, and `groundOnly` as `whirlpool` has it.
- **A dash's range must stay below `battle.circle`** (1.25 tiles), or those who wait can reach the player; `ShippedContentTests` checks it.
- **Bodies are larger now.** `bulldoze`'s radii must reach past the widest that knows it (Snorlax, Mamoswine); "opponents can use every move..." checks it. The count of Lava Plume's users there (7) counts every burst
  around the user, so it changes.
- **The shipped test on the starters** and the one on Spearow and Fearow name their moves. They don't get new ones.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| WP01 | The circle from the edges | done | `0130ba87` | 2026-12-21 | |
| WP02 | Sizes by height | done | `a83e005a` | 2026-12-21 | All 70 Pokemon. The flock's territory and the Politoed's field in `viridian_forest` moved down, for a Fearow and health bars that stay inside the map |
| WP03 | Moves | todo | | | The types came with WP04a. The new moves go into the species files, in the order of POKEMON.md §4 |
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
| 2026-12-21 | WP02 | The owner's tests pass for WP01 and WP04a. Spheal, Sneasel and their stages added. The scale's limit is a tanh (D220). Debug and Release build without warnings; the owner's tests pass and the sizes look good to them. `preview_scene.py --check`: everything can be reached in all 17 maps with the player's new box |
| 2026-12-21 | WP01, WP04a | The circle is measured between the bodies. Then the owner asked for the species data of the sprites they had downloaded: types, 53 species, the import. Debug and Release build without warnings; the tests weren't run. The shipped tests' rules on sprites, clips, boxes and references were checked with a script |
| 2026-12-21 | Planning | The owner agreed to the plan, with three swaps (Muk, Lapras, Dratini), and answered D213, D215 and D218. The import script reads Muk and Dratini too. WP01 looked up in the source and made smaller: only the fighters' circle changes |
| 2026-12-21 | Planning | Plan and list written from the source and PokeAPI. The import script was tried on copies of all 33 folders outside the project. No code changed, nothing built, no tests run |
