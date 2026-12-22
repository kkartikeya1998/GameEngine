# Mover progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: MV01, tests first

Handover, 2026-12-22. The design is accepted (D239, D240) and nothing is built. MV01 adds five test cases and changes no source.

**Before the code**
1. Read MV01 and *Invariants* in [PLAN.md](PLAN.md).
2. `git status` is clean, on `physics`. Make the branch: `git switch -c mover`. Set MV01 to `in progress` below.
3. Build Debug and Release as the baseline. Both can run at once: `cmake --build build-debug -j 6` and `cmake --build build-release -j 6`.

**The cases.** They have been compiled in copies of the three files, without a warning, and passed against the library of `78daee9d`. They need no new include, helper or CMake entry.

| File in `games/pokemon_rpg/tests` | Goes before the case | Guards |
|---|---|---|
| `MovementSystemTests.cpp`, three cases | "a jumper whose feet are above a low box crosses it and lands on the far side" | MV03: x before y; both axes blocked; no catching at a seam |
| `MoveMotionSystemTests.cpp`, one | "a dasher no longer a combatant (a fallback: …) snaps back and stops" | MV02: the dash keeps its line |
| `SessionScheduleTests.cpp`, one | "one who is away sits out the whole schedule, …" | MV02 to MV04: the turns, and the re-indexing between them |

`MovementSystemTests.cpp`:

```cpp
    TEST_CASE("at a prop's outer corner x goes first: it takes the step along x, and y is blocked from there")
    {
        JumpWorld w;
        w.addBox(140.f, 64.f); // x 140..204, y 168..232
        auto &position = *w.registry.get<PositionComponent>(w.player);
        position = PositionComponent{131.5f, 167.5f}; // its box ends half a px short of the corner on both axes
        intentOf(w.registry, w.player).move = {1.f, 1.f}; // 1.18 px each
        MovementSystem::update(w.registry, w.player, w.navigation, w.jump, w.hover, JumpWorld::kStep);

        CHECK(position.x == doctest::Approx(131.5f + 100.f / 60.f * 0.70710678f));
        CHECK(position.y == 167.5f);
        CHECK(w.registry.get<VelocityComponent>(w.player)->vx > 0.f);
        CHECK(w.registry.get<VelocityComponent>(w.player)->vy == 0.f);
    }

    TEST_CASE("in an inner corner, a prop beside it and a wall tile below, it stands")
    {
        JumpWorld w;
        w.addBox(133.f, 64.f); // 1 px right of its box
        w.map.tile_at(1, 3).setTerrain(TerrainType::Wall); // y from 192 on
        w.map.tile_at(2, 3).setTerrain(TerrainType::Wall);
        auto &position = *w.registry.get<PositionComponent>(w.player);
        position = PositionComponent{124.f, 192.f};
        intentOf(w.registry, w.player).move = {1.f, 1.f};
        MovementSystem::update(w.registry, w.player, w.navigation, w.jump, w.hover, JumpWorld::kStep);

        CHECK(position.x == 124.f);
        CHECK(position.y == 192.f);
        CHECK(w.registry.get<MovementStateComponent>(w.player)->current == MovementState::Idle);
    }

    TEST_CASE("it slides along two props side by side without catching where they meet")
    {
        JumpWorld w;
        w.addBox(100.f, 40.f);  // x 100..140, y from 168 on
        w.addBox(140.f, 160.f); // x 140..300
        auto &position = *w.registry.get<PositionComponent>(w.player);
        position = PositionComponent{124.f, 167.5f};
        intentOf(w.registry, w.player).move = {1.f, 1.f};
        for (int i = 0; i < 60; ++i)
            MovementSystem::update(w.registry, w.player, w.navigation, w.jump, w.hover, JumpWorld::kStep);

        CHECK(position.x == doctest::Approx(124.f + 100.f * 0.70710678f)); // a second of it, none lost
        CHECK(position.y == 167.5f);
    }
```

`MoveMotionSystemTests.cpp`:

