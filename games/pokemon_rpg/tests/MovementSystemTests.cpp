// Tests for MovementSystem (pokemon_rpg/ecs/movement/MovementSystem.h) against a fake
// INavigationQuery: what it asks the port, and one path for every mover, the
// player and the AI alike, moved by its ActorIntentComponent (docs/11_actor_state,
// M03a; a blocked axis is zeroed for everyone, D98). The jump (docs/10_height,
// H03) against the session's real navigation: boxes with and without a top,
// through CollisionQuery and the spatial index.
#include <doctest/doctest.h>

#include <optional>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/physics/Ballistics.h"
#include "engine/physics/SpatialIndex.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"
#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;
using engine::VelocityComponent;
using engine::Volume;

namespace
{
    // Answers every query with the configured flags and records what was asked.
    struct FakeNavigation final : INavigationQuery
    {
        bool bounds = true;
        bool passable = true;
        bool blocked = false;
        mutable std::vector<Traversal> passableAsked;
        mutable std::vector<EntityID> blockedSelf;

        bool inBounds(const AABB &) const override { return bounds; }
        bool isPassable(const AABB &, Traversal t) const override
        {
            passableAsked.push_back(t);
            return passable;
        }
        bool isBlocked(const Volume &, EntityID self) const override
        {
            blockedSelf.push_back(self);
            return blocked;
        }
        Floor floorUnder(const Volume &, EntityID) const override { return {}; }
    };

    constexpr float kDt = 0.5f;
    const VerticalMotion::Jump kNoJump{}; // for movers without an elevation
    const VerticalMotion::Hover kNoHover{}; // for movers that don't fly

    // A mover at (10, 20) with a 16 x 16 box, at `speed` px/s (sprint × 2),
    // asking to move along `move`.
    EntityID makeMover(Registry &registry, engine::Vec2f move, float speed = 1.f)
    {
        EntityID id = registry.create();
        registry.add<PositionComponent>(id, 10.f, 20.f);
        registry.add<VelocityComponent>(id);
        registry.add<DirectionComponent>(id);
        registry.add<MovementStateComponent>(id);
        registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 16.f);
        registry.add<FreeMovementComponent>(id, speed, 2.f);
        registry.add<ActorIntentComponent>(id).move = move;
        return id;
    }

    ActorIntentComponent &intentOf(Registry &registry, EntityID id) { return *registry.get<ActorIntentComponent>(id); }
}

// A 20 x 10 map of 64 px tiles, all ground, and the player: 100 px/s, a 16 x
// 8 footprint at its feet, an elevation, at (124, 200) (its box: x 116..132).
// A jump rises 64 px and lands after 0.5 s. Steps are 1/60 s.
struct JumpWorld
{
    static constexpr float kTile = 64.f;
    static constexpr float kStep = 1.f / 60.f;
    const VerticalMotion::Jump jump{engine::Ballistics::arcOf(64.f, 0.5f), 0.125f, 0.25f};
    // A flyer hovers 48 px up, easing at 6 /s, without a bob.
    const VerticalMotion::Hover hover{48.f, 8.f, 6.f, 0.f, 1.2f};

    Map map{20, 10, kTile};
    Registry registry;
    SpatialIndex index;
    SessionNavigation navigation{map, registry, index};
    EntityID player = spawnPlayer();

