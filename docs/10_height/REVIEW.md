# Height and jumping: review of the draft, and a revised design

Status: **done.** It reviewed the first draft of [PLAN.md](PLAN.md) (commit `f9e79e8`). The plan has since been
rewritten from it (draft 2), so the revised design, its decisions and its steps are in PLAN.md, not here. This file
keeps the findings and the evidence. Every fact below was checked against the source and the art on 2026-12-17. The measurements came from the PMD folders in
`games/pokemon_rpg/assets/textures/pokemon/` (frame sizes and durations from `AnimData.xml`, the body from the alpha of
`Hop-Anim.png`, the feet from the white pixel of each `*-Shadow.png`).

## 1. Summary

The draft's frame is right: the 2D ground plane stays, a box gets a vertical extent, the spatial index stays a 2D broad
phase, depth is the ground y, the camera follows the ground, everything without a height behaves exactly as today, and
the arc is integrated in the fixed step. Keep all of that.

It goes wrong where the model meets the numbers and the content:

- the jump comes from the art, which is one template shared by every Pokemon (§3.1);
- crossing a fence then depends on timing to within a few frames, and a mistimed jump teleports the player (§3.2);
- the dodge in battle can't happen with the proposed heights, and Tackle has no wind-up the player could react to (§3.3);
- "airborne" is a `MovementState`, although it is a separate state from walking (§3.4);
- z is measured from "the ground under the entity", which stops making sense once anything can be stood on, so flying
  and ledges have no place in the model (§3.6).

Some of the draft's statements about the current code are also wrong (§2).

The revision ([PLAN.md](PLAN.md), §4 below) treats height as a **third axis of the same box and the same move**, not
as an extra on the side. One collider with three sizes. One movement function that resolves x, y, then z. Jump numbers
that are design values, which the content is checked against. Animation that follows the arc.

## 2. Where the draft is wrong about the code

| # | Draft says | The code |
|---|---|---|
| 1 | D80: a *game* `ColliderSpanComponent`, written by the `collider` definition's new `height`/`base` keys | `collider` is the **engine's** definition (`parseCollider` in `engine/src/ecs/EngineComponents.cpp`). `JsonReader` rejects unknown keys, and an engine spawn function can't add a game component. As written, it can't be built: either the engine collider carries the vertical extent, or the content gets a second key |
| 2 | The content key is `collider.height` | "height" already means the footprint's y size: `CollisionComponent::height`, `AABB::height`, `size[1]` (the check says "width and height must be > 0"). The same word would name two axes |
| 3 | D81: "the clip holds its top frame" | A `loop: false` clip holds its **last** frame (`AnimationSystem::advance`). Hop's last frame is the landing crouch |
| 4 | "No set has a `jump` clip, so the AnimationSystem logs it missing" | `MovementAnimationSystem::clipNameFor` maps `Jumping` to `"idle"`, and `toString(MovementState)` isn't used anywhere. The AI's hop plays idle today, without a warning |
| 5 | Shadow: "the PMD shadow" | `*-Shadow.png` is a marker sheet (a white centre pixel and green, red and blue rings), not art. A shadow needs its own sprite |
| 6 | H04 cancels the baked rise | Every PMD clip has its own pivot, and sprites are drawn from the frame's bottom centre. Squirtle's feet are 11 px above the bottom in Idle, 31 in Hop, 32 in Attack and 25 in Hurt, so **today** its body jumps 21 image px (42 world px) up when Tackle plays, and 14 px when it is hurt. The open issue in `docs/04_assets/PROGRESS.md` records 4 px for Politoed's walk, but the attack clips are much worse. Before the rise can be cancelled, the pivot has to be fixed, or every jump starts by popping 20 px up |
| 7 | H07: "a jumpable fence on route_1" | route_1 already has six (5 `wooden_fence_horizontal`, 1 `wooden_fence_vertical`). A height on those prefabs makes all six jumpable at once and opens every path they close today |
| 8 | H02: `JumpSystem` after PlayerMovement, before CreatureAI | The player then moves with the z of the previous step, and every AI with the z of this step. The order differs by mover |

## 3. Game design problems

### 3.1 A jump taken from the art is only noise, and it can lock the player in

The Hop of all ten Pokemon is the same motion:

| | squirtle | wartortle | blastoise | bulbasaur | ivysaur | venusaur | charmander | charmeleon | charizard | politoed |
|---|---|---|---|---|---|---|---|---|---|---|
| frames | 10 | 10 | 10 | 10 | 10 | 10 | 10 | 10 | 10 | 10 |
| ticks | 24 | 24 | 24 | 24 | 24 | 24 | 24 | 24 | 24 | 24 |
| rise (image px) | 23 | 23 | 23 | 23 | 22 | 22 | 23 | 25 | 21 | 28 |

