# The Pokemon

Who lives in which biome, their data and what to download. The plan: [PLAN.md](PLAN.md).
Stats, heights, types and yields come from PokeAPI (`/pokemon`, `/pokemon-species`, `/evolution-chain`, `/type`), read on 2026-12-21. The owner agreed
on the Pokemon and their rarities, and saw the maps with their places and levels (2026-12-21, WP06); the moves and evolution levels are proposals.

## 1. Rarity

| Rarity | Where |
|---|---|
| `common` | In all three maps of the biome |
| `uncommon` | In two of them |
| `rare` | In one |
| `ultra rare` | One Pokemon, at one spot of one map |

Each biome has seven: three common, two uncommon, one rare and one ultra rare. The two old maps, `route_1` and `viridian_forest`, stay as they are.

## 2. Who lives where

**Countryside**

| Rarity | Pokemon | Maps | Levels | Types |
|---|---|---|---|---|
| common | Sentret | all | 3–6 | normal |
| common | Oddish | all | 3–6 | grass, poison |
| common | Starly | all | 3–5 | normal, flying |
| uncommon | Mareep | village, route_2 | 4–6 | electric |
| uncommon | Ponyta | route_1, route_2 | 4–6 | fire |
| rare | Scyther | route_2 | 7–8 | bug, flying |
| ultra rare | Snorlax | route_1, one spot | 10 | normal |

**Swamp**

| Rarity | Pokemon | Maps | Levels | Types |
|---|---|---|---|---|
| common | Wooper | all | 5–8 | water, ground |
| common | Lotad | all | 5–8 | water, grass |
| common | Croagunk | all | 6–9 | poison, fighting |
| uncommon | Muk | village, route_2 | 8–9 | poison |
| uncommon | Politoed (there already) | route_1, village | 7–9 | water |
| rare | Toxicroak | route_1 | 9–10 | poison, fighting |
| ultra rare | Goodra | route_2, one spot | 13 | dragon |

**Frozen**

| Rarity | Pokemon | Maps | Levels | Types |
|---|---|---|---|---|
| common | Swinub | all | 6–9 | ice, ground |
| common | Snorunt | all | 6–9 | ice |
| common | Spheal | all | 6–9 | ice, water |
| uncommon | Lapras | route_1, route_2 | 8–10 | water, ice |
| uncommon | Sneasel | village, route_2 | 7–9 | dark, ice |
| rare | Dratini | route_2 | 10–11 | dragon |
| ultra rare | Mamoswine | route_1, one spot | 14 | ice, ground |

**Cave**

| Rarity | Pokemon | Maps | Levels | Types |
|---|---|---|---|---|
| common | Zubat | all | 7–9 | poison, flying |
| common | Geodude | all | 7–10 | rock, ground |
| common | Aron | all | 7–10 | steel, rock |
| uncommon | Graveler | route_1, route_2 | 9–11 | rock, ground |
| uncommon | Lairon | village, route_2 | 9–11 | steel, rock |
| rare | Aggron | route_2 | 12–13 | steel, rock |
| ultra rare | Onix | route_1, one spot | 14 | rock, ground |

**Volcano**

| Rarity | Pokemon | Maps | Levels | Types |
|---|---|---|---|---|
| common | Slugma | all | 9–12 | fire |
| common | Numel | all | 9–12 | fire, ground |
| common | Houndour | all | 9–11 | dark, fire |
| uncommon | Magmar | route_1, route_2 | 11–13 | fire |
| uncommon | Houndoom | village, route_2 | 11–13 | dark, fire |
| rare | Camerupt | route_1 | 12–14 | fire, ground |
| ultra rare | Charizard (there already) | route_2, one spot | 16 | fire, flying |

Starly and Zubat fly (`s.flyer`); Scyther has no `Hover` animation, so it walks. Aron, Lairon and Aggron share the cave,
so that the sizes show.

## 3. To download