    EntityID spawnPlayer()
    {
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id, 124.f, 200.f);
        registry.add<VelocityComponent>(id);
        registry.add<DirectionComponent>(id);
        registry.add<MovementStateComponent>(id);
        registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 8.f);
        registry.add<FreeMovementComponent>(id, 100.f);
        registry.add<ActorIntentComponent>(id);
        registry.add<ElevationComponent>(id);
        return id;
    }

    // A solid box from x to x + width, y 168..232, `top` px tall (unbounded if 0).
    EntityID addBox(float x, float width, float top = 0.f)
    {
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id, x + width / 2.f, 232.f);
        auto &box = registry.add<CollisionComponent>(id, 0.f, 0.f, width, 64.f);
        if (top > 0.f)
            box.sizeZ = top;
        SessionSpatial::rebuild(index, registry, map);
        return id;
    }

    // `steps` steps walking right, jumping in the first if `jumpFirst`.
    void walk(int steps, bool jumpFirst = false)
    {
        for (int i = 0; i < steps; ++i)
        {
            auto &intent = *registry.get<ActorIntentComponent>(player);
            intent.move = {1.f, 0.f};
            intent.jump = jumpFirst && i == 0;
            MovementSystem::update(registry, player, navigation, jump, hover, kStep);
            intent.clearPresses(); // what ConsumeInputPresses does
        }
    }

    // `steps` steps standing, pressing jump in the first if `jumpFirst`.
    void stand(int steps, bool jumpFirst = false)
    {
        for (int i = 0; i < steps; ++i)
        {
            auto &intent = *registry.get<ActorIntentComponent>(player);
            intent.move = {0.f, 0.f};
            intent.jump = jumpFirst && i == 0;
            MovementSystem::update(registry, player, navigation, jump, hover, kStep);
            intent.clearPresses();
        }
    }

    // The player flies from now on (D110).
    void fly() { registry.add<LocomotionComponent>(player, Flying{}, LocomotionKinds{LocomotionKind::Flying}); }

    float x() const { return registry.get<PositionComponent>(player)->x; }
    const ElevationComponent &elevation() const { return *registry.get<ElevationComponent>(player); }
};

