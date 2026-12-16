// Tests for CollisionSystem::isAreaBlocked (pokemon_rpg/ecs/collision/CollisionSystem.h)
// over the spatial index: it must give the brute-force answer (S29, D39).
#include <doctest/doctest.h>

#include <random>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/collision/CollisionSystem.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::NullEntity;
using engine::PositionComponent;
using engine::Registry;

namespace
{
    constexpr float T = 64.f;

    // The pre-S29 scan: every solid Position + Collision entity but self.
    bool bruteForceBlocked(const Registry &registry, const AABB &box, EntityID self)
    {
        bool blocked = false;
        registry.each<CollisionComponent, PositionComponent>(
            [&](EntityID id, const CollisionComponent &c, const PositionComponent &p)
        {
            if (id != self && c.solid && box.intersects(c.resolve(p.x, p.y)))
                blocked = true;
        });
        return blocked;
    }

    struct Scene
    {
        Map map{20, 15, T};
        Registry registry;
        SpatialIndex index;
        std::vector<EntityID> ids;
        std::mt19937 rng;

        explicit Scene(unsigned seed) : rng(seed) {}

        float uniform(float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); }

        // Positions range a little past the map, so clamping is covered too.
        void populate(int count)
        {
            for (int i = 0; i < count; ++i)
            {
                EntityID id = registry.create();
                registry.add<PositionComponent>(id, uniform(-100.f, 20 * T + 100.f), uniform(-100.f, 15 * T + 100.f));
                registry.add<CollisionComponent>(id, uniform(-16.f, 16.f), uniform(-16.f, 16.f), uniform(4.f, 160.f),
                                                 uniform(4.f, 160.f), uniform(0.f, 1.f) < 0.8f);
                ids.push_back(id);
            }
        }

        AABB randomBox()
        {
            return AABB{uniform(-150.f, 20 * T + 50.f), uniform(-150.f, 15 * T + 50.f), uniform(0.f, 200.f),
                        uniform(0.f, 200.f)};
        }

        EntityID randomSelf()
        {
            if (uniform(0.f, 1.f) < 0.2f)
                return NullEntity;
            return ids[std::uniform_int_distribution<std::size_t>(0, ids.size() - 1)(rng)];
        }

        // Every mismatch between the index and the brute-force scan over `queries` random boxes.
        int mismatches(int queries)
        {
            int bad = 0;
            for (int q = 0; q < queries; ++q)
            {
                const AABB box = randomBox();
                const EntityID self = randomSelf();
                if (CollisionSystem::isAreaBlocked(registry, index, box, self) != bruteForceBlocked(registry, box, self))
                    ++bad;
            }
            return bad;
        }
    };

    EntityID addBox(Registry &registry, float x, float y, bool solid = true)
    {
        EntityID id = registry.create();
        registry.add<PositionComponent>(id, x, y);
        registry.add<CollisionComponent>(id, 0.f, 0.f, T, T, solid);
        return id;
    }
}

TEST_SUITE("CollisionSystem")
{
    TEST_CASE("blocked queries match the brute-force scan on seeded random scenes")
    {
        for (unsigned seed : {1u, 7u, 42u, 1234u, 99991u})
        {
            CAPTURE(seed);
            Scene scene(seed);
            scene.populate(200);
            SessionSpatial::rebuild(scene.index, scene.registry, scene.map);
            CHECK(scene.mismatches(1000) == 0);
        }
    }

    TEST_CASE("blocked queries still match after entities move and are re-indexed")
    {
        Scene scene(2024u);
        scene.populate(150);
        SessionSpatial::rebuild(scene.index, scene.registry, scene.map);
        for (int round = 0; round < 20; ++round)
        {
            CAPTURE(round);
            for (EntityID id : scene.ids)
            {
                auto *pos = scene.registry.get<PositionComponent>(id);
                pos->x += scene.uniform(-70.f, 70.f); // can cross a cell per move
                pos->y += scene.uniform(-70.f, 70.f);
                SessionSpatial::reindex(scene.index, scene.registry, id, T);
            }
            CHECK(scene.mismatches(200) == 0);
        }
    }

    TEST_CASE("self and non-solid boxes never block")
    {
        Map map{4, 4, T};
        Registry registry;
        SpatialIndex index;
        const EntityID self = addBox(registry, T * 1.5f, T * 2.f);
        addBox(registry, T * 2.5f, T * 2.f, /*solid=*/false);
        SessionSpatial::rebuild(index, registry, map);

        const AABB box{T, T, T, T};
        CHECK_FALSE(CollisionSystem::isAreaBlocked(registry, index, box, self));
        CHECK(CollisionSystem::isAreaBlocked(registry, index, box));
        CHECK_FALSE(CollisionSystem::isAreaBlocked(registry, index, AABB{2 * T, T, T, T}));
    }

    TEST_CASE("an entity destroyed since the rebuild no longer blocks")
    {
        Map map{4, 4, T};
        Registry registry;
        SpatialIndex index;
        const EntityID wall = addBox(registry, T * 1.5f, T * 2.f);
        SessionSpatial::rebuild(index, registry, map);
        registry.destroy(wall);
        const EntityID reused = registry.create(); // same index, new generation, no components
        CHECK(reused.index == wall.index);
        CHECK_FALSE(CollisionSystem::isAreaBlocked(registry, index, AABB{T, T, T, T}));
    }
}

} // namespace pokemon_rpg
