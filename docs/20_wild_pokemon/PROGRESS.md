# Wild Pokemon progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: none, the plan is done

WP01 to WP13 are done: the owner's tests pass and the game works. `wild_pokemon` is merged into the local `main` (2026-12-22), not pushed.

**The levels stay as they are** (owner, 2026-12-22). Calculated from the species, moves and maps with a script (each hit lands three times in four, half of the opponents' do; a human will differ), the Squirtle is soon stronger than the wild ones, and 0.35 was proposed:

| Beats | `experience.scale` | After `viridian_forest` | Countryside (wild: 4–8) | Volcano (wild: 10–13) |
|---|---|---|---|---|
| all | 1 (now) | 11 | 13 | 23 |
| half | 1 (now) | 9 | 11 | 19 |
| all | 0.35 | 8 | 10 | 17 |
| half | 0.35 | 7 | 8 | 14 |

- **A fight** takes 2 to 4 s against one, at any of these scales. From the countryside on it costs 1 to 2 % of the HP now, and 1 to 8 % with 0.35.
- `experience.scale` in `game.json` is the number to change if that is ever wanted, with the test "the wins over the wild starters of one round trip..." in `ShippedContentTests`.
- **Balls:** 10 from the fox and 10 on the ground, for a team of six: enough. All items on the ground are back when a map is entered again.
- **D231 and D232** are the session's proposals; the owner has played with both and changed nothing.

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
| WP07 | The team as data ⚑ | done | `ee80caa1` | 2026-12-22 | `PartyService`, `CreatureRecord`, F9 and F10. The moves go from map to map too (D225) |
| WP08 | The throw | done | `954690a0` | 2026-12-22 | `CaptureService`, `ThrownBallSystem`, P. The first ten balls come from the fox in `viridian_forest` (D226); how the ball flies: D227 |
| WP09 | Catching outside a battle | done | `3add10e2` | 2026-12-22 | `CaptureService::tryCatch`, `CatchEffect`, `PokemonCaught`. Red for half a second, as the owner asked (D228) |
| WP10 | Catching in a battle ⚑ | done | `f31a0670` | 2026-12-22 | `BattleDirector::withdraw`, `BattleOutcome::Caught`, `{caught}` in a dialogue (D229) |
| WP11 | The team screen | done | `718533f7` | 2026-12-22 | `TeamState`, `SpeciesPicture`, `PartyService::move`, `LeadError` (D230) |
| WP12 | The team fights ⚑ | done | `323d520d` | 2026-12-22 | `IPlayerTeam`, a `SendOut` for the player, `PlayerSentOut`, "Team 2/3" (D231) |
| WP13 | The whole way | done | `4d9ed30a` | 2026-12-22 | [README](README.md), the bar at the top edge (D232). The exp stays |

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
| WP05 | A Dragonair or an Onix as the player doesn't fit on some arrivals of the old `route_1` (`from_viridian_forest`). The game moves who doesn't fit to a free place within a tile; `preview_scene.py --check` says it without failing | Looked at in WP07: of all 70 at all arrivals, ten don't fit exactly and are moved by at most 9 px. A test holds it below a quarter of a tile |
| WP04 | Sentret stands on its tail and walks on all fours, so its health bar floats 0.32 tiles above its head while it walks (Charmeleon's 0.24, most others' below 0.15). One anchor per clip would be C++; left as it is | – |
| WP08 | `ctest` never runs the 88 test cases with a `;` in their name (86 of the game's, 2 of the engine's) and reports them as passed: CMake splits the name there, and doctest finds no case for either half. The test programs themselves run them all | Fixed before WP10 (`c01efaad`), as the owner agreed: the 85 there were left are renamed, and `tools/check_test_names.cmake` fails the build on such a name |
| WP02 | A large Pokemon at the top edge of a map is drawn past it, and so is its health bar: an Onix is 1.3 tiles tall. In the Politoed's field that is a matter of who the player is, once there is a team. No wild one starts near the edge | The bar and the damage stay on the map since WP13 (D232); the head is still cut off |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-22 | WP13 | The owner's tests pass for WP12 and the game works. The way through all maps was calculated, not played: too much exp. The top edge measured for all maps, and the bars kept inside. The README and the recipes. The owner keeps the exp as it is. Debug and Release build without warnings; the owner's tests pass and the game works |
| 2026-12-22 | WP12 | The next of the team comes in. The entity stays the player's, so the director needs only a port to the team. Found while writing it: exp is given when events are delivered, and a frame can have several steps, so the change of places waits for that. Debug and Release build without warnings; the owner's first run failed in one test, whose own attack pulled the Pokemon to the left (`d122804c`). The owner's tests pass now, and the game works |
| 2026-12-22 | WP11 | T opens the team's screen. Both open questions went as proposed (D230). The engine drew sprites in the world only, so `RenderSystem::submit` can draw on the screen now. The layout was looked at in a picture made by a script with the game's font and art, not in the game. Debug and Release build without warnings; the owner's tests pass and the screen works in the game |
| 2026-12-22 | WP10 | Who is hit in a battle is caught, a reserve too. The owner gave the line and agreed to the reserve and to repairing `ctest` first, which now lists every test case. The battle waits until the ball lies still, as after a faint. Debug and Release build without warnings; the owner's first `ctest` run failed in one test of 1556, which expected a ball to fly on under an overlay in a battle, where everything is held. The test is corrected; the game wasn't wrong. The owner's tests pass now, and the game works |
| 2026-12-22 | WP09 | Who is hit is caught. The owner's tests pass for WP08 and the game works. They asked for a red flash of half a second in place of the white one, so a sprite's flash has a colour now (engine). Debug and Release build without warnings; the owner's tests pass and the catch looks good to them. The tests with a `;` in their name (above) are still open |
| 2026-12-22 | WP08 | The throw, without a catch yet. The owner's tests pass for WP07 and the game looks good to them. They answered both open questions: the fox gives the ten balls, and a ball lies at the nearest free spot. Debug and Release build without warnings; the owner's first `ctest` run failed in one test, on a fixture without its font. Fixed, and the tests that `ctest` leaves out found by it |
| 2026-12-22 | WP07 | The team without a screen. A record has the five components a creature has; the `creature` component, F9 and later a caught one are made from it. The new leader and the old one change places. Arrivals tried with a script for all 70: nobody gets stuck. Debug and Release build without warnings; the tests and the game weren't run |
| 2026-12-21 | WP06 | All five biomes in one session, no split. Tables in the blueprints, checked by `sceneries/residents.py`; tried with broken tables on a copy. `s.wild` takes the place of the feet. `preview_scene.py --check` walks with two boxes, measures from box to box and takes a second. The owner's first run failed on two exits at the south edge, by a mistake in the new test: it kept the position on the map, where the game keeps the box. Fixed; Debug and Release build without warnings, the owner's tests pass, and the game looks good to them, with no errors in the log |
| 2026-12-21 | WP05 | The 20 drawn and measured as in WP04. Nothing changed: what stands out (Onix's head beyond its box, Zubat on the ground while it is hurt) is the pack's art |
| 2026-12-21 | WP04 | The 13 drawn as the game does, with their boxes, health bars and shadows, from eight sides and in every clip, and measured against the twelve there were. Ponyta's box fixed in the import script. Debug and Release build without warnings; the owner's tests pass and the Pokemon look good to them |
| 2026-12-21 | WP03 | The ten moves and who knows them. Every effect was looked at first: three of the planned ones gave way to others, and Rock Throw's stone is cut out of `boulder-toss` (D221). Debug and Release build without warnings; the owner's tests pass and the attacks look good to them |
| 2026-12-21 | WP02 | The owner's tests pass for WP01 and WP04a. Spheal, Sneasel and their stages added. The scale's limit is a tanh (D220). Debug and Release build without warnings; the owner's tests pass and the sizes look good to them. `preview_scene.py --check`: everything can be reached in all 17 maps with the player's new box |
| 2026-12-21 | WP01, WP04a | The circle is measured between the bodies. Then the owner asked for the species data of the sprites they had downloaded: types, 53 species, the import. Debug and Release build without warnings; the tests weren't run. The shipped tests' rules on sprites, clips, boxes and references were checked with a script |
| 2026-12-21 | Planning | The owner agreed to the plan, with three swaps (Muk, Lapras, Dratini), and answered D213, D215 and D218. The import script reads Muk and Dratini too. WP01 looked up in the source and made smaller: only the fighters' circle changes |
| 2026-12-21 | Planning | Plan and list written from the source and PokeAPI. The import script was tried on copies of all 33 folders outside the project. No code changed, nothing built, no tests run |
