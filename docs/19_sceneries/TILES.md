# The tiles of the biomes

`textures/tiles/<Biome>_Tiles.png`: 9 columns of 40 px tiles, numbered row by row from 0. A number means the same in every biome, so a layout
can be painted in any of them. In a Tiled map 1 is added (0 is empty there).

## Drawn (0–71)

| Tiles | Role | Blocks |
|---|---|---|
| 0–5, 30, 39, 40, 57, 70, 71 | Ground, and its variants | No |
| 14–17, 23–26, 32–35, 41–44 | A path one tile wide. The letters in a name are the sides it goes on to | No |
| 9–11, 18–20, 27–29 | An area of path: edges and corners. 12, 13, 21, 22: its inner corners | No |
| 6–8, 31 | Variants of the area's middle, 19 | No |
| 36–38, 45–47, 54–56, 48 | A raised platform and its stairs. The cliff is 54–56 | No: its edges are `props/blocker` entities (D205) |
| 49–51, 58–60, 67–69 | Water, a frozen lake or lava, at least two tiles wide. 52, 53, 61, 62: its inner corners | As water, but the ice doesn't (D203) |
| 63–66 | Variants of its middle, 59 | The same; of the ice only the hole, 66 |

A tile only blocks as a whole, not its picture. The edges of a platform are drawn inside their tiles, so the painter puts `props/blocker` entities along them.
Who paints a platform by hand in Tiled does the same.