```cpp
    TEST_CASE("a diagonal dash at a wall stops on its line: it doesn't slide along it")
    {
        Fixture f;
        f.navigation.walls.push_back(AABB{150.f, -200.f, 50.f, 800.f});
        const float d = 0.70710678f;
        f.dash({d, d});

        float farthest = 0.f;
        for (int i = 0; i < 120 && f.dashing(); ++i)
        {
            MoveMotionSystem::update(f.registry, f.navigation, f.spatial, f.hits, kDt);
            CHECK(f.at().y == doctest::Approx(f.at().x)); // out and back
            farthest = std::max(farthest, f.at().x);
        }
        CHECK(farthest <= 142.f); // its box ends at the wall
        CHECK(farthest > 142.f - 8.f);
        CHECK(f.hits.empty());
        CHECK(f.at() == kOrigin);
    }
```

`SessionScheduleTests.cpp`:

```cpp
    TEST_CASE("of two who want the same place the first in the step gets it: the player, then the wanderers in order")
    {
        Fixture f;
        const float T = f.config.tileSize;
        // A 32 x 32 body that moves 30 px a step.
        const auto mover = [&f, T](float x)
        {
            const EntityID id = f.registry.create();
            f.registry.add<PositionComponent>(id, x, T * 2.f);
            f.registry.add<VelocityComponent>(id);
            f.registry.add<DirectionComponent>(id);
            f.registry.add<MovementStateComponent>(id);
            f.registry.add<CollisionComponent>(id, 0.f, 0.f, 32.f, 32.f);
            f.registry.add<ActorIntentComponent>(id);
            f.registry.add<FreeMovementComponent>(id, 30.f * 60.f, 1.f);
            return id;
        };
        const auto wander = [&f, T](EntityID id, float targetX)
        {
            auto &ai = f.registry.add<WanderAIComponent>(id);
            ai.state = CreatureState::Moving;
            ai.targetX = targetX;
            ai.targetY = T * 2.f;
        };
        const auto x = [&f](EntityID id) { return f.registry.get<PositionComponent>(id)->x; };
        // 40 px between their boxes: room for one step, not for two.
        const EntityID left = mover(100.f);
        const EntityID right = mover(172.f);
        wander(right, 20.f);

        SUBCASE("the player and a wanderer")
        {
            f.player = left;
            f.intent.move = {1.f, 0.f};
        }
        SUBCASE("two wanderers") { wander(left, 400.f); }
        f.step();

        const EntityID first = f.player == left ? left : right; // the pool's order: right wanders first
        CHECK(x(left) == doctest::Approx(first == left ? 130.f : 100.f));
        CHECK(x(right) == doctest::Approx(first == left ? 172.f : 142.f));
    }
```

**Watch out**
- One that fails is a finding: write it under *Discovered issues* and ask. MV01 fixes nothing.
- In `JumpWorld` a tile is 64 px and a step 1/60 s; in `SessionScheduleTests` a tile is `config.tileSize`, 128 px.
- `JumpWorld::addBox` always puts a box at y 168 to 232. So the cases move the player to the box, not the box to the player.
- Two wanderers move in the order they got their `WanderAIComponent`, not by id. That is why the right one goes first in the second subcase.
- The working copies end their lines in CRLF, and Git Bash's `sed -i` turns them into LF.
- A test's name mustn't have a `;`: the build refuses it.

**For the owner to run**
- `build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts=MovementSystem,MoveMotion,SessionSchedule`
- No smoke test: the game doesn't change.

**Docs**: none but this file.

**Done when** both builds have no new warnings. Commit `[Mover MV01] Tests for corners, the dash's line and turns`, then `[Docs] MV01 done, tests pending`, and write the handover for MV02 here in place of this one.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| MV01 | Tests first | todo | | | |
| MV02 | One question | todo | | | |
| MV03 | Slide ⚑ | todo | | | |
| MV04 | Knockback | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, `[Mover MVNN] <summary>`, then `[Docs] MVNN done`, without attribution, on the branch `mover`. Never push.
- A new file goes into the CMake source list; a header-only one goes into none.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | D86 says creatures have no height and can't be jumped over. All 70 forms have one, and a test has a jumper that clears a creature | A note at D86, with the owner's word on which is meant |
| Planning | `INavigationQuery::isPassable` promises to be false off the map, so asking `inBounds` as well is needless | None: harmless, and a test pins it |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-22 | Planning | The owner accepted the smaller design, with knockback. The plan, D239 and D240. The five cases of MV01 tried outside the repo: they pass against today's code. No code changed; the suites and the game not run |
| 2026-12-22 | Planning | The proposal ([README.md](README.md)): the sketch compared with today's `MovementSystem` outside the repo, no difference in 360,000 steps. No code changed |
