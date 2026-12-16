# Height progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Review of the first draft: [REVIEW.md](REVIEW.md) ·
Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D79–D88, accepted 2026-12-17).
Before this: the [restructure](../restructure/PROGRESS.md) (R01–R19), finished.

## Next step

**H02** (clip offsets, engine and importer). H03 (elevation) could also start: both depend only on H01. Still open before H06: the low fence's art and which other props get a height.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → HNNa/HNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| H01 | Volumes: the collider's third size, `Volume`, the queries take it ⚑ | done | 63655c6 | 2026-12-17 | `JsonReader::numbers`; `CollisionComponent::offsetZ`/`sizeZ`; `world/Volume.h`; `CollisionQuery::volumeOf`/`spanOf`; `isBlocked(const Volume &, …)`; no behaviour change |
| H02 | Clip offsets in `AnimationSet` (engine); the importer fixes every clip's pivot ⚑ | todo | | | |
| H03 | Elevation: `ElevationComponent`, `VerticalMotion`, z in `MovementSystem`, the floor, the player's take-off | todo | | | |
| H04 | Draw at `y − z`; the depth rule; the shadow; bars and markers follow ⚑ | todo | | | |
| H05 | The jump clip: the importer's Hop, driven clips (engine) ⚑ | todo | | | |
| H06 | Content: a low fence on route_1; the height check in ShippedContent | todo | | | needs the owner's art |
| H07 | The AI's hop gets a real z | todo | | | |
| H08 | Battle: the dash's `reach` and `windup`; the dodge ⚑ | todo | | | |
| H09 | Docs refresh, smoke test | todo | | | |

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| H01 | The error "width and height must be > 0" is still used for 2D sizes that aren't footprints (`AnimationSet` frames, `game.json` bar and marker sizes, the scene's map size). Correct there; only the collider says "width and depth" now | none |

## Session log

Newest first. One entry per session.

| Date | Step | Summary |
|---|---|---|
| 2026-12-17 | H01 | Owner: tests pass. Marked done |
| 2026-12-17 | H01 | Owner accepted D79–D88 as recommended; branch `height` from `feedback-fixes` (`e33beda`). Engine: `JsonReader::numbers(key, min, max[, default])` (generic, "expected 2 or 3 numbers"); `ColliderDef`/`CollisionComponent` get `offsetZ` (0) and `sizeZ` (+inf), from the third number of `offset`/`size`, scaled like the rest; the check reports a height ≤ 0, and the footprint message is now "width and depth must be > 0" (one engine test expectation follows). Game: `world/Volume.h` (`kUnbounded`, `ZSpan`, `Volume` with an explicit constructor from an `AABB`); `CollisionQuery::volumeOf`/`spanOf`; `INavigationQuery::isBlocked`, `SessionNavigation` and `CollisionQuery::isAreaBlocked` take a `Volume`; MovementSystem, FreeSpot and MoveMotionSystem pass volumes at z = 0 (MoveMotion keeps its box arithmetic). Tests: `VolumeTests.cpp` (new, 4), CollisionQuery +4, EngineComponents +2 (and one extended), JsonReader +1; five test doubles and two callers take `Volume`. FORMAT §7 collider notes; game-ecs, game-session, game-world, engine-ecs, engine-assets notes. Debug and Release clean, boundary and layer checks pass. Tests pending (owner) |