| Tile | Countryside | Cave | Frozen | Swamp | Volcano |
|---|---|---|---|---|---|
| 0 | grass_a | rock_a | snow_a | bog_a | ground_a |
| 1 | grass_b | rock_b | snow_b | bog_b | ground_b |
| 2 | grass_c | rock_c | snow_c | bog_c | ground_c |
| 3 | grass_flowers_yellow | rock_uneven | snow_grass | moss_thick | ground_burnt |
| 4 | grass_flowers_pink | rock_uneven_b | snow_grass_b | moss_thick_b | ground_burnt_b |
| 5 | grass_flowers_mixed | rock_gravel | snow_sparkle | bog_sprouts | ground_embers |
| 6 | dirt_a | dirt_a | path_ice_a | mud_a | path_ash_a |
| 7 | dirt_b | dirt_b | path_ice_b | mud_b | path_ash_b |
| 8 | dirt_pebbles | dirt_pebbles | path_ice_grit | mud_puddles | path_ash_grit |
| 9 | patch_top_left | patch_top_left | patch_top_left | patch_top_left | patch_top_left |
| 10 | patch_top_mid | patch_top_mid | patch_top_mid | patch_top_mid | patch_top_mid |
| 11 | patch_top_right | patch_top_right | patch_top_right | patch_top_right | patch_top_right |
| 12 | patch_inner_tl | patch_inner_tl | patch_inner_tl | patch_inner_tl | patch_inner_tl |
| 13 | patch_inner_tr | patch_inner_tr | patch_inner_tr | patch_inner_tr | patch_inner_tr |
| 14 | path_single | path_single | path_single | path_single | path_single |
| 15 | path_end_top | path_end_top | path_end_top | path_end_top | path_end_top |
| 16 | path_end_right | path_end_right | path_end_right | path_end_right | path_end_right |
| 17 | path_end_bottom | path_end_bottom | path_end_bottom | path_end_bottom | path_end_bottom |
| 18 | patch_mid_left | patch_mid_left | patch_mid_left | patch_mid_left | patch_mid_left |
| 19 | patch_mid_mid | patch_mid_mid | patch_mid_mid | patch_mid_mid | patch_mid_mid |
| 20 | patch_mid_right | patch_mid_right | patch_mid_right | patch_mid_right | patch_mid_right |
| 21 | patch_inner_bl | patch_inner_bl | patch_inner_bl | patch_inner_bl | patch_inner_bl |
| 22 | patch_inner_br | patch_inner_br | patch_inner_br | patch_inner_br | patch_inner_br |
| 23 | path_end_left | path_end_left | path_end_left | path_end_left | path_end_left |
| 24 | path_horizontal | path_horizontal | path_horizontal | path_horizontal | path_horizontal |
| 25 | path_vertical | path_vertical | path_vertical | path_vertical | path_vertical |
| 26 | path_cross | path_cross | path_cross | path_cross | path_cross |
| 27 | patch_bottom_left | patch_bottom_left | patch_bottom_left | patch_bottom_left | patch_bottom_left |
| 28 | patch_bottom_mid | patch_bottom_mid | patch_bottom_mid | patch_bottom_mid | patch_bottom_mid |
| 29 | patch_bottom_right | patch_bottom_right | patch_bottom_right | patch_bottom_right | patch_bottom_right |
| 30 | grass_weeds | rock_cracked | snow_mound | moss_mound | basalt_mound |
| 31 | dirt_weeds | dirt_gravel | path_ice_snowy | mud_footprints | path_ash_cinders |
| 32 | path_corner_ne | path_corner_ne | path_corner_ne | path_corner_ne | path_corner_ne |
| 33 | path_corner_se | path_corner_se | path_corner_se | path_corner_se | path_corner_se |
| 34 | path_corner_sw | path_corner_sw | path_corner_sw | path_corner_sw | path_corner_sw |
| 35 | path_corner_nw | path_corner_nw | path_corner_nw | path_corner_nw | path_corner_nw |
| 36 | platform_top_left | wall_top_left | platform_top_left | platform_top_left | platform_top_left |
| 37 | platform_top_mid | wall_top_mid | platform_top_mid | platform_top_mid | platform_top_mid |
| 38 | platform_top_right | wall_top_right | platform_top_right | platform_top_right | platform_top_right |
| 39 | grass_stones | rock_pebbles | snow_footprints | bog_shrooms | ground_cracked |
| 40 | grass_weeds_b | rock_moss | snow_rocks | bog_roots | ground_pebbles |
| 41 | path_t_nes | path_t_nes | path_t_nes | path_t_nes | path_t_nes |
| 42 | path_t_esw | path_t_esw | path_t_esw | path_t_esw | path_t_esw |
| 43 | path_t_swn | path_t_swn | path_t_swn | path_t_swn | path_t_swn |
| 44 | path_t_wne | path_t_wne | path_t_wne | path_t_wne | path_t_wne |
| 45 | platform_mid_left | wall_mid_left | platform_mid_left | platform_mid_left | platform_mid_left |
| 46 | platform_mid_mid | wall_mid_mid | platform_mid_mid | platform_mid_mid | platform_mid_mid |
| 47 | platform_mid_right | wall_mid_right | platform_mid_right | platform_mid_right | platform_mid_right |
| 48 | platform_stairs | wall_stairs | platform_stairs | platform_stairs | platform_stairs |
| 49 |  | pool_top_left | lake_top_left | water_top_left | lava_top_left |
| 50 |  | pool_top_mid | lake_top_mid | water_top_mid | lava_top_mid |
| 51 |  | pool_top_right | lake_top_right | water_top_right | lava_top_right |
| 52 |  | pool_inner_tl | lake_inner_tl | water_inner_tl | lava_inner_tl |
| 53 |  | pool_inner_tr | lake_inner_tr | water_inner_tr | lava_inner_tr |
| 54 | platform_bottom_left | wall_bottom_left | platform_bottom_left | platform_bottom_left | platform_bottom_left |
| 55 | platform_bottom_mid | wall_bottom_mid | platform_bottom_mid | platform_bottom_mid | platform_bottom_mid |
| 56 | platform_bottom_right | wall_bottom_right | platform_bottom_right | platform_bottom_right | platform_bottom_right |
| 57 |  | rock_puddle | snow_drift | puddle | ash_drift |
| 58 |  | pool_mid_left | lake_mid_left | water_mid_left | lava_mid_left |
| 59 |  | pool_mid_mid | lake_mid_mid | water_mid_mid | lava_mid_mid |
| 60 |  | pool_mid_right | lake_mid_right | water_mid_right | lava_mid_right |
| 61 |  | pool_inner_bl | lake_inner_bl | water_inner_bl | lava_inner_bl |
| 62 |  | pool_inner_br | lake_inner_br | water_inner_br | lava_inner_br |
| 63 |  | water_plain | ice_plain | water_lilies | lava_crust |
| 64 |  | water_ripple | ice_cracked | water_lilies_b | lava_crust_b |
| 65 |  | water_glints | ice_cracked_b | water_duckweed | lava_bubbles |
| 66 |  | rock_cracked_b | ice_hole | water_shallow | lava_rock |
| 67 |  | pool_bottom_left | lake_bottom_left | water_bottom_left | lava_bottom_left |
| 68 |  | pool_bottom_mid | lake_bottom_mid | water_bottom_mid | lava_bottom_mid |
| 69 |  | pool_bottom_right | lake_bottom_right | water_bottom_right | lava_bottom_right |
| 70 |  | rock_crystal_bits | frozen_reeds | puddles_small | ground_lava_cracks |
| 71 |  | rock_gravel_b | snow_grass_c | bog_sprouts_b | ground_lava_cracks_b |

## Made (72–99, and 108–143 in the cave)

`games/pokemon_rpg/scripts/make_junction_tiles.py` composes them from the drawn ones and writes them into the same image. Run it again after a change to the art.

| Tiles | Role |
|---|---|
| 72–79 | An edge of a path area with one inner corner: left (ne, se), right (nw, sw), top (sw, se), bottom (nw, ne) |
| 80–85 | The middle with two: nw+ne, nw+sw, nw+se, ne+sw, ne+se, sw+se |
| 86–89 | The middle with three: all but nw, ne, sw, se |
| 90–97 | As 72–79, for water |
| 98, 99 | The middle of water with two: nw+se, ne+sw |
| 108–143 | The cave only: solid rock, one tile for every way it can go on to its neighbours (`rock_tiles` in the script). It blocks as a wall; its four round outer corners are ground, with `props/blocker` entities along the drawn edge |

In the cave the two kinds of path look different: a path one tile wide is flagstone, an area is bare earth. So in its blueprints `#` is always one tile wide, and `D` is the earth.

## Walking over water

A cell is water if any layer has water there, so a bridge alone doesn't help. `swamp_crossing`, `cave_crossing` and `volcano_crossing` are tilesets of the same
image in which nothing blocks. Under a bridge the layer `ground` is empty, and the layer `crossings` has the same tile from that tileset.
