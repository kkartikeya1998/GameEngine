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
python games/pokemon_rpg/scripts/preview_scene.py --check                              # can the player, and the widest Pokemon, walk everywhere?
```

`--boxes` shows what blocks, `--view` how much the camera shows. The painter overwrites the map. To go on by hand in Tiled, take the scenery out of the blueprint first.

A signpost (`s.put("signpost...")`) can be read: the scene's name, then what lies which way. The painter writes that into
`assets/interactions/signs/<scene>.interaction.json` from the names and `s.exit` (D206). After renaming a scene, paint them all, as its neighbours name it too.

## Make or change an object

The first 112 objects are the owner's art. The later ones (SN11) are drawn by `games/pokemon_rpg/scripts/make_scenery_objects.py` from `scenery_objects/<biome>.py`: a function
for each, its colours and sizes in it, and what blocks (`Art.blocks`, which walls, trunks and logs set by themselves). It writes the lower part of
`<Biome>_Objects.png`, the frames and the prefabs again each time, so don't edit those by hand. The upper part of the image stays as it is.
Pictures of them all beside some of the first ones (not in the repository, as they show a Pokemon sprite) are made by `make_scenery_objects.py --boards docs/19_sceneries/new_objects`.

## Names

| What | Where |
|---|---|
| Images | `textures/tiles/<Biome>_Tiles.png`, `<Biome>_Objects.png` |
| Tilesets | `tilesets/<biome>`, and `<biome>_crossing` |
| Sheet of the props | `sheets/<biome>_objects` |
| Props | `props/<biome>/<name>`; the folder is needed, as 12 names (`barrel`, `well`, `tent`...) are in two biomes or among the older props |
| Scenes | `<biome>/route_1`, `<biome>/route_2`, `<biome>/village` |

## The sceneries

| Biome | `route_1` | `village` | `route_2` | Wild, the ultra rare one last |
|---|---|---|---|---|
| Countryside | Clover Road | Milldale | Crossroads: the ways to the frozen land, the swamp and the cave | Sentret, Oddish, Starly, Mareep, Ponyta, Scyther, Snorlax, 3–10 |
| Swamp | Murkwater Trail: a bridge over the river | Lilypad Landing, around a lake | Sunken Path; ends there | Wooper, Lotad, Croagunk, Muk, Politoed, Toxicroak, Goodra, 5–13 |
| Frozen | Frostpine Trail | Hearthsnow | Mirror Lake: one walks over the ice; ends there | Swinub, Snorunt, Spheal, Lapras, Sneasel, Dratini, Mamoswine, 6–14 |
| Cave | Echo Tunnel | Lantern Camp, of miners | Crystal Hollow: the way to the volcano | Zubat, Geodude, Aron, Graveler, Lairon, Aggron, Onix, 7–14 |
| Volcano | Cinder Pass | Ashen Ruins | Heart of Fire: an island in the lava; ends there | Slugma, Numel, Houndour, Magmar, Houndoom, Camerupt, Charizard, 9–16 |

The old `route_1` leads to `countryside/route_1` at the right end of its path. Debug F5 goes through all scenes. A biome's Pokemon are the `s.wild` and `s.flyer`
lines of its blueprint: the place is that of the feet. Its table `WILD` says how rare each is, at which levels and on which maps, and `make_sceneries.py`
paints nothing while the lines differ from it (`sceneries/residents.py`, D211). `home=1` keeps one within a tile of its place, as every ultra rare.
