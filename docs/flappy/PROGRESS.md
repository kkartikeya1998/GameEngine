# Flappy progress

Read this first in every Flappy session, and update it last. Plan: [PLAN.md](PLAN.md).

## Next step

**Session 1** — engine blocker (optional tile sheet), build wiring and boundary checks, and the simulation with tests.

## Status

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| P0 | Plan | done | — | 2026-12-08 | Owner decisions F1–F4 |
| 1 | Engine blocker, wiring, simulation | todo | | | Split point after 1c |
| 2 | States, app, persistence, docs | todo | | | |

## Engine gaps found (document; fix only if a blocker, F2)

| Gap | Found in | Blocker? | Action |
|---|---|---|---|
| Tile sheet is mandatory (`Atlas` throws when it's missing) | Plan | yes | Fix in 1a |
| No engine RNG: `Random` lives in `game/core` | Plan | no | Flappy has its own copy; candidate for promotion |
| Launch-option parsing (`--assets`, `--log`) lives in `game/app` | Plan | no | Flappy has its own small parser; candidate |
| No coloured-shape component or render step | Plan | no | `ShapeComponent` + `ShapeRenderSystem` in Flappy; candidate |
| No collision query (overlap test) in the engine; only `AABB::intersects` | Plan | no | `CrashSystem` in Flappy |

## Session log

- 2026-12-08 — Planned. Branch `flappy` created from 768c2a6.