**State, 2026-12-21:** all 33 are there. The owner also downloaded 25 other stages of these Pokemon
([§4](#the-other-stages)): they live in no biome, but the wild ones can evolve into them. All 58 have their species file, animation set and prefabs (WP04a).

33 folders, from the PMD sprite collection: <https://sprites.pmdcollab.org>, by number, or the folder
`https://github.com/PMDCollab/SpriteCollab/tree/master/sprite/<number>`. Each goes unchanged, with **all** its files, into `games/pokemon_rpg/assets/textures/pokemon/<folder>/`.

| Number | Folder | Biome |
|---|---|---|
| 0161 | `sentret` | Countryside |
| 0043 | `oddish` | Countryside |
| 0396 | `starly` | Countryside |
| 0179 | `mareep` | Countryside |
| 0077 | `ponyta` | Countryside |
| 0123 | `scyther` | Countryside |
| 0143 | `snorlax` | Countryside |
| 0194 | `wooper` | Swamp |
| 0270 | `lotad` | Swamp |
| 0453 | `croagunk` | Swamp |
| 0089 | `muk` | Swamp |
| 0454 | `toxicroak` | Swamp |
| 0706 | `goodra` | Swamp |
| 0220 | `swinub` | Frozen |
| 0361 | `snorunt` | Frozen |
| 0363 | `spheal` | Frozen |
| 0131 | `lapras` | Frozen |
| 0215 | `sneasel` | Frozen |
| 0147 | `dratini` | Frozen |
| 0473 | `mamoswine` | Frozen |
| 0041 | `zubat` | Cave |
| 0074 | `geodude` | Cave |
| 0304 | `aron` | Cave |
| 0075 | `graveler` | Cave |
| 0305 | `lairon` | Cave |
| 0306 | `aggron` | Cave |
| 0095 | `onix` | Cave |
| 0218 | `slugma` | Volcano |
| 0322 | `numel` | Volcano |
| 0228 | `houndour` | Volcano |
| 0126 | `magmar` | Volcano |
| 0229 | `houndoom` | Volcano |
| 0323 | `camerupt` | Volcano |

Checked on 2026-12-21 with copies outside the project: `import_pokemon.py` reads all 33. Each has `Idle`, `Walk`, `Attack`, `Hurt`, `Sleep` and `Hop`. Many have no `Faint`, as seven of ours today: a faint
then plays `hurt` (D176). Zubat's `Hover` is a copy of `Shoot`, and Dragonair's `Idle` one of `Walk`: the script follows both (WP04a).

## 4. Species data

`height` is in metres. `growth` in the game's names (PokeAPI's `medium` is `mediumFast`).

The species files have all of this, the moves in the order given here: it says how often an opponent uses each ([D175](../15_move_effects/README.md#13-the-opponents-state-machine-step-6)).

| Pokemon | Height | HP | Atk | Def | SpA | SpD | Spe | `baseExp` | `growth` | Moves |
|---|---|---|---|---|---|---|---|---|---|---|
| Sentret | 0.8 | 35 | 46 | 34 | 35 | 45 | 20 | 43 | mediumFast | tackle, bite |
| Oddish | 0.5 | 45 | 50 | 55 | 75 | 65 | 30 | 64 | mediumSlow | tackle, acid, seed_bomb |
| Starly | 0.3 | 40 | 55 | 30 | 30 | 30 | 60 | 49 | mediumSlow | tackle, wing_attack |
| Mareep | 0.6 | 55 | 40 | 40 | 65 | 45 | 35 | 56 | mediumSlow | tackle, thunder_shock |
| Ponyta | 1.0 | 50 | 85 | 55 | 65 | 65 | 90 | 82 | mediumFast | tackle, ember, flamethrower |
| Scyther | 1.5 | 70 | 110 | 80 | 55 | 80 | 105 | 100 | mediumFast | tackle, bug_bite, wing_attack |
| Snorlax | 2.1 | 160 | 110 | 65 | 65 | 110 | 30 | 189 | slow | tackle, bite, bulldoze |
| Wooper | 0.4 | 55 | 45 | 45 | 25 | 25 | 15 | 42 | mediumFast | tackle, water_gun, bulldoze |
| Lotad | 0.5 | 40 | 30 | 30 | 40 | 50 | 30 | 44 | mediumSlow | tackle, water_gun, seed_bomb |
| Croagunk | 0.7 | 48 | 61 | 40 | 61 | 40 | 50 | 60 | mediumFast | tackle, acid, force_palm |
| Muk | 1.2 | 105 | 105 | 75 | 65 | 100 | 50 | 175 | mediumFast | tackle, acid, bulldoze |
| Toxicroak | 1.3 | 83 | 106 | 65 | 86 | 65 | 85 | 172 | mediumFast | tackle, acid, force_palm, bite |
| Goodra | 2.0 | 90 | 100 | 70 | 110 | 150 | 80 | 270 | slow | tackle, dragon_pulse, whirlpool, surf |
| Swinub | 0.4 | 50 | 50 | 40 | 30 | 30 | 50 | 50 | slow | tackle, ice_shard, bulldoze |
| Snorunt | 0.7 | 50 | 50 | 50 | 50 | 50 | 50 | 60 | mediumFast | tackle, ice_shard, bite |
| Spheal | 0.8 | 70 | 40 | 50 | 55 | 50 | 25 | 58 | mediumSlow | tackle, water_gun, ice_shard |
| Lapras | 2.5 | 130 | 85 | 80 | 85 | 95 | 60 | 187 | slow | tackle, ice_shard, water_gun, surf |
| Sneasel | 0.9 | 55 | 95 | 55 | 35 | 75 | 115 | 86 | mediumSlow | tackle, bite, ice_shard |
| Dratini | 1.8 | 41 | 64 | 45 | 50 | 50 | 50 | 60 | slow | tackle, dragon_pulse, whirlpool |
| Mamoswine | 2.5 | 110 | 130 | 80 | 70 | 60 | 80 | 239 | slow | tackle, ice_shard, bulldoze, rock_throw |
| Zubat | 0.8 | 40 | 45 | 35 | 30 | 40 | 55 | 49 | mediumFast | tackle, wing_attack, acid |
| Geodude | 0.4 | 40 | 80 | 100 | 30 | 30 | 20 | 60 | mediumSlow | tackle, rock_throw, bulldoze |
| Aron | 0.4 | 50 | 70 | 100 | 40 | 40 | 30 | 66 | slow | tackle, metal_claw, rock_throw |
| Graveler | 1.0 | 55 | 95 | 115 | 45 | 45 | 35 | 137 | mediumSlow | tackle, rock_throw, bulldoze |
| Lairon | 0.9 | 60 | 90 | 140 | 50 | 50 | 40 | 151 | slow | tackle, metal_claw, rock_throw |
| Aggron | 2.1 | 70 | 110 | 180 | 60 | 60 | 50 | 239 | slow | tackle, metal_claw, rock_throw, bulldoze |
| Onix | 8.8 | 35 | 45 | 160 | 30 | 45 | 70 | 77 | mediumFast | tackle, rock_throw, bulldoze |
| Slugma | 0.7 | 40 | 40 | 40 | 70 | 40 | 20 | 50 | mediumFast | tackle, ember, lava_plume |
| Numel | 0.7 | 60 | 60 | 40 | 65 | 45 | 35 | 61 | mediumFast | tackle, ember, bulldoze |
| Houndour | 0.6 | 45 | 60 | 30 | 80 | 50 | 65 | 66 | slow | tackle, ember, bite |
| Magmar | 1.3 | 65 | 95 | 57 | 100 | 85 | 93 | 173 | mediumFast | tackle, ember, flamethrower, lava_plume |
| Houndoom | 1.4 | 75 | 90 | 50 | 110 | 80 | 95 | 175 | slow | tackle, bite, flamethrower |
| Camerupt | 1.9 | 70 | 100 | 70 | 105 | 75 | 40 | 161 | mediumFast | tackle, ember, lava_plume, bulldoze |

Heights of the twelve there are: Bulbasaur 0.7, Ivysaur 1.0, Venusaur 2.0, Charmander 0.6, Charmeleon 1.1, Charizard 1.7, Squirtle 0.5, Wartortle 1.0, Blastoise 1.6, Spearow 0.3, Fearow 1.2, Politoed 1.1.

### The other stages

25 more that the owner downloaded. Data from PokeAPI, 2026-12-21; the moves are proposals.

| Pokemon | Types | Height | HP | Atk | Def | SpA | SpD | Spe | `baseExp` | `growth` | Moves |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Ampharos | electric | 1.4 | 90 | 75 | 85 | 115 | 90 | 55 | 230 | mediumSlow | tackle, thunder_shock, dragon_pulse |
| Dragonair | dragon | 4.0 | 61 | 84 | 65 | 70 | 70 | 70 | 147 | slow | tackle, dragon_pulse, whirlpool |
| Dragonite | dragon, flying | 2.2 | 91 | 134 | 95 | 100 | 100 | 80 | 270 | slow | tackle, dragon_pulse, whirlpool, wing_attack |
| Flaaffy | electric | 0.8 | 70 | 55 | 55 | 80 | 60 | 45 | 128 | mediumSlow | tackle, thunder_shock |
| Furret | normal | 1.8 | 85 | 76 | 64 | 45 | 55 | 90 | 145 | mediumFast | tackle, bite |
| Glalie | ice | 1.5 | 80 | 80 | 80 | 80 | 80 | 80 | 168 | mediumFast | tackle, ice_shard, bite |
| Gloom | grass, poison | 0.8 | 60 | 65 | 70 | 85 | 75 | 40 | 138 | mediumSlow | tackle, acid, seed_bomb |
| Golbat | poison, flying | 1.6 | 75 | 80 | 70 | 65 | 75 | 90 | 159 | mediumFast | tackle, wing_attack, acid, bite |
| Golem | rock, ground | 1.4 | 80 | 120 | 130 | 55 | 65 | 45 | 223 | mediumSlow | tackle, rock_throw, bulldoze |
| Goomy | dragon | 0.3 | 45 | 50 | 35 | 55 | 75 | 40 | 60 | slow | tackle, water_gun, dragon_pulse |
| Grimer | poison | 0.9 | 80 | 80 | 50 | 40 | 50 | 25 | 65 | mediumFast | tackle, acid, bulldoze |
| Lombre | water, grass | 1.2 | 60 | 50 | 50 | 60 | 70 | 50 | 119 | mediumSlow | tackle, water_gun, seed_bomb |
| Ludicolo | water, grass | 1.5 | 80 | 70 | 70 | 90 | 100 | 70 | 216 | mediumSlow | tackle, water_gun, seed_bomb, surf |
| Magcargo | fire, rock | 0.8 | 60 | 50 | 120 | 90 | 80 | 30 | 151 | mediumFast | tackle, ember, lava_plume, rock_throw |
| Piloswine | ice, ground | 1.1 | 100 | 100 | 80 | 60 | 60 | 50 | 158 | slow | tackle, ice_shard, bulldoze, rock_throw |
| Quagsire | water, ground | 1.4 | 95 | 85 | 85 | 65 | 65 | 35 | 151 | mediumFast | tackle, water_gun, bulldoze, surf |
| Rapidash | fire | 1.7 | 65 | 100 | 70 | 80 | 80 | 105 | 175 | mediumFast | tackle, ember, flamethrower |
| Scizor | bug, steel | 1.8 | 70 | 130 | 100 | 55 | 80 | 65 | 175 | mediumFast | tackle, bug_bite, metal_claw, wing_attack |
| Sealeo | ice, water | 1.1 | 90 | 60 | 70 | 75 | 70 | 45 | 144 | mediumSlow | tackle, water_gun, ice_shard |
| Sliggoo | dragon | 0.8 | 68 | 75 | 53 | 83 | 113 | 60 | 158 | slow | tackle, water_gun, dragon_pulse |
| Staraptor | normal, flying | 1.2 | 85 | 120 | 70 | 50 | 60 | 100 | 218 | mediumSlow | tackle, wing_attack, force_palm |
| Staravia | normal, flying | 0.6 | 55 | 75 | 50 | 40 | 40 | 80 | 119 | mediumSlow | tackle, wing_attack |
| Vileplume | grass, poison | 1.2 | 75 | 80 | 85 | 110 | 90 | 50 | 221 | mediumSlow | tackle, acid, seed_bomb |
| Walrein | ice, water | 1.4 | 110 | 80 | 90 | 95 | 90 | 65 | 239 | mediumSlow | tackle, water_gun, ice_shard, surf |
| Weavile | dark, ice | 1.1 | 70 | 120 | 65 | 45 | 85 | 125 | 179 | mediumSlow | tackle, bite, ice_shard, metal_claw |

### Evolutions

Only within the Pokemon we have. The starters evolve at 7 and 10 in place of 16 and 36, so the others are lowered too.

| From | Into | Level (proposed) | In the original games |
|---|---|---|---|
| Croagunk | Toxicroak | 12 | 37 |
| Geodude | Graveler | 10 | 25 |
| Aron | Lairon | 11 | 32 |
| Lairon | Aggron | 14 | 42 |
| Numel | Camerupt | 12 | 33 |
| Houndour | Houndoom | 10 | 24 |
| Sentret | Furret | 7 | 15 |
| Oddish | Gloom | 9 | 21 |
| Gloom | Vileplume | 13 | Leaf Stone |
| Starly | Staravia | 7 | 14 |
| Staravia | Staraptor | 12 | 34 |
| Mareep | Flaaffy | 8 | 15 |
| Flaaffy | Ampharos | 12 | 30 |
| Ponyta | Rapidash | 13 | 40 |
| Scyther | Scizor | 14 | Metal Coat |
| Wooper | Quagsire | 9 | 20 |
| Lotad | Lombre | 9 | 14 |
| Lombre | Ludicolo | 13 | Water Stone |
| Grimer | Muk | 12 | 38 |
| Goomy | Sliggoo | 11 | 40 |
| Sliggoo | Goodra | 15 | 50 |
| Swinub | Piloswine | 12 | 33 |
| Piloswine | Mamoswine | 15 | Ancient Power |
| Snorunt | Glalie | 14 | 42 |
| Dratini | Dragonair | 13 | 30 |
| Dragonair | Dragonite | 18 | 55 |
| Zubat | Golbat | 10 | 22 |
| Graveler | Golem | 14 | trade |
| Slugma | Magcargo | 13 | 38 |
| Spheal | Sealeo | 11 | 32 |
| Sealeo | Walrein | 15 | 44 |
| Sneasel | Weavile | 13 | Razor Claw |

## 5. Types

All fifteen are in the game since WP04a. Nine new ones: `electric`, `bug`, `ground`, `fighting`, `dragon`, `ice`, `dark`, `rock`, `steel`. The six there are get entries against them. All fifteen files as they will be:

| Type | `strong` (x2) | `weak` (x0.5) | `immune` (x0) |
|---|---|---|---|
| normal | – | rock, steel | – |
| fire | bug, steel, grass, ice | rock, fire, water, dragon | – |
| water | ground, rock, fire | water, grass, dragon | – |
| grass | ground, rock, water | flying, poison, bug, steel, fire, grass, dragon | – |
| flying | fighting, bug, grass | rock, steel, electric | – |
| poison | grass | poison, ground, rock | steel |
| electric | flying, water | grass, electric, dragon | ground |
| bug | grass, dark | fighting, flying, poison, steel, fire | – |
| ground | poison, rock, steel, fire, electric | bug, grass | flying |
| fighting | normal, rock, steel, ice, dark | flying, poison, bug | – |
| dragon | dragon | steel | – |
| ice | flying, ground, grass, dragon | steel, fire, water, ice | – |
| dark | – | fighting, dark | – |
| rock | flying, bug, fire, ice | fighting, ground, steel | – |
| steel | rock, ice | steel, fire, water, electric | – |

## 6. New moves

In the game since WP03 (D221). All use motions that exist, so none needed C++. Power, type and category are the original games'; cooldown, range, speed and times are ours, set beside the moves there were. Why each art was
chosen: [move effects §15](../15_move_effects/README.md#15-the-ten-moves-of-the-wild-pokemon).

| Move | Type | Category | Motion | Power | Cooldown (s) | Range (tiles) | Speed (tiles/s) | Windup (s) | Art |
|---|---|---|---|---|---|---|---|---|---|
| `thunder_shock` | electric | special | projectile | 40 | 1.2 | 2.75 | 7 | 0.48 | `lightning/lightning-cast`, `projectiles/lightning-bolt-flight`, `-impact` |
| `ice_shard` | ice | physical | projectile | 40 | 1.2 | 2.5 | 6.5 | 0.48 | `ice/ice-cast`, `projectiles/ice-shard-flight`, `-impact` |
| `dragon_pulse` | dragon | special | projectile | 85 | 2.4 | 3 | 5.5 | 0.42 | `arcane/arcane-cast`, `projectiles/arcane-bolt-flight`, `-impact` |
| `rock_throw` | rock | physical | projectile | 50 | 1.4 | 2.25 | 4.5 | 0.42 | `projectiles/rock-flight` (made), `nature/boulder-toss` |
| `bulldoze` | ground | physical | burst around the user, `groundOnly` | 60 | 2 | 1.1 to the sides, 0.28 up and down | spreads in 0.28 s | 0.48 | `impacts/ground-slam` |
| `bug_bite` | bug | physical | dash | 60 | 1.2 | 1 | 14 | 0.35 | `impacts/punch-hit` |
| `force_palm` | fighting | physical | dash | 60 | 1.2 | 0.9 | 14 | 0.35 | `melee/pommel-stun` |
| `bite` | dark | physical | dash | 60 | 1.2 | 1 | 14 | 0.35 | `melee/shadow-claw` |
| `metal_claw` | steel | physical | dash | 50 | 1 | 1 | 14 | 0.35 | `melee/x-slash` |
| `wing_attack` | flying | physical | dash | 60 | 1.2 | 1.15 | 16 | 0.35 | `wind/wind-gust` |

## 7. Sizes

As they are since WP02; the rule is in [PLAN.md](PLAN.md#sizes). *Art* is the size of the body as it is drawn, in tiles, *body* what it is in the game, *scale* the `sprite.scale` that the import script writes.

| Pokemon | Height (m) | Art | Body | Scale | Width of the box (tiles) |
|---|---|---|---|---|---|
| Goomy | 0.3 | 0.23 | 0.28 | 1.22 | 0.27 |
| Spearow | 0.3 | 0.28 | 0.28 | 1.02 | 0.13 |
| Starly | 0.3 | 0.28 | 0.28 | 1.00 | 0.12 |
| Aron | 0.4 | 0.28 | 0.29 | 1.04 | 0.23 |
| Geodude | 0.4 | 0.31 | 0.29 | 0.92 | 0.20 |
| Swinub | 0.4 | 0.26 | 0.29 | 1.10 | 0.24 |
| Wooper | 0.4 | 0.29 | 0.29 | 0.99 | 0.22 |
| Lotad | 0.5 | 0.26 | 0.33 | 1.25 | 0.27 |
| Oddish | 0.5 | 0.27 | 0.33 | 1.23 | 0.15 |
| Squirtle | 0.5 | 0.30 | 0.33 | 1.09 | 0.24 |
| Charmander | 0.6 | 0.31 | 0.37 | 1.19 | 0.26 |
| Houndour | 0.6 | 0.33 | 0.37 | 1.10 | 0.24 |
| Mareep | 0.6 | 0.33 | 0.37 | 1.13 | 0.25 |
| Staravia | 0.6 | 0.31 | 0.37 | 1.17 | 0.26 |
| Bulbasaur | 0.7 | 0.30 | 0.40 | 1.32 | 0.29 |
| Croagunk | 0.7 | 0.30 | 0.40 | 1.32 | 0.29 |
| Numel | 0.7 | 0.32 | 0.40 | 1.27 | 0.28 |
| Slugma | 0.7 | 0.31 | 0.40 | 1.30 | 0.28 |
| Snorunt | 0.7 | 0.32 | 0.40 | 1.26 | 0.28 |
| Flaaffy | 0.8 | 0.32 | 0.43 | 1.33 | 0.29 |
| Gloom | 0.8 | 0.34 | 0.44 | 1.27 | 0.28 |
| Magcargo | 0.8 | 0.36 | 0.44 | 1.21 | 0.26 |
| Sentret | 0.8 | 0.38 | 0.44 | 1.14 | 0.25 |
| Sliggoo | 0.8 | 0.34 | 0.43 | 1.28 | 0.28 |
| Spheal | 0.8 | 0.28 | 0.42 | 1.51 | 0.33 |
| Zubat | 0.8 | 0.34 | 0.43 | 1.28 | 0.16 |
| Grimer | 0.9 | 0.32 | 0.46 | 1.42 | 0.49 |
| Lairon | 0.9 | 0.36 | 0.47 | 1.29 | 0.44 |
| Sneasel | 0.9 | 0.39 | 0.47 | 1.20 | 0.26 |
| Graveler | 1 | 0.38 | 0.49 | 1.31 | 0.29 |
| Ivysaur | 1 | 0.32 | 0.49 | 1.50 | 0.33 |
| Ponyta | 1 | 0.32 | 0.48 | 1.51 | 0.33 |
| Wartortle | 1 | 0.34 | 0.49 | 1.45 | 0.32 |
| Charmeleon | 1.1 | 0.33 | 0.51 | 1.54 | 0.34 |
| Piloswine | 1.1 | 0.36 | 0.52 | 1.43 | 0.49 |
| Politoed | 1.1 | 0.36 | 0.52 | 1.45 | 0.32 |
| Sealeo | 1.1 | 0.39 | 0.52 | 1.35 | 0.30 |
| Weavile | 1.1 | 0.42 | 0.53 | 1.24 | 0.27 |
| Fearow | 1.2 | 0.39 | 0.55 | 1.40 | 0.31 |
| Lombre | 1.2 | 0.36 | 0.54 | 1.50 | 0.33 |
| Muk | 1.2 | 0.36 | 0.54 | 1.49 | 0.51 |
| Staraptor | 1.2 | 0.37 | 0.54 | 1.45 | 0.32 |
| Vileplume | 1.2 | 0.37 | 0.54 | 1.47 | 0.32 |
| Magmar | 1.3 | 0.42 | 0.58 | 1.39 | 0.30 |
| Toxicroak | 1.3 | 0.36 | 0.56 | 1.56 | 0.34 |
| Ampharos | 1.4 | 0.33 | 0.56 | 1.68 | 0.37 |
| Golem | 1.4 | 0.37 | 0.58 | 1.57 | 0.34 |
| Houndoom | 1.4 | 0.45 | 0.60 | 1.35 | 0.30 |
| Quagsire | 1.4 | 0.39 | 0.59 | 1.50 | 0.33 |
| Walrein | 1.4 | 0.42 | 0.60 | 1.44 | 0.49 |
| Glalie | 1.5 | 0.41 | 0.62 | 1.50 | 0.52 |
| Ludicolo | 1.5 | 0.39 | 0.61 | 1.56 | 0.54 |
| Scyther | 1.5 | 0.43 | 0.62 | 1.44 | 0.32 |
| Blastoise | 1.6 | 0.41 | 0.63 | 1.55 | 0.53 |
| Golbat | 1.6 | 0.39 | 0.62 | 1.60 | 0.35 |
| Charizard | 1.7 | 0.43 | 0.66 | 1.53 | 0.53 |
| Rapidash | 1.7 | 0.42 | 0.66 | 1.56 | 0.34 |
| Dratini | 1.8 | 0.34 | 0.61 | 1.79 | 0.39 |
| Furret | 1.8 | 0.37 | 0.64 | 1.72 | 0.38 |
| Scizor | 1.8 | 0.43 | 0.68 | 1.58 | 0.35 |
| Camerupt | 1.9 | 0.39 | 0.67 | 1.72 | 0.38 |
| Goodra | 2 | 0.44 | 0.71 | 1.63 | 0.56 |
| Venusaur | 2 | 0.39 | 0.68 | 1.73 | 0.59 |
| Aggron | 2.1 | 0.48 | 0.75 | 1.56 | 0.54 |
| Snorlax | 2.1 | 0.41 | 0.70 | 1.72 | 0.59 |
| Dragonite | 2.2 | 0.46 | 0.75 | 1.64 | 0.56 |
| Lapras | 2.5 | 0.59 | 0.85 | 1.44 | 0.49 |
| Mamoswine | 2.5 | 0.48 | 0.80 | 1.67 | 0.57 |
| Dragonair | 4 | 0.46 | 0.87 | 1.91 | 0.66 |
| Onix | 8.8 | 0.75 | 1.32 | 1.76 | 0.60 |

Every Pokemon is larger than its stage before, but Dragonite (2.2 m) isn't larger than Dragonair (4 m). The largest pair, two Dragonair, circle each other at 1.95 of the 2 tiles of `reserveCircle`.
