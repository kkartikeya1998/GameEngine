// Tests for SessionSpatial (pokemon_rpg/session/SessionSpatial.h): which entities the
// session indexes, at which box, and re-indexing after a move (S29, D39).
#include <doctest/doctest.h>

#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;

namespace
{
    constexpr float T = 64.f;

    std::vector<EntityID> found(const SpatialIndex &index, const AABB &box)
    {
        std::vector<EntityID> ids;
        index.query(box, [&ids](EntityID id)
        {
            ids.push_back(id);
            return false;
        });
        return ids;
    }
}

TEST_SUITE("SessionSpatial")
{
    TEST_CASE("boxOf: the collision box, a one-tile box for a world item without one, else none")
    {
        Registry registry;
        const EntityID solid = registry.create();
        registry.add<PositionComponent>(solid, 100.f, 200.f);
        registry.add<CollisionComponent>(solid, 0.f, 0.f, 20.f, 10.f);
        const EntityID item = registry.create();
        registry.add<PositionComponent>(item, 30.f, 40.f);
        registry.add<WorldItemComponent>(item, "potion", 1);
        const EntityID bare = registry.create();
        registry.add<PositionComponent>(bare, 1.f, 1.f);
        const EntityID noPos = registry.create();
        registry.add<CollisionComponent>(noPos);

        const auto box = SessionSpatial::boxOf(registry, solid, T);
        REQUIRE(box);
        CHECK(box->x == 90.f); // resolve: feet at the bottom centre
        CHECK(box->y == 190.f);
        const auto itemBox = SessionSpatial::boxOf(registry, item, T);
        REQUIRE(itemBox);
        CHECK(itemBox->x == 30.f);
        CHECK(itemBox->width == T);
        CHECK_FALSE(SessionSpatial::boxOf(registry, bare, T));
        CHECK_FALSE(SessionSpatial::boxOf(registry, noPos, T));
    }

    TEST_CASE("rebuild sizes the grid to the map and indexes only entities with a box")
    {
        Map map{6, 5, T};
        Registry registry;
        SpatialIndex index;
        const EntityID solid = registry.create();
        registry.add<PositionComponent>(solid, T * 1.5f, T * 2.f);
        registry.add<CollisionComponent>(solid, 0.f, 0.f, T, T);
        const EntityID bare = registry.create();
        registry.add<PositionComponent>(bare, T, T);

        SessionSpatial::rebuild(index, registry, map);
        CHECK(index.cols() == 6);
        CHECK(index.rows() == 5);
        CHECK(index.cellSize() == T);
        CHECK(index.size() == 1);
        CHECK(index.contains(solid));
        CHECK_FALSE(index.contains(bare));
    }

    TEST_CASE("rebuild drops entities destroyed since the last one")
    {
        Map map{4, 4, T};
        Registry registry;
        SpatialIndex index;
        const EntityID a = registry.create();
        registry.add<PositionComponent>(a, T, T);
        registry.add<CollisionComponent>(a, 0.f, 0.f, T, T);
        SessionSpatial::rebuild(index, registry, map);
        registry.destroy(a);
        SessionSpatial::rebuild(index, registry, map);
        CHECK(index.size() == 0);
    }

    TEST_CASE("reindex follows a move and drops an entity that lost its box")
    {
        Map map{8, 8, T};
        Registry registry;
        SpatialIndex index;
        const EntityID e = registry.create();
        registry.add<PositionComponent>(e, T * 0.5f, T);
        registry.add<CollisionComponent>(e, 0.f, 0.f, T / 2.f, T / 2.f);
        SessionSpatial::rebuild(index, registry, map);

        registry.get<PositionComponent>(e)->x = T * 6.5f;
        registry.get<PositionComponent>(e)->y = T * 7.f;
        SessionSpatial::reindex(index, registry, e, T);
        CHECK(found(index, AABB{0.f, 0.f, T - 1.f, T - 1.f}).empty());
        CHECK(found(index, AABB{6 * T + 1.f, 6 * T + 1.f, 10.f, 10.f}) == std::vector<EntityID>{e});

        registry.remove<CollisionComponent>(e);
        SessionSpatial::reindex(index, registry, e, T);
        CHECK_FALSE(index.contains(e));
    }
}

} // namespace pokemon_rpg
