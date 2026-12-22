# Mover plan

Status: **not started** (accepted 2026-12-22). Progress: [PROGRESS.md](PROGRESS.md). Why, the API and what was compared: [README.md](README.md). Decisions: D239, D240 in
[DECISIONS.md](../02_refactor/DECISIONS.md). Branch: `mover`, from `physics`. Commits: `[Mover MVNN] <summary>`. ⚑ marks a public API change of the engine.
The general step rules (definition of done, sizes) are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).

## Goal

1. **One place says whether a step is free,** for walking, the dash and `FreeSpot`.
2. **The engine has the way a body slides:** `Slide::move`, x and then y, without knowing any rule.
3. **A hit can push its target.** It uses the walk that exists, so walls, water, a battle's edge and falling hold for it too.

**Unchanged by MV01 to MV03:** every result, to the bit. MV04 changes play only for moves that name a `knockback`.

**Not in this plan:** sweeping to the exact contact, an engine query for bodies (design C), damage from a wall, a push upwards, pushes from anything but a move's hit.

## Invariants

1. **The order of the schedule stays,** and each mover is re-indexed before the next one moves (D39, D96).
2. **`Slide` knows only two `Vec2f` and a function.** No registry, entity, index, height or `dt`. It writes nothing.
3. **`INavigationQuery` stays as it is,** and so do its ten test fakes.
4. **x before y.** An axis is taken whole or not at all.
5. **The dash doesn't slide.** It stops on its line, or its unchecked way back would no longer be the way it came.
6. **A push turns nobody.** `VelocityComponent` stays 0 while hurt: `DirectionSystem` faces along it.

## Steps

### MV01: Tests first `[S]`

- Five cases for what the next steps could break and no test covers: a prop's outer corner, an inner corner, the seam of two props, a diagonal dash at a wall, two movers for one place.
- No source changes. They must pass against today's code; one that fails is a finding, not something to fix here.
- The cases are in [PROGRESS.md](PROGRESS.md), ready to paste.
- No behaviour change.

### MV02: One question `[S]`

- `StepRules::isFree` in `ecs/movement/StepRules.h` and `.cpp`, both forms, as in [README §4](README.md#rpg-ecsmovementsteprulesh).
- Users: `MovementSystem` (x and y), `MoveMotionSystem` (its private `isFree` goes), `FreeSpot` (its private `isFree` calls the second form).
- The order is bounds, tiles, bodies. Walking asks the bodies first today; the answer is the same, as none of the three changes anything. Bounds stay first: a test checks that no tile is asked for off the map.
- `MovementSystem::changeMode` keeps its own `isPassable`: it asks about landing, not about a step.
- Tests: `StepRulesTests`: each of the three can refuse; a mover overlapped at the start lets out in the first form and blocks in the second. The others pass unchanged.
- Docs: `game-ecs.md`, the sequence diagram in `engine-physics.md`.
- No behaviour change.

### MV03: Slide ⚑ `[S]`

- `engine/physics/Slide.h`, header only, the code in [README §4](README.md#engine-enginephysicsslideh). `MovementSystem` uses it for x and y, as in [README §5 A](README.md#a-walking), still without the push.
- `moved` becomes "a velocity is left after the slide", which is the same as today.
- **The comparison:** a copy of the old loop beside the new one in a program outside the repo, random scenes, places compared exactly. Swap the axes once to see that it notices.
- Tests: `SlideTests` in `engine_tests`, the cases of [README §8](README.md#8-tests-and-acceptance). `MovementSystemTests` passes unchanged.
- Docs: `engine-physics.md` (type, diagram, tests), `game-ecs.md`, ARCHITECTURE.md §3.3, the skill (`engine/physics` slides too).
- No behaviour change.

### MV04: Knockback `[M]`

- **Content:** `"knockback"` in a move, in tiles, ≥ 0, 0 if left out. `MoveMetadata::read` and `validate`.
- **State:** `Hurt::push`, world px/s, 0 by default. `ActorAction::hurt(action, seconds, push = {})`, and `ActorAction::pushOf(action)` to read it: 0 for anybody who isn't hurt.
- **Start:** `BattleDirector::hurt` gets the hit. Push = the direction from the attacker's middle to the target's × `knockback · tileSize / hurtTime`. Both places are read before a cut-short dash goes back to its origin. No push without an attacker's position, or if both are at one point.
- **Each step:** `MovementSystem` slides by the push while `moveLocked`. Velocity stays 0, the gait Idle.
- **Limit:** `SessionContent::checkKnockback`: no push faster than 480 px/s, which is 8 px a step, the side of the narrowest body. At `hurtTime` 0.2 that is 0.75 tiles. It needs `hurtTime` from the manifest, so it can't be the move's own check.
- Tests: open ground (64 px for half a tile in 0.2 s, give or take a step); a wall; along a wall; water; a battle's edge; in the air; facing kept; a second hit replaces it; a faint and "No effect" push nobody; the end of the battle ends it; the limit at load; the schedule: pushed in its own turn and indexed there.
- Docs: FORMAT.md (Move, `hurtTime`), `game-battle.md`, `game-ecs.md`, `game-domain.md`, ARCHITECTURE.md §5.3 and §9.
- Try it with Tackle at 0.25. The owner decides the values, and which other moves get one.
- Behaviour change: only for moves with a `knockback`.

### Order

MV01 → MV02 → MV03 → MV04.

## Risks

- **A hurt Pokemon turns round** if the push is written into its velocity (invariant 6). The test of its facing shows it.
- **A push that never ends.** `Hurt` runs down only while the battle is Fighting or SendOut. The end of a battle interrupts it (D104), and the test says so.
- **A fighter is pushed over somebody outside the battle.** They pass each other (D181), so that is right.
- **The player is pushed onto a warp, or past the flee distance** (6 tiles). Allowed, as walking there is (D240).
- **Swapped `from` and `to`** in the function handed to `Slide`: one who came down on a Pokemon would be stuck. `MovementSystemTests` has that case.

## Smoke test

Run `build-debug\PokemonRPG.exe`:

1. (Every step) Walk, sprint and jump against trees, fences and the map's edge, also diagonally and into corners. Slide along a row of fences.
2. (MV02, MV03) Fight with Tackle, also diagonally at somebody behind a tree. Let a flyer pass over a fence and over water.
3. (MV04) Tackle a wild Pokemon in the open, against a tree, at the water's edge and while it jumps. Let it tackle you. It is pushed away, keeps facing you, and can act as soon as before.
4. (MV04) In a trainer's field, tackle somebody at the edge: they stay inside.
5. `game.log`: no `ERROR` or `FATAL`.
