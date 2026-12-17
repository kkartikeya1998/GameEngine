# Height and jumping

The player can jump (Space). A jump has a real height: the creature leaves the ground, its shadow stays on what is under
it, and it lands. Low things that look low (the low fence on route_1, four low rocks) can be jumped over and stood on;
everything else still blocks. In a battle a jump at the opponent's tell dodges Tackle. Wild Pokemon hop in place with
the same physics. The model also holds flying, which the [actor state plan](../11_actor_state/README.md) added on top of
it.

| Document | Role |
|---|---|
| [PLAN.md](PLAN.md) | Steps H01–H09: what each step did, the smoke test, what comes afterwards |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues (art details left to the owner), session log |
| [REVIEW.md](REVIEW.md) | The review of the first draft, and why the model changed for draft 2 |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D79–D88 (shared log) |

Branch: `height` (from `main` at `1ce78c9`), continued by `actor_state`, which merges both into `main`. How the code
does it now: [game-ecs](../01_architecture/modules/game-ecs.md) (elevation, `VerticalMotion`, `MovementSystem`),
[game-state-ui](../01_architecture/modules/game-state-ui.md) (drawing at `y − z`, shadows), the content format in
[FORMAT.md](../04_assets/FORMAT.md) (`collider` heights, clip `offset` and `frameOffsets`, `game.json` `jump` and
`shadow`).

## The model

The world stays a 2D ground plane: `PositionComponent` x, y, the spatial index, sorting and the camera are unchanged.
Height is a third axis that only some things have.

```mermaid
flowchart LR
    subgraph content["Content"]
        COL["collider<br/>offset [x, y, z], size [w, h, top]"]
        JUMP["game.json jump<br/>height, airTime, low, buffer, recovery"]
        CLIP["clips: offset,<br/>jump frameOffsets"]
    end
    subgraph ecs["ECS (each fixed step)"]
        MS["MovementSystem<br/>x, then y, then z"]
        VM["VerticalMotion<br/>takeOff · step"]
        EL["ElevationComponent<br/>Grounded | Airborne {arc}<br/>z, floor, buffer, recovery"]
        FL["Floor: the highest top<br/>under the footprint"]
    end
    subgraph draw["Drawing"]
        SPR["sprite at y − z<br/>depth by ground y"]
        SH["shadow on the floor"]
        AN["jump clip driven<br/>by the arc's progress"]
    end
    COL --> FL --> VM
    JUMP --> VM
    MS --> VM --> EL
    EL --> SPR
    EL --> SH
    EL --> AN
    CLIP --> AN
```

- **z is absolute, with a floor under it** (D79). `ElevationComponent` holds z, the floor under the footprint, and the
  mode: `Grounded`, or `Airborne` with a closed-form arc (z0, v0, t) from which speed and the clip's progress are
  derived. Only `VerticalMotion` writes it.
- **A box's height is the collider's third number** (D80): `"offset": [x, y, z]`, `"size": [w, h, top]`. A box
  without a top is unbounded and blocks at every height, so all old content behaves as before. A box with a finite top
  can be stood on (D86); creatures stay unbounded.
- **The jump is design values in `game.json`** (D82), the same for every form: 0.5 tile high, 0.55 s in the air. A top
  at most `low` (0.25 tile) is jumped over; a `ShippedContent` test keeps every top either below `low` or above the
  jump, so nothing is "almost jumpable".
- **Full steering in the air** (D84), a jump buffer (a press 0.1 s before landing jumps again) and a landing recovery
  (0.15 s).
- **The art follows the arc** (D81): every clip gets an `offset` that puts its feet where `Idle`'s are (before this,
  Squirtle's body jumped 21 px up whenever it attacked), and the `jump` clip (PMD's `Hop`) gets `frameOffsets` that
  cancel the rise drawn into it, because the game raises the sprite by z itself. The clip is driven by the arc, not the
  clock.
- **Shadows** are always drawn for entities with an elevation (D87), on the floor under them, from `game.json`
  `shadow`.
- **The dodge** (D85): a dash has a `reach` above its user's feet and a `windup`; Tackle's are 0.25 tile and 0.35 s.
  A target whose height span is above the reach isn't hit, and the dash turns back at its body. A move can't start in
  the air.
- **Pickups, warps and triggers stay 2D** (D88).

## What changed

| Step | Commit | What the code gained |
|---|---|---|
| H01 | 63655c6 | `CollisionComponent::offsetZ`/`sizeZ`; `world/Volume.h`; `CollisionQuery::volumeOf`/`spanOf`; `isBlocked` takes a volume |
| H02 | b239d3f | Engine `AnimationSet::Clip::offset`/`frameOffsets`; the importer fixes every clip's pivot; the 10 sets regenerated |
| H03 | 7af7c6b | `ElevationComponent`, `VerticalMotion`, `world/Floor.h`, `game.json` `jump`; `MovementSystem` resolves x, y, z; the player's take-off |
| H04 | 45dd751 | Drawing at `y − z`, `spriteDepth`, `ShadowRenderer`, `game.json` `shadow`, `scripts/make_shadow.py`; bars and the "!" follow z |
| H05 | 73edcd4 | Driven clips (engine `AnimationComponent::drive`); the importer's `Hop` → `jump` with `frameOffsets` |
| H06 | ea7d20a | The low fence (`scripts/make_low_fence.py`), tops for `rock_02`–`rock_05`, the height check in `ShippedContent` |
| H07 | 4146810 | The wild Pokemon's hop gets a real z, in place |
| H08 | dd49b5e | `DashMotion::reach` and `windup`, `DashPhase::Windup`, `BattleError::Airborne`: the dodge |
| H09 | 16c394f | Docs refresh; smoke test passed |

## Adding height to content

- **A prop you can jump onto:** give its `collider` a third size, its top in image px: `"size": [w, h, top]`. Keep the
  top at most `jump.low` × tile (jumped over and stood on) or above `jump.height` × tile (blocks); `ShippedContent`
  fails anything in between.
- **A Pokemon's jump clip** comes from its PMD `Hop` through `import_pokemon.py`; nothing is written by hand.
- **The feel** is `game.json` `jump` (FORMAT §2, `game.json`); every form shares it.
