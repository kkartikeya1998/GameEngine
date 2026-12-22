# Physics toolkit progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: PH01, one place for how high somebody is

Handover, 2026-12-22. No code has changed yet. The branch `physics` exists, from `main` at `251a7e60`, and holds only these documents.

**Before the code**
1. Read PH01 and *The code* in [PLAN.md](PLAN.md), and D235.
2. `git status` is clean, on `physics`. Build Debug and Release as the baseline.
3. Set PH01 to `in progress` below. Point the table in the skill `rpg-engine-dev` (§1, "No plan runs") at this plan; the skill isn't in git.

**The new code**
- `ecs/movement/ElevationQuery.h`: `ElevationQuery::zOf(registry, id)`, inline as `BattleQuery` is, so it has no source file.
- `ecs/collision/CollisionQuery.h`: `bodyOf(registry, id)`, an `optional<Volume>`. None without a `PositionComponent`; without a collider a point that reaches every height, as `volumeOf` gives for a null collider.

**The 18 places** (search for `elevation->z : `)

| Place | Becomes |
|---|---|
| `CollisionQuery.cpp` (`elevationOf`), `MoveMotionSystem.cpp` and `WaveSystem.cpp` (`zOf`), `FloatingTextSystem.cpp` (`heightOf`) | The private helper goes, its callers use `ElevationQuery::zOf` |
| `BattleAISystem.cpp` (`isWayClear`), `ConeSystem.cpp`, `ProjectileSystem.cpp`, `CatchEffect.cpp`, `Presence.cpp`, `MoveHitBoxRenderer.cpp`, `AreaHits.h`, `CastWindup.h`, `HeadHeight.h` | `ElevationQuery::zOf` |
| `ThrownBallSystem.cpp` (`bodyOf`), `OneShotEffect.cpp` (`bodyMiddle`) | `CollisionQuery::bodyOf` |
| `MovementSystem.cpp`, `GameplayRenderer.cpp` (twice) | **Stay:** they use the rest of the component too |

Then `BattleAISystem.cpp`'s `boxOf` becomes the footprint of `bodyOf`: the same box, also for one without a collider or a position.

**Watch out**
- `ThrownBallSystem::eachBody` goes on walking `ElevationComponent`, `PositionComponent` and `CollisionComponent`. Another walk could change which of two Pokemon is hit.
- `has<ElevationComponent>` as "is a Pokemon" isn't touched here: that is PH02.
- `MovementAnimationSystem`, `CreatureAISystem`, `ActorRules`, `BattleStage`, `ShadowRenderer` and `MoveEffectSystem` read other parts of the elevation, and stay.
- Drop the `ElevationComponent.h` include where nothing else needs it.

**Tests**
- New: `ElevationQueryTests.cpp` (with and without an elevation), listed in the tests' `CMakeLists.txt`. `bodyOf` in `CollisionQueryTests.cpp`: at a height, without a collider, without a position.
- All others pass without a change. If one needs a change, something behaves differently: stop and look.
- For the owner to run, from PowerShell, all suites and then the game:
  ```powershell
  build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe
  build-debug\PokemonRPG.exe
  ```
  Of the plan's smoke test: 1, 2, 3 and 7.

**Done when** both builds have no new warnings, a search for `elevation->z : ` finds only the three that stay, and `game-ecs.md` names the two functions.
Commit `[Physics PH01] One place for how high somebody is`, then `[Docs] PH01 done, tests pending`, and write the handover for PH02 here.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| PH01 | One place for how high somebody is | todo | | | |
| PH02 | The rules of who stops whom get names | todo | | | |
| PH03 | `engine/physics`: volumes and boxes ⚑ | todo | | | |
| PH04 | Sweeps and shapes ⚑ | todo | | | |
| PH05 | One place for arcs ⚑ | todo | | | |
| PH06 | The spatial grid ⚑ | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, `[Physics PHNN] <summary>`, then `[Docs] PHNN done`, without attribution, on the branch `physics`. Never push.
- A new file goes into the CMake source list; a moved one leaves its old list.
- Move first, then change: a moved file stays recognisable in the diff.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | "On the map, on passable tiles, in nobody's way" is asked in four places (`MovementSystem` twice, `MoveMotionSystem::isFree`, `FreeSpot`) | Mover, after this plan |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-22 | Planning | The analysis, then the plan, cut so that Mover can follow (owner). D234–D238. No code changed, nothing built, no tests run |