TEST_SUITE("MovementSystem")
{
    TEST_CASE("a mover moves by its intent times its speed on each free axis, and walks")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, {0.8f, -0.4f}, 10.f);

        MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt);

        CHECK(registry.get<VelocityComponent>(id)->vx == doctest::Approx(8.f));
        CHECK(registry.get<VelocityComponent>(id)->vy == doctest::Approx(-4.f));
        CHECK(registry.get<PositionComponent>(id)->x == doctest::Approx(14.f));
        CHECK(registry.get<PositionComponent>(id)->y == doctest::Approx(18.f));
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Walking);
    }

    TEST_CASE("a move longer than 1 is scaled down to 1 - sprint multiplies the speed and sprints")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, {3.f, 4.f}, 10.f); // length 5

        MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt);
        CHECK(registry.get<VelocityComponent>(id)->vx == doctest::Approx(6.f));
        CHECK(registry.get<VelocityComponent>(id)->vy == doctest::Approx(8.f));

        intentOf(registry, id).move = {1.f, 0.f};
        intentOf(registry, id).sprint = true;
        MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt);
        CHECK(registry.get<VelocityComponent>(id)->vx == doctest::Approx(20.f)); // the multiplier 2
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Sprinting);
    }

    TEST_CASE("no move: velocity 0 and idle")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, {0.f, 0.f}, 10.f);
        registry.get<VelocityComponent>(id)->vx = 5.f; // whatever it was: the intent decides
        registry.get<MovementStateComponent>(id)->current = MovementState::Walking;

        MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt);

        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
        CHECK(registry.get<PositionComponent>(id)->x == 10.f);
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Idle);
    }

    TEST_CASE("without an intent or a speed it does nothing")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID noIntent = makeMover(registry, {1.f, 0.f}, 10.f);
        registry.remove<ActorIntentComponent>(noIntent);
        EntityID noSpeed = makeMover(registry, {1.f, 0.f}, 10.f);
        registry.remove<FreeMovementComponent>(noSpeed);
        registry.get<VelocityComponent>(noSpeed)->vx = 3.f;

        MovementSystem::update(registry, noIntent, nav, kNoJump, kNoHover, kDt);
        MovementSystem::update(registry, noSpeed, nav, kNoJump, kNoHover, kDt);

        CHECK(registry.get<PositionComponent>(noIntent)->x == 10.f);
        CHECK(registry.get<PositionComponent>(noSpeed)->x == 10.f);
        CHECK(registry.get<VelocityComponent>(noSpeed)->vx == 3.f); // untouched
        CHECK(nav.blockedSelf.empty());
    }

    TEST_CASE("isBlocked is asked with the moving entity as self")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, {1.f, -1.f});

        MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt);

        REQUIRE(nav.blockedSelf.size() == 2);
        CHECK(nav.blockedSelf[0] == id);
        CHECK(nav.blockedSelf[1] == id);
    }

    TEST_CASE("a blocked mover stays put, loses its velocity on the blocked axis and goes idle (D98)")
    {
        Registry registry;
        EntityID id = makeMover(registry, {0.8f, -0.4f}, 10.f);
        registry.get<MovementStateComponent>(id)->current = MovementState::Walking;

        SUBCASE("blocked by an entity") { FakeNavigation nav; nav.blocked = true;
            MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt); }
        SUBCASE("out of bounds") { FakeNavigation nav; nav.bounds = false;
            MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt); }
        SUBCASE("impassable tiles") { FakeNavigation nav; nav.passable = false;
            MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt); }

        CHECK(registry.get<PositionComponent>(id)->x == 10.f);
        CHECK(registry.get<PositionComponent>(id)->y == 20.f);
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
        CHECK(registry.get<VelocityComponent>(id)->vy == 0.f);
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Idle);
        CHECK(intentOf(registry, id).move == engine::Vec2f{0.8f, -0.4f}); // the request isn't changed
    }

    TEST_CASE("a mover blocked on one axis keeps the other: against a wall it faces along it and walks")
    {
        // Its box starts at x 2 (resolve: x - width / 2): any step right leaves
        // the bounds, so x is refused and y is free.
        struct RightWall final : INavigationQuery
        {
            bool inBounds(const AABB &box) const override { return box.x <= 2.f; }
            bool isPassable(const AABB &, Traversal) const override { return true; }
            bool isBlocked(const Volume &, EntityID) const override { return false; }
            Floor floorUnder(const Volume &, EntityID) const override { return {}; }
        } nav;
        Registry registry;
        EntityID id = makeMover(registry, {0.6f, 0.8f}, 10.f);

        MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt);

        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
        CHECK(registry.get<VelocityComponent>(id)->vy == doctest::Approx(8.f));
        CHECK(registry.get<PositionComponent>(id)->x == 10.f);
        CHECK(registry.get<PositionComponent>(id)->y == doctest::Approx(24.f));
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Walking);
    }

    TEST_CASE("tiles are not queried for a box that is out of bounds")
    {
        Registry registry;
        FakeNavigation nav;
        nav.bounds = false;
        EntityID id = makeMover(registry, {1.f, -1.f});

        MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt);

        CHECK(nav.passableAsked.empty());
    }

    TEST_CASE("the tiles it may cross come from its locomotion profile (D109)")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, {1.f, 0.f});

        SUBCASE("no LocomotionComponent: on foot")
        {
            MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt);
            REQUIRE(nav.passableAsked.size() == 1);
            CHECK(nav.passableAsked[0] == Traversal::Walking);
        }
        SUBCASE("on foot")
        {
            registry.add<LocomotionComponent>(id);
            MovementSystem::update(registry, id, nav, kNoJump, kNoHover, kDt);
            REQUIRE(nav.passableAsked.size() == 1);
            CHECK(nav.passableAsked[0] == Traversal::Walking);
        }
    }

    TEST_CASE("a walker is blocked by a low box")
    {
        JumpWorld w;
        w.addBox(140.f, 16.f, 16.f); // a low fence: x 140..156, 16 px tall
        w.walk(60);
        CHECK(w.x() <= 132.f); // the box's right edge stops at 140
        CHECK(w.x() > 130.f);
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 0.f);
    }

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

    TEST_CASE("a jumper whose feet are above a low box crosses it and lands on the far side")
    {
        JumpWorld w;
        w.addBox(140.f, 16.f, 16.f);
        w.walk(1, true);
        CHECK(w.elevation().airborne());
        int steps = 1;
        while (!w.elevation().grounded() && steps < 40)
        {
            w.walk(1);
            ++steps;
        }
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 0.f);
        CHECK(steps >= 30); // 0.5 s, give or take the rounding of the step
        CHECK(steps <= 31);
        CHECK(w.x() - 8.f > 156.f); // its box is past the fence
    }

    TEST_CASE("coming down over a low box lands on its top, and walking off it falls to the ground")
    {
        JumpWorld w;
        w.addBox(140.f, 160.f, 16.f); // x 140..300: too deep to clear in one jump
        w.walk(1, true);
        w.walk(35); // 0.6 s
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 16.f);
        CHECK(w.elevation().floor.z == 16.f);
        CHECK(w.elevation().floor.depth == 232.f); // the box's position y: it has no sprite

        w.walk(90); // 2.1 s in all: x 334; off the top from x 308 on, and the fall takes 0.125 s
        CHECK(w.x() > 308.f);
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 0.f);
    }

    TEST_CASE("a jumper clears a creature with a height, and one that comes down on it doesn't stand there but walks out")
    {
        JumpWorld w;
        const EntityID narrow = w.addBox(140.f, 16.f, 40.f);
        w.registry.add<ElevationComponent>(narrow); // a mover
        w.walk(20);
        CHECK(w.x() <= 132.f); // on the ground it blocks
        w.registry.get<PositionComponent>(w.player)->x = 120.f;
        w.walk(1, true);
        w.walk(35);
        CHECK(w.x() - 8.f > 156.f); // over it

        JumpWorld v;
        const EntityID wide = v.addBox(140.f, 160.f, 40.f);
        v.registry.add<ElevationComponent>(wide);
        v.stand(6, true); // up, to above its top
        while (!v.elevation().grounded())
            v.walk(1);
        CHECK(v.elevation().z == 0.f); // on the ground, not on its back
        REQUIRE(v.x() + 8.f > 140.f); // inside its box
        REQUIRE(v.x() - 8.f < 300.f);
        const float landed = v.x();
        v.walk(10);
        CHECK(v.x() > landed); // and not stuck
    }

    TEST_CASE("a box without a height blocks at any z")
    {
        JumpWorld w;
        w.addBox(140.f, 16.f);
        for (int jump = 0; jump < 3; ++jump)
            w.walk(60, true);
        CHECK(w.x() <= 132.f);
    }

    TEST_CASE("one press jumps once: the press is used up by its take-off")
    {
        JumpWorld w;
        w.walk(1, true);
        int takeOffs = 1;
        bool wasAirborne = true;
        for (int i = 0; i < 120; ++i) // 2 s without another press
        {
            w.walk(1);
            if (w.elevation().airborne() && !wasAirborne)
                ++takeOffs;
            wasAirborne = w.elevation().airborne();
        }
        CHECK(takeOffs == 1);
        CHECK(w.elevation().grounded());
    }

    TEST_CASE("an entity without an elevation stays at z 0, and its press is ignored")
    {
        JumpWorld w;
        w.registry.remove<ElevationComponent>(w.player);
        w.addBox(140.f, 16.f, 16.f);
        w.walk(60, true);
        CHECK(w.x() <= 132.f);
    }

    TEST_CASE("without a move it still steps z: off a top it falls and lands")
    {
        JumpWorld w;
        auto &elevation = *w.registry.get<ElevationComponent>(w.player);
        elevation.z = 16.f; // on a top that isn't there: it falls
        MovementSystem::update(w.registry, w.player, w.navigation, w.jump, kNoHover, JumpWorld::kStep);
        CHECK(w.elevation().airborne());
        CHECK(w.elevation().z < 16.f);
        for (int i = 0; i < 60; ++i)
            MovementSystem::update(w.registry, w.player, w.navigation, w.jump, kNoHover, JumpWorld::kStep);
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 0.f);
    }

    TEST_CASE("a hurt mover stands: no walk, no take-off, idle (D105)")
    {
        JumpWorld w;
        w.registry.add<ActionComponent>(w.player, ActionComponent{Hurt{1.f}, std::nullopt});
        w.registry.get<VelocityComponent>(w.player)->vx = 50.f; // walking when it was hit
        w.registry.get<MovementStateComponent>(w.player)->current = MovementState::Walking;
        w.walk(1, true);
        CHECK(w.x() == 124.f);
        CHECK(w.registry.get<VelocityComponent>(w.player)->vx == 0.f);
        CHECK(w.registry.get<MovementStateComponent>(w.player)->current == MovementState::Idle);
        CHECK(w.elevation().grounded()); // the jump press is dropped
        CHECK(w.elevation().jumpBuffer == 0.f);
    }

    TEST_CASE("a mover hurt in the air keeps falling and lands, without steering (D105)")
    {
        JumpWorld w;
        w.walk(1, true); // takes off, moving right
        REQUIRE(w.elevation().airborne());
        w.registry.add<ActionComponent>(w.player, ActionComponent{Hurt{10.f}, std::nullopt});
        const float x = w.x();
        const float z = w.elevation().z;
        w.walk(1);
        CHECK(w.elevation().z != z); // the arc goes on
        CHECK(w.x() == x);
        for (int i = 0; i < 60 && w.elevation().airborne(); ++i)
            w.walk(1);
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 0.f);
        CHECK(w.x() == x);
    }

    TEST_CASE("a hurt mover goes where the hit pushes it, whatever it asks for, with velocity 0 and idle (D240)")
    {
        JumpWorld w;
        w.registry.add<ActionComponent>(w.player, ActionComponent{Hurt{10.f, {-240.f, 320.f}}, std::nullopt});
        w.walk(12, true); // 0.2 s, asking to go right and to jump
        CHECK(w.x() == doctest::Approx(124.f - 48.f));
        CHECK(w.registry.get<PositionComponent>(w.player)->y == doctest::Approx(200.f + 64.f));
        CHECK(w.registry.get<VelocityComponent>(w.player)->vx == 0.f); // it keeps its facing
        CHECK(w.registry.get<VelocityComponent>(w.player)->vy == 0.f);
        CHECK(w.registry.get<MovementStateComponent>(w.player)->current == MovementState::Idle);
        CHECK(w.elevation().grounded());
    }

    TEST_CASE("a push stops at a prop, and one at an angle slides along it")
    {
        JumpWorld w;
        w.addBox(140.f, 64.f); // 8 px right of its box, down to y 232
        w.registry.add<ActionComponent>(w.player, ActionComponent{Hurt{10.f, {320.f, 0.f}}, std::nullopt});
        const float step = 320.f / 60.f;
        w.stand(12);
        CHECK(w.x() == doctest::Approx(124.f + step)); // the next one would overlap
        CHECK(w.registry.get<PositionComponent>(w.player)->y == 200.f);

        w.registry.get<ActionComponent>(w.player)->state = Hurt{10.f, {320.f, 120.f}};
        w.stand(12);
        CHECK(w.x() == doctest::Approx(124.f + step));
        CHECK(w.registry.get<PositionComponent>(w.player)->y == doctest::Approx(200.f + 24.f));
        CHECK(w.registry.get<VelocityComponent>(w.player)->vy == 0.f);
    }

    TEST_CASE("nobody on foot is pushed into the water, a flyer is pushed over it")
    {
        JumpWorld w;
        w.map.tile_at(3, 2).setTerrain(TerrainType::Water); // x 192..256
        w.map.tile_at(3, 3).setTerrain(TerrainType::Water);
        w.registry.add<ActionComponent>(w.player, ActionComponent{Hurt{10.f, {320.f, 0.f}}, std::nullopt});
        SUBCASE("on foot")
        {
            w.stand(24);
            CHECK(w.x() <= 184.f); // its box ends at the water
            CHECK(w.x() > 184.f - 320.f / 60.f);
        }
        SUBCASE("in the air")
        {
            w.fly();
            w.stand(24);
            CHECK(w.x() == doctest::Approx(124.f + 128.f));
        }
    }

    TEST_CASE("a mover pushed in a jump goes on in its arc and lands where it was pushed")
    {
        JumpWorld w;
        w.stand(1, true);
        REQUIRE(w.elevation().airborne());
        w.registry.add<ActionComponent>(w.player, ActionComponent{Hurt{10.f, {60.f, 0.f}}, std::nullopt});
        int steps = 0;
        for (; steps < 60 && w.elevation().airborne(); ++steps)
            w.stand(1);
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 0.f);
        CHECK(steps > 20); // the whole of its 0.5 s
        CHECK(w.x() == doctest::Approx(124.f + static_cast<float>(steps)));
    }

    TEST_CASE("a jump press in the intent takes any mover off, the same as the player's")
    {
        JumpWorld w;
        w.registry.get<ActorIntentComponent>(w.player)->jump = true;
        MovementSystem::update(w.registry, w.player, w.navigation, w.jump, kNoHover, JumpWorld::kStep);
        CHECK(w.elevation().airborne());
        CHECK(w.elevation().z > 0.f);
        CHECK(w.elevation().jumpBuffer == 0.f); // used up by the take-off
    }

    TEST_CASE("a flyer rises to its hover height and holds it - a jump press does nothing (D111, D113)")
    {
        JumpWorld w;
        w.fly();
        w.stand(1, true);
        CHECK(w.elevation().hovering());
        CHECK(w.elevation().jumpBuffer == 0.f); // the press was dropped, not kept
        w.stand(179); // 3 s in all
        CHECK(w.elevation().z == doctest::Approx(48.f).epsilon(0.001));
        CHECK(w.registry.get<MovementStateComponent>(w.player)->current == MovementState::Idle);
        w.stand(1, true);
        CHECK(w.elevation().hovering());
    }

    TEST_CASE("a flyer passes over a low box, its height rising with the top (D112)")
    {
        JumpWorld w;
        w.addBox(140.f, 160.f, 16.f); // x 140..300, 16 px tall
        w.fly();
        w.stand(120); // up first: 48 px over the ground
        w.walk(60);   // 1 s at 100 px/s: x 224, over the box
        CHECK(w.x() > 200.f);
        CHECK(w.elevation().floor.z == 16.f);
        w.stand(120);
        CHECK(w.elevation().z == doctest::Approx(64.f).epsilon(0.001));
        CHECK(w.elevation().hovering());
    }

    TEST_CASE("a box without a height blocks a flyer at any height (D112)")
    {
        JumpWorld w;
        w.addBox(140.f, 16.f);
        w.fly();
        w.stand(120);
        w.walk(60);
        CHECK(w.x() <= 132.f);
    }

    TEST_CASE("a land request brings a flyer down - at touchdown it is on foot and grounded (D110)")
    {
        JumpWorld w;
        w.registry.add<LocomotionComponent>(w.player, Flying{}, LocomotionKinds{LocomotionKind::Flying});
        w.registry.get<LocomotionComponent>(w.player)->modes.add(LocomotionKind::OnFoot);
        w.stand(180);
        REQUIRE(w.elevation().z > 40.f);
        w.registry.get<ActorIntentComponent>(w.player)->locomotion = LocomotionKind::OnFoot;
        w.stand(1);
        CHECK(LocomotionRules::isLanding(w.registry.get<LocomotionComponent>(w.player)));
        w.stand(120);
        CHECK(std::holds_alternative<OnFoot>(w.registry.get<LocomotionComponent>(w.player)->mode));
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 0.f);
        w.stand(1, true); // on foot it jumps again
        CHECK(w.elevation().airborne());
    }

    TEST_CASE("a take-off request: only from the ground, then it rises (D110)")
    {
        JumpWorld w;
        w.registry.add<LocomotionComponent>(w.player, OnFoot{}, LocomotionKinds{LocomotionKind::OnFoot});
        w.registry.get<LocomotionComponent>(w.player)->modes.add(LocomotionKind::Flying);
        w.stand(1, true); // jumps on foot
        REQUIRE(w.elevation().airborne());
        w.registry.get<ActorIntentComponent>(w.player)->locomotion = LocomotionKind::Flying;
        w.stand(1); // mid-jump: refused
        CHECK(std::holds_alternative<OnFoot>(w.registry.get<LocomotionComponent>(w.player)->mode));
        w.stand(60); // landed
        REQUIRE(w.elevation().grounded());
        w.registry.get<ActorIntentComponent>(w.player)->locomotion = LocomotionKind::Flying;
        w.stand(1, true); // the jump press in the same step is dropped: it flies now
        CHECK(std::holds_alternative<Flying>(w.registry.get<LocomotionComponent>(w.player)->mode));
        CHECK(w.elevation().hovering());
        w.stand(180);
        CHECK(w.elevation().z == doctest::Approx(48.f).epsilon(0.001));
    }

    TEST_CASE("a mode request is ignored while hurt, and for a kind outside modes (D110)")
    {
        JumpWorld w;
        w.fly(); // may only fly
        w.stand(60);
        w.registry.get<ActorIntentComponent>(w.player)->locomotion = LocomotionKind::OnFoot;
        w.stand(1);
        CHECK_FALSE(LocomotionRules::isLanding(w.registry.get<LocomotionComponent>(w.player)));

        w.registry.get<LocomotionComponent>(w.player)->modes.add(LocomotionKind::OnFoot);
        w.registry.add<ActionComponent>(w.player, ActionComponent{Hurt{1.f}, std::nullopt});
        w.registry.get<ActorIntentComponent>(w.player)->locomotion = LocomotionKind::OnFoot;
        w.stand(1);
        CHECK_FALSE(LocomotionRules::isLanding(w.registry.get<LocomotionComponent>(w.player)));
        CHECK(w.elevation().hovering()); // hurt in the air, it hovers on
    }

    TEST_CASE("a landing over water is refused: a walker couldn't stand there (D110)")
    {
        JumpWorld w;
        w.map.tile_at(1, 3).setTerrain(TerrainType::Water); // under the player (x 116..132, y 192..200)
        w.map.tile_at(2, 3).setTerrain(TerrainType::Water);
        w.registry.add<LocomotionComponent>(w.player, Flying{}, LocomotionKinds{LocomotionKind::Flying});
        w.registry.get<LocomotionComponent>(w.player)->modes.add(LocomotionKind::OnFoot);
        w.stand(60);
        w.registry.get<ActorIntentComponent>(w.player)->locomotion = LocomotionKind::OnFoot;
        w.stand(1);
        CHECK_FALSE(LocomotionRules::isLanding(w.registry.get<LocomotionComponent>(w.player)));
        CHECK(w.elevation().hovering());
    }

    TEST_CASE("in a battle a flyer comes down to the battle height, and rises when it ends (D114)")
    {
        JumpWorld w;
        w.fly();
        w.stand(180);
        REQUIRE(w.elevation().z == doctest::Approx(48.f).epsilon(0.001));
        w.registry.add<CombatantComponent>(w.player); // the battle starts
        w.stand(18); // 0.3 s: 8 + 40·e^(−1.8) = 14.6 px
        CHECK(w.elevation().z < 16.f);
        w.stand(162);
        CHECK(w.elevation().z == doctest::Approx(8.f).epsilon(0.001));
        CHECK(w.elevation().hovering());
        w.registry.remove<CombatantComponent>(w.player); // it ends
        w.stand(180);
        CHECK(w.elevation().z == doctest::Approx(48.f).epsilon(0.001));
    }

    TEST_CASE("a flyer crosses water, a walker doesn't (D112)")
    {
        // The player's box (x 116..132, y 192..200) is in row 3; tiles x 3..4 of it are water.
        SUBCASE("a walker stops at the shore")
        {
            JumpWorld w;
            w.map.tile_at(3, 3).setTerrain(TerrainType::Water);
            w.map.tile_at(4, 3).setTerrain(TerrainType::Water);
            w.walk(60);
            // The box's right edge stops at the water's x 192; Map::isPassable lets a box touch a tile by 0.01 px.
            CHECK(w.x() < 184.5f);
            CHECK(w.x() > 180.f);
        }
        SUBCASE("a flyer crosses it")
        {
            JumpWorld w;
            w.map.tile_at(3, 3).setTerrain(TerrainType::Water);
            w.map.tile_at(4, 3).setTerrain(TerrainType::Water);
            w.fly();
            w.walk(90);
            CHECK(w.x() > 260.f); // its box over the water
        }
    }
}

} // namespace pokemon_rpg
