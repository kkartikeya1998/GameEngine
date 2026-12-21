# Sceneries progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: none, the plan is done

The owner's tests pass, and the maps and the game look good (SN12). Next, as a plan of its own: Pokemon that suit each biome, in place of the dummies.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| SN01 | The assets in their places | done | 669a56c3 | 2026-12-21 | Every file of `temp/` was compared with its copy before it was deleted |
| SN02 | The tools and one scene | done | ecfbf64a | 2026-12-21 | `swamp/route_1`, 30 x 18 tiles. Two new tests, three widened to every scene |
| SN03 | Feedback | done | a9de832c | 2026-12-21 | Plants in groups; walls follow what is drawn. One new test |
| SN04 | Countryside | done | 9f8bb911 | 2026-12-21 | Joined to the old `route_1`; the trader fox in the village |
| SN05 | Swamp | done | 9f8bb911 | 2026-12-21 | `route_1` has its real exits; its mushroom ground is off the road |
| SN06 | Frozen | done | 9f8bb911 | 2026-12-21 | The way over the lake is the ice itself |
| SN07 | Cave | done | 9f8bb911 | 2026-12-21 | 36 tiles of solid rock, made. One walks through `mine_support`: only its posts block |
| SN08 | Volcano | done | 9f8bb911 | 2026-12-21 | One walks through `ruin_arch` too |
| SN09 | The whole way | done | 9f8bb911 | 2026-12-21 | Every exit has one back; `--check` finds hidden items and Pokemon. |
| SN10 | Signposts | done | 5fb8bb87 | 2026-12-21 | 34 of them; the cave got its first. One new test |
| SN11 | More objects | done | f3f8af2f | 2026-12-21 | 142, drawn by `make_scenery_objects.py` into the images there were |
| SN12 | They are in the sceneries | done | dfae644f | 2026-12-21 | All 142, each at least once. Some flora grows in one map of its biome only |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, then `[Docs] SNNN done`, without attribution, on the branch `sceneries`. Never push.
- Look at the preview of every scene, also at `--scale 1`, before showing it.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| SN10 | The old `route_1` and `viridian_forest` have no signpost: the biomes' art is drawn in another style | Owner: if wanted |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-21 | SN12 | The 142 new objects are in the 15 scenes, each at least once. The owner likes the countryside, and wants flora that grows in one map only: each biome has some. No exit, spawn, warp, Pokemon, item or signpost was moved (compared with the committed maps). Both builds are clean. The owner's tests pass, and the maps and the game look good |
| 2026-12-21 | SN11 | 134 objects drawn and shown. The owner likes them, but for: dripping lava on `tree_ember` and `bush_ember`, trees with side branches in the countryside and the swamp (nine), no `tree_violet`. Now in the images, sheets and prefabs; the first 112 frames are the same pixel for pixel, and every collider was looked at. Both builds are clean. The owner's tests pass |
| 2026-12-21 | SN10 | The owner's tests pass and the sceneries are right. They want the signposts to say the place and its neighbours: done. Tests not run |
| 2026-12-21 | SN04–SN09 | Fourteen more sceneries. One commit for all five biomes: they lead to each other, and a warp to a missing scene stops the start. Every preview was looked at. Both builds are clean. The tests weren't run, nor was the game |
| 2026-12-21 | SN03 | The owner's tests pass, and the scene is right but for two things. Both are corrected; the rest of the look is agreed, so SN04 follows |
| 2026-12-21 | SN01, SN02 | Plan written. The assets checked, corrected and moved; the first scene painted and looked at in the preview. Both builds are clean. The tests weren't run, nor was the game |
