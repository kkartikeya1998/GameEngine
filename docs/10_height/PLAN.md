# Height and jumping plan (draft 2)

Status: **finished** (H01–H09 done, 2026-12-17). **Accepted** (owner, 2026-12-17: D79–D88 as recommended). Progress: [PROGRESS.md](PROGRESS.md). It is written
from [REVIEW.md](REVIEW.md), which reviewed the first draft (`f9e79e8`) and explains why the model changed. Decisions:
[DECISIONS.md](../02_refactor/DECISIONS.md) D79–D88. Branch: `height`. Commits: `[Height HNN] <summary>`. ⚑ marks a public
API or content format change.

## Goal

The player can jump (Space). A jump has a real height: the creature leaves the ground, its shadow stays on what is
under it, and it lands. Low things that look low (a low fence) can be jumped over; everything else still blocks. A late
jump lands on top of the low thing instead of failing. In battle, a jump at the opponent's tell dodges a ground move
(Tackle). The model also holds flying and ledges, which come later.

**Unchanged:** the 2D ground plane (`PositionComponent` x, y), the spatial index (2D footprints), the scheduler and
event bus, the map's draw order, sorting by ground y, the camera on the ground position, pickups, warps and triggers
(2D). A collider without a height is unbounded upwards and blocks at every height. So all current content, the six
fences of route_1 included, behaves as it does today until it is given a height.

## What is there today (checked against the source, 2026-12-17)

- **Input:** Space binds `JumpCommand` → `PlayerControlComponent::jumpRequested`. It is kept until a fixed step and
  cleared by `ConsumeInputPresses`. Nothing reads it.
- **State:** `MovementState::Jumping` exists. `CreatureAISystem` sets it for 0.6 s (`JUMP_DURATION`, a hop in place).
  `MovementAnimationSystem::clipNameFor` maps it to `"idle"`, so the hop plays idle, without a warning.
  `toString(MovementState)` (which says `"jump"`) isn't used.
