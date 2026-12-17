# Height progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Review of the first draft: [REVIEW.md](REVIEW.md) ·
Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D79–D88, accepted 2026-12-17).
Before this: the [restructure](../restructure/PROGRESS.md) (R01–R19), finished.

## Next step

**H03** (elevation). H05 (the jump clip) also needs H03. Still open before H06: the low fence's art and which other props get a height.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → HNNa/HNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| H01 | Volumes: the collider's third size, `Volume`, the queries take it ⚑ | done | 63655c6 | 2026-12-17 | `JsonReader::numbers`; `CollisionComponent::offsetZ`/`sizeZ`; `world/Volume.h`; `CollisionQuery::volumeOf`/`spanOf`; `isBlocked(const Volume &, …)`; no behaviour change |
| H02 | Clip offsets in `AnimationSet` (engine); the importer fixes every clip's pivot ⚑ | done | b239d3f | 2026-12-17 | `Clip::offset`/`frameOffsets`/`offsetOf`; `SpriteFrameComponent::offset`; GameplayRenderer and the bar's frame-top fallback add it; the importer writes each clip's `offset`; the 10 sets regenerated |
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
| H02 | Every clip's feet (row 0, frame 0) are at its frame's centre in x, in all 10 sets (every frame width is even), so every written offset is `[0, dy]`. The x part is still computed and would be written | none |
| H02 | The other direction rows don't all agree with row 0. Attack (blastoise, charizard, charmeleon, squirtle; the other six agree): the shadow centre moves by up to 1 px in x and 2 px in y between rows. Hurt (all 10): by up to 3 px in x and 6 px in y (Blastoise; 2 and 4 for most), the recoil away from the facing drawn into each row. A clip `offset` is the same for every direction, so these remain (at most 6 image px, 12 world px) | owner (per-direction offsets, if it shows) |
| H02 | The art moves the feet within a clip: Attack's lunge is drawn into its frames (row 0: Squirtle's shadow goes 19 px forward, Charizard's 22, Politoed's 20), while Tackle's dash moves the body a tile as well. Hurt's second frame steps back 1 px, Faint slides up to 4 px in x, Walk bobs up to 4 px (Bulbasaur), Idle by 1 px (Blastoise, Politoed). `frameOffsets` could cancel the lunge, but it is the same in every direction and the lunge isn't | H08 or owner |
| H02 | `Sleep-Anim.png` has one row (facing down) in every set, but the importer writes it as `rows8`: facing any other way reads rows below the image. Nothing plays `sleep` today | owner |
| H01 | The error "width and height must be > 0" is still used for 2D sizes that aren't footprints (`AnimationSet` frames, `game.json` bar and marker sizes, the scene's map size). Correct there; only the collider says "width and depth" now | none |

## Session log

Newest first. One entry per session.

| Date | Step | Summary |
|---|---|---|
| 2026-12-17 | H02 | Owner: tests pass. Marked done |
| 2026-12-17 | H02 | Engine: `AnimationSet::Clip` gets `offset` (`[dx, dy]`, image px, +y down) and `frameOffsets` (one per frame or none; a wrong count is "needs one offset per frame (N), has M"), `offsetOf(frame)` (clamped like the rest); a copy keeps both (and can't give its own: unknown key). `SpriteFrameComponent::offset` (0 for sheets), written by `AnimationSystem` and by the `sprite` spawn for the initial frame. Game: `GameplayRenderer` draws at the position + offset × render scale (depth and debug box stay at the position); `HealthBarRenderer::anchorHeight`'s frame-top fallback is (height − offset.y) × scale. `import_pokemon.py`: `feet()` reads each clip's `-Shadow.png` white pixel (first frame, facing down), and each clip gets the `offset` that puts its feet on Idle's, written only when not `[0, 0]`; `--check` covers it. The 10 sets regenerated (all x 0; e.g. Squirtle attack `[0, 21]`, hurt `[0, 14]`, sleep `[0, -4]`; Charizard attack `[0, 21]`; Politoed walk `[0, -4]`). Measured every direction row and frame: four issues logged. Tests: AnimationSet +3, AnimationSystem +1, EngineComponents (one extended), HealthBar +1, GameplayRenderer +2 (fixture `clip_offsets/`). FORMAT clip rows, notes and §5.1; engine-assets, engine-ecs, engine-render, game-state-ui notes; the assets *Pokemon folders* issue closed. Debug and Release clean, boundary and layer checks pass. Tests pending (owner) |
| 2026-12-17 | H01 | Owner: tests pass. Marked done |
| 2026-12-17 | H01 | Owner accepted D79–D88 as recommended; branch `height` from `feedback-fixes` (`e33beda`). Engine: `JsonReader::numbers(key, min, max[, default])` (generic, "expected 2 or 3 numbers"); `ColliderDef`/`CollisionComponent` get `offsetZ` (0) and `sizeZ` (+inf), from the third number of `offset`/`size`, scaled like the rest; the check reports a height ≤ 0, and the footprint message is now "width and depth must be > 0" (one engine test expectation follows). Game: `world/Volume.h` (`kUnbounded`, `ZSpan`, `Volume` with an explicit constructor from an `AABB`); `CollisionQuery::volumeOf`/`spanOf`; `INavigationQuery::isBlocked`, `SessionNavigation` and `CollisionQuery::isAreaBlocked` take a `Volume`; MovementSystem, FreeSpot and MoveMotionSystem pass volumes at z = 0 (MoveMotion keeps its box arithmetic). Tests: `VolumeTests.cpp` (new, 4), CollisionQuery +4, EngineComponents +2 (and one extended), JsonReader +1; five test doubles and two callers take `Volume`. FORMAT §7 collider notes; game-ecs, game-session, game-world, engine-ecs, engine-assets notes. Debug and Release clean, boundary and layer checks pass. Tests pending (owner) |
