// Tests for FreeSpot (pokemon_rpg/ecs/movement/FreeSpot.h, E09): the nearest place an
// entity whose box overlaps something can stand instead, against a fake
// INavigationQuery with one solid box and a wall column of impassable ground.
#include <doctest/doctest.h>

#include <optional>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/movement/FreeSpot.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/world/INavigationQuery.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;
using engine::Volume;
using engine::ZSpan;

namespace
{
    // A solid box at x 100–120, y 0–60 blocks; a box above y 0 or left of x 0 is
    // out of bounds; with `wallLeft`, a box reaching left of x 80 is impassable
    // unless the traversal includes Flying.
    struct FakeNavigation final : INavigationQuery
    {
        AABB solid{100.f, 0.f, 20.f, 60.f};
        ZSpan span; // of the solid box: no top
        bool wallLeft = false;

        bool inBounds(const AABB &box) const override { return box.x >= 0.f && box.y >= 0.f; }
        bool isPassable(const AABB &box, Traversal traversal) const override
        {
            return !wallLeft || box.x >= 80.f || any(traversal & Traversal::Flying);
        }
        bool isBlocked(const Volume &volume, EntityID) const override { return volume.intersects(Volume{solid, span}); }
        Floor floorUnder(const Volume &, EntityID) const override { return {}; }
    };

    // A 20 x 10 box whose bottom centre is the position (resolve centres the box
    // on x and puts its bottom at y; the offset moves it from there).
    const CollisionComponent kCollider{0.f, 0.f, 20.f, 10.f};
}

TEST_SUITE("FreeSpot")
{
    TEST_CASE("a free position is kept")
    {
        const FakeNavigation navigation;
        const auto spot = FreeSpot::nearest(navigation, kCollider, {85.f, 20.f}, EntityID{}, Traversal::Walking, 32.f);
        REQUIRE(spot.has_value());
        CHECK(*spot == Vec2f{85.f, 20.f}); // the box ends at x 95, before the solid
    }

    TEST_CASE("an overlapping box moves the shortest way out, in whole pixels")
    {
        const FakeNavigation navigation;
        // The box spans x 93–113, y 30–40. Out of the solid: 13 px left, 27 px
        // right, 30 px down; up would leave the map.
        const auto spot = FreeSpot::nearest(navigation, kCollider, {103.f, 40.f}, EntityID{}, Traversal::Walking, 32.f);
        REQUIRE(spot.has_value());
        CHECK(*spot == Vec2f{90.f, 40.f}); // box 80–100 touches the solid's edge: free
    }

    TEST_CASE("the ground counts: the spot must be passable for the entity's traversal")
    {
        FakeNavigation navigation;
        navigation.wallLeft = true;
        // The box at x 90 spans 80–100: passable, so the way out stays the same.
        CHECK(FreeSpot::nearest(navigation, kCollider, {103.f, 40.f}, EntityID{}, Traversal::Walking, 32.f) ==
              std::optional<Vec2f>{Vec2f{90.f, 40.f}});
        // At x 88 the box spans 78–98: clear of the solid, but over the wall;
        // 2 px right it is free.
        CHECK(FreeSpot::nearest(navigation, kCollider, {88.f, 40.f}, EntityID{}, Traversal::Walking, 32.f) ==
              std::optional<Vec2f>{Vec2f{90.f, 40.f}});
        // A flier may stand over the wall: it stays.
        CHECK(FreeSpot::nearest(navigation, kCollider, {88.f, 40.f}, EntityID{}, Traversal::Flying, 32.f) ==
              std::optional<Vec2f>{Vec2f{88.f, 40.f}});
    }

    TEST_CASE("a box over a low top is free, one lower than the top isn't")
    {
        FakeNavigation navigation;
        navigation.span = {0.f, 30.f};
        CHECK(FreeSpot::nearest(navigation, kCollider, {103.f, 40.f}, EntityID{}, Traversal::Walking, 32.f, 30.f) ==
              std::optional<Vec2f>{Vec2f{103.f, 40.f}});
        CHECK(FreeSpot::nearest(navigation, kCollider, {103.f, 40.f}, EntityID{}, Traversal::Walking, 32.f, 20.f) ==
              std::optional<Vec2f>{Vec2f{90.f, 40.f}});
    }

    TEST_CASE("nothing within the distance gives none")
    {
        const FakeNavigation navigation;
        CHECK_FALSE(FreeSpot::nearest(navigation, kCollider, {110.f, 30.f}, EntityID{}, Traversal::Walking, 4.f));
    }

    TEST_CASE("settle moves the entity out of the overlap, and leaves a free one where it is")
    {
        const FakeNavigation navigation;
        Registry registry;
        const EntityID stuck = registry.create();
        registry.add<PositionComponent>(stuck, 103.f, 40.f);
        registry.add<CollisionComponent>(stuck, kCollider);
        CHECK(FreeSpot::settle(registry, stuck, navigation, 32.f));
        CHECK(registry.get<PositionComponent>(stuck)->x == 90.f);
        CHECK(registry.get<PositionComponent>(stuck)->y == 40.f);

        const EntityID free = registry.create();
        registry.add<PositionComponent>(free, 50.f, 40.f);
        registry.add<CollisionComponent>(free, kCollider);
        CHECK_FALSE(FreeSpot::settle(registry, free, navigation, 32.f));
        CHECK(registry.get<PositionComponent>(free)->x == 50.f);

        const EntityID boxless = registry.create();
        registry.add<PositionComponent>(boxless, 103.f, 40.f);
        CHECK_FALSE(FreeSpot::settle(registry, boxless, navigation, 32.f));
    }

    TEST_CASE("settle crosses the tiles of the entity's locomotion profile: on foot, walking")
    {
        FakeNavigation navigation;
        navigation.wallLeft = true;
        Registry registry;
        const EntityID walker = registry.create();
        registry.add<PositionComponent>(walker, 88.f, 40.f);
        registry.add<CollisionComponent>(walker, kCollider);
        CHECK(FreeSpot::settle(registry, walker, navigation, 32.f)); // no LocomotionComponent: on foot
        CHECK(registry.get<PositionComponent>(walker)->x == 90.f);

        registry.get<PositionComponent>(walker)->x = 88.f;
        registry.add<LocomotionComponent>(walker); // OnFoot
        CHECK(FreeSpot::settle(registry, walker, navigation, 32.f));
        CHECK(registry.get<PositionComponent>(walker)->x == 90.f);
    }

    TEST_CASE("settle lets a flyer stay over tiles only a flyer may cross")
    {
        FakeNavigation navigation;
        navigation.wallLeft = true;
        Registry registry;
        const EntityID flier = registry.create();
        registry.add<PositionComponent>(flier, 88.f, 40.f);
        registry.add<CollisionComponent>(flier, kCollider);
        registry.add<LocomotionComponent>(flier, Flying{}, LocomotionKinds{LocomotionKind::Flying});
        CHECK_FALSE(FreeSpot::settle(registry, flier, navigation, 32.f)); // free for a flier
        CHECK(registry.get<PositionComponent>(flier)->x == 88.f);
    }
}

} // namespace pokemon_rpg
