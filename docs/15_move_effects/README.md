# Move effects

Giving moves real art, from the asset pack **PVFX Foundry 1.4** (Studio Deimos, 453 effects). This document says how the
pack is built, how it fits this game, and what each kind of effect needs before a move can use it.

**Status: all steps of §8 (1 to 7b) are done and seen by the owner in the game, their tests pass (2026-12-19).** Surf gathers water on its user, sends two lines of foam that run out where they stop;
Tackle sparks where it hits. Ember, Water Gun, Seed Bomb and Acid are projectiles (§10). Lava Plume and Whirlpool are bursts and
Flamethrower is a cone (§11). The facts about the pack come from a script run over the manifests and sheets of all 453 effects, both
tiers, grid layout.

## In short

- Take **`strict/grid`** only: `sprite-sheet.png` and `manifest.json`. Leave `lit`, `packed` and `recipe.json`.
- The animation format we have can describe these sheets as they are. **Loading them needs no C++.**
- All art points **right**. The game turns it with the aim and mirrors it for the left (D160).
- What decides the work is the effect's **shape** (travels, comes out of the user, lands on the target, ...), not its element.
- A move file names its effects. The pack's names stay as they are, so move names and effect names never have to match.

## 1. What the pack contains

```
effects/<family>/<effect>/<tier>/<layout>/   sprite-sheet.png, manifest.json, recipe.json
                          lit | strict
                                 grid | packed
pack.json                                    index: description, tags, size, pivot, timing, impact_ms
CATALOG.html                                 browse everything offline
```

| Fact | Checked on all 453 |
|---|---|
| Grid: row-major, 8 columns, every cell the full canvas | Yes. A sheet with fewer than 8 frames is only as wide as its frames |
| One frame time per effect | Yes: 50 to 100 ms, mostly 70 or 60 |
| A one-shot ends on an empty frame | Yes (294 one-shots, 159 loops) |
| `strict` has no half-transparent pixels | Yes. `lit` nearly always has some |
| Canvas sizes | From 12 x 20 to 176 x 136 (widest 180, tallest 144), set per effect |

- **`pivot`** is the point of the canvas that belongs on the gameplay position: the ground, the hit point or the mouth.
- **`impact_ms`** is when the hit happens, counted from the start of the clip. 180 effects have it. It is **only in
  `pack.json`**, not in the manifest, so it has to be noted when an effect is copied.
- **Licence:** CC0, also for commercial use, no credit needed. Its scope names the sheets and manifests but not
  `recipe.json`, and the game has no use for that file, so leave it out.

### Why strict and grid

- **Strict:** hard edges and few colours, like the Pokemon sprites. `lit` is the same animation with a soft glow.
- **Grid:** one cell size per sheet, which is what our format reads. `packed` would need a new reader, to save little space.

## 2. The example: `water/surf-foam` for Surf

