# Physics toolkit progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: PH02, the rules of who stops whom get names

Handover, 2026-12-22. PH01 is committed and both builds have no new warnings. **The owner hasn't run its tests or the game yet:**

```powershell
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe
build-debug\PokemonRPG.exe
```

Of the plan's smoke test: 1, 2, 3 and 7. If something fails, it comes before PH02.

**Before the code**
1. Read PH02 and *The code* in [PLAN.md](PLAN.md), and D237 (with D86 and D181).
2. `git status` is clean, on `physics`. Build Debug and Release as the baseline. Set PH02 to `in progress` below.

**The new code**
- `ecs/collision/BodyRules.h` and `.cpp` (into the game's `CMakeLists.txt`): `isMover`, `passEachOther`, `canStandOn`.
- `CollisionQuery::Support` and `supportUnder` in place of `floorUnder`: the entity and its top, without a depth.

**The places**

| Place | Becomes |
|---|---|
| `CollisionQuery.cpp`, the private `passEachOther` | `BodyRules::passEachOther`, moved as it is |
| `CollisionQuery.cpp`, `isAreaBlocked`'s last line | `BodyRules::isMover(registry, id)` |
| `CollisionQuery.cpp`, `floorUnder`'s check of solid and mover | `BodyRules::canStandOn` |
| `MovePath.cpp`, `firstObstacle` | `BodyRules::isMover`; its check for a `CombatantComponent` stays |
| `SessionNavigation::floorUnder` | Makes the `Floor` from `supportUnder`; the draw depth (`spriteDepth`, else the position's y) moves here |

**Watch out**
- `ThrownBallSystem::eachBody` goes on walking the elevations. Add the comment that the order decides which of two is hit.
- `supportUnder` keeps the strict `top > best so far`, from 0: the first of two equal tops wins, and the ground wins at 0.
- Without a support the depth is the default `Floor`'s, minus infinity.
- `PlayerCarryOver`'s `has<ElevationComponent>` asks whether to add one, not whether it is a mover. It stays.
- `CollisionQuery.cpp` may need neither `ElevationComponent.h`, `BattleQuery.h`, `SpriteDepth.h` nor `SpriteAssetComponent.h` afterwards.

**Tests**
- New: `BodyRulesTests.cpp`, listed in the tests' `CMakeLists.txt`.
- `CollisionQueryTests`: two cases call `floorUnder` ("floorUnder is the highest finite top..." and "a mover's top is no floor..."). They ask for the entity and its top. The two checks of the depth of a real support (the fence's sprite, the crate's y) move to `SessionNavigationTests`, with the ground's.
- The other files that name `floorUnder` are fakes of `INavigationQuery` and don't change.

**Done when** both builds have no new warnings, a search for `has<ElevationComponent>` finds only `BodyRules.cpp` and `PlayerCarryOver.cpp`, and `game-ecs.md` and `game-session.md` are right.
Commit `[Physics PH02] The rules of who stops whom get names`, then `[Docs] PH02 done, tests pending`, and write the handover for PH03 here.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| PH01 | One place for how high somebody is | done, tests pending | `2ec98c5c` | 2026-12-22 | No behaviour change. 4 new test cases |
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
| 2026-12-22 | PH01 | `ElevationQuery::zOf` and `CollisionQuery::bodyOf` in place of 15 of the 18 lookups; the other three stay, as planned. No existing test changed. Debug and Release build without new warnings; tests and game not run (owner) |
| 2026-12-22 | Planning | The analysis, then the plan, cut so that Mover can follow (owner). D234–D238. No code changed, nothing built, no tests run |
