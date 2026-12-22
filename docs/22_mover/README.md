# Mover: a small function, not a body mover

Status: **accepted** (owner, 2026-12-22), nothing is built yet. It replaces the outline in [docs/21_physics/PLAN.md](../21_physics/PLAN.md#next-mover) and §4 of its
[README](../21_physics/README.md). Checked against the source at `78daee9d`.

| Document | Role |
|---|---|
| This file | Why, the designs compared, the API |
| [PLAN.md](PLAN.md) | Steps MV01–MV04 |
| [PROGRESS.md](PROGRESS.md) | Status of each step, the next one's handover, session log |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D239, D240 (shared log) |

## 1. Summary

**Don't build `BodyMover`. Build a function of about 20 lines, and let knockback go through the walk that exists.**

1. **The engine gets `Slide::move`:** try the x step, then the y step, and keep each one that is free. The caller hands in "is it free there?" as a
   function. It knows no registry, entity, index, height or rule.
2. **The RPG gets one `StepRules::isFree`** for that question, which is written out four times today. `INavigationQuery`, `BodyRules` and
   `SessionNavigation` stay as they are.
3. **Knockback is a velocity in `Hurt`.** `MovementSystem` moves a hurt Pokemon by it in place of its intent. Walls, water, a battle's edge, falling, the
   order of the schedule and the index then work without new code.
4. **The dash keeps its own loop.** It shares the question, not the way of moving: it must stop on its line, and a slide would leave it.

`BodyPolicy`, `RpgBodyPolicy`, `MoveResult::under` and an engine-side `Support` are dropped.

**Evidence.** I compiled the sketch in §4 outside the repo and ran it beside the real `MovementSystem`: 60 random scenes, 10 movers each, with walls, water,
props, jumps, flyers and fighters. In 360,000 mover steps, 116,246 of them blocked, place, velocity, height and gait were identical to the bit. With the two
axes swapped on purpose, 55,279 steps differed, so the comparison does notice a mistake.

## 2. What is wrong with the present proposal

The proposal: `BodyMover::move(registry, index, id, delta, policy) -> {blockedX, blockedY, under}`, with a policy of five questions.

| # | Problem | Why it matters |
|---|---|---|
| 1 | **It assumes walking and dashing move alike.** Walking tries x, then y. The dash goes along a line in sub-steps and stops at the first thing | A dash through `move` would slide along a wall, off its aim. Its way back runs straight to its origin, unchecked, because the way out was free; after a slide it wouldn't be |
| 2 | **The policy can't be plugged in where it is needed.** `RpgBodyPolicy` is in `session`, `MovementSystem` in `ecs`, and `ecs` may not include `session` | With a concept, `MovementSystem` would become a template over its policy, or need a virtual wrapper around it. `INavigationQuery` already solves this (D25) |
| 3 | **The policy mixes three jobs:** the ground (`mayBeAt`), who stops whom (`passEachOther`, `isMover`) and what can be stood on (`canStandOn`, `zOf`) | Each has its own user. One that only slides must still answer all five |
| 4 | **`mayBeAt(footprint, self)` lacks the traversal.** What a Pokemon may cross depends on its locomotion | The policy would look it up again for each test. `MovementSystem` knows it already |
| 5 | **`under` is asked at the wrong moment, and is half an answer** | Only the vertical step needs it, once, after x and y. The dash never does: its z waits. The RPG also needs the draw depth, so it would ask again |
| 6 | **It would write the registry and the index** | Two owners for "where is it". The session re-indexes with `SessionSpatial::boxOf`, which knows about items without a collider; the engine doesn't |

**The single questions**

| Question | Answer |
|---|---|
| `Registry`, or an explicit body? | Neither. The algorithm needs a place, a displacement and a yes or no |
| `mayBeAt` apart from the filter between bodies? | Yes, and it is: `inBounds`/`isPassable` and `isStepBlocked`. Both stay in the RPG |
| Is `isMover` necessary? | As a rule, yes: who comes down on a Pokemon must be able to walk out of it (`CollisionQuery::isAreaBlocked`). As an engine question, no |
| `canStandOn` in Mover? | No. It belongs to the vertical step (`floorUnder`, then `VerticalMotion`) |
| `zOf` in the interface? | No. `CollisionQuery` builds the other body's `Volume` with its z (D235); the engine never sees the other body |
| Apply the move, or return it? | Return it. The caller writes its own components |
| The index: pass it in, or hide it behind an interface? | Neither. The caller's function uses it, as `SessionNavigation` does today |

## 3. The designs compared

| | A: `BodyMover` + `BodyPolicy` | **B: `Slide::move` + a function** | C: B, and the engine also finds the blocker |
|---|---|---|---|
| The engine knows | Registry, index, entities, five rules | `Vec2f` | Registry, index, colliders, a filter |
| Moves out of the RPG | Most of `CollisionQuery`, `SessionNavigation` | The x-then-y loop | `isAreaBlocked`'s loop too |
| Fits the layers | Only with a template or a wrapper | Yes | Yes |
| The ten test fakes of `INavigationQuery` | Rewritten | Unchanged | Unchanged |
| A second game writes | A policy | Its own "is it free?" | A filter, and its tiles |
| Risk | Medium: the path of every creature | Low | Medium |
| Useful for Flappy | No | No | No |

**I recommend B.** C is a sound next step if a second game with solid bodies comes: `isAreaBlocked` would become an engine query with a filter
`(EntityID other, bool overlapsAlready) -> bool`. Today it would only move a 15-line loop away from its rules.

A fourth way, sweeping to the exact contact, would close the gap of up to one step in front of a wall. It changes where everybody stops, so it is no
extraction. Left out.

**An honest weak spot of B:** the engine gains little code, and only the RPG uses it. I still put it there: it depends on nothing but `Vec2f`, it can be
tested without a game, and the next game gets the axis order and the wall sliding for free. If that isn't enough for you, the same function can live in
`ecs/movement`, and nothing else in this proposal changes.

### Who owns what

```mermaid
flowchart TB
    subgraph RPG["pokemon_rpg"]
        SCH["session: SessionSchedule<br/>order, re-indexing"]
        NAV["session: SessionNavigation<br/>tiles, battle edge, bodies"]
        MS["ecs: MovementSystem<br/>intent or push, facing, z"]
        MM["ecs: MoveMotionSystem<br/>the dash's own loop"]
        FS["ecs: FreeSpot"]
        SR["ecs: StepRules::isFree (new)"]
        PORT["world: INavigationQuery"]
    end
    subgraph ENG["engine/physics"]
        SL["Slide::move (new)"]
        SW["Sweep, Boxes, SpatialIndex"]
    end
    SCH --> MS
    SCH --> MM
    MS --> SL
    MS --> SR
    MM --> SR
    MM --> SW
    FS --> SR
    SR --> PORT
    NAV -. implements .-> PORT
    NAV --> SW
```

| The engine answers | The RPG answers |
|---|---|
| Which axes of this step can be taken, and where does it end? | Is this place free for this Pokemon? |
| Do these boxes overlap, and when do they meet? | Who is solid for whom? Who may leave an overlap? |
| Who is near this box? | What can be stood on, and how is it drawn? When does it jump, fall, land? |
| | In which order do they move, and when is the index updated? |

## 4. The API

### Engine: `engine/physics/Slide.h`

```cpp
namespace engine::Slide
{
struct Result
{
    Vec2f at;              // where it ends
    bool blockedX = false; // it asked to move along x and couldn't
    bool blockedY = false;
};

// One step from `from` by `delta`: along x, then along y from where that ended. An axis is taken
// whole or not at all. isFree(from, to) says whether the step between them is allowed; it isn't
// asked for an axis without a way. Nothing is swept: a step longer than the body can skip what is thin.
template <std::predicate<Vec2f, Vec2f> IsFree>
Result move(Vec2f from, Vec2f delta, IsFree &&isFree)
{
    Result result{from};
    const auto tryStep = [&](Vec2f step)
    {
        const Vec2f to{result.at.x + step.x, result.at.y + step.y};
        if (!isFree(result.at, to))
            return false;
        result.at = to;
        return true;
    };
    if (delta.x != 0.f)
        result.blockedX = !tryStep({delta.x, 0.f});
    if (delta.y != 0.f)
        result.blockedY = !tryStep({0.f, delta.y});
    return result;
}
}
```

`isFree` gets `from` too, because "it overlaps this one already, let it out" depends on where it comes from. A one-way platform would need it as well.

**What the result leaves out**

| Left out | Why |
|---|---|
| Requested displacement | The caller has just passed it |
| Actual displacement | `at - from` |
| Who blocked it, contact point, normal | Nobody would read them. The dash finds its target itself, before it asks what blocks. If a wall slam ever does damage, the flags are enough |
| Support | A question of the vertical step, asked once at `at` |

### RPG: `ecs/movement/StepRules.h`

```cpp
namespace StepRules
{
    // Whether `self` may go from `from` to `to`: on the map, on tiles `modes` cross, in nobody's way.
    bool isFree(const INavigationQuery &navigation, const engine::Volume &from, const engine::Volume &to,
                engine::EntityID self, Traversal modes);
    // Whether it may be put at `at`: as above, but an overlap counts, whoever it is with.
    bool isFree(const INavigationQuery &navigation, const engine::Volume &at, engine::EntityID self, Traversal modes);
}
```

The first is for walking (x and y) and the dash, the second for `FreeSpot`. The tiles are asked before the bodies, as the dash does; walking does it the
other way round today, with the same answer, since neither changes anything.

### Recommendations, one by one

| Recommendation | Solves | Why at this layer | Adds | Now or later |
|---|---|---|---|---|
| `Slide::move` | The x-then-y loop, written inside `MovementSystem` | It is arithmetic on two numbers | One header | Now, or in `ecs` (see §3) |
| `StepRules::isFree` | Four copies of one rule | It names the traversal and the RPG's port | One small file | Now |
| `Hurt::push` | Knockback | What a hit does is the RPG's | One field, one content key | With knockback |
| An engine body query (C) | A second game writing `isAreaBlocked` again | Boxes and the index are the engine's | A filter interface | Later, with that game |
| Sweeping to the contact | The gap in front of a wall | `Sweep` is the engine's | Changes every stop | Later, if somebody sees the gap |

## 5. In use

### A. Walking

The middle of `MovementSystem::update`. What comes before (constraints, take-off) and after (`floorUnder`, `VerticalMotion`) stays.

```cpp
const Vec2f walk{move.x * speed, move.y * speed};
const Vec2f moving = constraints.moveLocked ? pushOf(registry, id) : walk; // walk is 0 while hurt
const auto isFree = [&](Vec2f from, Vec2f to)
{
    return StepRules::isFree(navigation, Boxes::volumeOf(collision, from.x, from.y, z),
                             Boxes::volumeOf(collision, to.x, to.y, z), id, profile.passable);
};
const Slide::Result step = Slide::move({position->x, position->y}, {moving.x * dt, moving.y * dt}, isFree);
position->x = step.at.x;
position->y = step.at.y;
velocity->vx = step.blockedX ? 0.f : walk.x; // faces along the free axis (D98); a push turns nobody
velocity->vy = step.blockedY ? 0.f : walk.y;
const bool moved = velocity->vx != 0.f || velocity->vy != 0.f;
```

### B. Dashing

`MoveMotionSystem::advanceOut` keeps its loop: sub-steps of at most half the body's smaller side, then `firstContact`, then "is it free?". Only its private
`isFree` goes, for `StepRules::isFree`. Who is hit, the reach and the way back don't change.

### C. Knockback

```cpp
struct Hurt
{
    float left = 0.f;
    engine::Vec2f push{0.f, 0.f}; // world px/s, away from the hit while it lasts; 0: it stands
};
```

- **Start:** `BattleDirector::hurt` sets it from the move's `knockback`: `direction * distance / hurtTime`, from the attacker's middle to the target's
  (`MoveMotionSystem::directionTo`, taken before a cut-short dash is put back at its origin).
- **Each step:** `MovementSystem` moves it, as above, in the target's own turn. The player is pushed in `PlayerMovement`, an opponent in `AIMovement`, and
  each is re-indexed there.
- **End:** with the `Hurt`. A new hit replaces it (D106), and the end of the battle ends it (`interrupt`, D104).

In the sketch, half a tile (64 px over 0.2 s) moved exactly 64 px in 12 steps, stopped short of a prop on x while y went on, and kept falling when the
target was in the air. The velocity stayed 0, so it keeps facing its attacker.

D101 expected a knockback "motion with its own collision". It needs neither: D105 made a hurt Pokemon go on through `MovementSystem`, so the collision is there.

### D. A platformer, one day

```cpp
const Ballistics::Fall fall = Ballistics::step({-pos.y, -vel.vy}, gravity, maxFall, dt);
const Slide::Result step = Slide::move({pos.x, pos.y}, {vel.vx * dt, -fall.height - pos.y}, isFree);
const bool landed = step.blockedY && fall.speed <= 0.f;
```

It works without a word about Pokemon, with one limit: a landing stops up to one step above the ground. That game would want the exact contact from `Sweep`,
and that is the time to add it.

## 6. How a step is resolved

| Case | What happens | Against today |
|---|---|---|
| X, then y | y is tried from where x ended | Same |
| Diagonal | Two steps, each whole or nothing. The length is set by the caller, not here | Same |
| Wall sliding | The blocked axis is dropped, the other goes on | Same |
| Convex corner, hit exactly | x wins if x alone is free. The order is fixed, so it is repeatable | Same |
| Inside corner | Both blocked, it stands | Same |
| Several obstacles | One is enough to block. Which one doesn't matter, as only yes or no is asked | Same |
| Equal times | Can't happen: no times. In the dash the lower id wins, as now | Same |
| Fast movement | Not swept, see below | Same |
| Overlapping a Pokemon at the start | It may walk out, or further in (`isStepBlocked`) | Same |
| Overlapping a prop at the start | It can't move until `FreeSpot` puts it elsewhere | Same |
| No displacement on an axis | Not asked, not blocked | Same |
| Tiny displacement | Handled like any other. No threshold | Same |
| Tolerance | None. Boxes that only touch don't overlap (`AABB::intersects`). The dash keeps its 0.01 px slack | Same |

**Tunnelling.** A step can skip an obstacle only if it is longer than the body and the obstacle together along that axis.

| | World px per step |
|---|---|
| The player walking / sprinting | 4.3 / 6.4 |
| Knockback of half a tile in 0.2 s | 5.3 |
| Narrowest Pokemon (Starly, 8 px deep) and narrowest prop (`rock_05`, 5 px) together | 13 |
| Tackle, before its sub-steps | 30 |

So walking and a normal knockback are safe without sub-steps. Rule: a step stays at or below 8 px, the narrowest body's side. For knockback that means at
most 0.75 tiles in 0.2 s, checked when the content loads. A stronger one would call `Slide::move` several times per step; I'd add that only then.

## 7. Schedule and index

Nothing in `SessionSchedule` changes, neither a system nor its place:

`SpatialIndex` (rebuild) → `PlayerIntent` → `PlayerMovement`, re-index → `Swarm` → `CreatureAI` → `BattleAI` → `KeepClear` → `AIMovement`, re-index after
each → `BattleCommands` → `MoveMotion` (the dash re-indexes itself) → … → `BattleResolve`

| Guarantee | Kept by |
|---|---|
| One entity per call, in the game's order | `Slide::move` has no list of bodies and no `dt` |
| Later ones see where earlier ones went | `playerMovement` and `aiMovement` still re-index after each mover |
| No `physics.step()` | There is no object that could have one |
| The game owns the index | The engine function never sees it |
| Falling is the game's | `VerticalMotion` runs after the slide, as now |
| No hidden writes | It returns a value; it has no registry to write to |

A hit lands in `BattleResolve`, after all movement. So a push starts in the next step, in the target's own turn, and no second pass of movement is needed.

## 8. Tests and acceptance

**`SlideTests`, in `engine_tests`, with a function in place of a world:** a free diagonal; x blocked, y goes on, and the reverse; both blocked; y is tried
from where x ended; a corner where only the order decides; an axis without a way isn't asked; `from` and `to` are the right ones.

| Asked for | Exists | New |
|---|---|---|
| Against walls, sliding | `MovementSystemTests`: "a blocked mover stays put…", "…blocked on one axis keeps the other" | |
| Diagonals, corners | | A corner of a prop, and between two props, in a real `SessionNavigation` |
| Dash doesn't tunnel | `MoveMotionSystemTests`: "a fast dash can't pass through a thin collider" | A diagonal dash at a wall stops on its line and doesn't slide |
| Knockback | | Open ground; wall; along a wall; water; a battle's edge; in the air; facing kept; hit again; battle ends |
| Several obstacles | `CollisionQueryTests`: random scenes against a brute-force scan | |
| Heights | "a jumper … crosses it", "a box with a top blocks only the volumes its span overlaps" | |
| Passing through each other | `BodyRulesTests`, `CollisionQueryTests` (D181) | A pushed fighter and an outsider |
| Props against Pokemon | "a mover's top is no support, and one overlapped already doesn't block the way out" | |
| One after the other | `SessionScheduleTests`: the index holds the moved player, and creature | Two movers for one gap: the first gets it, the second is stopped by its new place |

**Accepted when**

1. Before knockback, every existing test passes unchanged, and the comparison from §1, old loop against new, finds no difference.
2. Without a `knockback` key in the content, the game plays as before.
3. `Slide.h` includes only `engine/math` and the standard library, and `check_engine_boundary` passes.
4. `SlideTests` links the engine alone and names no entity, component or tile.
5. `StepRules::isFree` is the only place that joins the map's questions with the question about bodies.
6. The order of the schedule is unchanged (`SessionScheduleTests`).

## 9. Migration

Four steps, each playable, each its own commit. The details are in [PLAN.md](PLAN.md).

| Step | Content | Behaviour |
|---|---|---|
| **MV01** Tests first `[S]` | The new cases for corners, the dash's line and two movers for one gap, against today's code | None |
| **MV02** One question `[S]` | `StepRules::isFree`; `MovementSystem`, `MoveMotionSystem` and `FreeSpot` use it | None |
| **MV03** Slide ⚑ `[S]` | `Slide::move` and `SlideTests`; `MovementSystem` uses it. The comparison runs once more, against the real change | None |
| **MV04** Knockback `[M]` | `Hurt::push`, the `knockback` key of a move, its check at load, tests, FORMAT.md | New feature, off until a move names it |

MV01 to MV03 are worth having without MV04. If you never want knockback, I'd do MV01 and MV02 and leave `Slide` out: with walking as its only use, it would
only move a loop.

## 10. Trade-offs and decisions

**What B costs**

- A second game with solid bodies writes its own "is it free?". Design C is ready for that day.
- Walking still stops up to one step (6.4 px at a sprint) short of a wall, as today.
- `Slide::move` can't tell that a step is too long. Its comment says so, and the content check guards the one new source of speed.
- D238 moved `SpatialIndex` into the engine because Mover would need it. This Mover doesn't. The index does no harm there, so I'd leave it.

**Decisions**

The owner accepted 1 to 3. For 4 to 6 my recommendation stands until they say otherwise (D240).

| # | Question | I recommend |
|---|---|---|
| 1 | Design B in place of `BodyMover`? | Yes |
| 2 | `Slide` in the engine, or in the RPG until a second game needs it? | The engine, if knockback comes |
| 3 | Knockback at all, and is it set per move or once for all? (Amends D101) | Per move, `"knockback"` in tiles, 0 if left out. Tackle at about 0.25 to try it |
| 4 | Does one that is pushed at a wall slide along it, or stop? | Slide: the same call, and it looks natural |
| 5 | May a push take the player onto a warp or a touch trigger, or past the flee distance? | Yes, as walking can. Each push is short |
| 6 | Even speed, or fast at first and then slower? | Even first. It is one line to change once you have seen it |

**Where documents and code disagree**

- D86 says creatures have no height, so nobody jumps over one. All 70 forms have one now, and `MovementSystemTests` has a jumper that clears a creature. The code is right.
- The README of the physics plan has walking and the dash share "one test". They share the question only (§2, 1).
- `INavigationQuery::isPassable` promises to be false off the map, so `inBounds` is asked twice. Harmless; a test pins the order. Not part of this.
