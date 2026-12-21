# Sceneries progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: the owner's walk through the sceneries

The owner runs `pokemon_rpg_tests.exe -ts=ShippedContent` and walks the way ([the sceneries](README.md#the-sceneries)). What they find is corrected in the
blueprints. After that: Pokemon that suit each biome, in place of the dummies.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| SN01 | The assets in their places | done | 669a56c3 | 2026-12-21 | Every file of `temp/` was compared with its copy before it was deleted |
| SN02 | The tools and one scene | done | ecfbf64a | 2026-12-21 | `swamp/route_1`, 30 x 18 tiles. Two new tests, three widened to every scene |
| SN03 | Feedback | done, tests pending | a9de832c | 2026-12-21 | Plants in groups; walls follow what is drawn. One new test |
| SN04 | Countryside | done, tests pending | 9f8bb911 | 2026-12-21 | Joined to the old `route_1`; the trader fox in the village |
| SN05 | Swamp | done, tests pending | 9f8bb911 | 2026-12-21 | `route_1` has its real exits; its mushroom ground is off the road |
| SN06 | Frozen | done, tests pending | 9f8bb911 | 2026-12-21 | The way over the lake is the ice itself |
| SN07 | Cave | done, tests pending | 9f8bb911 | 2026-12-21 | 36 tiles of solid rock, made. One walks through `mine_support`: only its posts block |
| SN08 | Volcano | done, tests pending | 9f8bb911 | 2026-12-21 | One walks through `ruin_arch` too |
| SN09 | The whole way | done, tests pending | 9f8bb911 | 2026-12-21 | Every exit has one back; `--check` finds hidden items and Pokemon. Not walked in the game |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, then `[Docs] SNNN done`, without attribution, on the branch `sceneries`. Never push.
- Look at the preview of every scene, also at `--scale 1`, before showing it.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| SN02 | The signposts say nothing | Owner: should they? One interaction file each |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-21 | SN04–SN09 | Fourteen more sceneries. One commit for all five biomes: they lead to each other, and a warp to a missing scene stops the start. Every preview was looked at. Both builds are clean. The tests weren't run, nor was the game |
| 2026-12-21 | SN03 | The owner's tests pass, and the scene is right but for two things. Both are corrected; the rest of the look is agreed, so SN04 follows |
| 2026-12-21 | SN01, SN02 | Plan written. The assets checked, corrected and moved; the first scene painted and looked at in the preview. Both builds are clean. The tests weren't run, nor was the game |
