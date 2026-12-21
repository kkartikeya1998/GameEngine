# Sceneries plan

Status: **done** (2026-12-21). Progress: [PROGRESS.md](PROGRESS.md). Decisions: D201–D207 in [DECISIONS.md](../02_refactor/DECISIONS.md).
Branch: `sceneries`, from `state_cleanup`. Commits: `[Sceneries SNNN] <summary>`. The general step rules are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).

## Goal

1. The owner's art for five biomes (tiles, 112 props) is in the asset structure, and loads.
2. Each biome has 3 or 4 scenes: at least two routes and one village.
3. The player can walk from `route_1` to every one of them and back.
4. Each has some wild Pokemon. They are dummies of the species there are; those that suit a biome come later.

**Not in it:** the inside of houses, people with something to say, new Pokemon, music, animated water.

## Were the assets compatible?

The art was: the grid, the frames and the numbering of the tiles hold. The data wasn't, and is corrected in SN01.

| Found | Corrected |
|---|---|
| Sheets: frames were `{x, y, w, h}`, and `pixelsPerTile` was missing: the game wouldn't start | `[x, y, w, h]`, 40 |
| Images were named in `textures/objects/`, which the project doesn't have | `textures/tiles/`, with the others |
| Twelve prop names are there twice, e.g. `barrel` in two biomes | `props/<biome>/<name>` |
| No tile blocked: one could walk through cliffs, water and lava | Terrain in the tilesets for water and lava, walls along the edges for cliffs (D205) |
| `sortOffset` copied from the older art, which is six times as large: bushes were always behind the player, and a player at the upper end of `walkway_v` or `bridge_charred_v` was hidden under it | From the foot of the art; what lies flat is in the layer `terrain` |
| Colliders at the lower edge of the frame, up to 11 px below the foot of the art | At the foot. Houses, ponds, the tent and the campfire have a better size |
| No tile where a wide path meets a narrow one | 28 junction tiles, made from the drawn ones |

## Steps

| Step | What | Size |
|---|---|---|
| SN01 | The assets in their places, corrected; junction tiles; tilesets; `temp/` gone | M |
| SN02 | The painter, the preview, and one scene to judge: `swamp/route_1`. F5 goes through every scene (Debug). Tests for every scene: reachable, warps lead beside warps | M |
| SN03 | The owner's feedback on it: how much stands there, paths, sizes. Repeated until it is right. **What is agreed is written here** | S |
| SN04 | Countryside: `route_1`, `village`, `route_2`; the way in from the old `route_1` | M |
| SN05 | Swamp: `route_1` as agreed, `village`, `route_2` | M |
| SN06 | Frozen: `route_1`, `village`, `route_2` | M |
| SN07 | Cave: `route_1`, `village` (a mining camp), `route_2`. Rooms need inner corners of the rock wall, which the art lacks: made as in SN01 | M |
| SN08 | Volcano: `route_1`, `village` (among the ruins), `route_2` | M |
| SN09 | The whole way walked and corrected; documents | S |
| SN10 | Signposts that say where one is and what lies which way (owner) | S |
| SN11 | More objects for each biome (owner): slanting crystals and stones, houses, logs along the vertical axis, flora. Drawn, approved, then in the sheets and as prefabs | M |
| SN12 | The new objects in the sceneries, through the blueprints | M |

## The way through

```
old route_1 ── countryside/route_1 ── countryside/village ── countryside/route_2 ─┬─ swamp/route_1 ── swamp/village ── swamp/route_2
                                                                                 ├─ frozen/route_1 ── frozen/village ── frozen/route_2
                                                                                 └─ cave/route_1 ── cave/village ── cave/route_2
                                                                                                                         └─ volcano/route_1 ── volcano/village ── volcano/route_2
```

## Agreed look

From the owner's feedback on `swamp/route_1` (2026-12-21), for every scenery:

- How much stands there, the paths (one tile wide), the sizes and the size of the map (30 x 18) are right.
- **What grows, grows together**: most mushrooms in one part of the scene, close to each other; a single one here and there. The same for other plants (`Scenery.group`).
- **An item or a wild Pokemon can be seen**: not behind a tree. `preview_scene.py --check` finds the hidden ones.
- **Nothing blocks where nothing is drawn** (D205).

From the owner's feedback on the countryside with the new objects (SN12, 2026-12-21), for every biome:

- **Variety, not density**: new objects replace old ones or stand among them. A village mixes houses of all sizes and colours, some of the old ones among them.
- A forest keeps its main colour, with a few trees of another kind or colour among them.
- **Each biome has trees or plants that grow in one of its maps only**: willows, lotus and iris in the swamp's village, ember trees in the volcano's `route_2`.