- **Art:** every PMD folder has `Hop-Anim.png`, `Hop-Shadow.png` and `Hop-Offsets.png`. Four have `LeapForth`.
  `import_pokemon.py` doesn't import them. All ten Hops are one template: 10 frames, durations `[2, 1, 2, 3, 4, 4, 3, 2,
  1, 2]` (24 ticks, 0.40 s), a rise of 21–28 image px drawn into the frames. Frames 0 and 9 are on the ground.
  `*-Shadow.png` is a marker sheet (white centre pixel, coloured rings), not art.
- **Pivots:** each PMD clip has its own frame size, and its frames are centred on the body. Sprites are drawn from the
  frame's bottom centre, so a clip with another size draws its feet elsewhere. Squirtle's feet are 11 image px above the
  frame bottom in Idle, 31 in Hop, 32 in Attack and 25 in Hurt: **its body jumps 21 px up when Tackle plays, and 14 px
  when it is hurt.** (The open *Pokemon folders* issue in `docs/04_assets/PROGRESS.md` records 4 px for Politoed's walk.)
- **Collision:** `engine::CollisionComponent` is a footprint at the feet (`offsetX/Y`, `width`, `height`, `solid`),
  spawned by the **engine's** `collider` definition (`parseCollider`; unknown keys are errors). "height" is the
  footprint's y size. `MovementSystem` tries x then y against `INavigationQuery` (`inBounds`, `isPassable` by tile
  `Traversal`, `isBlocked` by solid entities through the `SpatialIndex`). `FreeSpot` and `MoveMotionSystem` use the same
  three queries. There is no height anywhere.
- **Drawing:** sprites are drawn bottom-centred at the position. Depth is `position.y + sprite.sortOffset`. Health bars
  and popups are placed from the position.
- **Clip format:** `image`, `frame`, `layout`, `durations`, `loop`, `copy`/`speed`. A `loop: false` clip holds its
  last frame. There is no offset of any kind.
- **Battle:** Tackle is a dash of 1 tile at 14 tiles/s (an out leg of about 0.07 s), with no wind-up. A press on
  cooldown is dropped (`BattleError::OnCooldown`).
- **Numbers:** a tile is 128 world px. Pokemon art is 64 px per tile (scale 2), `summer_objects` 256 (scale 0.5). Walk
  speed is 128 world px/s, sprint ×1.5.

## The model

```
            z (up, world px above the map's ground)
            |
            |   +-----------+  top    = z + offsetZ + sizeZ   (unbounded if no third size)
            |   |  volume   |
            |   +-----------+  bottom = z + offsetZ
            +------------------------> ground plane (x, y): the footprint, as today
```

1. **One collider, three sizes.** Content: `"collider": {"offset": [x, y, z], "size": [w, d, h]}`. The third numbers
   are optional: without them the box is unbounded upwards. Same unit as the other two. From now on the docs call the
   sizes width, depth and height. Engine `CollisionComponent` gets `offsetZ = 0` and `sizeZ = +inf`. The engine only
   parses, scales and stores them. Positions stay 2D, Flappy is unchanged, and there is one component per box, so no
   collision site can forget the height (D80).
2. **`Volume`** (game, `world/`): a footprint `AABB` plus a `ZSpan {bottom, top}`. Two volumes collide when their
   footprints overlap and their spans overlap. `volumeOf(collider, position, z)` is the only function that builds one.
   `INavigationQuery::isBlocked` takes a `Volume` (no default argument, so the compiler finds every caller), and
   `floorUnder(volume, self)` returns the `Floor {z, depth}` under it: the highest finite top of a solid box its
   footprint overlaps, or the map's ground (z 0).
3. **Elevation** (game): `ElevationComponent { z; floor; mode; jumpBuffer; recovery; }`, runtime only, added with
   `creature` (D79, D83). z is **absolute**, world px above the map's ground. `mode` is
   `std::variant<Grounded, Airborne, Flying>`; `Airborne {z0, v0, t}` is in closed form, `z = z0 + v0·t − g·t²/2`.
   Only `VerticalMotion` changes `mode`. `Flying` is declared for later and nothing enters it yet.
4. **The third axis of the same move.** `MovementSystem` resolves x, then y, against volumes at the current z, then z
   (`VerticalMotion::step` against `floorUnder`). After x and y, every solid box the footprint overlaps is below the
   feet (any other would have blocked the move). The floor is the highest of them. Coming down over a box lands on its
   top; walking off a top falls. The player and the AI go through the same function, in the same order.
5. **Design numbers.** `game.json` `"jump": {"height": 0.5, "airTime": 0.55, "low": 0.25, "buffer": 0.1, "recovery":
   0.15}` (tiles, seconds), one value for every form (D82): `v0 = 4h/T` ≈ 465 px/s and `g = 8h/T²` ≈ 1693 px/s².
   ShippedContent checks that every finite solid top is either ≤ `low` or ≥ `height`, so no height sits where crossing
   it depends on timing. A press in the air is buffered for `buffer`; `recovery` after a landing blocks the next
   take-off.
6. **Drawing.** The sprite is drawn at `(x, y − z)`. Its depth is `max(y + sortOffset, floor.depth + ε)`, so a jumper
   over a fence, or standing on it, draws in front of it. A shadow sprite is drawn at `(x, y − floor.z)` for every
   entity with an elevation (D87), as wide as its footprint, smaller the higher it is. The art follows the arc: clips get
   a whole-clip `offset` (the pivot fix), per-frame `frameOffsets` (to cancel the rise drawn into Hop), and can be
   *driven* by a 0..1 progress instead of the clock. The jump clip's progress is `(v0 − vz)/(2·v0)`.
7. **Creatures stay unbounded in this plan.** A jump never clears a creature, and nobody stands on one (D86). The dodge
   doesn't use body heights: a dash hits with its footprint × `[0, reach]` (D85), so a jumper whose feet are above the
   reach is missed. Its body still blocks the dash, which turns back without a hit.

## Decisions (accepted, 2026-12-17)

The review's recommendations, changed in two places: D85 (an attack press in the air is refused, not buffered, as a
press on cooldown is today) and D86 (no rule for landing on a creature is needed, because creatures stay unbounded).

| # | Question | Decision |
|---|---|---|
| D79 | Where z lives, and what it means | A game `ElevationComponent` with an **absolute** z above the map's ground and the `Floor` under it. The draft's "above the ground under the entity" breaks as soon as there is a top to stand on |
| D80 | The vertical extent of a box | `offsetZ`/`sizeZ` on the engine `CollisionComponent`; content gives the third number of `offset`/`size`. The engine owns the `collider` key, and one box stays one component. The alternative is a separate game key (`"volume": {...}`), with two keys for one box and every collision site reading two components |
| D81 | The rise drawn into the Hop art | Engine clip `offset` (fixes the pivot of every clip), `frameOffsets` (cancels the rise), driven clips (frame from progress). z is the only truth about the height, for any air time or length of fall |
| D82 | Jump height and air time | `game.json` design values, one for every form (the art is one template). A designed per-species value may come later, never a measured one. ShippedContent's "low or tall, nothing between" check |
| D83 | Which entities jump | The player, and the AI's hop with a real z (H07). `ElevationComponent` comes with `creature` |
| D84 | Control in the air | Full steering, plus the jump buffer and the landing recovery |
| D85 | Battle | A dash's `reach` (tiles) and `windup` (s) make the dodge. Tackle gets `reach: 0.25` and `windup: 0.35`: a press from about 0 to 270 ms after the tell dodges. A dash without `reach` hits at any height (today's behaviour). An airborne user can't start a move (`BattleError::Airborne`, dropped like a press on cooldown). A jump press while dashing is dropped. The opponent doesn't jump |
| D86 | Standing on tops | Every solid box with a finite top can be stood on. Creatures stay unbounded, so nobody stands on one |
| D87 | Shadows | Drawn always, for every entity with an elevation (every creature), so nothing pops in at take-off. This changes the look of every creature |
| D88 | Pickups, warps, touch and proximity triggers | Stay 2D: they fire in the air, as today. A script that starts mid-jump freezes the player in the air while its dialogue is up; this is accepted |

Settled before H06 (owner, 2026-12-17, D86 *Clarified*): the low fence's art is cut from the horizontal fence by a
script, and the low rocks `rock_02`–`rock_05` get a height too.

## Steps

| Step | Title | Size | Depends on |
|---|---|---|---|
| H01 | Volumes: the collider's third size, `Volume`, the queries take it ⚑ | M | |
| H02 | Clip offsets in `AnimationSet` (engine); the importer fixes every clip's pivot ⚑ | M | |
| H03 | Elevation: `ElevationComponent`, `VerticalMotion`, z in `MovementSystem`, the floor, the player's take-off | M | H01 |
| H04 | Draw at `y − z`; the depth rule; the shadow; bars and markers follow ⚑ | M | H03 |
| H05 | The jump clip: the importer's Hop, driven clips (engine) ⚑ | M | H02, H03 |
| H06 | Content: a low fence on route_1; the height check in ShippedContent | S | H03 |
| H07 | The AI's hop gets a real z | S | H03 |
| H08 | Battle: the dash's `reach` and `windup`; the dodge ⚑ | M | H03 |
| H09 | Docs refresh, smoke test | S | all |

```mermaid
flowchart LR
    H01 --> H03
    H03 --> H04 --> H09
    H02 --> H05
    H03 --> H05 --> H09
    H03 --> H06 --> H09
    H03 --> H07 --> H09
    H03 --> H08 --> H09
```

H01 and H02 are independent, and each is worth keeping on its own: H01 changes no behaviour, and H02 fixes the
pivot issue that is already open. The game stays playable after every step. Until H04 the jump isn't drawn. Until H06
nothing has a finite top, so a jump crosses nothing it couldn't walk through. Until H05 an airborne creature plays its
idle or walk clip.

### H01: Volumes: the collider's third size, `Volume`, the queries take it ⚑ `[M]`

- Engine: `parseCollider` reads `offset` and `size` as two or three numbers (a generic two-or-three-number read in
  `JsonReader`). The check: a given third size must be > 0. `spawnCollider` scales `offsetZ`/`sizeZ` like the others.
  `CollisionComponent` gets `offsetZ = 0` and `sizeZ = +inf`. No game names.
- Game: `world/Volume.h` (`kUnbounded`, `ZSpan::overlaps`, `Volume::intersects`), and `volumeOf(collider, position,
  z)` in `ecs/collision/CollisionQuery.h`. `INavigationQuery::isBlocked(const Volume &, EntityID)` and
  `CollisionQuery::isAreaBlocked(..., const Volume &, ...)`: the 2D broad phase on the footprint, the span in the narrow
  phase. Callers (MovementSystem x and y, FreeSpot, MoveMotionSystem's `isFree`) pass z = 0. Pickups, warps and triggers
  are unchanged.
- FORMAT §7 `collider` row and notes (width, depth, height).
- Tests: `ZSpan`/`Volume` (unbounded overlaps every span; tops that only touch don't overlap); the engine collider
  parses two and three numbers, rejects a height ≤ 0 and scales it in pixels and in tiles; CollisionQuery: a finite box
  doesn't block a volume above its top, an unbounded one does. Every current test passes unchanged.

### H02: Clip offsets in `AnimationSet` (engine); the importer fixes every clip's pivot ⚑ `[M]`

- A clip may give `"offset": [dx, dy]` (image px, the whole clip) and `"frameOffsets": [[dx, dy], ...]` (one per
  frame, the same for every direction). A copy inherits both. A wrong count is a content error.
- `SpriteFrameComponent::offset` (image px, 0 for sheets) is written by `AnimationSystem` (clip offset + frame offset).
  `GameplayRenderer` adds it × render scale to the draw position, and so does the health bar's frame-top fallback.
- `import_pokemon.py`: each clip's `offset` moves its feet (the white pixel of its `-Shadow.png`) to where Idle's are.
  It is written only when it isn't zero, and `--check` covers it. The ten sets are regenerated.
- Behaviour change (intended): Attack, Hurt and every clip with another frame size stop shifting the creature. Closes
  the *Pokemon folders* issue in `docs/04_assets/PROGRESS.md`.
- Tests (engine): parse, the count error, copies inherit; the frame's offset follows the frame; the renderer adds it
  scaled. Game: a set with offsets draws where expected.

### H03: Elevation: `ElevationComponent`, `VerticalMotion`, z in `MovementSystem`, the floor, the player's take-off `[M]`

- `GameConfig::jump` (`JumpConfig`: `height`, `airTime`, `low`, `buffer`, `recovery`; tiles and seconds), from
  `game.json` `"jump"` (`ContentManifestLoader`; every value > 0, `low < height`).
- `ecs/movement/ElevationComponent.h`: z, floor, mode (`std::variant<Grounded, Airborne, Flying>`), jumpBuffer,
  recovery. The `creature` component's spawn adds it.
- `ecs/movement/VerticalMotion.h/.cpp` (pure): `arcOf(height, airTime)` → `{v0, gravity}`; `takeOff` (only when
  grounded and out of recovery); `step(elevation, arc, floor, dt)`: integrates `Airborne` in closed form, lands on the
  floor (`Grounded`, recovery starts), and starts a fall (`Airborne{z0 = z, v0 = 0}`) when the floor drops away.
- `INavigationQuery::floorUnder(const Volume &, EntityID)` → `Floor {z, depth}`, through
  `CollisionQuery::floorUnder`: the highest finite top of a solid box the footprint overlaps, whose top is ≤ the feet.
  Its depth is that entity's `spriteDepth` (its position y without a sprite). Otherwise `{0, -inf}`.
- `MovementSystem::update(..., const JumpConfig &, dt, input)`: take-off (the press, or a buffered press), then x and y
  with the volume at z, then the floor and `VerticalMotion::step`. A press while airborne sets the buffer. Dashers are
  skipped as today, so a jump press while dashing is dropped. `MovementState` keeps Idle, Walking and Sprinting:
  `Jumping` goes, and CreatureAI's hop sets Idle until H07 (it plays idle today too).
- The schedule doesn't change: PlayerMovement and AIMovement call the same function.
- The kept press waits out the recovery (D84, clarified by the owner in H03): it counts if it comes within `buffer`
  s of the landing, and jumps the moment the recovery ends.
- Tests: `VerticalMotion` (the apex is exactly h at T/2, the landing at T, z never goes below the floor, a buffered
  press jumps on landing, no take-off in recovery); MovementSystem (a walker is blocked by a low box; a jumper with feet
  above it crosses; a late jump lands on top, and walking on falls to the ground; an unbounded box blocks at any z; a
  held key jumps once); `floorUnder`; GameSession (a map change mid-jump arrives grounded); SessionSchedule order
  unchanged.

### H04: Draw at `y − z`; the depth rule; the shadow; bars and markers follow ⚑ `[M]`

- `GameplayRenderer`: an entity with an elevation is drawn at `y − z`, with depth `max(spriteDepth, floor.depth + ε)`.
- The shadow: a soft ellipse frame (`textures/fx/shadow.png` in `sheets/fx.sheet.json`, named in `game.json`
  `"shadow"`). It is drawn at `(x, y − floor.z)`, as wide as the footprint, and shrinks to half size at `jump.height`
  above the floor. On the map's ground it is on `GroundDecoration`; on a top it is on `Characters` at
  `floor.depth + ε/2` (under its entity).
- `HealthBarRenderer::barRects`, the "!" alert (`FloatingTextSystem` follows its owner's `y − z`) and the
  `AimMarkerRenderer` origin follow z. Popups keep their spawn point. The camera stays on the ground position.
- Debug: the footprint rect as today, plus the top's outline at `y − top` when the top is finite.
- Tests (`GameplayRendererTests` recorder): an airborne sprite's y; its depth on the ground is unchanged, and over a box
  it is in front of the box; the shadow is at the floor, under the entity; the bar follows z.

### H05: The jump clip: the importer's Hop, driven clips (engine) ⚑ `[M]`

- Engine: `AnimationComponent::drive(clip, progress)` chooses the frame whose share of the clip's total duration
  contains `progress` (0..1) and doesn't advance with time. `play` returns the clip to the clock.
- `import_pokemon.py` imports `Hop` as `"jump"` (`loop: false`), with `frameOffsets` that cancel the rise (the
  lowest opaque row of each frame against frame 0, after the clip's `offset`). The ten sets are regenerated.
- `MovementAnimationSystem`: while airborne, it drives `"jump"` with `(v0 − vz)/(2·v0)`, held before the last frame
  until touchdown; a fall from a top starts at the apex's progress. Grounded in recovery and not moving: the last
  frame (the landing crouch). Otherwise as today. A set without `"jump"` keeps idle or walk, with no warning.
- FORMAT §5.1 (the imported clips) and the clip format rows.
- Tests (engine): the frame from progress, at the ends and at frame boundaries. Game: the clip chosen and driven in
  the air, during recovery, and on the ground. ShippedContent: every form's set has `"jump"` with `frameOffsets`.

### H06: Content: a low fence on route_1; the height check in ShippedContent `[S]`

- `props/wooden_fence_low`, with a third collider size ≤ `jump.low`, and its own art (lower than `wooden_fence_*`, so
  the player can see it can be jumped; the owner's art). It is placed once in `maps/route_1.tmj`, where it makes an
  optional shortcut, and re-imported with `import_tiled.py`. The six existing fences stay unbounded.
- Heights for other props only where the owner wants them.
- ShippedContent: every finite solid top is ≤ `jump.low` or ≥ `jump.height` (the message names the prefab); the
  low fence is jumpable.

### H07: The AI's hop gets a real z `[S]`

- `CreatureAISystem`: entering `CreatureState::Jumping` calls `VerticalMotion::takeOff`, and it leaves when grounded
  again, not after `JUMP_DURATION` (removed). It takes the `JumpConfig`.
- Tests: a wild creature's hop rises, lands where it took off, then idles.

### H08: Battle: the dash's `reach` and `windup`; the dodge ⚑ `[M]`

- `DashMotion` gets `reach` (tiles; absent = unbounded, which is today's behaviour) and `windup` (s; absent = 0).
  `moves/tackle.move.json`: `"reach": 0.25, "windup": 0.35`.
- `DashPhase::Windup`: the dasher stays in place playing its clip, then Out.
- `MoveMotionSystem::firstContact`: the hit volume is the footprint × `[0, reach]`, tested against the target's volume
  at its z. When it misses, the target's body still blocks, and the dash turns back without a hit.
- `BattleDirector::useMove`: an airborne user gets `BattleError::Airborne`, and the press is dropped as on cooldown.
- FORMAT §4 move motion rows.
- Tests: a dash against a target whose feet are above `reach` turns back without a hit; one against a grounded target
  hits as before; the windup delays the rush; an airborne user can't start a move; a dash without `reach` hits at any
  height.

### H09: Docs refresh, smoke test `[S]`

- `docs/01_architecture/modules/` (game-ecs, game-session, game-state-ui, game-battle, engine-render, engine-assets),
  FORMAT, ARCHITECTURE §5.3 (no new stage; MovementSystem's z), DECISIONS D79–D88 as answered, the closed issue in
  `docs/04_assets/PROGRESS.md`.

## Smoke test (from H04)

1. Space standing still: a hop of half a tile, and a landing. The shadow stays on the ground and shrinks, and the camera
   doesn't bob. (From H05) the hop's first frame doesn't pop up.
2. Space held: one jump. A press just before landing: a second jump. More presses in the air: nothing.
3. Jump while walking: the player keeps moving and lands farther on.
4. (From H06) Walk into the low fence: blocked. Jump over it at a walk: across. Jump late: stand on it, walk off, drop.
   Jump at an old fence or a house: blocked in the air too.
5. (From H02) Tackle and getting hurt: the creature's body stays where it stands.
6. (From H07) A wild Pokemon's idle hop rises and lands like the player's.
7. (From H08) In a battle: jump at the opponent's tell, and the Tackle misses. Attack in the air: nothing.
8. `game.log`: no `ERROR`/`FATAL`, no missing-clip warning for `jump`.

## Afterwards (not planned yet)

- **Flying**: `Flying` mode (no gravity, z eases to a target height). A flyer passes over what is below its feet. While
  flying, `Traversal::Flying` tiles (water) are passable, and a landing is refused over a tile the creature can't stand
  on. Enabled by a species ability, which makes it a progression unlock. It needs finite creature and house heights.
- **Ledges**: a tileset property `"ledge": "down"` (one-way, crossed only by an automatic hop downwards, as in the
  classic routes): `VerticalMotion::takeOff` with a forced horizontal velocity. The map is drawn flat, so a raised
  plateau box would look wrong.
- Buffered presses for attacks (in the air and on cooldown alike).
- Landing on a creature (a bounce, or starting its battle), once creatures have finite tops.
- A jump attack (a move whose motion is a leap: `LeapForth`, which only four of the ten folders have).
- Raised ground and slopes with tile heights.
