# Move effects

Giving moves real art, from the asset pack **PVFX Foundry 1.4** (Studio Deimos, 453 effects). This document says how the
pack is built, how it fits this game, and what each kind of effect needs before a move can use it.

**Status: analysis only (2026-12-19).** No art is in the repo and no code has changed. Surf is still drawn as a blue
square (`WaveRenderer`). The facts about the pack come from a script run over the manifests and sheets of all 453
effects, both tiers, grid layout. The facts about the game come from reading the code; nothing here has been run in it yet.

## In short

- Take **`strict/grid`** only: `sprite-sheet.png` and `manifest.json`. Leave `lit`, `packed` and `recipe.json`.
- The animation format we have can describe these sheets as they are. **Loading them needs no C++.**
- All art points **right**, and the renderer can't mirror or rotate a sprite. That is the main missing piece.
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

## 2. The example: `water/tidal-wave` for Surf

96 x 56 canvas, pivot (48, 47) on the ground, 20 frames of 70 ms (1.4 s), one-shot, `impact_ms` 350.

| Frames | What is seen | Use for Surf |
|---|---|---|
| 0–4 | The swell rises and curls | Rise, then hold frame 4 while the wave travels |
| 5 | It breaks (350 ms) | Start of the end |
| 5–18 | Foam, spray, a puddle that drains | Plays where the wave stops |
| 19 | Empty | |

Playing the clip from start to end on the moving wave would look wrong, for three reasons:

1. **It is too long.** Surf's wave lives 4 tiles / 7 tiles per second = 0.57 s; the clip lasts 1.4 s. So it is cut into two
   clips, `rise` and `break`.
2. **It moves inside its canvas.** The middle of the swell goes from x = 16 to 44 in frames 0–4. The wave entity moves as
   well, so the art would run ahead of the hit area. `frameOffsets` cancels it.
3. **The wave entity is destroyed at the end of its range.** `break` needs an entity of its own that outlives it.

The size fits. At `pixelsPerTile` 64, as the Pokemon have, the canvas is 1.5 x 0.875 tiles and Surf's `size` is 1.5. The
drawn crest is narrower, about 0.8 tiles, so the hit area is wider than what is seen; judge that in play.

In our format (durations in 1/60 s: 70 ms = 4.2):

```json
{
  "pixelsPerTile": 64,
  "clips": {
    "rise":  { "image": "assets://textures/fx/pvfx/water/tidal-wave/sprite-sheet.png", "frame": [96, 56],
               "columns": 8, "strips": { "down": 0 }, "loop": false, "durations": [4.2, 4.2, 4.2, 4.2, 4.2],
               "offset": [0, 9], "frameOffsets": [[32, 0], [27, 0], [21, 0], [13, 0], [4, 0]] },
    "break": { "image": "assets://textures/fx/pvfx/water/tidal-wave/sprite-sheet.png", "frame": [96, 56],
               "columns": 8, "strips": { "down": 5 }, "loop": false,
               "durations": [4.2, 4.2, 4.2, 4.2, 4.2, 4.2, 4.2, 4.2, 4.2, 4.2, 4.2, 4.2, 4.2, 4.2, 4.2],
               "offset": [0, 9] }
  }
}
```

`break` needs an offset of its own too, so that it starts where the crest was; that is tuned by eye.

## 3. From a manifest to our format

| Manifest | `.anim.json` |
|---|---|
| `source_size` [w, h] | `frame` |
| 8 columns | `columns`: 8, `strips`: `{ "down": <first frame> }` (every direction falls back to `down`) |
| `duration` in ms | `durations`: ms x 60 / 1000 |
| `loop_mode` `loop` / `none` | `loop` true / false |
| `pivot` [px, py] | `offset`: `[w / 2 - px, h - py]`, because we draw from the bottom centre |
| – | `pixelsPerTile`: 64 |

This is mechanical, so a script should write it, as `import_pokemon.py` does for the sprites. Cutting into clips and
cancelling drift are choices per effect; the script needs a small input for those.

## 4. The shapes, and what each needs

| Shape | How to recognise it | Examples | What the game needs |
|---|---|---|---|
| **A. Flight and impact** | `<name>-flight` (loop) with `<name>-impact` | fireball, water-bolt, thorn-shot, acid-glob, ice-shard, lightning-bolt | A `projectile` motion: straight, ends at the first hit. Rotation |
| **B. Wave on the ground** | Pivot on the ground, seen from the side | `water/tidal-wave` | The `wave` motion (done). Rotation and mirroring (D160) |
| **C. Out of the user** | Pivot at the left edge | `fire/flamethrower`, `fire/fire-breath`, `water/water-jet`, `wind/air-burst` | A `cone` or `beam` motion that stays with its user. Rotation |
| **D. Around the user** | Pivot in the middle, a ring | `explosions/fire-nova`, `ice/frost-nova`, `lightning/static-burst` | A `burst` motion: one circle. No rotation |
| **E. At a point** | Pivot low, the action comes down or up | `lightning/lightning-strike`, `nature/vine-snare`, `fire/fire-pillar` | A `strike` motion: a delay, then a hit at the aim. No rotation |
| **F. On the one hit** | Small, pivot in the middle | `impacts/hit-spark`, `impacts/punch-hit`, `melee/dual-claw-rend` | No motion: a one-shot where a hit lands. Works with `dash` (Tackle) |
| **G. Before the move** | `<element>-cast` | `fire/fire-cast`, `water/water-cast`, `nature/nature-cast` | No motion: a one-shot on the user during `windup` |

