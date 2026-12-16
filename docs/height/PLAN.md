# Height and jumping plan (draft)

Status: **draft, for the owner to review.** Nothing here is decided yet. The open questions are D79–D85 below. Once
they are answered, they go into [DECISIONS.md](../refactor/DECISIONS.md), the steps are fixed, and a `PROGRESS.md`
is started. Proposed branch: `height`. Commits: `[Height HNN] <summary>`. ⚑ marks a public API or content format change.

## Goal

The player can jump (Space). A jump has a real height. The creature leaves the ground, its shadow stays on the
ground, and it lands. Low things (a fence, a small bush, a rock) can be jumped over; tall things (a house, a tree) still
block. Later steps add one-way ledges (jump down, never up), and jumping in battle, where a jump dodges a dash.

**Unchanged:** the 2D ground plane (`PositionComponent` x, y), the spatial index (2D footprints), the scheduler and
event bus, the map's draw order, sorting by ground y. Every collider that has no height keeps blocking at every height,
so all current content behaves exactly as it does today until it is given heights.

## What is there today (checked against the source, 2026-12-17)

- **Input:** Space binds `JumpCommand` → `PlayerControlComponent::jumpRequested`. It is kept until a fixed step and
  cleared by `ConsumeInputPresses`. Nothing reads it.
- **State:** `MovementState::Jumping` exists, and its clip name is `"jump"`. `CreatureAISystem` sets it for 0.6 s
  (a jump in place). No set has a `"jump"` clip, so the AnimationSystem logs it missing once and the frame stays.
- **Art:** every PMD folder has `Hop-Anim.png`, `Hop-Shadow.png`, `Hop-Offsets.png` (and `LeapForth-*`).
  `import_pokemon.py` doesn't import them (`CLIPS` lists only Idle, Walk, Attack, Sleep, Hurt, Faint).
  **The rise is drawn into the Hop frames.** For Squirtle (32×72 frames, 10 frames, 24 PMD ticks ≈ 0.4 s), the space
  under the body goes 31, 41, 47, 51, 52, 54, 52, 48, 42, 31 px. The body rises 23 image px (≈ 0.36 tile) and comes
  back down.
- **Collision:** `engine::CollisionComponent` is a footprint at the feet (offset, size, solid). `MovementSystem` tries x
  then y against `INavigationQuery` (`inBounds`, `isPassable` by tile `Traversal`, `isBlocked` by solid entities
  through the `SpatialIndex`). There is no height anywhere.
- **Drawing:** sprites are drawn bottom-centred at the position. Depth is `position.y + sprite.sortOffset`. Health
  bars and popups are placed from the position.
- **Clip format:** `image`, `frame`, `layout`, `durations`. There is no per-frame offset.

## The model (proposed)

```
            z (up, world px above the ground under the entity)
            |
            |   +-----------+  top    = base + height
            |   |  vertical |
            |   |   span    |
            |   +-----------+  bottom = base (0 for almost everything)
            +------------------------> ground plane (x, y): the footprint, as today
```

1. **Elevation of an entity:** `ElevationComponent { float z = 0; float vz = 0; bool grounded = true; }` (game, ecs/
   movement). Runtime state. z is world px above the ground under the entity. An entity without it is always on the
   ground (z = 0).
2. **3D collision box = footprint + vertical span.** The footprint stays `engine::CollisionComponent`. A new game
   component, `ColliderSpanComponent { float base = 0; float height; }`, adds the vertical extent (D80). Two boxes collide
   when their footprints overlap **and** their spans overlap. A collider without a span is infinitely tall, as today.
3. **Jump physics:** a jump of height `h` and air time `T` is the parabola `v0 = 4h/T` and `g = 8h/T²`. It is integrated in
   the fixed step, so it is deterministic. Each creature's `h` and `T` come from its art (measured by the importer from the
   Hop frames, D82), so the drawn hop and the simulated one agree.
