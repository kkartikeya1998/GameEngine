# Wild Pokemon and a team of one's own

Each of the five biomes has seven kinds of Pokemon, from common to ultra rare. P throws a Pokeball at one, T opens the team, and in a
battle the team fights one after the other. All 70 Pokemon are drawn by their real height.

| Document | Role |
|---|---|
| [PLAN.md](PLAN.md) | Steps WP01–WP13: sizes, biomes, catching, the team; the decisions |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log |
| [POKEMON.md](POKEMON.md) | Who lives where, their data, moves, evolutions and sizes |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D208–D232 (shared log) |

How the code does it now: [game-domain](../01_architecture/modules/game-domain.md) (`PartyService`, `CaptureService`) and
[game-battle §5.9](../01_architecture/modules/game-battle.md) (the team in a battle).

## In short

- **Catching:** the fox in `viridian_forest` gives 10 balls. Who is hit is caught, always, in a battle too; not the Pokemon of a team. A ball
  that misses can be picked up again.
- **The team:** six with the one you play. The order in the team's screen is the order they come in when one faints. In a battle 1–6 switch to that one (D233).
- **After a battle** the leader leads again, and who fainted has 1 HP. If all faint, the battle is lost and all are healed.
- **Exp** goes to who fights as the opponent faints.
- **Everybody is back** when a map is entered again.

## Add a Pokemon to a biome

No C++. First the Pokemon itself, if the game doesn't have it: its sprite folder and species file ([FORMAT §5.1](../04_assets/FORMAT.md#51-adding-a-pokemon)).
Its sprites and the moves aren't in the repository (`.gitignore`), so they have to be there locally.

1. **The table.** In `games/pokemon_rpg/scripts/sceneries/<biome>.py`, a line in `WILD`: rarity, lowest and highest level, its maps.
   ```python
   "mareep": ("uncommon", (4, 6), ("village", "route_2")),
   ```
2. **The places.** In the blueprint of each of these maps, a line for each one: id, species, where its feet are (tiles), levels.
   ```python
   s.wild("mareep_1", "mareep", 9.4, 3.9, (4, 5))
   s.flyer("starly_1", "starly", 27.0, 11.4, (3, 5))      # it flies; its sprites need a Hover
   s.wild("scyther_1", "scyther", 9.0, 5.0, (7, 8), ambush=1.5)   # it attacks who comes this close (tiles)
   s.wild("snorlax_1", "snorlax", 9.0, 5.0, (10, 10), home=1)     # it stays within a tile of its place
   ```
   Open ground, not where the player arrives.
3. **Paint and check.**
   ```
   python games/pokemon_rpg/scripts/make_sceneries.py
   python games/pokemon_rpg/scripts/import_tiled.py
   python games/pokemon_rpg/scripts/preview_scene.py --check
   python games/pokemon_rpg/scripts/preview_scene.py countryside/village --out preview.png
   ```
4. **The test.** `ShippedContentTests` has the same table (species, levels, maps): change it there too. Then [POKEMON.md §2](POKEMON.md#2-who-lives-where).

**A biome has exactly** three common ones (in all three maps), two uncommon (in two), one rare (in one) and one ultra rare (one Pokemon in one map), and a
map has four to nine Pokemon. `make_sceneries.py` paints nothing otherwise. So a new kind takes the place of another, or the numbers in
`RARITIES` (`sceneries/residents.py`) change, and with them the test's.

The two old maps, `route_1` and `viridian_forest`, have no blueprint and no table: a Pokemon is a point in their Tiled map (FORMAT §5.1, step 4).

## Change how it plays

| What | Where |
|---|---|
| How fast one levels up | `experience.scale` in `game.json`: 1 is the classic yield. For one species `baseExp` in its file |
| Range, speed and arc of a throw, which item is thrown | `capture` in `game.json` |
| How many balls the fox gives | `interactions/gifts/first_pokeballs.interaction.json`, number and text |
| The wait until the next one comes in | `battle.sendOut` in `game.json` |
| The size of a team | `PartyService::kMaxSize` (C++) |
| The rule for the size of the pictures | The constants in `import_pokemon.py`, then run it |