**Avoid the all-in-one clips** for aimed moves: `projectiles/ice-shard`, `fire/fireball-impact`, `shadow/shadow-bolt`,
`lightning/ball-lightning`, `wind/wind-blade`. They draw launch, flight and hit in one canvas, so the distance is fixed.
Where there is a `-flight` and `-impact` pair, take the pair. Two names mislead: `fire/fireball-impact` includes the flight,
`projectiles/fireball-impact` is only the hit.

Casts let go at 420 to 480 ms, while our windups are 250 and 350 ms. The clip keeps its
speed and the windup gets longer (D161): a move with a cast clip winds up for that clip's `impact_ms`.

## 5. What is missing in the code

| Gap | Today | Needed by |
|---|---|---|
| Mirroring | `SpriteDraw` has a scale, no flip | A, B, C |
| Rotation around the pivot | None. `SpriteDraw` is anchored at its bottom centre | A, B, C |
| One-shot effects | No helper. `LifetimeComponent` and `AnimationSystem` already do the parts | A, B, F, G |
| A move naming its effects | The move file has no key for it | All |
| Depth | `WaveRenderer` draws over every character | B, D, E: on the ground they should sort by y like a creature |

Limits of the battle system that no art changes:

- **Opponents only use a dash, from slot 1.** New moves are for the player until `BattleAISystem` learns them.
- **`status` moves are an error,** so heals, shields, buffs, poison and sleep have no rule behind them yet.
- **Types:** fire, flying, grass, normal, poison and water exist. A lightning or ice move needs a new type file first
  (content only), and no species in the game has those types.

## 6. Where things go

```
assets/textures/fx/pvfx/<family>/<effect>/   sprite-sheet.png, manifest.json   copied from strict/grid, unchanged
assets/animations/fx/<effect>.anim.json      written by the script             id: fx/<effect>
assets/moves/<move>.move.json                names the effects                 the only place that links the two
```

A proposal for the move file (not implemented):

```json
"effects": { "cast": "fx/water-cast", "travel": "fx/tidal-wave", "hit": "fx/water-splash" }
```

Each key is optional. An unknown id would stop the start, like every other reference. Changing a move's look is then
one line.

## 7. Choosing an effect for a move

1. Open the pack's `CATALOG.html`, filter by family, switch to Strict.
2. Decide the **shape** (§4) first: how should the move behave? Then the look.
3. Note the effect id, and `impact_ms` from `pack.json` if it has one.
4. Copy the two files of `strict/grid` to the folder in §6.
5. Fill in a row:

| Move | Type | Shape | Cast | Travel | Hit | Who learns it |
|---|---|---|---|---|---|---|
| Surf | water | B | – | `water/tidal-wave` | – | Squirtle (has it) |
| *(yours)* | | | | | | |

Candidates for the types we have. These are suggestions by look; the choice is the owner's:

| Type | Candidates | Shape |
|---|---|---|
| Fire | `projectiles/fireball-flight` + `-impact` · `fire/flamethrower` · `explosions/fire-nova` | A · C · D |
| Water | `projectiles/water-bolt-flight` + `-impact` · `water/water-jet` | A · C |
| Grass | `projectiles/thorn-shot-flight` + `-impact` · `nature/vine-snare` | A · E |
| Poison | `projectiles/acid-glob-flight` + `-impact` | A |
| Flying | `wind/air-burst` · `wind/wind-slash-wave` | C |
| Normal | `melee/dual-claw-rend` · `impacts/hit-spark` (for Tackle) | F |

## 8. Order of work

| Step | What | Gives |
|---|---|---|
| 1 | The import script, rotation and mirroring, `travel` in the move file | Surf with its art |
| 2 | One-shot effects: `hit` and `cast` | Surf's `break`, a spark for Tackle |
| 3 | The `projectile` motion | Four moves with one motion: fire, water, grass, poison |
| 4 | One more motion, `cone` or `burst` | A fifth or sixth move that plays differently |

Step 3 gives the most for its cost. Steps 1 and 2 come first because it uses both.

## 9. Decided by the owner (2026-12-19)

1. **Direction (D160).** Directional art turns with the aim. On the right side it rotates from straight up (-90°) through right
   (0°) to straight down (90°). An aim to the left is the mirror image of the same aim to the right, so the art is never
   upside down. In code: `angle = atan2(dy, |dx|)`, mirrored when `dx < 0`, around the effect's pivot. Surf too.
2. **Timing and data (D161).** Clips play at the pack's own speed, and a move's windup and travel follow them. How that
   plays is tuned later. Type, category and power come from the Pokemon games' data. Cooldown, range, speed and size aren't in
   that data: they stay ours.
3. **Opponents (D162).** They will use the new moves as well, but later. Until then they use a dash from slot 1. New motions
   must not assume that the user is the player.

Surf's power is 50 today and 90 in the games since generation VI (95 before), so step 1 changes it. Tackle's 40 is already
right.
