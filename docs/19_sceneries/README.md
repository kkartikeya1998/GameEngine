# Sceneries

Five biomes to walk through: countryside, swamp, frozen, cave and volcano, each with at least two routes and a village.

| Document | Role |
|---|---|
| [PROGRESS.md](PROGRESS.md) | Where the plan is. Read it first |
| [PLAN.md](PLAN.md) | The steps |
| [TILES.md](TILES.md) | What each tile number is, and how to walk over water |

## Make or change a scenery

A scenery is a blueprint in `games/pokemon_rpg/scripts/sceneries/<biome>.py`: rows of characters for the ground, and a line for each thing on it. What the
characters mean is at the top of `painter.py`.

```
python games/pokemon_rpg/scripts/make_sceneries.py swamp/route_1                       # blueprint -> maps/swamp/route_1.tmj
python games/pokemon_rpg/scripts/import_tiled.py                                       # map -> scene
python games/pokemon_rpg/scripts/preview_scene.py swamp/route_1 --out preview.png      # a picture, without the game
python games/pokemon_rpg/scripts/preview_scene.py --check                              # can the player walk everywhere?
```

`--boxes` shows what blocks, `--view` how much the camera shows. The painter overwrites the map. To go on by hand in Tiled, take the scenery out of the blueprint first.

## Names

| What | Where |
|---|---|
| Images | `textures/tiles/<Biome>_Tiles.png`, `<Biome>_Objects.png` |
| Tilesets | `tilesets/<biome>`, and `<biome>_crossing` |
| Sheet of the props | `sheets/<biome>_objects` |
| Props | `props/<biome>/<name>`; the folder is needed, as 12 names (`barrel`, `well`, `tent`...) are in two biomes or among the older props |
| Scenes | `<biome>/route_1`, `<biome>/route_2`, `<biome>/village` |
