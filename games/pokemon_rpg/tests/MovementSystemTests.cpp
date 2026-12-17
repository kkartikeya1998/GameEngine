// Tests for MovementSystem (pokemon_rpg/ecs/movement/MovementSystem.h) against a fake
// INavigationQuery: what it asks the port, and the player/AI difference
// (a non-null input means the player; blocked AI keeps its velocity). The jump
// (docs/height, H03) against the session's real navigation: boxes with and
// without a top, through CollisionQuery and the spatial index.
#include <doctest/doctest.h>

#include <vector>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::VelocityComponent;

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

    EntityID makeMover(Registry &registry, float vx, float vy)
    {
        EntityID id = registry.create();
        registry.add<PositionComponent>(id, 10.f, 20.f);
        registry.add<VelocityComponent>(id, vx, vy);
        registry.add<DirectionComponent>(id);
        registry.add<MovementStateComponent>(id);
        registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 16.f);
        return id;
    }

    EntityID makePlayer(Registry &registry)
    {
        EntityID id = makeMover(registry, 0.f, 0.f);
        registry.add<FreeMovementComponent>(id, 100.f);
        return id;
    }
}

// A 20 x 10 map of 64 px tiles, all ground, and the player: 100 px/s, a 16 x
// 8 footprint at its feet, an elevation, at (124, 200) (its box: x 116..132).
// A jump rises 64 px and lands after 0.5 s. Steps are 1/60 s.
struct JumpWorld
{
    static constexpr float kTile = 64.f;
    static constexpr float kStep = 1.f / 60.f;
    const VerticalMotion::Jump jump{VerticalMotion::arcOf(64.f, 0.5f), 0.125f, 0.25f};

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
            PlayerControlComponent input;
            input.move = {1.f, 0.f};
            input.jumpRequested = jumpFirst && i == 0;
            MovementSystem::update(registry, player, navigation, jump, kStep, &input);
        }
    }

    float x() const { return registry.get<PositionComponent>(player)->x; }
    const ElevationComponent &elevation() const { return *registry.get<ElevationComponent>(player); }
};

TEST_SUITE("MovementSystem")
{
    TEST_CASE("an AI entity moves by velocity times dt on each free axis")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, 4.f, -2.f);

        MovementSystem::update(registry, id, nav, kNoJump, kDt);

        CHECK(registry.get<PositionComponent>(id)->x == doctest::Approx(12.f));
        CHECK(registry.get<PositionComponent>(id)->y == doctest::Approx(19.f));
    }

    TEST_CASE("isBlocked is asked with the moving entity as self")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, 4.f, -2.f);

        MovementSystem::update(registry, id, nav, kNoJump, kDt);

        REQUIRE(nav.blockedSelf.size() == 2);
        CHECK(nav.blockedSelf[0] == id);
        CHECK(nav.blockedSelf[1] == id);
    }

    TEST_CASE("a blocked AI entity stays put and keeps its velocity")
    {
        Registry registry;
        EntityID id = makeMover(registry, 4.f, -2.f);

        SUBCASE("blocked by an entity") { FakeNavigation nav; nav.blocked = true;
            MovementSystem::update(registry, id, nav, kNoJump, kDt); }
        SUBCASE("out of bounds") { FakeNavigation nav; nav.bounds = false;
            MovementSystem::update(registry, id, nav, kNoJump, kDt); }
        SUBCASE("impassable tiles") { FakeNavigation nav; nav.passable = false;
            MovementSystem::update(registry, id, nav, kNoJump, kDt); }

        CHECK(registry.get<PositionComponent>(id)->x == 10.f);
        CHECK(registry.get<PositionComponent>(id)->y == 20.f);
        CHECK(registry.get<VelocityComponent>(id)->vx == 4.f);
        CHECK(registry.get<VelocityComponent>(id)->vy == -2.f);
    }

    TEST_CASE("tiles are not queried for a box that is out of bounds")
    {
        Registry registry;
        FakeNavigation nav;
        nav.bounds = false;
        EntityID id = makeMover(registry, 4.f, -2.f);

        MovementSystem::update(registry, id, nav, kNoJump, kDt);

        CHECK(nav.passableAsked.empty());
    }

    TEST_CASE("traversal comes from MovementCapabilityComponent, else walking")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, 4.f, 0.f);

        SUBCASE("no capability")
        {
            MovementSystem::update(registry, id, nav, kNoJump, kDt);
            REQUIRE(nav.passableAsked.size() == 1);
            CHECK(nav.passableAsked[0] == Traversal::Walking);
        }
        SUBCASE("surf and fly")
        {
            registry.add<MovementCapabilityComponent>(id, Traversal::Surfing | Traversal::Flying);
            MovementSystem::update(registry, id, nav, kNoJump, kDt);
            REQUIRE(nav.passableAsked.size() == 1);
            CHECK(nav.passableAsked[0] == (Traversal::Surfing | Traversal::Flying));
        }
    }

    TEST_CASE("with input the player moves at its speed and walks")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makePlayer(registry);
        PlayerControlComponent input;
        input.move = {1.f, 0.f};

        MovementSystem::update(registry, id, nav, kNoJump, kDt, &input);

        CHECK(registry.get<PositionComponent>(id)->x == doctest::Approx(60.f));
        CHECK(registry.get<VelocityComponent>(id)->vx == doctest::Approx(100.f));
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Walking);
    }

    TEST_CASE("a blocked player stays put, loses its velocity on that axis and goes idle")
    {
        Registry registry;
        FakeNavigation nav;
        nav.blocked = true;
        EntityID id = makePlayer(registry);
        registry.get<MovementStateComponent>(id)->current = MovementState::Walking;
        PlayerControlComponent input;
        input.move = {1.f, 0.f};

        MovementSystem::update(registry, id, nav, kNoJump, kDt, &input);

        CHECK(registry.get<PositionComponent>(id)->x == 10.f);
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Idle);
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

    TEST_CASE("the AI steps z too, but never takes off")
    {
        JumpWorld w;
        auto &elevation = *w.registry.get<ElevationComponent>(w.player);
        elevation.z = 16.f; // on a top that isn't there: it falls
        elevation.jumpBuffer = 1.f; // a kept press, which only the player's input takes off with
        MovementSystem::update(w.registry, w.player, w.navigation, w.jump, JumpWorld::kStep);
        CHECK(w.elevation().airborne());
        CHECK(w.elevation().z < 16.f);
        for (int i = 0; i < 60; ++i)
            MovementSystem::update(w.registry, w.player, w.navigation, w.jump, JumpWorld::kStep);
        CHECK(w.elevation().grounded());
        CHECK(w.elevation().z == 0.f);
    }
}

} // namespace pokemon_rpg