4. **Drawing:** the sprite is drawn at `(x, y − z)`. Depth stays the ground y, so a jumper doesn't sort behind what is
   in front of it. A shadow (the PMD shadow, or a flat ellipse) is drawn at `(x, y)` while z > 0. The health bar and the
   "!" marker follow `y − z`. The camera follows the ground position, so it doesn't bob.
5. **Moving while airborne:** horizontal movement goes on in the air (with the same speed, or a factor: D84).
   `MovementSystem` asks `isBlocked(box, self, span)` with the mover's span at its current z. A fence of height 16 blocks a
   walker but not a jumper whose feet are above 16.
6. **Landing on top of things** is **not** in this plan. A jumper always comes down to the ground. If it would land
   inside a solid box, it is moved out with `FreeSpot`. Standing on props needs a ground-height query per position. That is
   the start of a real 2.5D world and is listed under *Afterwards*.

## Open questions (to be answered before H01)

| # | Question | Recommendation |
|---|---|---|
| D79 | Where does z live: a game component (`ElevationComponent`) or a third field on `engine::PositionComponent`? | Game component. The engine and Flappy stay 2D. Systems that don't care about height never see it |
| D80 | The vertical span: a game component (`ColliderSpanComponent`, written by the `collider` definition's new `height`/`base` keys) or new fields on `engine::CollisionComponent`? | Game component, for the same reason. The content key is still `collider.height`, so authors see one collider |
| D81 | The baked rise in the Hop art: (a) add per-frame offsets to the clip format (engine `AnimationSet`, ⚑) so the importer can "ground" the hop and z does the rising; (b) use the art as it is and don't offset the sprite during the clip, faking z to match; (c) re-render grounded Hop sheets into a generated folder | (a). z is then the single truth (jumping down a ledge lasts longer than the clip, and the clip holds its top frame). (b) breaks as soon as air time differs from the clip. (c) duplicates images |
| D82 | Jump height and air time: per creature from the art (the importer writes `jump: {height, seconds}` into the form) or one value in `game.json`? | Per creature from the art, with a `game.json` scale for tuning (as `experience.scale`) |
| D83 | Which entities can jump? Only the player, or wild creatures too (`CreatureAISystem`'s hop in place gets a real z)? | Both. The AI's existing Jumping state becomes a real hop (h from its form). It's cheap once the system exists |
| D84 | Control in the air: full steering, reduced (×0.6), or locked to the take-off velocity? | Full steering. The game is top-down and forgiving; it matches how walking already feels |
| D85 | Battle: does a jump dodge a dash (Tackle) when the attacker's span misses the jumper's? Can the player jump during a battle at all? | Yes to both, in H08, behind the same span check. The aim marker and the attack press are unchanged |

Also to confirm: the default `height` the importer gives a Pokemon form (proposed: its `healthBar.offset`, the top of
its head) and a first set of prop heights (proposed: banners, flags and small bushes jumpable; houses, castles, towers,
large bushes not).

## Steps

| Step | Title | Size | Depends on |
|---|---|---|---|
| H01 | `JumpArc`: the pure maths, and `ElevationComponent` ⚑ | S | |
| H02 | `JumpSystem`: take-off, gravity, landing, for the player | M | H01 |
| H03 | Draw at `y − z`; the shadow; bars and markers follow ⚑ | M | H02 |
| H04 | Clip offsets in `AnimationSet` (engine) ⚑ | M | |
| H05 | The importer: grounded `jump` clip, `jump` and `collider.height` in forms ⚑ | M | H04 |
| H06 | Vertical spans: `collider.height`, the 3D blocking rule ⚑ | M | H02 |
| H07 | Content: prop heights, a jumpable fence on route_1; ShippedContent checks | S | H05, H06 |
| H08 | Battle and AI: the AI's hop gets real z; a jump dodges a dash | M | H06 |
| H09 | Docs refresh, smoke test | S | all |

```mermaid
flowchart LR
    H01 --> H02 --> H03
    H02 --> H06 --> H07
    H04 --> H05 --> H07
    H06 --> H08 --> H09
    H03 --> H09
    H07 --> H09
```

H01 and H04 are independent. The game stays playable after every step. Until H06 a jump crosses nothing it couldn't
walk through. Until H05 the jump has no clip of its own (the walk or idle clip plays, raised by z).

### H01: `JumpArc`: the pure maths, and `ElevationComponent` ⚑ `[S]`

- `ecs/movement/JumpArc.h`: `struct JumpArc { float v0, gravity; }`, `JumpArc::of(height, seconds)`,
  `step(z, vz, dt, gravity)` → the new `{z, vz, landed}` (semi-implicit Euler, z clamped at 0).
- `ElevationComponent` (runtime only, no content key).
- Tests: the apex is `h` at `T/2` within one fixed step's error; a landing happens at `T` ± one step; z never goes below 0.

### H02: `JumpSystem`: take-off, gravity, landing, for the player `[M]`

- `JumpSystem::update(registry, player, intent, dt)` in FixedUpdate, **after PlayerMovement, before CreatureAI**.
  A press while grounded sets `vz = v0`, `grounded = false`, `MovementState::Jumping`. Then it integrates every
  `ElevationComponent` and lands it (`grounded = true`, state back to what movement says).
- `MovementSystem` doesn't overwrite `Jumping` while airborne. `MovementAnimationSystem` plays `"jump"` while airborne
  and falls back to `"idle"`/`"walk"` if the set has no `"jump"` (no missing-clip warning).
- `GameConfig::jump` (`height`, `seconds`, `scale`), read from `game.json` as a default until H05 gives per-form values.
- The player prefab gets `ElevationComponent` through a new `elevation` content key (`{}`) or always at spawn (decide in
  the step; proposed: always at spawn for creatures).
- No jump while a dialogue/overlay is up (the session is frozen anyway), or while dashing.
- Tests: SessionSchedule order; a press jumps once, a held key doesn't re-jump on landing; no double jump in the air;
  a map change lands the player (z = 0 in the carry-over).

### H03: Draw at `y − z`; the shadow; bars and markers follow ⚑ `[M]`

- `GameplayRenderer`: the sprite's draw y is `pos.y − z`, its depth stays `spriteDepth` (ground). The shadow is a
  sprite or ellipse at `(x, y)` on a layer under characters, shrinking with z (scale `1 − z/(2h)`, clamped).
- `HealthBarRenderer::barRects`, the alert marker (`FloatingTextSystem` owner position) and `AimMarkerRenderer`'s
  origin take z into account. Popups keep their spawn point.
- Debug: the collider box is drawn at the ground, and a second outline shows the span when there is one (after H06).
- Tests: a renderer test with a recorder (as `GameplayRendererTests`): an airborne entity's sprite y and unchanged z
  order; the shadow only while airborne.

### H04: Clip offsets in `AnimationSet` (engine) ⚑ `[M]`

- A clip may list `"offsets": [[dx, dy], ...]` (image px, one per frame, or one per frame per direction for `rows8`).
  `AnimationSystem` writes the current frame's offset into `SpriteFrameComponent`, and the renderer adds it × scale.
- Engine-only: no game names. Flappy and every existing clip are unchanged (no `offsets` = zeros).
- Tests (engine): parse, a wrong count is a content error, the frame's offset follows the frame; render adds it.

### H05: The importer: grounded `jump` clip, `jump` and `collider.height` in forms ⚑ `[M]`

- `import_pokemon.py`: imports `Hop` as `"jump"` (`loop: false`). It measures the body's lowest opaque row per frame
  (as above) and writes `offsets` that cancel the rise, so the body stays still in the frame and z does the rising.
- Writes into the form: `"jump": {"height": <max rise × scale>, "seconds": <sum of durations / 60>}` and
  `"collider": {..., "height": <healthBar offset>}`. `--check` covers both.
- FORMAT §5.1 and §7 rows for `jump` and `collider.height`.
- Tests: ShippedContent: every form has a jump with `height > 0` and `seconds > 0`, and a `jump` clip with offsets.

### H06: Vertical spans: `collider.height`, the 3D blocking rule ⚑ `[M]`

- `collider` gains optional `height` and `base` (image px, like `size`). The definition adds `ColliderSpanComponent`
  when `height` is given. `null`/absent = infinitely tall (today's behaviour).
- `INavigationQuery::isBlocked(box, self, span)`, where `span` is the mover's `[z + base, z + base + height]`.
  `SessionNavigation` skips a candidate whose span doesn't overlap. `CollisionQuery::isAreaBlocked` gets the same.
  The spatial index is unchanged (2D broad phase, z in the narrow phase).
- Landing inside a solid box (a jump that ended over a fence): `FreeSpot::settle` moves the lander to the nearest free
  spot.
- Pickups, warps and touch/proximity triggers stay 2D (decide: proposed so, a jump over a warp still warps).
- Tests: MovementSystem: a walker is blocked by a 16 px fence, a jumper at z = 20 passes it, a jumper at z = 20 is
  blocked by a 64 px wall; the landing settle; a collider without height blocks at any z.

### H07: Content: prop heights, a jumpable fence on route_1; ShippedContent checks `[S]`

- Heights for the props in `prefabs/props/` (owner's list, see the open questions). A fence or a row of small bushes
  placed in `maps/route_1.tmj` (Tiled), re-imported with `import_tiled.py`.
- ShippedContent: the jumpable props are lower than the player's jump; the tall ones are higher; no wild Pokemon starts
  inside a solid box (already checked).

### H08: Battle and AI: the AI's hop gets real z; a jump dodges a dash `[M]`

- `CreatureAISystem`'s Jumping state starts a real jump (`JumpSystem::start(registry, id)`), with its form's arc in
  place of `JUMP_DURATION`.
- `MoveMotionSystem`: a dash hits only if the attacker's span overlaps the target's (D85). A projectile motion, when it
  comes, gets the same rule.
- `BattleAISystem` doesn't jump (not in this plan).
- Tests: a dash under a jumper misses and goes on to its range; one against a grounded target hits as before.

### H09: Docs refresh, smoke test `[S]`

- `docs/architecture/modules/` (game-ecs, game-session, game-state-ui, game-battle, engine-render, engine-assets),
  FORMAT, ARCHITECTURE §5.3 (the new stage), DECISIONS D79–D85 as answered.

## Smoke test (from H03)

1. Press Space standing still: the player hops up about a third of a tile and lands. The shadow stays on the ground and
   shrinks at the top. The camera doesn't bob.
2. Hold Space: one jump, not a stream. Press it in the air: nothing.
3. Jump while walking: the player keeps moving and lands farther on.
4. (From H06/H07) Walk into the fence: blocked. Jump over it: through. Jump at the house: blocked in the air too.
5. Jump next to a warp or a pickup: it still triggers (if decided so).
6. (From H08) A wild Pokemon's idle hop rises and lands like the player's. In a battle, jump as the opponent Tackles:
   it misses.
7. `game.log`: no `ERROR`/`FATAL`, no missing-clip warning for `jump`.

## Afterwards (not planned yet)

- Standing on props or on raised ground: a ground-height query (per tile elevation from the tileset, per prop top),
  falling off edges, step-up limits.
- Ledges: a tileset property `"ledge": "down"` (one-way, crossed only by an automatic hop downwards, as in the classic
  routes). This needs D81(a) and H02's arc. It is a good first use of the elevation query, once it exists.
- Flying creatures (Traversal::Flying) holding a z, and Surfing at z below 0 (bobbing).
- A jump attack (a move whose motion is a leap: the `LeapForth` art).
