# Sceneries progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: SN03, the owner's feedback on `swamp/route_1`

Wait for it. Then change the blueprint in `games/pokemon_rpg/scripts/sceneries/swamp.py`, paint, import and preview ([how](README.md#make-or-change-a-scenery)), and write what is agreed
into [PLAN.md](PLAN.md#agreed-look). No other scene before that.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| SN01 | The assets in their places | done | 669a56c3 | 2026-12-21 | Every file of `temp/` was compared with its copy before it was deleted |
| SN02 | The tools and one scene | done | ecfbf64a | 2026-12-21 | `swamp/route_1`, 30 x 18 tiles. Two new tests, three widened to every scene |
| SN03 | Feedback | done, tests pending | a9de832c | 2026-12-21 | Plants in groups; walls follow what is drawn. One new test |
| SN04 | Countryside | todo | | | |
| SN05 | Swamp | todo | | | |
| SN06 | Frozen | todo | | | |
| SN07 | Cave | todo | | | |
| SN08 | Volcano | todo | | | |
| SN09 | The whole way | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, then `[Docs] SNNN done`, without attribution, on the branch `sceneries`. Never push.
- Look at the preview of every scene, also at `--scale 1`, before showing it.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| SN01 | `mine_support` and `ruin_arch` look like gates but block over their whole width: an entity has one collider | SN07, SN08: decide whether one walks through |
| SN01 | The art has no inner corners for a rock wall, so a cave can't be cut into the rock yet | SN07 |
| SN02 | `swamp/route_1` leads to the old `route_1` and `viridian_forest`, one way only | SN04, SN05 |
| SN02 | The signposts say nothing | Owner: should they? One interaction file each |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-21 | SN03 | The owner's tests pass, and the scene is right but for two things. Both are corrected; the rest of the look is agreed, so SN04 follows |
| 2026-12-21 | SN01, SN02 | Plan written. The assets checked, corrected and moved; the first scene painted and looked at in the preview. Both builds are clean. The tests weren't run, nor was the game |
