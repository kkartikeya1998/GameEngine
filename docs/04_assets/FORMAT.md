# Asset format

The target format for every content file of the RPG. Plan: [PLAN.md](PLAN.md). Decisions: D41 to D47 in
[DECISIONS.md](../02_refactor/DECISIONS.md).

**Status: in use.** All content the game loads has this format (A08b). How it is loaded:
[game-session](../01_architecture/modules/game-session.md#53-loading-the-content) and
[engine-assets](../01_architecture/modules/engine-assets.md). The format it replaced is gone (A09).

Contents: [1. Model](#1-model) · [2. Files and ids](#2-files-and-ids) · [3. Common rules](#3-common-rules) ·
[4. Resources](#4-resources) · [5. Prefabs](#5-prefabs) · [6. Scenes](#6-scenes) · [7. Components](#7-components) ·
[8. Interactions](#8-interactions) · [9. Migration example](#9-migration-example)

## 1. Model

There are three categories of file.

| Category | What it holds | Rule |
|---|---|---|
| **Resource** | Shared read-only data: sheets, tilesets, animation sets, items, interactions | Never an entity. Other files refer to it by id |
| **Prefab** | A set of components | Every key under `components` is one component registered in code |
| **Scene** | Tile layers and a list of prefab instances | One `entities` list. No list per entity kind |

```mermaid
flowchart LR
    subgraph files["Files"]
        Sheet["sheet, tileset, animation"]
        Data["item, interaction"]
        Prefab["prefab"]
        Scene["scene"]
    end
    Prefab -->|"refers to"| Sheet
    Prefab -->|"refers to"| Data
    Scene -->|"places, overrides"| Prefab
    Scene -->|"tile layers"| Sheet
    Scene --> Merge["extends + prefab + override"]
    Prefab --> Merge
    Merge --> Reg["ComponentRegistry: parse, check"]
    Reg --> Spawn["spawn: registry.add"]
```

Adding content then costs:

| To add | You write |
|---|---|
| A prop, creature, pickup or NPC | One prefab file |
| An instance of it in a map | One line in the scene |
| A conversation, gift or trade | One interaction file |
| A new kind of interaction step | One struct, one parser and one handler ([§8.4](#84-add-a-new-step-type-in-c)) |
| A new behaviour | One component, one registration and one system |

## 2. Files and ids

```
assets/
  game.json
  fonts/        textures/                       raw files (textures/pokemon/<id>/: a downloaded sprite folder)
  sheets/       summer_objects.sheet.json, fx.sheet.json, wooden_fence_low.sheet.json
  tilesets/     summer.tileset.json
  animations/   bulbasaur.anim.json, fx/water/surf-foam.anim.json
  items/        potion.item.json
  types/        grass.type.json
  moves/        tackle.move.json
  species/      bulbasaur.species.json
  interactions/ route1/wild_gift.interaction.json
  prefabs/      props/tree_medium.prefab.json
  scenes/       route_1.scene.json
```

- **One asset per file.**
- **The id is the path** under the kind's folder, without the suffix: `prefabs/props/tree_medium.prefab.json` is the
  prefab `props/tree_medium`. A file never states its own id, so the two can't disagree and duplicates can't exist.
- **Files are found by folder and suffix** (D42). A file or folder whose name starts with `_` is skipped, for drafts.
- **References name the kind by their key**: `"item": "potion"`, `"interaction": "route1/wild_gift"`. Raw files keep
  the `assets://` form.

`game.json` names the scene the game starts in, the player's prefab and the fonts, which are required, and the look of
the battle health bars, the aim marker and the player HUD, the battle's attack buffer, the pace of levelling, the
evolution animation's timing, the jump, the flyers' hover, the shadow, what a team's members drop and how a drop bounces, which are optional:

```json
{
  "startScene": "route_1",
  "player": "characters/player",
  "fonts": { "ui": "assets://fonts/Pixfay.otf" },
  "healthBar": {
    "size": [64, 4], "border": 1, "margin": 2, "easeRate": 1,
    "highAbove": 0.5, "midAbove": 0.2,
    "colors": { "border": [16, 16, 16], "background": [64, 64, 64, 220],
                "high": [64, 200, 72], "mid": [232, 200, 48], "low": [216, 56, 48] }
  },
  "experience": { "scale": 1 },
  "teamDrops": { "item": "coin", "perLevel": 1, "chance": 0.5 },
  "dropBounce": { "height": 0.4, "airTime": 0.4, "bounces": 2, "speedKept": 0.6 },
  "capture": { "item": "pokeball", "range": 4, "speed": 7, "arc": 0.25, "spin": 2, "flash": 0.5 },
  "battle": { "attackBuffer": 0.25, "hurtTime": 0.2, "faintBlink": 0.12, "hitFlash": 0.08, "attackers": 1, "circle": 1.25, "reserveCircle": 2, "rest": [1, 1.5], "slotWeights": [40, 30, 20, 10],
              "aimAheadLevel": 7,
              "areaMargin": 0.2, "fade": 0.3, "sendOut": 1, "ending": 1.5 },
  "evolution": { "fadeIn": 0.6, "swaps": 5, "firstInterval": 0.45, "speedUp": 0.8, "hold": 0.5, "fadeOut": 0.6 },
  "cameraShake": { "strength": [2, 10], "fullAt": 0.5, "duration": 0.3 },
  "movement": { "playerSpeed": 128, "npcSpeed": 60, "sprintMultiplier": 1.5 },
  "jump": { "height": 0.5, "airTime": 0.55, "low": 0.25, "buffer": 0.1, "recovery": 0.15 },
  "flight": { "height": 0.75, "battleHeight": 0.1, "ease": 6, "bob": 0.04, "bobPeriod": 1.2 },
  "shadow": { "sheet": "fx", "frame": "shadow" },
  "aimMarker": { "size": [10, 10], "color": [255, 255, 255, 200] },
  "playerHud": {
    "margin": [16, 16], "textSize": 22, "gap": 4, "hpBarSize": [160, 6], "barSize": [160, 4],
    "border": 1,
    "colors": { "text": [255, 255, 255], "border": [16, 16, 16], "background": [64, 64, 64, 220],
                "fill": [72, 160, 248] }
  },
  "opponentList": {
    "margin": [16, 16], "textSize": 18, "gap": 3, "entryGap": 8, "barSize": [180, 4], "waitingAlpha": 0.45
  },
  "battleArea": {
    "lineWidth": 3,
    "colors": { "line": [255, 255, 255, 160], "fill": [0, 0, 0, 0], "outside": [0, 0, 0, 0] }
  }
}
```

- `healthBar` (B07): every key is optional, and a missing one keeps its built-in value (the values above). `size` is
  the box of a full bar (max HP) in world pixels, `border` the outline around it (0 for none), `margin` the gap between
  the outline and the bar's anchor (the creature's `healthBar.offset`, §7). `easeRate` is how fast the fill follows the
  HP, in full bars per second (> 0). The fill is `high` above `highAbove`, `mid` above `midAbove`, `low` at or below
  it (`0 <= midAbove <= highAbove <= 1`). A colour is `[r, g, b]` or `[r, g, b, a]`, each 0–255.
- `aimMarker` (B10): the rect drawn at the mouse while the player is in a battle. Both keys are optional, with the
  values above as built-in ones. `size` is its width and height in world pixels (> 0), centred on the aim; `color` is
  a colour as above.
- `battle` (actor_state M04, D99; M05b, D101): optional, as is each key. `attackBuffer` (seconds, > 0, default 0.25)
  is how long an attack press that can't start at once (the user is still in a move, hurt, on cooldown or in the air)
  is kept and tried again each step, with the aim it had when pressed. A newer press replaces it; any other refusal
  (an empty slot) drops it, and so does the battle's end. `hurtTime` (seconds, > 0, default 0.2) is how long a hit
  stops its target: it stands (it can't walk, jump or start a move; in the air it falls on), and the move it was using
  is cut short, its cooldown given back. One value for every move. A move's `knockback` (§4, Move) pushes the target meanwhile, so a
  shorter `hurtTime` pushes faster, and the start stops if that is too fast for a move.
  `faintBlink` (seconds, > 0, default 0.12; D176) is the pace at which a beaten opponent blinks before it is gone: it plays its `hurt` clip for
  `hurtTime`, then it is hidden and shown three times, each part this long. `hurtTime` and six of these together should be shorter than `sendOut`, or
  the next one appears while the last still blinks.
  `hitFlash` (seconds, >= 0, default 0.08; D190) is how long whoever is hit is white, fading to their own colours; 0 turns it off. It is over
  with `hurtTime` at the latest.
  The next three say how several opponents share the fight (group_battle G03, D129, D137); against one they change
  nothing. `attackers` (an integer >= 1, default 1) is how many have the turn to attack at a time. The other fighting
  ones keep `circle` (tiles, > 0, default 1.25; D209) between their body and the player's and fly round them; those still
  waiting to join keep `reserveCircle` (tiles, more than `circle`, default 2), measured from box centre to box centre. A
  body reaches half the diagonal of its box from its centre, so a large one circles farther out, but never beyond `reserveCircle`.
  `rest` (`[min, max]` in seconds, min > 0, default `[1, 1.5]`; D173) is how long every opponent rests after its move, a random time
  between the two, so it can be answered.
  `slotWeights` (4 integers >= 1, default `[40, 30, 20, 10]`; D175) is how often an opponent goes for the move in slot 1, 2, 3 and 4, against the others
  it could use at that moment: with two moves 40 to 30. The order of the `moves` in `creature` or the species so says which come often. A
  creature's own `slotWeights` replace them.
  `aimAheadLevel` (an integer >= 1, default 7; D170) is the level from which on an opponent aims a projectile, and a burst with a `range`,
  where a walking player will be; below it aims at where they are.
  `areaMargin` (tiles, > 0, default 0.2; G08, D139) is how far the battle's area, the circle that goes with the player, reaches
  beyond `reserveCircle`. No rule depends on it.
  `fade` and `sendOut` are for a battle in a field, against a Pokemon that leads a `team` (docs/14_trainer_battle, D152). `fade`
  (seconds, >= 0, default 0.3) is how long the screen takes to black, and again to clear, at its beginning and at its end; with 0
  no fade is seen. `sendOut` (seconds, > 0, default 1) is the time from a faint until the next one is in the field;
  in every battle also the time from the faint of the player's Pokemon until the next of the team comes in (D231).
  `ending` (seconds, >= 0, default 1.5; battle_state BS02b, D186) is how long every battle won or lost goes on after the last faint: nobody moves
  or attacks. It lasts longer if a move in the air, its art or the faint does, so with 0 only those count. The script (a dialogue) and an evolution
  come after it. The damage and exp numbers last 1.2 s.
- `experience` (exp_evo E05, D68): optional. `scale` (> 0, default 1) multiplies the exp a defeated wild opponent gives
  (its `baseExp · level / 7`, rounded down, at least 1).
- `teamDrops` (battle_state BS07, D187): what a beaten member of a led `team` may leave on the ground. Its leader drops what its
  species does (§4, `drops`). Without the section members drop nothing; given, `item` (an item with a prefab `prefabs/items/<item>`, §5.2) is required. `perLevel` (an
  integer >= 1, default 1) is how many for each of its levels, `chance` (> 0, at most 1, default 0.5) how often.
- `dropBounce` (effect_improvements EI08, D195): how the item a beaten Pokemon drops jumps up and bounces; every key optional, with the values above
  as built-in ones. It rises `height` tiles (>= 0) and lands after `airTime` seconds (>= 0), from when on it can be picked up. Then it bounces `bounces`
  times (an integer >= 0): a landing leaves it `speedKept` (> 0, at most 1) of its speed, so each bounce lasts that share of the one before and rises the
  square of it (0.14 and 0.05 tiles; it lies still after 0.78 s). Only its picture moves. An `airTime` of 0 turns it off.
- `capture` (wild_pokemon WP08, D213, D227): the ball the player throws with P. Without the section nothing can be thrown; given, `item` (an item with a prefab `prefabs/items/<item>`, §5.2) is
  required: a throw takes one from the inventory. The rest is optional, with the values above as built-in ones: it flies at most `range` tiles (> 0), at `speed` tiles per second (> 0) over the
  ground, `arc` tiles high for each tile of its way (>= 0) and with `spin` turns per second (>= 0). It falls and bounces as `dropBounce` says, without the jump a drop begins with.
  Who is caught is red for `flash` seconds (>= 0, D228) while it goes into the ball, which waits in the air until then.
- `evolution` (exp_evo E08): the timing of the evolution animation, in seconds; every key optional, with the values
  above as built-in ones. The sprite fades to white over `fadeIn` (>= 0), then the forms alternate for `swaps`
  intervals (an integer >= 1; the last shows the new form), the first `firstInterval` long (> 0) and each next
  `speedUp` (> 0) times the one before; it stays white for `hold` (>= 0) and fades back over `fadeOut` (>= 0).
- `cameraShake` (effect_improvements EI03, D191): the shake of the picture when the player is hit; every key optional, with the values
  above as built-in ones. `strength` is `[min, max]` in world px (min >= 0): `min` for a scratch, rising to `max` for a hit that takes the share
  `fullAt` of the player's health (> 0, at most 1) or more. It dies away over `duration` seconds (>= 0). `[0, 0]` or a duration of 0 turns it off.
- `movement`: how fast everyone walks; every key optional, with the values above as built-in ones, each > 0. Speeds are
  world pixels per second: `playerSpeed` is the player's, `npcSpeed` that of every other mover (wild and trained Pokemon),
  in and out of a battle. Sprinting multiplies the player's by `sprintMultiplier`. One prefab or placement can have its
  own with `movement.speed`, `movement.sprintMultiplier` or `wander.speed` (§7).
- `jump` (docs/10_height, D82, D84): one jump for every creature; every key optional, with the values above as built-in
  ones, each > 0. A jump rises `height` tiles and lands `airTime` seconds after its take-off. `low` (tiles, below
  `height`) is the highest top a walker is meant to be stopped by and a jumper to clear. A press that can't take off is
  kept: one in the air for `buffer` seconds, and once landed it waits out the `recovery` (seconds after every landing
  in which no jump starts), then jumps.
- `flight` (docs/11_actor_state M07, D111, D114): one hover for every flyer (a mover whose `locomotion` mode is
  `flying`); every key optional, with the values above as built-in ones. Out of a battle a flyer hovers `height` tiles
  above its floor (a top under it raises it), in a battle `battleHeight` (below `height`; inside a dash's `reach`, so
  it can be hit). Its height moves towards the goal at `ease` per second (1 − e^(−ease·dt) of the way each step), and it
  bobs `bob` tiles up and down every `bobPeriod` seconds. Each > 0, except `bob` (>= 0).
- `shadow` (docs/10_height H04, D87): the frame drawn under every creature (every entity with an elevation), on the floor
  under it: as wide as its collider's footprint and centred on it, shrinking to half size at `jump.height` above that
  floor. Without it no shadow is drawn; given, both keys are required: `sheet` (a sheet id) and `frame` (one of its
  frames), checked once the sheets are loaded. The shipped one is `sheets/fx.sheet.json`'s `shadow`, the 22 x 8 px
  `textures/fx/shadow.png`, made from the PMD sprites' own shadow rings by `games/pokemon_rpg/scripts/make_shadow.py`
  (`--check` tells whether it is up to date). Any frame will do: it is scaled to each footprint, keeping its aspect.
- `playerHud` (exp_evo E06, group_battle G06): the player's Pokemon's name and level ("Squirtle  Lv. 5"), its HP bar
  and a thin exp bar, one under the other at the bottom left of the screen, in and out of battles. Every key is
  optional, with the values above as built-in ones; sizes are screen pixels. `margin` is `[x, y]` from the left and
  bottom edges to the exp bar's outline (>= 0), `hpBarSize` and `barSize` the boxes of a full HP and exp bar (> 0),
  `border` their outline (>= 0, 0 for none), `textSize` the text's character size (an integer > 0), `gap` the space
  between the text line and the HP bar's outline, and between the two bars' (>= 0). The exp bar's fill (`fill`) is the
  way from the start of the current level to the next (full at level 100). The HP bar shows the real HP at once, its
  fill in the colours and at the thresholds of `healthBar`. Colours as above.
- `opponentList` (group_battle G07, D134): the opponents of the running battle at the bottom right of the screen, each
  with name, level and HP bar, in the order they join, the last at the bottom. Every key is optional, with the values
  above as built-in ones; sizes are screen pixels. `margin` is `[x, y]` from the right and bottom edges to the last
  bar's outline (>= 0), `textSize` an integer > 0, `gap` the space between a name and its bar's outline and `entryGap`
  between two entries (>= 0), `barSize` the box of a full bar (> 0). `waitingAlpha` (> 0, at most 1) dims the ones
  still waiting to join: it multiplies the opacity. The outline's width and the colours are `playerHud`'s, the fills'
  those of `healthBar`. With these values 16 entries fit on the screen.
- `battleArea` (group_battle G08, D140): the look of the battle's area, in every battle. Every key is optional, with the
  values above as built-in ones. `lineWidth` (world pixels, >= 0) is the width of the outline, along the inside of
  its edge. `colors`: `line`; `fill`, the ground inside, under shadows and creatures; `outside`, everything beyond the
  area, over the creatures but under the health bars, the aim marker and the HUD, so `[0, 0, 0, 150]` leaves only the
  battle lit. A colour with alpha 0 isn't drawn.

## 3. Common rules

- Keys are `camelCase`. One concept has one name: an image is always `image`, never `texture` or `texturePath`.
- Vectors are arrays: `[x, y]`. Rectangles are `[x, y, w, h]`.
- **Positions** (`at`, `spawns`, a scene's `areas`) are in **tiles**, so they don't depend on `GameConfig::tileSize`. An entity's position
  is its bottom centre, as today.
- **Art sizes** (frames, collider offsets and sizes, `sortOffset`) are in **pixels of the source image**.
  `pixelsPerTile` on the sheet, tileset or animation set says how many of them make one tile, and gives the scale:
  `tileSize / pixelsPerTile`. `sprite.scale` multiplies it (default 1).
- **Unknown keys are errors.** So are unknown enum values, broken references and missing required keys. They stop
  the start, listed as `<file>: <path>: <message>`. The list has every problem of one stage: first the resources, then the
  prefabs, then the scenes and `game.json`'s ids. A later stage can't be checked while an earlier one is broken.

## 4. Resources

**Sheet**: one image with named frames. The path and resolution are written once, not per object.

```json
{
  "image": "assets://textures/tiles/SimpleSummer_Objects.png",
  "pixelsPerTile": 256,
  "frames": {
    "blue_banner":   [1129, 1789, 160, 240],
    "bushes_large":  [525, 1849, 240, 140],
    "tree_medium":   [725, 1045, 360, 400]
  }
}
```

**Tileset**: a uniform grid, numbered from 0, row by row. `tiles` lists only the tiles that aren't plain walkable ground;
it is required, but may be empty. Each entry has a `terrain`: `ground`, `wall` or `water`.
Walls and water block walkers by the whole tile; flyers cross water.

```json
{
  "image": "assets://textures/tiles/SimpleSummer_Tiles.png",
  "pixelsPerTile": 256,
  "columns": 9,
  "count": 63,
  "tiles": {}
}
```

For example, `"tiles": { "12": { "terrain": "wall" } }` makes tile 12 solid in every scene. `summer` has
no entries; the biomes have water ([their tiles](../19_sceneries/TILES.md)).

**Animation set**: named clips, in one format for both kinds of sheet used today.

| Key | Meaning |
|---|---|
| `image`, `frame` | The image and the size of one frame |
| `durations` | One entry per frame, in 1/60 s. The frame count is its length |
| `layout: "rows8"` | One row per direction, clockwise from down (the PMD sheets) |
| `strips` + `columns` | Or: the first frame index per direction in a packed grid (the fox) |
| `loop` | Default `true`. A clip that doesn't loop stops on its last frame |
| `offset` | Optional `[dx, dy]`, image px, +y down: where the whole clip is drawn from the position. Default `[0, 0]` |
| `frameOffsets` | Optional `[[dx, dy], ...]`, image px: one per frame, added to `offset`, the same for every direction (`jump` cancels the rise drawn into its frames with them) |
| `copy` + `speed` | Or: another clip of this set, played `speed` times as fast (default 1) |

- `strips` takes `down` (required), `downRight`, `right`, `upRight`, `up`, `upLeft`, `left` and `downLeft`. A direction
  without a strip plays `down`.
- A `copy` has no other keys: it takes everything else, `loop`, `offset` and `frameOffsets` included, from the clip it
  names. That clip can't be a copy itself.
- A frame is drawn bottom-centred at the position plus `offset` plus its `frameOffsets` entry, times the sprite's
  scale. The offsets move the drawing only: the depth, the collider and every anchor stay at the position.
  `frameOffsets` must have exactly one entry per frame (as many as `durations`), or the set doesn't load.
- The game plays a clip by name on the clock, or *drives* it: a jumper's `jump` shows the frame whose share of the
  clip's total duration contains the jump's progress (0 at the take-off, 0.5 at the apex), whatever the jump's air
  time. So `durations` set how the frames divide the arc. Its last frame (the landing) waits for the touchdown, and
  it stays during the landing recovery while the creature stands still. A set without `jump` plays `idle` or `walk`
  in the air.
- `games/pokemon_rpg/scripts/import_pokemon.py` writes the set of every Pokemon sprite folder ([§5.1](#51-adding-a-pokemon)); don't
  edit those sets by hand. `games/pokemon_rpg/scripts/import_fx.py` writes the ones under `animations/fx/`, the art of moves, from
  `textures/fx/pvfx/` ([how](../15_move_effects/README.md#3-from-a-manifest-to-our-format)).

**Item**: every key is optional. `displayName` defaults to the id, `maxStack` to 99 and `category` to `misc`. The
categories are `medicine`, `pokeball`, `key_item`, `tm`, `berry`, `held_item` and `misc`. `icon` is a name that nothing
draws yet.

```json
{
  "displayName": "Potion",
  "description": "A basic medicine. Restores a small amount of HP.",
  "category": "medicine",
  "maxStack": 99,
  "effects": [ { "type": "heal", "amount": 10 } ]
}
```

**Type**: one creature type, and how its moves do against the others. Every key is optional: `name` defaults to the
id, the lists to empty. A move of this type does ×2 against the types in `strong`, ×0.5 against `weak`, ×0 against
`immune` and ×1 against any other. Each entry names a type, and a type may appear only once across the three lists.
A move that does ×0 says "No effect" and doesn't hurt its target or interrupt it (D193).

```json
{ "name": "Fire", "strong": ["grass"], "weak": ["fire", "water"] }
```

**Move**: one move a creature can use. `name` defaults to the id and `effects` is optional; the rest is required. `type` names a type.
`category` is `physical` (Attack against Defense) or `special` (Sp. Attack against Sp. Defense); `status` is reserved
and an error for now. `power` is 1–250, `cooldown` the seconds (> 0) before its user can use it again, counted from its start; their other moves are free meanwhile (D174). `motion` is how the
move moves, a typed object like a step: `dash` plays the user's attack clip for `windup` seconds (the
tell; the player may walk meanwhile, an opponent stands), then rushes up to `range` tiles towards the aim at `speed` tiles/s and comes back (both > 0). It hits the first
opponent it touches whose feet are less than `reach` tiles above the dasher's; one that has jumped higher is missed (the
dodge): the dash goes on under it, or turns back where it is in the way. `reach` is optional (> 0 when given; without it the dash hits at
any height) and so is `windup` (≥ 0 when given, 0 = no tell, the default). `wave` (Surf) plays the same clip for `windup` seconds (optional, the
same), then sends a front towards the aim, `range` tiles at `speed` tiles/s, while its user is free
again: a box `width` tiles across its way and `depth` along it, turned with the aim (D194), whose back starts at the user's middle. So it reaches `range` + `depth` tiles.
It goes through bodies and walls and hits every opponent when it gets to them, once each, whose feet are less than
`height` tiles above where its user stood; all five are required and > 0. `projectile` (Ember) plays
the clip and frees its user in the same way, then sends a cube of `size` tiles straight towards the aim, up to `range` tiles at `speed` tiles/s, its
middle `height` tiles above its user's feet (all four required and > 0). It hits the first opponent it touches and is over there,
or at a wall, a solid prop or the edge of the field or map. `burst` (Lava Plume, Whirlpool) plays the clip and frees its user in the same way,
then goes off around it, or with a `range` (optional, > 0) at the aim, at most that many tiles away and not behind a wall. After `delay` seconds it
grows for `grow` seconds (both optional, ≥ 0) to an ellipse `radius` tiles to the sides and `radiusY` up and down, and hits every opponent it
reaches, once each. `cone` (Flamethrower) plays the clip for `windup` seconds and for the `duration` seconds it blows, while its user may walk: a
jet that goes with the user and turns to the aim, its front `range` tiles away after `range` / `speed` seconds and `width` tiles wide there. It too hits each opponent once, and a
hit on its user ends it. Both hit feet less than `height` tiles above the user's, and a wall, or a solid prop that high, protects whoever is behind it. A burst with
`"groundOnly": true` (optional, default `false`; Whirlpool, D178) lies on the map's ground, whatever its user stands on, and hits only who stands there too: nobody who flies, jumps or stands on a prop. Who flies gets "No effect" (D193). Its `height` then
says only which walls and props are in the way. `radius`, `radiusY`,
`width`, `duration`, `height`, and a cone's `range` and `speed`, are required and > 0. Opponents use all
the moves they know (D168), how often by slot (`battle.slotWeights`).
`knockback` (tiles, >= 0, default 0; mover MV04, D240) is how far a hit pushes its target: away from the user, from middle to middle, evenly over
`battle.hurtTime`. Walls, props, water (on foot), the edge of a team's field and other fighters stop it, or it slides along them; it goes on
facing where it did. A hit without effect, or one its target faints of, pushes nobody. At most 480 world px/s, 0.75 tiles in 0.2 s: more stops the start.
An unknown motion type is an error. New motion types are added in C++ to `MotionRegistry`
(`pokemon_rpg/content/metadata/MoveMotions.h`).
`effects` is the move's art (docs/15_move_effects): each key is optional and names an animation set, which has a clip of the key's name.
`cast` is played once on the user from the start of the `windup`, which should be as long as the clip needs to its release (D161); it
vanishes if the windup is cut short. `hit` is played once on each target the move hits. `travel` is what a `wave` or a `projectile` shows on its way,
drawn pointing right and turned with the aim (D160), and the set's clip `end`, if it has one, is played once where the wave is over. A wave
without it is a blue box; a dash shows none. A projectile needs a `travel`, and has an `impact` instead of a `hit`: played once where it is over,
whatever stopped it. Only a projectile has one. A cone needs a `travel`, shown while it blows, with its tip at the user, and its `end` is played where it was over.
A burst needs a `burst`, a ring on the ground that is played once where it goes off; only a burst has one. An unknown set, one without the clip, or a `cast`, `hit`, `end`, `impact` or `burst` clip that loops, is an error.

```json
{
  "name": "Tackle",
  "type": "normal",
  "category": "physical",
  "power": 40,
  "cooldown": 0.8,
  "knockback": 0.25,
  "motion": { "type": "dash", "range": 1.0, "speed": 14.0, "reach": 0.25, "windup": 0.35 },
  "effects": { "hit": "fx/impacts/hit-spark" }
}
```

**Species**: one kind of creature. `name` defaults to the id; `types` (1 or 2, different), `height` (metres, > 0; how large it is drawn and
blocks: `import_pokemon.py` makes `sprite.scale` from it, so run it after a change, §5.1), all six `base` stats
(each 1–255), `moves` (1–4 move ids, in slot order), `baseExp` (1–1000: a defeated wild one gives
`baseExp · level / 7` exp) and `growth` (how fast it levels: `fast`, `mediumFast`, `mediumSlow` or `slow`, the classic
curves) are required. `evolution` is optional: `into` names another species (not itself) and `level` (2–100) is when it
evolves. A chain that comes back on itself, and an evolution whose species or `into` has no form
(`prefabs/forms/<id>`, §5.1), stop the start (docs/06_exp_evo). `drops` is optional (battle_state BS07, D187): what one may leave on the
ground when it is beaten, wild or as the leader of a `team`. Each entry has an `item`, a `quantity` (>= 1, default 1) and a `chance` (> 0, at most 1 = always), and is
rolled on its own. An item without its prefab (§5.2) stops the start. A creature's stats come from these and its level, and it
knows these moves unless its `creature` lists its own (§7, `creature`).

```json
{
  "name": "Bulbasaur",
  "types": ["grass", "poison"],
  "height": 0.7,
  "base": { "hp": 45, "attack": 49, "defense": 49, "spAttack": 65, "spDefense": 65, "speed": 45 },
  "moves": ["tackle"],
  "baseExp": 64,
  "growth": "mediumSlow",
  "evolution": { "into": "ivysaur", "level": 7 },
  "drops": [{ "item": "potion", "chance": 0.25 }]
}
```

## 5. Prefabs

```json
{
  "extends": "creatures/wild_base",
  "components": {
    "creature": { "species": "bulbasaur" }
  }
}
```

- `components` maps component names to their values ([§7](#7-components)). `{}` is valid for a component with only
  defaults.
- `extends` names one parent. Chains are allowed, cycles are errors.
- `"template": true` marks a prefab that isn't complete alone, such as a base or a warp without a destination. Its
  missing required keys are reported where it is used, not in its own file. The mark isn't inherited.

**Merge order**: parent, then prefab, then the scene's override. The rules are those of JSON Merge Patch
([RFC 7396](https://www.rfc-editor.org/rfc/rfc7396)):

| Value | Result |
|---|---|
| Object | Merged key by key |
| Array, string, number, boolean | Replaced |
| `null` | The component or key is removed |

`"collider": null` in a scene therefore places a walk-through copy.

### 5.1 Adding a Pokemon

A Pokemon is its sprite folder, downloaded as it is, and one data file. No C++ and no hand-tuned prefab (D63).

1. Download its sprite folder from the PMD sprite collection (AnimData.xml and the `<Name>-Anim.png`,
   `-Shadow.png` and `-Offsets.png` sheets) into `games/pokemon_rpg/assets/textures/pokemon/<id>/`, unchanged. The folder name is the id:
   lower case, `_` for spaces (`mr_mime`).
2. Run `python games/pokemon_rpg/scripts/import_pokemon.py`. For every folder it writes:
   - `animations/<id>.anim.json`: the clips `idle`, `walk`, `attack`, `sleep`, `hurt`, `faint`, `jump`, `hover` (those the folder has;
     `Idle` and `Walk` are required) and `run` (walk at double speed). PMD frames are centred on the body and each
     clip has its own frame size, so each clip gets the `offset` that puts its feet (the white pixel of its
     `<Name>-Shadow.png`, first frame facing down) where `Idle`'s are; it is written only when it isn't `[0, 0]`.
     Without it, Squirtle's body would jump 21 image px up whenever it attacks. PMD's `Hop` becomes `jump`
     (`loop: false`), with `frameOffsets` that move each frame down by the rise drawn into it (its lowest opaque row,
     facing down, against frame 0's; a frame reaching lower, like Fearow's landing, isn't moved up): the game raises
     a jumper by its height itself, so the art mustn't add its own 21–28 px. PMD's `Hover` becomes `hover` (looping), the clip a flyer plays whatever it does in the air (D115).
     An animation that is a copy (`CopyOf`) plays the other one's sheets, whether that is a clip here or not (Zubat's `Hover` is its `Shoot`);
   - `prefabs/forms/<id>.prefab.json`: the Pokemon's **form**, its look: `sprite`, `animation` (that set), `collider`
     and `healthBar`, the components that come from its art (D64). Its `sortOffset` is the shadow's centre (the white
     pixel of `Idle-Shadow.png`), its collider the shadow of the folder's `ShadowSize` (the green, red or blue ring;
     Ponyta's is set in the script's `SHADOW_SIZES`, D222) with the height from that centre to the highest opaque pixel, at least 18 px as it is drawn so that a flyer's projectile doesn't pass over it,
     its health bar offset the highest opaque pixel of any `Idle` frame, all from the bottom centre of the first
     `Idle` frame facing down. Its `sprite.scale` makes the drawn body as large as the species' `height` asks for: `0.5 · height^0.6` tiles, from 0.28 to
     1.5; a scale above 1 bends towards 2 (`1 + tanh(scale − 1)`), which it never reaches (D208, D220). The player's prefab extends one, and an evolution swaps them;
   - `prefabs/pokemon/<id>.prefab.json`: a wild creature (`creatures/wild_base`) of species `<id>` with the same four
     components as its form;
   - `species/<id>.species.json`, **only if there is none**: a stub (type `normal`, `height` 1, every base stat 50, Tackle,
     `baseExp` 50, `growth` `mediumFast`).
3. Fill in the species: `name`, `types` (1–2), `height`, `base` stats, `baseExp`, `growth` and any `evolution` and `drops`
   ([§4](#4-resources)). Then run the script again: the size comes from the `height`. The script never changes an
   existing species file.
4. Place `pokemon/<id>` in a map (`games/pokemon_rpg/maps/*.tmj`, class `pokemon/<id>`) with an `interactable` that names a battle
   (`wild_battle`, `wild_ambush`, [§8.6](#86-battles)), and run `python games/pokemon_rpg/scripts/import_tiled.py`.
   A flyer is a placement too, since the wild prefab is the script's: give it the custom properties
   `locomotion.mode` `flying` and `locomotion.modes` `["flying", "onFoot"]` (it hovers, and its wander AI lands and
   takes off; `["flying"]` keeps it in the air), as viridian_forest's Spearow and Fearow do ([§7](#7-components)).

The animation sets, `prefabs/forms/` and `prefabs/pokemon/` belong to the script: an edit there is lost at the next
run, and `import_pokemon.py --check` reports it (with every folder whose files are missing or out of date, and every
`prefabs/forms/` or `prefabs/pokemon/` file without a folder). To change one placement, override its components in the
map. The player is a Pokemon too: its prefab (`characters/player`, written by hand) extends its form,
`forms/squirtle`, and adds the player's own components.

### 5.2 Items on the ground

What can be dropped (a species' `drops`, `teamDrops` in `game.json`) or thrown (`capture`) lies on the ground as the prefab `prefabs/items/<item id>`. It is checked at load: it must be there
and no template, have a `worldItem` of that item, and a collider with `"solid": false`. The drop sets its own quantity, and bounces (`dropBounce`, §2); one placed in a map lies still.

```json
{ "extends": "items/pickup", "components": { "sprite": { "sheet": "items", "frame": "potion" }, "worldItem": { "item": "potion" } } }
```

For a new item: its `items/<id>.item.json`, a 16 x 16 px picture in `textures/items/items.png`, its frame in `sheets/items.sheet.json`, and this prefab. The shipped pictures
are drawn by `games/pokemon_rpg/scripts/make_items.py`, which keeps an image that is there unless it gets `--force`, so better art can replace it. The same prefab can be placed in a map.

## 6. Scenes

```json
{
  "name": "Example",
  "size": [3, 2],
  "layers": [
    { "name": "ground", "tileset": "summer", "tiles": [ [57, 57, 27], [57, 57, -1] ] }
  ],
  "spawns": { "default": [1.5, 1.5] },
  "areas": { "meadow": { "at": [0, 0], "size": [3, 2] } },
  "entities": [
    { "id": "oak_tree", "prefab": "props/tree_medium", "at": [0.5, 1.75] }
  ]
}
```

- Every key above is required, except `areas` and an entity's `id` and `components`. A scene has at least one layer.
- `tiles` has one array per row. A value is an index into the tileset, counted from 0. `-1` is empty.
- Each layer has its own tileset. Layers draw in order, below all entities. A cell is a wall if any layer has a wall
  there, else water if any layer has water.
- `spawns` are named positions inside the scene. `default` is required.
- `areas` are named rectangles: `at` is the top left corner and `size` the width and height, both in tiles and both
  required. An area lies inside the scene (it may touch the edge) and is at least 3 tiles wide and 2 high. Areas may
  overlap. An area does nothing by itself: whoever names it decides what it is for.
- `components` overrides the prefab for this entity ([§5](#5-prefabs)).
- `id` is optional, unique in the scene, without a `/`, and stable. It is **required** when the merged entity has an `interactable`
  component, because completion is stored as `<scene>/<id>`.

### 6.1 Painting a scene in Tiled

The shipped scenes are generated from [Tiled](https://www.mapeditor.org/) maps (A12, D49): `games/pokemon_rpg/maps/<id>.tmj` becomes
`games/pokemon_rpg/assets/scenes/<id>.scene.json`. **Edit the map, not the scene file**, then run:

```
python games/pokemon_rpg/scripts/import_tiled.py            # every map; or name one: games/pokemon_rpg/maps/route_1.tmj
python games/pokemon_rpg/scripts/import_tiled.py --check    # fails if a scene file differs from its map
```

`games/pokemon_rpg/maps/` isn't copied into the build; only the generated scenes ship. The importer lists every problem of every map and
writes nothing if there is one.

| In Tiled | In the scene |
|---|---|
| The map's string property `name` (the only map property) | `name` |
| The map's width and height | `size` |
| A tile layer | A layer. It may use one tileset, whose file name is the scene tileset's id (`games/pokemon_rpg/maps/tilesets/summer.tsj` is `summer`). An empty cell is `-1` |
| A point in the object layer `spawns` | A spawn, named by the point's name. `default` is required |
| A rectangle in the object layer `areas` | An area, named by the rectangle's name. Without one the scene has no `areas` key |
| A point in any other object layer | An entity, in layer and object order: class → `prefab`, name → `id` (optional), position → `at` |
| A custom property of such a point | An override: `warp.scene` = `"route_1"` is `"components": {"warp": {"scene": "route_1"}}` |

- The map's tiles are as large as those of its tilesets: 256 px for `summer`, 40 px for the biomes ([sceneries](../19_sceneries/README.md)). A position in tiles is
  its pixel position divided by that.
- Property values: `int`, `float` and `bool` as they are, and `string` as text, except that a string starting with `[`
  or `{`, or exactly `null`, is read as JSON: `creature.level` = `[3, 5]`, `inventory` = `{}`, `collider` = `null`.
- Errors: flipped or rotated tiles, infinite or non-orthogonal maps, image and group layers, offset layers, a layer
  with two tilesets, a tileset embedded in the map, objects that aren't plain points (tile objects, shapes, rotation, and
  rectangles outside the layer `areas`), an entity without a class, and any other map property.
- Errors in the layer `areas`: anything but a plain rectangle (points, ellipses, polygons, texts, tile objects, templates,
  rotation), one without a name, two with one name, and one with a class or custom properties, which would be lost. An
  area outside the map or too small is reported by the game's loader.
- The importer doesn't know prefabs or components: a wrong prefab id or key is reported by the game's loader at start
  (and by `ShippedContentTests`).
- Entities are dots in Tiled, not pictures. `games/pokemon_rpg/scripts/preview_scene.py <scene> --out <png>` draws a scene.
- `props/blocker` is a wall without a picture; `collider.size` is its size in tiles.

## 7. Components

The registered names, the data an author writes and the ECS components they produce. Runtime state (`currentFrame`,
`stateTimer`, velocity) is never in a file.

| Name | Keys | Adds | Registered by |
|---|---|---|---|
| `sprite` | `sheet`, `frame`, `scale`, `layer`, `sortOffset` | `SpriteAssetComponent`, `SpriteFrameComponent` | engine |
| `animation` | `set`, `initial` | `AnimationComponent` | engine |
| `collider` | `offset`, `size`, `solid`, `unit` | `CollisionComponent` | engine |
| `movement` | `speed`, `sprintMultiplier` | `FreeMovementComponent`, velocity, direction, movement state, `ActorIntentComponent`, `LocomotionComponent` (on foot; what it crosses and whether it jumps come from its mode's profile, D109) | game |
| `locomotion` | `mode` (`"onFoot"` or `"flying"`), `modes` (the modes it may enter; absent: just `mode`; must include it) | nothing itself: it sets the start mode and the unlock of the mover's `LocomotionComponent` (D110). Needs `movement` or `wander`. A flyer crosses ground and water (never walls), passes over finite tops (walking Pokemon too), is blocked by boxes without a height, never jumps, and hovers by `game.json` `flight`. A wanderer whose `modes` has both lands and takes off by itself now and then (1 in 4 at the end of an idle; in a swarm the leader decides for all, §7 `swarm`); a landing over water is refused | game |
| `wander` | `speed`, `allowedTiles` | `WanderAIComponent`, `FreeMovementComponent` (its `speed`, no sprint), `TileRestrictionComponent`, velocity, direction, movement state, `ActorIntentComponent`, `LocomotionComponent` (on foot) | game |
| `creature` | `species`, `level`, `moves`, `slotWeights` | `CreatureComponent` (species, a level rolled in the range), `StatsComponent`, `MovesetComponent`, `ExperienceComponent` (the start of that level on the species' curve), and `HealthComponent` unless the entity has `health` | game |
| `wild` | none | `WildComponent` | game |
| `npc` | none | `NpcComponent` | game |
| `health` | `max` | `HealthComponent` | game |
| `healthBar` | `offset` | `HealthBarAnchorComponent` | game |
| `inventory` | none | `InventoryComponent` | game |
| `playerControl` | none | `PlayerControlComponent`, a marker: this entity takes the player's input. The input reaches it through its `ActorIntentComponent`, so it moves, attacks and interacts only with `movement` too | game |
| `interactable` | `interaction`, `trigger`, `radius`, `name`; or `name`, `options` (`interaction`, `label`, `trigger`, `radius`) | `InteractableComponent` (name, one option per entry) | game |
| `worldItem` | `item`, `quantity` | `WorldItemComponent` | game |
| `warp` | `scene`, `spawn` | `WarpComponent` | game |
| `swarm` | `leader`, `members`, `roam`, `spread`, `spacing`, `battle` | `SwarmComponent`; its creatures get a `SwarmMemberComponent` when the scene spawns | game |
| `team` | `field`, `members` (`species`, `level`, `moves`, `slotWeights`) | `TeamComponent`, on the leader; the members are made for the battle | game |

- `healthBar.offset` is where the battle health bar sits: image pixels above the entity's position (up is positive,
  unlike `sortOffset`), usually the top of the creature's head, so the empty space in animation frames doesn't push the
  bar up and the bar doesn't jump between clips of different heights. It needs a `sprite` (its scale applies). Without
  it, the bar sits above the top of the current frame. The look of the bar is in `game.json` (§2).
- `sprite.sheet` and `frame` may be left out when the prefab has an `animation`, which supplies the image. If both are
  there, the animation wins: its set gives the image and the scale of the sprite, `sortOffset` and the collider.
- `animation.set` and `initial` (the first clip) are required, and so is a `sprite` (`{}` is enough).
- `sprite.sortOffset` moves the depth-sorting line down from the entity's position, or up if negative. It defaults to 0.
  The collider plays no part: a prop whose collider has an `offset` usually wants the same value here.
- `sprite.layer` is `background`, `terrain`, `groundDecoration`, `characters` (default), `projectiles` or
  `foregroundEffects`.
- `collider` sizes are art pixels of the prefab's sprite (`"unit": "pixels"`, the default). `"unit": "tiles"` is for
  prefabs without one. `size` is `[width, depth]` (the footprint on the ground) or `[width, depth, height]`, and
  `offset` is `[x, y]` or `[x, y, z]` (z lifts the box's bottom off the ground; default 0). Width and depth must be
  above 0; leave the collider out of things that don't block or trigger. A height, if given, must be above 0. Without
  one, the box has no top: it blocks at every height, as every box did before heights (docs/10_height, D80). A top
  at or below `jump.low` can be jumped over, and stood on; one at or above `jump.height` can't be crossed. Nothing may
  sit between the two (ShippedContent checks every prefab and placement but the movers'), since crossing it would depend on the
  jump's timing. The shipped tops are the art's height above the collider's bottom edge: `props/wooden_fence_low`
  (52 px: art made by `games/pokemon_rpg/scripts/make_low_fence.py`, `sheets/wooden_fence_low`) and `props/rock_02`
  to `rock_05` (35–51 px). Every other prop, the other fences and `rock_01` included, has none (D86).
  A Pokemon's height (19–38 px, from its art) is where it is in the way and can be hit: what is above it passes over
  it. It is no floor: nobody stands on a Pokemon, and one that comes down on another walks out of it.
- `movement.speed`, `movement.sprintMultiplier` and `wander.speed` are optional and above 0, the speeds in world pixels
  per second. Left out, they are those of `game.json` `movement` (§2). `wander.speed` is the mover's speed, also in a battle (a wanderer never sprints, D97). An entity
  can't have both `movement` and `wander` (a load error).
- `wander.allowedTiles` is a list of `[x, y]` cells. Left out or empty, the creature may go anywhere.
- `creature.species` names a species (required). `creature.level` is `[min, max]`, both included, and defaults to
  `[5, 5]`. It is rolled again at every spawn. The stats at that level are `2·base·level/100 + 5` (integer maths), and
  the max HP is `2·base·level/100 + level + 10`; a creature starts with full HP.
- `creature.moves` (optional, 1–4 move ids) replaces the species' moves; the first is slot 1 (key 1 in battle).
- `creature.slotWeights` (optional, an integer >= 1 per move; D175) replaces `battle.slotWeights` of `game.json` for this creature, e.g. `"moves": ["tackle",
  "acid"], "slotWeights": [20, 80]`. Only opponents use it. In Tiled: the string property `creature.slotWeights` with the value `[20, 80]`.
- `wild` marks a wild creature. `creatures/wild_base` has it. The player is a creature too, but not wild.
- `npc` marks a character that isn't a creature, such as the fox that trades: it tells it from a prop. `characters/fox` has it. In a
  battle against a team the NPCs in its field disappear until it ends, as creatures do (D144, D148).
- `health` starts full and `inventory` empty. On a creature, `health.max` replaces the max HP of its stats.
- `interactable` needs a `collider`, which is how the player reaches it. `trigger`, `name` and `options` are described
  in [§8.2](#82-attach-it-to-an-entity).
- `worldItem.quantity` defaults to 1. A pickup's collider must say `"solid": false`, or the player can't touch it.
- `warp` takes the player to the spawn `spawn` (default `"default"`) of the scene `scene` when they walk into its
  collider. It needs a collider with `"solid": false`; a solid one is an error. Whether the scene and the spawn exist is
  checked once every scene is loaded, for placed warps only: a prefab that is never placed isn't checked. A warp doesn't
  fire for a player who arrives on it until they have left it, nor while a script runs (the player has to leave and
  come back). Of two warps entered in the same step, only one fires.

The template `triggers/warp` is a tile-sized box with no picture. A scene places it with a destination, and a size if
one tile isn't right:

```json
{ "id": "to_viridian_forest", "prefab": "triggers/warp", "at": [0.25, 6.0],
  "components": { "collider": { "size": [0.5, 1] },
                  "warp": { "scene": "viridian_forest", "spawn": "from_route_1" } } }
```

Put the arrival spawn next to the warp that leads back, not on it, so the player can walk on without stepping off first.

A `swarm` groups wanderers of its scene that belong together (docs/12_swarm, D118). It is an entity of its own, placed
with the template `swarms/flock`, which has no picture; its `at` is the centre of the swarm's territory. The
members gather around their leader; when it faints, the next member leads. A swarm without a leader gathers
around `at` first, then goes on every 6–10 s to a random tile within 2 tiles, inside the territory.
It walks or flies together: its creatures with both `locomotion.modes` land and take off with the leader, or without one
now and then as the swarm goes on.

```json
{ "id": "forest_swarm", "prefab": "swarms/flock", "at": [8, 2.75],
  "components": { "swarm": { "leader": "fearow_1", "members": ["spearow_1", "spearow_2"], "roam": [2, 0.75],
                             "battle": { "atOnce": 3 } } } }
```

- `leader` is an entity id; left out, the swarm has none. `members` (required) lists the others, without the leader, in
  the order they take over the lead (D121). Together at least two.
- `roam` (required) is the territory: tiles to each side of `at`, both above 0. Keep a flyer's far enough below the
  top of the scene (a Fearow's 2.4 tiles): it is drawn above its position, by its frame and `flight.height` (`game.json`).
- `spread` (default 1) is how far from the swarm's gathering point a member goes, and `spacing` (default 0.6) the room
  between two members, both in tiles and above 0; `spacing` is at most `spread`.
- `battle` (optional) makes the swarm fight together: `"battle": { "atOnce": 3 }` (D132). A battle with any of them is
  then one with all, `atOnce` (required, at least 1) of them at a time (§8.6). Without it they fight one by one.
- Checked with the scene, once the rest of it is right: every id is an entity of the scene with `wander` and without
  `wander.allowedTiles` (the territory replaces them), with a `creature` if the swarm has a `battle`, in one swarm only,
  and the territory lies in the scene.
- In Tiled it is a point of class `swarms/flock` with the string properties `swarm.leader`, `swarm.members`
  (`["spearow_1", "spearow_2"]`) and `swarm.roam` (`[2, 0.75]`), and the int property `swarm.battle.atOnce`.

A `team` makes its Pokemon the leader of others, who aren't in the scene (docs/14_trainer_battle, D156, D157). A
`battle` step against the leader is one against the team, in the field and without fleeing: the leader fights first, then the
members in this order, one at a time. Each gives exp. Afterwards everyone is back in their place, the leader with full HP, won
or lost. The game has one, the Politoed of `viridian_forest`:

```json
{ "id": "politoed_1", "prefab": "pokemon/politoed", "at": [0.5, 1.6875],
  "components": { "wild": null, "wander": null, "movement": {}, "creature": { "level": [7, 7] },
                  "interactable": { "name": "Politoed", "interaction": "teams/politoed_battle" },
                  "team": { "field": "meadow_field",
                            "members": [ { "species": "charmander", "level": 5 },
                                         { "species": "bulbasaur", "level": 6 } ] } } }
```

Its field is the scene's `"areas": { "meadow_field": { "at": [1, 0.8125], "size": [4, 2] } }`. How to make a team, with
the rules for a good place: [docs/14_trainer_battle](../14_trainer_battle/README.md#make-a-team).

- The leader has a `creature`, an `interactable` (whose script starts the battle) and `movement`: it stands in its place,
  so it doesn't `wander`, and needs a speed to walk in the battle. It can't be `wild`.
- `field` (required) is one of the scene's `areas` ([§6](#6-scenes)). The leader stands beside it: its collider may touch
  the area but not reach into it. Both are checked with the scene, once the rest of it is right.
- `members` (required, at least one) lists the others, without the leader. `species` and `level` (one number, 1–100) are
  required, and the species needs a form (`prefabs/forms/<species>`). `moves` and `slotWeights` work as in `creature`.
- A member is the template `creatures/trained_base` (its walking speed) with that creature and its species' form. It isn't
  `wild`, doesn't `wander` and has no `interactable`.
- In Tiled, `team.field` is a string property and `team.members` one that holds the list as JSON. `wild` and `wander` are
  string properties with the value `null`.

Each name is registered once, with everything the loader needs:

```cpp
// ecs/GameComponents.cpp. Def is what the file says; the spawn function makes the ECS component from it.
components.add<HealthDef>("health",
    [](JsonReader &in) { return HealthDef{in.required<int>("max")}; },
    [](const HealthDef &d, ComponentCheck &check) { if (d.max < 1) check.errorAt("max", "must be >= 1"); },
    [](const HealthDef &d, SpawnContext &ctx) { ctx.add<HealthComponent>(d.max, d.max); });
```

A check may look up assets (`check.require<Species>("species", id)`) and another component of the same entity
(`check.def<ColliderDef>()`); a spawn function may too (`ctx.def<HealthDef>()`: `creature` adds health only without it).

## 8. Interactions

An interaction has three separate parts. Keeping them apart is what makes one script usable in many places.

| Part | Where | Answers |
|---|---|---|
| **Script** | `interactions/*.interaction.json` | What happens |
| **`interactable` component** | Prefab or scene override | Who has it, and what triggers it |
| **Step type** | C++: `StepRegistry` and `StepHandlers` | What one step can do |

The runtime behind it exists and stays: `InteractionDirector`, `StepRegistry`, `StepHandlers` and `InteractionFlags`.
Only the files around it change.

```mermaid
sequenceDiagram
    participant P as Player
    participant IS as InteractionSystem
    participant Bus as EventBus
    participant D as InteractionDirector
    participant H as StepHandlers
    P->>IS: presses E next to the entity
    IS->>Bus: InteractionRequested(interaction, scene/id)
    Bus->>D: handleRequested
    D->>D: already completed for this target? then stop
    loop each step
        D->>H: handler for the step's C++ type
        H-->>D: Done, or Running until done()
    end
    D->>D: mark completed unless repeatable
```

### 8.1 The script

`interactions/route1/wild_gift.interaction.json`:

```json
{
  "repeatable": false,
  "steps": [
    { "type": "dialogue", "text": "Meow?" },
    { "type": "grant_item", "item": "potion", "quantity": 1 },
    { "type": "dialogue", "text": "The wild Pokemon dropped something!" }
  ]
}
```

Steps run in order. `repeatable` defaults to `false`: the script runs once per target (D6).

Step types:

| Type | Keys | State |
|---|---|---|
| `dialogue` | `text`; `{caught}` in it is the name of the Pokemon caught last in the battle before it ([§8.6](#86-battles)) | works |
| `grant_item` | `item`, `quantity` | works |
| `take_item` | `item`, `quantity` | works ([§8.4](#84-add-a-new-step-type-in-c)) |
| `wait` | `seconds` | works |
| `alert` | `seconds` (optional, 1) | works: a "!" over the target for `seconds`, then the next step; gameplay isn't paused |
| `battle` | `won`, `lost`, `fled`, `caught` (each optional) | works ([§8.6](#86-battles)) |
| `animation` | `animation`, `target` | stub: logs and continues |
| `choice`, `if` | [§8.5](#85-branches) | works |

### 8.2 Attach it to an entity

On a prefab, every instance has it:

```json
{
  "components": {
    "sprite": { "sheet": "summer_objects", "frame": "blue_banner" },
    "collider": { "size": [45, 25] },
    "interactable": { "interaction": "signs/welcome" }
  }
}
```

On one placed entity, only that one has it. This also replaces the prefab's interaction:

```json
{ "id": "gift_banner", "prefab": "props/blue_banner", "at": [4.9609375, 6.796875],
  "components": { "interactable": { "interaction": "route1/wild_gift" } } }
```

`trigger` says what starts it:

| `trigger` | Starts when | State |
|---|---|---|
| `"press"` (default) | The player presses E in reach | works |
| `"touch"` | The player walks into the box | works |
| `"proximity"` | The player comes within `radius` tiles of the box | works |

A `touch` trigger fires once when the player's box enters the collider, which must say `"solid": false` (a solid one is
an error). It fires again only after the player has left the box, and not at all for a player who arrives in a scene
inside it until they step out. E doesn't start it. An entry while a script runs is dropped, like a press, so the player
has to leave and come back. Completion works as for a press: a script that isn't `repeatable` runs once per target. An
entity that is also a warp takes the player away instead; the script doesn't start.

**Several interactions on one entity.** Instead of `interaction` and `trigger`, list `options`, each with its own
`interaction`, optional `label` and `trigger`; `name` names the entity in the menu (D53). At least one option;
`interaction` or `trigger` next to `options` is an error. The shorthand above is one option without a label.

```json
"interactable": {
  "name": "Bulbasaur",
  "options": [
    { "label": "Battle", "interaction": "wild_battle" },
    { "label": "Talk",   "interaction": "route1/wild_gift" }
  ]
}
```

A press offers every `press` option of every interactable in reach, nearest entity first, then in option order.
Options whose script is a completed one-shot are left out. One left runs at once; with two or more a menu lists them as
`"<name>: <label>"` (without a name, just the label; without a label, the interaction id), at most three, then
`Cancel`. Cancel runs nothing. While the menu is open other presses and touches are dropped. Each `touch` option has its
own enter rule; walking in starts one: the first entered option of the lowest entity. A touch option needs a collider
with `"solid": false` as above; with only press options it may be solid.

A `proximity` trigger needs `radius` (tiles, > 0; `radius` on another trigger is an error). Its zone is the collider
grown by `radius` on every side, and it follows the `touch` rule: once per entry, not for a player who arrives inside
until they step out, dropped while a script runs. Unlike `touch`, the collider may be solid, so a creature can ambush
the player when they come near: `{ "trigger": "proximity", "radius": 2, "interaction": "wild/ambush" }`.

An item can start a script too, through its existing effect: `{ "type": "interaction", "interaction": "read_letter" }`.

### 8.3 Add an interaction from existing steps

No C++. One file, plus one reference to it.

A sign, readable every time (`signs/welcome`):

```json
{ "repeatable": true, "steps": [ { "type": "dialogue", "text": "Route 1. Beware of wild Pokemon!" } ] }
```

A one-time gift with a pause (`route1/campfire_cache`):

```json
{
  "steps": [
    { "type": "dialogue", "text": "Something is hidden in the ashes..." },
    { "type": "wait", "seconds": 0.5 },
    { "type": "grant_item", "item": "pokeball", "quantity": 3 },
    { "type": "dialogue", "text": "You found 3 Pokeballs!" }
  ]
}
```

A battle with the creature the script belongs to ([§8.6](#86-battles)):

```json
{
  "steps": [
    { "type": "dialogue", "text": "A wild Bulbasaur blocks the way!" },
    { "type": "battle", "won": [ { "type": "dialogue", "text": "The wild Bulbasaur fainted!" } ] }
  ]
}
```

### 8.4 Add a new step type in C++

Needed only when no existing step can do it. Example: `take_item`, for trades and deliveries. `InteractionDirector`
doesn't change.

1. The data, in `content/metadata/InteractionSteps.h`:

   ```cpp
   // "take_item": removes `quantity` of `itemId` from the actor.
   struct TakeItemStep : InteractionStep
   {
       std::string itemId;
       int quantity = 1;
   };
   ```

2. Its parser and checks, in `StepRegistry::withBuiltinSteps`. A wrong item id then fails at startup, not in play:

   ```cpp
   steps.add<TakeItemStep>(
       "take_item",
       [](JsonReader &in)
       {
           TakeItemStep s;
           s.itemId = in.required<std::string>("item");
           s.quantity = in.optional("quantity", 1);
           return s;
       },
       [](const TakeItemStep &s, StepCheck &check)
       {
           check.require<ItemMetadata>(s.itemId, "item");
           check.expect(s.quantity >= 1, "quantity", "must be >= 1");
       });
   ```

3. Its behaviour, in `StepHandlers::withBuiltinSteps`:

   ```cpp
   handlers.add<TakeItemStep>(
       [](const TakeItemStep &step, StepContext &ctx)
       {
           auto taken = ctx.inventory().take(ctx.actor(), step.itemId, step.quantity);
           if (!taken)
               LOG_WARNING("take_item refused: " + taken.error().toString());
           return StepStatus::Done;
       });
   ```

`InventoryService::take` is a small method over `InventoryRules::removeItem` (A11), and it belongs in the service
because only the service may change an inventory. It is all or nothing: a player with too few loses nothing, and the
script goes on. This is the usual real cost of a step: the registration is
fixed, but the service it calls may need a new method. A step that needs a service `StepContext` doesn't offer adds an
accessor there. A step that shows UI adds a method to `IInteractionPresenter`.

The step is then available to every script:

```json
{
  "steps": [
    { "type": "dialogue", "text": "A potion! Trade it for a Pokeball?" },
    { "type": "take_item", "item": "potion" },
    { "type": "grant_item", "item": "pokeball" }
  ]
}
```

This trade has a gap: a player without a potion still gets the Pokeball. Linear scripts can't express that, which is
why branches are in the plan.

### 8.5 Branches

`choice` and `if` hold step lists, so scripts can decide (A11, D46). The same trade, correct:

```json
{
  "repeatable": true,
  "steps": [
    { "type": "choice", "text": "Trade a Potion for a Pokeball?", "options": [
      { "label": "Yes", "steps": [
        { "type": "if", "hasItem": { "item": "potion", "quantity": 1 },
          "then": [
            { "type": "take_item", "item": "potion" },
            { "type": "grant_item", "item": "pokeball" },
            { "type": "dialogue", "text": "Pleasure doing business!" }
          ],
          "else": [ { "type": "dialogue", "text": "You don't have a Potion." } ] }
      ] },
      { "label": "No", "steps": [ { "type": "dialogue", "text": "Come back any time." } ] }
    ] }
  ]
}
```

- `choice`: `text` and `options`, 2 to 4 of them (the box shows four), each with a `label` and its `steps` (which may be
  empty). The player moves with Up and Down, picks with E or Enter, and Escape picks the **last** option: put the
  answer that does nothing last.
- `if`: exactly one condition, `then` (at least one step) and an optional `else`. The conditions:
  - `"hasItem": { "item", "quantity" }` (quantity defaults to 1): the player holds at least that many.
  - `"beaten": true`: the player has won a battle against the target, a Pokemon that leads a `team` (§7), since the
    game was started. `"beaten": false`: not yet (trainer_battle T07, D154). See [§8.6](#86-battles).
- After a branch, the script goes on with the step after the `choice` or `if`. Branches nest, and an error inside one
  names its place: `steps[0].options[1].steps[0].item`.
- A script that isn't `repeatable` counts as done whichever branch it took. A one-shot offer answered "No" is gone, so
  an offer the player may decline should be `"repeatable": true`, as the trade is.
- A map change during a branch ends the whole script, as it does elsewhere.

This is the one interaction feature that does change `InteractionDirector`: it runs a stack of step lists instead of
one index (D46). After it, step types stay pluggable as before. A step type that holds steps registers with
`StepRegistry::addNested`, whose parser and validator get the registry to read and check them.

The game has this trade: the fox in `viridian_forest` (`trades/potion_for_pokeball`). The potion comes from the gift on
`route_1`. The same fox gives the first 10 Pokeballs (`gifts/first_pokeballs`, wild_pokemon D226): one one-shot script named by two of its
options, a `proximity` one and "Talk", so it runs once in all, whichever comes first.

### 8.6 Battles

`battle` starts a real-time battle in the world between the player and the entity whose interaction runs (the
target), and waits until it ends (battle B06, D50, D54):

```json
{ "type": "battle",
  "won":  [ { "type": "dialogue", "text": "The wild Bulbasaur fainted!" } ],
  "lost": [ { "type": "dialogue", "text": "You ran back to safety..." } ],
  "fled": [],
  "caught": [ { "type": "dialogue", "text": "Gotcha! {caught} has joined your team." } ] }
```

- Both sides must be creatures (`creature`) with HP left. A target that isn't one (a sign, an item's script) can't be
  fought: the step is skipped with a warning in the log, and the script goes on.
- While it runs, the opponent stops wandering and the player walks freely. Warps, touch and proximity triggers are
  ignored, because a script is running (D48).
- A target whose swarm has a `battle` (§7) brings the swarm, whichever member's script runs: the target, then the others
  by their distance to the player, then the leader, `atOnce` of them at a time; those without HP are left out (D127,
  D128). The next joins as one faints. A script that isn't `repeatable` is done only for the member that started it.
- It ends as `won` (no opponent has HP left: a `wild` opponent is removed as it faints), `lost` (the player has none:
  their HP comes back to max where they stand), `fled` (the player is more than 6 tiles from every fighting
  opponent) or `caught` (the last opponent left went into a Pokeball, wild_pokemon D229). Then the list of that outcome runs, and the script goes on after the `battle`. Each list is optional and
  may be empty; an error inside one names its place: `steps[1].won[0].text`.
- `{caught}` in a dialogue's text is the name of the Pokemon caught last in that battle. Without a catch it stays as it is, so use it only in `caught`.
- A battle also ends, with no list, if a side stops existing; a map change ends it and the whole script.
- A script that isn't `repeatable` counts as done whichever way the battle ended, so a battle the player may flee and
  try again should be `"repeatable": true`.
- `trainer` is gone (an unknown key). A battle against a Pokemon that leads a `team` (§7) is the same step.
- A leader that lost counts as beaten as soon as the battle is over, so already for the `won` list. It stays so across
  map changes until the game is closed. A leader is on its place again after each battle, so its script is `repeatable` and
  asks first:

  ```json
  { "repeatable": true,
    "steps": [
      { "type": "if", "beaten": true,
        "then": [ { "type": "dialogue", "text": "You two are strong!" } ],
        "else": [
          { "type": "dialogue", "text": "Let's see what you can do!" },
          { "type": "battle",
            "won":  [ { "type": "dialogue", "text": "Well fought!" } ],
            "lost": [ { "type": "dialogue", "text": "Come back when you're ready." } ] } ] } ] }
  ```

  After a loss it fights again, with its full team. A map change before the last fade is over ends the battle without a
  result: the leader isn't beaten, even if its last Pokemon had fainted. Wild Pokemon and flocks never count as beaten.

The game's battles are shared scripts that any wild creature can name, all `repeatable`:

- `wild_battle`: the battle, with a line for each outcome. The Bulbasaur of `route_1` offers it on a press next to
  its gift, as the options `Battle` and `Talk` (the menu shows `Bulbasaur: Battle`, `Bulbasaur: Talk`, `Cancel`; once
  the one-shot gift is taken, a press starts the battle at once). The Bulbasaur of `viridian_forest` runs it on a
  press, alone (no menu).
- `wild_ambush`: an `alert` (a "!" over the Pokemon for 1 s, the world keeps running), then the same battle. The Charmanders of `viridian_forest` and
  `route_1` run it on a `proximity` trigger with a radius of 1.5 tiles.
- `swarm_battle` and `swarm_ambush`: the same steps with a flock's lines ("The flock is beaten!", "You got away from the
  flock!", D135). The Fearow of `viridian_forest` runs the first on a press, its Spearow the second on a `proximity`
  trigger with a radius of 1.25 tiles; their swarm fights together, three at a time (group_battle G05).
- `teams/politoed_battle`: the leader's script above, word for word. The Politoed of `viridian_forest` runs it on a press
  (trainer_battle T08); a script of its own, as it has the leader's lines.

Each wild creature that faints gives the player exp at once, whatever the battle's end (D131; §2, `game.json` `experience`;
§4, species `baseExp`). The wild levels are set so that the player's level 5 Squirtle reaches its first evolution (level 7) after 3–4 wins: the first Pokemon of
each map at 3–5, the second at 3–4 (exp_evo E10). The flock's are lower, Spearow 2–4 and Fearow 6–7, as it fights
together (D133).

## 9. Migration example

A record of the conversion in A08. The old files and classes named here no longer exist.

Four entities of `simple_summer.json`: a tree, a bush, the gift banner and the wild Bulbasaur. The values below were
checked by a script that applies the rules above to these blocks and compares the resulting world-space sprite,
collider, depth, position, tile and animation values with those the old loader gave.

### 9.1 Before: one entity, three files

The wild Bulbasaur was:

| Where | What |
|---|---|
| `metadata/species.json` `Render.species1` | A 0×0 rectangle on `pokemon.jpeg`, only there for `tile_size: 64` (the scale) |
| `metadata/species.json` `Collision.species1` | The collider |
| `metadata/species.json` `PmdAnimation.species1` | The clips |
| `metadata/species.json` `archetypes.species1` | The three names again |
| `maps/simple_summer.json` `wild_pokemon[0]` | Species, level range, pixel position, interaction |
| `WildPokemonFactory.cpp` | Velocity, direction, movement state, wander AI, the name `"species" + id` |
| `GameConfig::wildPokemonSpeed` | Its speed |

### 9.2 After

`animations/bulbasaur.anim.json`:

```json
{
  "pixelsPerTile": 64,
  "clips": {
    "idle":   { "image": "assets://textures/creatures/bulbasaur/Idle-Anim.png",   "frame": [32, 40], "layout": "rows8", "durations": [40, 6, 6] },
    "walk":   { "image": "assets://textures/creatures/bulbasaur/Walk-Anim.png",   "frame": [40, 40], "layout": "rows8", "durations": [4, 4, 4, 4, 4, 4] },
    "attack": { "image": "assets://textures/creatures/bulbasaur/Attack-Anim.png", "frame": [64, 72], "layout": "rows8", "durations": [4, 2, 4, 2, 2, 2, 2, 2, 2, 2, 4], "loop": false },
    "sleep":  { "image": "assets://textures/creatures/bulbasaur/Sleep-Anim.png",  "frame": [24, 24], "layout": "rows8", "durations": [30, 35] },
    "hurt":   { "image": "assets://textures/creatures/bulbasaur/Hurt-Anim.png",   "frame": [40, 56], "layout": "rows8", "durations": [2, 8], "loop": false },
    "faint":  { "image": "assets://textures/creatures/bulbasaur/Faint-Anim.png",  "frame": [32, 24], "layout": "rows8", "durations": [8, 12, 4, 10], "loop": false }
  }
}
```

`prefabs/creatures/wild_base.prefab.json`, shared by every wild creature:

```json
{
  "template": true,
  "components": {
    "wander": { "speed": 60 }
  }
}
```

`prefabs/creatures/bulbasaur.prefab.json`:

```json
{
  "extends": "creatures/wild_base",
  "components": {
    "sprite": { "sortOffset": -20 },
    "animation": { "set": "bulbasaur", "initial": "idle" },
    "collider": { "offset": [0, -20], "size": [16, 12] },
    "creature": { "species": "bulbasaur" }
  }
}
```

`prefabs/props/tree_medium.prefab.json`:

```json
{
  "components": {
    "sprite": { "sheet": "summer_objects", "frame": "tree_medium", "sortOffset": -40 },
    "collider": { "offset": [-10, -40], "size": [80, 50] }
  }
}
```

`prefabs/props/bushes_large.prefab.json`:

```json
{
  "components": {
    "sprite": { "sheet": "summer_objects", "frame": "bushes_large", "sortOffset": -25 }
  }
}
```

`prefabs/props/blue_banner.prefab.json`:

```json
{
  "components": {
    "sprite": { "sheet": "summer_objects", "frame": "blue_banner" },
    "collider": { "size": [45, 25] }
  }
}
```

`scenes/route_1.scene.json`, with 4 of its 37 entities:

```json
{
  "name": "Route 1",
  "size": [11, 7],
  "layers": [
    { "name": "ground", "tileset": "summer", "tiles": [
      [57, 57, 57, 57, 57, 57, 57, 57, 57, 57, 57],
      [57, 57, 57, 57, 57, 57, 57, 57, 57, 57, 57],
      [57, 57, 57, 57, 57, 57, 57, 57, 57, 57, 57],
      [57, 57, 27, 55, 55, 28, 34, 52, 34, 35, 57],
      [57, 57, 39, 57, 57, 44, 57, 57, 57, 51, 57],
      [55, 55, 47, 57, 57, 42, 57, 57, 57, 57, 57],
      [57, 57, 57, 57, 57, 44, 57, 57, 57, 57, 57]
    ] }
  ],
  "spawns": { "default": [1.5625, 6.25] },
  "entities": [
    { "id": "tree_medium_1", "prefab": "props/tree_medium", "at": [0.5078125, 1.875] },
    { "id": "bushes_large_1", "prefab": "props/bushes_large", "at": [1.953125, 2.1875] },
    { "id": "blue_banner_1", "prefab": "props/blue_banner", "at": [4.9609375, 6.796875],
      "components": { "interactable": { "interaction": "route1/wild_gift" } } },
    { "id": "bulbasaur_1", "prefab": "creatures/bulbasaur", "at": [2.5, 3.75],
      "components": {
        "creature": { "level": [3, 5] },
        "interactable": { "interaction": "route1/wild_gift" } } }
  ]
}
```

The script `route1/wild_gift` is the one in [§8.1](#81-the-script). The sheet and tileset are in
[§4](#4-resources).

### 9.3 Field mapping

| Old | New |
|---|---|
| `Render.<id>.texture` | `sheets/*.sheet.json` `image`, once per image |
| `Render.<id>.x/y/w/h` | `frames.<name>` |
| `Render.<id>.tile_size` | `pixelsPerTile` on the sheet, tileset or animation set |
| `Collision.<id>` `offset_x/offset_y`, `width/height` | `collider.offset`, `collider.size` |
| Collider bottom edge (`offset_y`), implicitly | `sprite.sortOffset`, with the same value |
| 0×0 collider | No collider |
| Animated entity's dummy Render entry | Gone. `pixelsPerTile` on the animation set |
| `Animation`, `PmdAnimation` | `animations/*.anim.json` |
| `archetypes.<id>` | Gone. The prefab is the definition |
| `map_objects`, `wild_pokemon`, `item_pickups` | `entities` |
| `type`, `archetype`, `"species" + speciesId` | `prefab` |
| `origin` in pixels | `at` in tiles: value / 128 |
| `giftInteraction`, `interaction` | `components.interactable.interaction` |
| `level_min`, `level_max` | `creature.level: [min, max]` |
| `itemId`, `quantity` on a pickup | `components.worldItem` |
| `SS_Grass01` to `SS_Grass63` | Tile index: the number minus 1 |
| Map ids `1` and `2` | Scene ids `route_1` and `viridian_forest` |
| `kFallbackSpawn` (200, 800) | `spawns.default` |
| `itemId`, `trainerId`, `waitSeconds`, `animationId`, `targetEntity` in steps | `item`, `trainer`, `seconds`, `animation`, `target` |
| `id` in an `interaction` item effect | `interaction` |
| Interactions `route1_wild_gift`, `oak_intro` | `route1/wild_gift`, `trainers/oak_intro` |

### 9.4 What changes in play

One thing, on purpose: **bushes stop blocking**. Their 0×0 collider defaulted to `solid: true`, and the overlap test
counts a zero-size box that lies inside the player's box. Each bush was an invisible one-point obstacle.