Every one has the durations `[2, 1, 2, 3, 4, 4, 3, 2, 1, 2]`. The rise only looks different because the lowest opaque
row moves when the legs tuck (Politoed's frame 5). So D82 measures the same jump ten times, with errors. An obstacle
whose height falls inside that ±3 px band is jumpable by some forms and not by others. An evolution swaps the form, so it
can then shut a player in behind a fence they jumped over, or open a gate early. Level design needs a number it can rely
on, and the art can't give one.

### 3.2 With the draft's numbers, crossing a fence takes frame-perfect timing

To clear a fence, the feet must stay above its top for as long as the footprints overlap. That distance is the fence's
footprint depth plus the player's: 12.5 + 12 world px to cross a horizontal fence, 22.5 + 28 to cross a vertical one.
The **take-off window** is how much later or earlier the press can come and still clear it:

| Arc | Fence | top 16, walk | top 16, sprint | top 24, walk | top 24, sprint |
|---|---|---|---|---|---|
| draft (art): 46 px, 0.40 s | horizontal | 132 ms | 195 ms | 85 ms | 149 ms |
| | vertical | **impossible** | 60 ms | **impossible** | 14 ms |
| 0.5 tile (64 px), 0.55 s | horizontal | 285 ms | 349 ms | 243 ms | 307 ms |
| | vertical | 82 ms | 213 ms | 40 ms | 172 ms |

(World px. Walk 128 px/s, sprint 192. The draft's example fence is 16 px. 24 px is about the fence's posts.) When a
jump is mistimed, the draft calls `FreeSpot::settle`, which moves the player to the *nearest* free spot. That is often
the far side, so a late jump teleports the player across the fence. Better numbers help, but they can't make every
crossing forgiving (40 ms in the last table). What fixes it is to let a late jump **land on top** and walk off (PLAN.md, *The model* 4).

### 3.3 The dodge (D85) can't happen, and it couldn't be a reaction

The draft gives a creature's span the height of its `healthBar.offset`, which is 32 image px (64 world px) for Squirtle.
The jump peaks at 46 world px. A grounded tackler's span `[0, 64]` overlaps any jumper's `[z, z + 64]` while z < 64,
so every dash still hits. And even if it didn't, Tackle's out leg is 1 tile at 14 tiles/s, about 0.07 s (4 frames), with
no wind-up, so the player could only dodge by guessing. Worse, a jump that dodges for free and has no recovery lets the
player bunny-hop out of reach forever.

### 3.4 Airborne isn't a movement state

Idle, walking and sprinting say how the creature moves along the ground. Airborne says where it is vertically. The two
vary independently: one can walk while airborne. Putting both in one enum is why the draft needs "MovementSystem doesn't
overwrite Jumping while airborne". It also leaves no room for falling, landing or flying without multiplying the cases.

### 3.5 What the player sees

- Jumpable and unjumpable fences would share one art, so the player can't tell which is which.
- A shadow that appears only while airborne pops in at take-off.
- Ground-y sorting draws a jumper *behind* a fence while it is above the fence, for the first half of the crossing (its
  ground y is still north of the fence's depth line).

### 3.6 z "above the ground under the entity" can't hold flying or ledges

That definition only works while the ground is flat at 0. Once there is a top to stand on, walking off it would drop z
by the step. Use an absolute z, above the map's ground, plus a *floor* that tells what lies under the entity. Also,
`Traversal::Flying` today means "crosses water tiles at z = 0", so it will need a meaning once z exists.

## 4. Where each finding is answered in PLAN.md

| Finding | PLAN.md |
|---|---|
| §2 #1, #2: D80 can't be built; "height" names the footprint's depth | *The model* 1 (the collider's third size, on the engine component), D80, H01 |
| §2 #3, #4; §3.1: the clip holds its last frame; the jump from the art | *The model* 5 and 6, D81, D82 (design values; driven clips), H05 |
| §2 #5: the PMD shadow isn't art | H04 (our own shadow frame) |
| §2 #6: every clip's pivot | D81, H02 (a clip `offset` from each clip's `-Shadow.png`) |
| §2 #7: route_1's six fences | *Unchanged* (they stay unbounded), H06 (a separate low fence) |
| §2 #8: the order of movers | *The model* 4 (one function for the player and the AI) |
| §3.2: frame-perfect crossing; FreeSpot teleports | *The model* 4 and 5 (landing on tops; 0.5 tile and 0.55 s; the "low or tall" check), D84, D86 |
| §3.3: the dodge | *The model* 7, D85, H08. With the plan's arc, the feet are above 0.25 tile from 0.08 to 0.47 s after take-off. With a 0.35 s wind-up, the hit comes 0.35 to 0.42 s after the tell, so a press from about −50 to 270 ms after the tell dodges (a human reacts in about 200–250 ms) |
| §3.4: airborne isn't a movement state | *The model* 3 (`ElevationComponent::mode`), H03 (`MovementState::Jumping` goes) |
| §3.5: what the player sees | *The model* 6 (the depth rule; the shadow always drawn), D87, H06 (the low fence has its own art) |
| §3.6: relative z | *The model* 3 (absolute z and a floor), D79, *Afterwards* (flying, ledges) |

Two recommendations changed between the review and the plan. An attack press in the air is refused, as a press on
cooldown is today, instead of being buffered (D85). And since creatures stay unbounded in this plan, nobody can land
on one, so the bounce the review proposed isn't needed (D86).
