// Tests for Boxes (engine/physics/Boxes.h): boxOf, spanOf and volumeOf.
#include <doctest/doctest.h>

#include <optional>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/Boxes.h"

namespace engine
{

TEST_SUITE("Boxes")
{
    TEST_CASE("boxOf is the collider at the entity's position")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id, 100.f, 50.f);
        const AABB expected = registry.add<CollisionComponent>(id, 2.f, -3.f, 20.f, 10.f).resolve(100.f, 50.f);

        const std::optional<AABB> box = Boxes::boxOf(registry, id);
        REQUIRE(box);
        CHECK(box->x == expected.x);
        CHECK(box->y == expected.y);
        CHECK(box->width == 20.f);
        CHECK(box->height == 10.f);
    }

    TEST_CASE("boxOf is none without a collider, and none without a position")
    {
        Registry registry;
        const EntityID point = registry.create();
        registry.add<PositionComponent>(point, 100.f, 50.f);
        CHECK_FALSE(Boxes::boxOf(registry, point));

        const EntityID nowhere = registry.create();
        registry.add<CollisionComponent>(nowhere, 0.f, 0.f, 20.f, 10.f);
        CHECK_FALSE(Boxes::boxOf(registry, nowhere));

        CHECK_FALSE(Boxes::boxOf(registry, NullEntity));
    }

    TEST_CASE("volumeOf puts the footprint where resolve does and the span from z + offsetZ up by sizeZ")
    {
        CollisionComponent box{2.f, -3.f, 20.f, 10.f};
        box.offsetZ = 4.f;
        box.sizeZ = 16.f;
        const Volume volume = Boxes::volumeOf(box, 100.f, 50.f, 8.f);
        CHECK(volume.footprint.x == box.resolve(100.f, 50.f).x);
        CHECK(volume.footprint.y == box.resolve(100.f, 50.f).y);
        CHECK(volume.footprint.width == 20.f);
        CHECK(volume.footprint.height == 10.f);
        CHECK(volume.span.bottom == 12.f);
        CHECK(volume.span.top == 28.f);
    }

    TEST_CASE("a collider without a height reaches every z, and no collider is an unbounded point")
    {
        const Volume tall = Boxes::volumeOf(CollisionComponent{0.f, 0.f, 20.f, 10.f}, 0.f, 0.f, 5.f);
        CHECK(tall.span.bottom == 5.f);
        CHECK(tall.span.top == kUnbounded);

        const Volume point = Boxes::volumeOf(nullptr, 7.f, 9.f, 3.f);
        CHECK(point.footprint.x == 7.f);
        CHECK(point.footprint.y == 9.f);
        CHECK(point.footprint.width == 0.f);
        CHECK(point.footprint.height == 0.f);
        CHECK(point.span.bottom == 3.f);
        CHECK(point.span.top == kUnbounded);
        CHECK(Boxes::spanOf(nullptr, 3.f).top == kUnbounded);
    }
}

} // namespace engine
