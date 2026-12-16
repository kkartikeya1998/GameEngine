// Tests for MovementSystem (pokemon_rpg/ecs/movement/MovementSystem.h) against a fake
// INavigationQuery: what it asks the port, and the player/AI difference
// (a non-null input means the player; blocked AI keeps its velocity).
#include <doctest/doctest.h>

#include <vector>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/movement/MovementSystem.h"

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
    };

    constexpr float kDt = 0.5f;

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

TEST_SUITE("MovementSystem")
{
    TEST_CASE("an AI entity moves by velocity times dt on each free axis")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, 4.f, -2.f);

        MovementSystem::update(registry, id, nav, kDt);

        CHECK(registry.get<PositionComponent>(id)->x == doctest::Approx(12.f));
        CHECK(registry.get<PositionComponent>(id)->y == doctest::Approx(19.f));
    }

    TEST_CASE("isBlocked is asked with the moving entity as self")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, 4.f, -2.f);

        MovementSystem::update(registry, id, nav, kDt);

        REQUIRE(nav.blockedSelf.size() == 2);
        CHECK(nav.blockedSelf[0] == id);
        CHECK(nav.blockedSelf[1] == id);
    }

    TEST_CASE("a blocked AI entity stays put and keeps its velocity")
    {
        Registry registry;
        EntityID id = makeMover(registry, 4.f, -2.f);

        SUBCASE("blocked by an entity") { FakeNavigation nav; nav.blocked = true;
            MovementSystem::update(registry, id, nav, kDt); }
        SUBCASE("out of bounds") { FakeNavigation nav; nav.bounds = false;
            MovementSystem::update(registry, id, nav, kDt); }
        SUBCASE("impassable tiles") { FakeNavigation nav; nav.passable = false;
            MovementSystem::update(registry, id, nav, kDt); }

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

        MovementSystem::update(registry, id, nav, kDt);

        CHECK(nav.passableAsked.empty());
    }

    TEST_CASE("traversal comes from MovementCapabilityComponent, else walking")
    {
        Registry registry;
        FakeNavigation nav;
        EntityID id = makeMover(registry, 4.f, 0.f);

        SUBCASE("no capability")
        {
            MovementSystem::update(registry, id, nav, kDt);
            REQUIRE(nav.passableAsked.size() == 1);
            CHECK(nav.passableAsked[0] == Traversal::Walking);
        }
        SUBCASE("surf and fly")
        {
            registry.add<MovementCapabilityComponent>(id, Traversal::Surfing | Traversal::Flying);
            MovementSystem::update(registry, id, nav, kDt);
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

        MovementSystem::update(registry, id, nav, kDt, &input);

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

        MovementSystem::update(registry, id, nav, kDt, &input);

        CHECK(registry.get<PositionComponent>(id)->x == 10.f);
        CHECK(registry.get<VelocityComponent>(id)->vx == 0.f);
        CHECK(registry.get<MovementStateComponent>(id)->current == MovementState::Idle);
    }
}

} // namespace pokemon_rpg