Surf had the pack's `water/tidal-wave` at first, a wave seen from the side, which stood on its side when aimed up or down. Since effect_improvements EI07 (D194) it is foam, a line
on the ground seen from above, so it can be turned any way. It is the first of two sheets that aren't the pack's as they are (the other is Rock Throw's stone, §15): `scripts/make_surf_foam.py` makes it from `shoreline-foam` of the pack's
old version 0.10 (CC0 too), kept unchanged in `scripts/art/shoreline-foam/`. It draws two lines, the second the mirror image of the first (the owner's wish), in Water Gun's blues,
and turns them by a quarter, so that their front points right as all art does.

32 x 96 canvas, pivot (22, 48), 16 frames of 50 ms, a loop. The front is 8 px before the pivot: half of Surf's `depth`, so it lies on the front of the box it hits with.

| Frames | What is seen | Use for Surf |
|---|---|---|
| 0–11 | The foam swells | `travel`: 0.6 s; the wave lives `range / speed`, 0.61 s |
| 12–15 | It runs out | `end`: plays where the wave stops |

The end is a clip of its own because the wave entity is destroyed when it is over: an entity of its own outlives it. It plays however the wave
ended: at its range, at the edge of the field or map, or because its user stopped fighting (D163).

`import_fx.py` writes the set `fx/water/surf-foam` from the folder's `clips.json`, which says only what is a choice:

```json
{
  "clips": {
    "travel": { "frames": [0, 11], "once": true },
    "end": { "frames": [12, 15], "once": true }
  }
}
```

More keys are for art that needs them: `"pixelsPerTile"` draws it bigger or smaller (64, the Pokemon's, if not given), and `"centre"` cancels a drift inside the canvas,
which would run ahead of what the game moves (§3). `tidal-wave` needed both. `"pivot"` puts another point of the canvas on the position (§15).

## 3. From a manifest to our format

| Manifest | `.anim.json` |
|---|---|
| `source_size` [w, h] | `frame` |
| 8 columns | `columns`: 8, `strips`: `{ "down": <first frame> }` (every direction falls back to `down`) |
| `duration` in ms | `durations`: ms x 60 / 1000 |
| `loop_mode` `loop` / `none` | `loop` true / false |
| `pivot` [px, py] | `offset`: `[w / 2 - px, h - py]`, because we draw from the bottom centre |
| – | `pixelsPerTile`: 64, or the one in `clips.json` (fewer draws it bigger) |

`python games/pokemon_rpg/scripts/import_fx.py` writes this for every effect folder (`--check` changes nothing and tells whether
they match). Cutting into clips and cancelling drift are choices per effect, so they are in a `clips.json` beside the sheet:
each clip has a name, `frames` (first and last), optionally `once` (`true` plays a loop only once) and optionally `centre`: `true` keeps what each frame shows centred on
the pivot, a frame number moves the whole clip as far as that one frame needs. `pivot`, `[x, y]`, replaces the manifest's for that clip.

## 4. The shapes, and what each needs

| Shape | How to recognise it | Examples | What the game needs |
|---|---|---|---|
| **A. Flight and impact** | `<name>-flight` (loop) with `<name>-impact` | fireball, water-bolt, thorn-shot, acid-glob, ice-shard, lightning-bolt | The `projectile` motion (done): straight, ends at the first hit. Rotation |
| **B. Wave on the ground** | A line across its way, seen from above | `water/surf-foam` (made by us, §2) | The `wave` motion (done). Rotation and mirroring (D160). One seen from the side (`water/tidal-wave`) stands on its side when aimed up or down |
| **C. Out of the user** | Pivot at the left edge | `fire/flamethrower`, `fire/fire-breath`, `water/water-jet`, `wind/air-burst` | The `cone` motion (done): stays with its user and turns with the aim. Rotation |
| **D. Around the user** | Pivot in the middle, a ring | `explosions/fire-nova`, `ice/frost-nova`, `lightning/static-burst` | The `burst` motion (done): an ellipse on the ground, drawn in two halves. No rotation |
| **E. At a point** | Pivot low, the action comes down or up | `lightning/lightning-strike`, `nature/vine-snare`, `fire/fire-pillar` | The `burst` motion with a `range` and a `delay` hits at the aim. Its art is drawn as a ring on the ground, so a pillar or a bolt still needs its own drawing. No rotation |
| **F. On the one hit** | Small, pivot in the middle | `impacts/hit-spark`, `impacts/punch-hit`, `melee/dual-claw-rend` | No motion: a one-shot where a hit lands. Works with `dash` (Tackle) |
| **G. Before the move** | `<element>-cast` | `fire/fire-cast`, `water/water-cast`, `nature/nature-cast` | No motion: a one-shot on the user during `windup` |

**Avoid the all-in-one clips** for aimed moves: `projectiles/ice-shard`, `fire/fireball-impact`, `shadow/shadow-bolt`,
`lightning/ball-lightning`, `wind/wind-blade`. They draw launch, flight and hit in one canvas, so the distance is fixed.
Where there is a `-flight` and `-impact` pair, take the pair. Two names mislead: `fire/fireball-impact` includes the flight,
`projectiles/fireball-impact` is only the hit.

Casts let go at 420 to 480 ms, while our windups are 250 and 350 ms. The clip keeps its
speed and the windup gets longer (D161): a move with a cast clip winds up for that clip's `impact_ms`. The `windup` in the move
file is set to it by hand, since `impact_ms` is only in `pack.json`: 0.42 for `water/water-cast`.

## 5. What is missing in the code

| Gap | Today | Needed by |
|---|---|---|
| ~~Mirroring, rotation around the pivot~~ | Done in step 1: `SpriteDraw::rotation`, `mirrored`, `pivot`; `EffectPoseComponent` | A, B, C |
| ~~One-shot effects~~ | Done in step 2: `OneShotEffect::spawn`, a sprite that lives as long as its clip | A, B, F, G |
| ~~A move naming its effects~~ | Done: `effects.cast`, `travel` (with its end) and `hit` | F, G and the end of A and B |
| ~~A ring around someone~~ | Done in step 4: two sprites, its back behind them and its front before them (`EffectPart`) | D |
| Depth | A wave with art sorts by y among the characters, half way from its middle to the lowest point of its turned footprint. It ignores the top its user stands on, so from a box it may be drawn behind that box. A burst ignores it too | D, E |

Limits of the battle system that no art changes:

- ~~Opponents only use a dash, from slot 1.~~ Done in step 5 (§12). A new motion needs its reach in `AIMoves`, or opponents never use it.
- **`status` moves are an error,** so heals, shields, buffs, poison and sleep have no rule behind them yet.
- ~~**Types:**~~ all fifteen exist, and each has a move, since wild_pokemon WP04a and WP03 (§15).

## 6. Where things go

```
assets/textures/fx/pvfx/<family>/<effect>/        sprite-sheet.png, manifest.json   copied from strict/grid, unchanged (surf-foam: made, §2)
                                                  clips.json                        written by hand (§3)
assets/animations/fx/<family>/<effect>.anim.json  written by import_fx.py           id: fx/<family>/<effect>
assets/moves/<move>.move.json                     names the effects                 the only place that links the two
```

The family is part of the id because the pack uses names twice (`fireball-impact`). In the move file:

```json
"effects": { "travel": "fx/water/surf-foam" }
```

| Key | Clip of the set | Where | When |
|---|---|---|---|
| `cast` | `cast` | The middle of the user's body, following it | From the start of the windup, once. It stays behind when the move is let go, and vanishes if the windup is cut short (D163) |
| `travel` | `travel` | The wave or the projectile, turned with the aim (D160) | While it is under way |
| `travel` | `end` (optional) | Where the wave stopped, standing as it did | When it is over, once |
| `travel` | `travel`, `end` (optional) | A cone: at its user, posed anew as it moves and turns | While it blows; then `end` once, if it had come all the way out |
| `burst` | `burst` | A burst: where it goes off, on the ground | Once, from the moment it is let go, also if it stops hitting before |
| `hit` | `hit` | The middle of the target's body | At each hit, once. Not for a projectile |
| `impact` | `impact` | The middle of whom a projectile hit (D189), else where it was over; mirrored with its way but not turned (D164); after a steep shot in two halves (D165) | Once, whatever stopped it |

An unknown set, one without its clip, or a clip that is played once but loops, stops the start. Changing a move's look is one line.
Effects and popups play on under a dialogue or the evolution screen, which freeze the world, once no battle runs
(`GameSession::tickUnderOverlay`); a wave still on its way breaks there, a projectile has its impact, a cone its end, and a burst hits no more. The pause menu and the inventory hold them. `cast` and `hit` are drawn upright, over all characters and under the health bars (layer `Projectiles`). They work with every motion
and for every combatant (D162).

## 7. Choosing an effect for a move

1. Open the pack's `CATALOG.html`, filter by family, switch to Strict.
2. Decide the **shape** (§4) first: how should the move behave? Then the look.
3. Note the effect id, and `impact_ms` from `pack.json` if it has one.
4. Copy the two files of `strict/grid` to the folder in §6, add a `clips.json` (§3) and run `import_fx.py`.
5. Fill in a row:

| Move | Type | Shape | Cast | Travel | Hit | Who learns it |
|---|---|---|---|---|---|---|
| Surf | water | B | `water/water-cast` (420 ms) | `water/surf-foam` | – | Squirtle (has it) |
| Tackle | normal | F | – | – | `impacts/hit-spark` | Everyone (has it) |
| Ember | fire | A | `fire/fire-cast` (480 ms) | `projectiles/fireball-flight` | `projectiles/fireball-impact` | The Charmander line (has it) |
| Water Gun | water | A | `water/water-cast` (420 ms) | `projectiles/water-bolt-flight` | `projectiles/water-bolt-impact` | The Squirtle line (has it) |
| Seed Bomb | grass | A | `nature/nature-cast` (420 ms) | `projectiles/thorn-shot-flight` | `projectiles/thorn-shot-impact` | The Bulbasaur line (has it) |
| Lava Plume | fire | D | `fire/fire-cast` (480 ms) | `explosions/fire-nova` (as `burst`, 120 ms) | – | The Charmander line (has it) |
| Whirlpool | water | D | `water/water-cast` (420 ms) | `water/whirlpool`, frames 8–19 once (as `burst`) | – | The Squirtle line (has it) |
| Flamethrower | fire | C | `fire/fire-cast` (480 ms) | `fire/fire-breath` | – | The Charmander line (has it) |
| Acid | poison | A | `nature/nature-cast` (420 ms) | `projectiles/acid-glob-flight` | `nature/acid-spit`, frames 5–19 | The Bulbasaur line (has it) |
| Thunder Shock | electric | A | `lightning/lightning-cast` (480 ms) | `projectiles/lightning-bolt-flight` | `projectiles/lightning-bolt-impact` | Mareep's line (has it) |
| Ice Shard | ice | A | `ice/ice-cast` (480 ms) | `projectiles/ice-shard-flight` | `projectiles/ice-shard-impact` | The ice types (have it) |
| Dragon Pulse | dragon | A | `arcane/arcane-cast` (420 ms) | `projectiles/arcane-bolt-flight` | `projectiles/arcane-bolt-impact` | The dragons, Ampharos (have it) |
| Rock Throw | rock | A | – | `projectiles/rock-flight` (made, §15) | `nature/boulder-toss`, frames 6–21 | The rock types and others (have it) |
| Bulldoze | ground | D | – | `impacts/ground-slam` (as `burst`) | – | The ground types and others (have it) |
| Bug Bite | bug | F | – | – | `impacts/punch-hit` | Scyther, Scizor (have it) |
| Force Palm | fighting | F | – | – | `melee/pommel-stun` | Croagunk, Toxicroak, Staraptor (have it) |
| Bite | dark | F | – | – | `melee/shadow-claw` | The dark types and others (have it) |
| Metal Claw | steel | F | – | – | `melee/x-slash` | The steel types, Weavile (have it) |
| Wing Attack | flying | F | – | – | `wind/wind-gust` | The birds, Zubat's line and others (have it) |
| *(yours)* | | | | | | |

Candidates for the first six types. These are suggestions by look; the choice is the owner's:

| Type | Candidates | Shape |
|---|---|---|
| Fire | `projectiles/fireball-flight` + `-impact` · `fire/flamethrower` · `explosions/fire-nova` | A · C · D |
| Water | `projectiles/water-bolt-flight` + `-impact` · `water/water-jet` | A · C |
| Grass | `projectiles/thorn-shot-flight` + `-impact` · `nature/vine-snare` | A · E |
| Poison | `projectiles/acid-glob-flight` + `-impact` | A |
| Flying | `wind/air-burst` · `wind/wind-slash-wave` | C |
| Normal | `melee/dual-claw-rend` | F |

## 8. Order of work

| Step | What | Gives |
|---|---|---|
| 1 (done) | The import script, rotation and mirroring, `travel` in the move file | Surf with its art |
| 2 (done) | One-shot effects: `hit` and `cast` | The end of the wave, a spark for Tackle, Surf's cast |
| 3 (done) | The `projectile` motion | Four moves with one motion: fire, water, grass, poison |
| 3b (done) | Hit boxes as a debug drawing, for every move; an impact that suits steep aims (D165) | Clearer tuning, better impacts |
| 4 (done) | The `burst` and `cone` motions (§11) | Lava Plume, Whirlpool and Flamethrower |
| 5 (done) | Opponents use their other moves (D162, §12): `BattleAISystem` picks a move and knows each motion's reach | Every species fights with its own moves |
| 6a (done) | The opponents' states, and a rest after each move (§13) | A pause to answer in, against a single opponent too |
| 6b (done) | A cooldown per move, for the player too (§13) | Another move can follow at once |
| 6c (done) | Fixed odds per slot, which a placed Pokemon can replace (§13) | The order of the moves says how often each comes |
| 7a (done) | Whirlpool hits only who stands on the ground (D178, §11) | Birds and whoever stands on a rock are safe from it |
| 7b (done) | A beaten opponent is seen hurt and blinks before it is gone (§14) | A faint that can be seen |

Steps 1 and 2 came first because step 3 uses both.

## 9. Decided by the owner (2026-12-19)

1. **Direction (D160).** Directional art turns with the aim. On the right side it rotates from straight up (-90°) through right
   (0°) to straight down (90°). An aim to the left is the mirror image of the same aim to the right, so the art is never
   upside down. In code: `angle = atan2(dy, |dx|)`, mirrored when `dx < 0`, around the effect's pivot. Surf too.
2. **Timing and data (D161).** Clips play at the pack's own speed, and a move's windup and travel follow them. How that
   plays is tuned later. Type, category and power come from the Pokemon games' data. Cooldown, range, speed and size aren't in
   that data: they stay ours.
3. **Broken off (D163).** A wave that is cut short still breaks. A cast effect whose windup is cut short vanishes.
4. **Opponents (D162).** They use the new moves as well, since step 5 (§12). New motions
   must not assume that the user is the player.

Surf's power is 90, as in the games since generation VI (it was 50 before step 1). Tackle's 40 was already right.

## 10. Projectiles (step 3)

**Hit boxes (3b):** a Debug build draws the box every move hits with, in magenta (`MoveHitBoxRenderer`): the footprint at the bottom and at
the top of its span, for a wave (dotted, as it is turned), a projectile and a dash on its way out. Release draws none. A dash or a short shot may show it for a few frames only.

Decided by the owner on 2026-12-19 (D164). `ProjectileSystem` runs them.

- **The way:** straight from the middle of the user's footprint towards the aim, as far as `range`. The user is free once it is let go.
- **What stops it:** the first opponent it touches; a wall or a solid prop; the edge of the field or map; its range; its user
  leaving the battle. Water, its own side, reserves and other Pokemon don't.
- **What it hits with:** a cube of `size` tiles (0.25 for all four), its middle `height` tiles (0.25) above its user's feet, so from
  0.125 to 0.375. Every Pokemon on the ground or hovering in a battle is in it, and a jump (0.5) clears it.
  `ShippedContentTests` checks this for every species. Walls and props stop its middle, not the cube: else a user
  standing beside a wall couldn't shoot along it. So a target pressed against the far side of a very thin prop can be hit through it.
- **The impact** is one sheet, the flight another, so it has its own key, `impact`. It plays once wherever the projectile is over and takes the
  place of `hit`: a projectile with a `hit`, or one without a `travel`, stops the start, as does an `impact` on another motion.
  On a hit its pivot is on the middle of the target's footprint, at the projectile's height kept within the target's body (D189);
  otherwise it is where the projectile stopped. It is drawn over all characters. It isn't turned, because water and acid run down into a puddle, which at this height lies
  roughly on the ground.
- **A steep shot (D165):** the art shows a hit from the left, so the steeper the shot, the thinner the impact (down to 0.6 of its width), and
  the wider a second, mirrored one on the other side of the hit point. Straight up or down the two are equal. Below `|dir.y|` = 0.35, about 20°,
  there is no second one. The widths are constants in `MoveEffectSystem.cpp`.

**Not used, and why:** `fire/fireball-impact`, `nature/acid-spit` and `nature/leaf-storm` draw start, flight and end in one canvas. Of
`acid-spit` only the splat is used: `acid-glob-impact` is a splash on the ground, seen from the side. `leaf-storm` suits a cone or a burst
(§11). `water/bubble-burst` has no flight. The pack has no poison cast.

**Trying them:** the player is a Squirtle, so it has only Water Gun (key 3). In a Debug build F8 gave it the four projectile moves;
since step 4 it gives others (§11).

## 11. Bursts and cones (step 4)

Decided by the owner on 2026-12-19 (D166); the hit shape and the drawing of the ring are D167, Whirlpool's ground D178.

| | Lava Plume | Whirlpool | Flamethrower |
|---|---|---|---|
| Motion | `burst`, around its user | `burst`, at the mouse, at most 2.5 tiles away | `cone` |
| Hits in | An ellipse, 0.93 tiles to the sides, 0.3 up and down | An ellipse, 0.55 by 0.22 | A triangle, 1.8 tiles long, 0.9 wide at its end |
| When | 0.12 to 0.48 s after it is let go, as the ring grows | 0.35 s after it, all at once, when the crest is highest | 0.72 s, all the way out after 0.18 s |
| Height | Feet below 0.3 tiles | Feet on the map's ground (at most 1 px above it) | Feet below 0.375 tiles |
| Cooldown | 2.5 s | 1.5 s | 2.5 s |

- **Both:** each opponent is hit once per use. Hoverers are hit, except by Whirlpool; a jump clears them all. A wall, or a solid prop as high as the move, protects whoever is behind it,
  but the art is still drawn over it.
- **A burst** (`BurstSystem`) frees its user as soon as it is let go, and a hit on the user doesn't stop it. One at the mouse goes off in front of a wall that is in the way, and inside the field.
- **Whirlpool is `groundOnly`** (D178, step 7a): it goes down into the ground, so it hits nobody above it: no hovering bird until it has landed, nobody on a rock or box. Over a flyer "No effect" pops up (D193), over the others nothing. A jump dodges it for nearly
  all of its 0.55 s (before, about 0.35 s). The pool lies on the map's ground even if its user stands on a rock. Its `height` (0.3) only says which walls and props are in the way.
  *Later, maybe:* opponents don't draw it while the player stands on something (`isAvailable` in `BattleAISystem.cpp`). Not needed now: only the Politoed has it, and its field has no props.
- **A cone** (`ConeSystem`) keeps its user busy while it blows, but the user walks. It goes with the user and turns to the point it was aimed at; if that is nearer than its
  range, to the point at its range in that direction. A hit on the user ends it. If it had come all the way out it burns off (`end`), else it vanishes.
- **The art sets the times**, by hand: `delay` and `delay + grow` are when the ring starts and is widest, `duration` is the length of `travel`. `ShippedContentTests` checks them. The art of a burst and the
  end of a cone are one-shots that outlive the motion.
- **The art sets the sizes**, by `pixelsPerTile`: 64 for Whirlpool and Flamethrower, so their pixels are as small as a Pokemon's, and 48 for Lava Plume, 1.33 times that. They were 32, 48 and 32
  at first, which the owner found too big and too coarse (2026-12-19). To change one, scale the move's sizes in tiles by the same factor. The magenta hit box (dots for these) shows whether they agree.
- **Whirlpool's art is a loop** in the pack, so it appears and vanishes at once; a fade would need new drawing code.
- **An alternate art for Lava Plume** (the owner, 2026-12-19): `fire/flame-ring`, not copied into the game yet. Canvas 112 x 80, pivot (56, 60), 17 frames of 70 ms, one-shot, the same
  kind of ring. It starts in frame 1 and is widest from frame 5, about 52 px to each side and 17 up and down. At `pixelsPerTile` 64 that is `radius` 0.81, `radiusY` 0.27, `delay` 0.07 and
  `grow` 0.28. To use it: copy it (§7), name it in `effects.burst` and set those four; `ShippedContentTests` has `fire-nova`'s frames written in (2 and 8; here 1 and 5).
- **Not used:** `wind/air-burst` draws dust on a level floor, which stands on its side when the art is turned up or down. `fire/flamethrower` loops and has no end.

**Trying them:** in a Debug build F8 gives the player Ember, Whirlpool, Lava Plume and Flamethrower on left click, right click, E and Q, for good. Whirlpool takes the place of Water Gun
(both are on the Squirtle's own keys 3 and 4 without F8), Lava Plume that of Seed Bomb, and Flamethrower that of Acid.
For `groundOnly`: on route_1 Whirlpool (key 4) hits the wild Bulbasaur; in viridian_forest the flock gets "No effect", and the Politoed's can be jumped over.

## 12. Opponents use their moves (step 5)

Decided by the owner on 2026-12-19 (D168 to D171). `BattleAISystem` decides; `AIMoves` (domain) tells it how each of an opponent's moves reaches the player.

- **Which move:** drawn at random each time it has its turn (§13).
- **Where from:** it walks up until the drawn move reaches the player and doesn't back off. It stands while it uses a move, Flamethrower included.

| Move | It attacks from about (tiles, from its middle to the nearest edge of the player's box) |
|---|---|
| Tackle | 0.9, from box to box |
| Ember, Seed Bomb | 2.4 |
| Water Gun | 2.8 |
| Acid | 2.15 |
| Whirlpool | 2.25 |
| Flamethrower | 1.6 from the edge of its own box |
| Lava Plume | 0.84 to the sides, 0.27 up and down |
| Surf | 2.73 |

- **If the player keeps away:** after 6 s out of the move's reach it draws another one (`BattleAISystem::CHOICE_LIMIT`).
- **Walls (D169):** it doesn't shoot at a wall or a high prop, but goes on walking towards the player. It finds no way round. Tackle and Surf aren't checked.
- **The aim (D170):** the player's middle when the windup begins. From level 7 on (`game.json` `battle.aimAheadLevel`) Water Gun and the like and Whirlpool are aimed where a walking player will be. A jump still clears them all.
- **Balance (D171):** the wild Bulbasaurs of both scenes and the one in the Politoed's team know only Tackle and Acid. Politoed knows Tackle, Water Gun and Whirlpool.
- **Tests:** `AIMovesTests` lets an opponent attack from every side and distance with each motion and runs the real move: wherever it attacks, it must hit a player who stands still.

**Trying it:** route_1 has a wild Bulbasaur (Tackle, Acid); viridian_forest has the Charmander that ambushes (Tackle, Ember, Lava Plume, Flamethrower) and the Politoed's team. F5 changes the scene.

## 13. The opponents' state machine (step 6)

Decided by the owner on 2026-12-19 (D172 to D175): an opponent makes a move, rests for some time, then picks its next move.

```
waiting -- a turn is free: draws a move --> approaching -- the move begins --> attacking -- it is over or cut short --> resting --> waiting
```

- **Waiting** is for groups: it circles until its turn comes. A single opponent goes on at once.
- **The rest:** 1 to 1.5 s, drawn each time (`game.json` `battle.rest`), also after a move that a hit cut short. Half of the rests it stands, else it walks round the
  player at the distance it is at. A hit doesn't make it longer. It took the place of `battle.linger` and the jitter.
- **No rest before the first attack.**
- **Cooldowns (D174):** each move has its own, for the player too. An opponent draws only among the moves that are off cooldown, and rests on while none is. Strong moves
  (2.2 to 2.5 s) so hardly ever come twice in a row.
- **The odds (D175):** fixed to the slots, 40 / 30 / 20 / 10 (`game.json` `battle.slotWeights`), among the moves it could use then. The order of `moves` says which
  move is in which slot. One Pokemon in a scene can have its own odds:

  ```json
  "creature": { "level": [3, 5], "moves": ["tackle", "acid"], "slotWeights": [20, 80] }
  ```

  Scenes are generated, so in Tiled it is the string property `creature.slotWeights` with the value `[20, 80]`; a team's members take `"slotWeights"` in their list. Nothing uses it yet.
- **Other rules against a move** (later): `isAvailable` in `BattleAISystem.cpp`.
- How it works: [game-battle](../01_architecture/modules/game-battle.md) §5.5.

**Trying it:** the same Pokemon as in §12, and the flock of viridian_forest (Tackle only), whose last bird now rests as well. As the player, let
Water Gun or Surf follow a Tackle at once.

## 14. The faint (step 7b)

Decided by the owner on 2026-12-19 (D176, D177): a beaten opponent doesn't vanish at once. It plays its `hurt` clip, blinks three times and is then gone.

| From the faint | What is seen |
|---|---|
| 0 to 0.2 s (`battle.hurtTime`) | `hurt`, at its place and height and in the direction it faced |
| to 0.92 s | Three times hidden, then shown, 0.12 s each (`game.json` `battle.faintBlink`), its shadow too |

- **It is only a picture.** The Pokemon itself has left the battle in the step of the faint: it can't be hit, blocks nobody, gives its exp at once and makes room for the next one.
- **The last wild one:** "The wild Pokemon fainted!" opens when it is gone. The player can walk meanwhile.
- **A team:** the next one comes 1 s after the faint, so just after the blink. After the last one both sides stand still until it is gone, then the fade begins.
- **The player's own faint** is as before.
- How it works: [game-battle](../01_architecture/modules/game-battle.md) §5.3.

**Trying it:** the wild Bulbasaur of route_1 for a single faint; viridian_forest for birds that faint in the air while the others fight on, and for the Politoed's team.

## 15. The ten moves of the wild Pokemon

Made in [wild_pokemon](../20_wild_pokemon/PLAN.md) WP03 (2026-12-21, D221), without C++. The numbers are in [POKEMON.md §6](../20_wild_pokemon/POKEMON.md#6-new-moves).

- **A `hit` is never mirrored or turned,** wherever the dash came from. So its art must look right from every side: `melee/palm-strike-burst`, `wind/air-burst`, `impacts/heavy-punch-ring` and `melee/kick-arc`
  point right and would point the wrong way half of the time. Taken instead: `melee/pommel-stun` (a ring) and `wind/wind-gust`, which blows to the right too, but over the whole target.
- **`impacts/metal-clang`** is only a few sparks, the colour of Tackle's. `melee/dual-claw-rend` looks like fire. `melee/x-slash` is two cuts in steel blue.
- **Rock Throw.** The pack has no stone in flight. `scripts/make_rock_flight.py` cuts one out of `nature/boulder-toss` (frames 2–5, without the shadow) into `projectiles/rock-flight`; the landing is that effect's own, so the
  stone that breaks is the one that flew. The landing stands on the ground and an impact is played 0.25 tiles above it, so its `pivot` in `clips.json` is 12 px higher than the pack's. Run the script again only if `boulder-toss` changes.
- **No cast** for Rock Throw and Bulldoze: the pack has none of earth. Their tell is the attack animation, as Tackle's, for 0.42 and 0.48 s.
- **Bulldoze** is drawn at 48 pixels per tile, as Lava Plume is. `radius` is how far the dust has come in frame 4, `radiusY` how far the ring on the ground is from the middle; `delay` is frame 0, the flash, and
  `delay + grow` the start of frame 4. `impacts/shockwave-ring` is blue, and `impacts/crater-impact` leaves a black hole under its user.
