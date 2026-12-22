// Tests for CollisionQuery (pokemon_rpg/ecs/collision/CollisionQuery.h): volumeOf, bodyOf, and
// isAreaBlocked over the spatial index, which must give the brute-force answer (S29, D39)
// and compare heights (docs/10_height, H01); floorUnder, and other entities' elevation (H03).
#include <doctest/doctest.h>

#include <limits>
#include <optional>
#include <random>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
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
using engine::RenderLayer;
using engine::SpriteAssetComponent;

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
                const bool blocked = CollisionQuery::isAreaBlocked(registry, index, Volume{box}, self);
                if (blocked != bruteForceBlocked(registry, box, self))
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

    // A solid T x T box with a top: `height` tall, its bottom `base` above the ground.
    EntityID addLowBox(Registry &registry, float x, float y, float height, float base = 0.f)
    {
        const EntityID id = addBox(registry, x, y);
        auto *box = registry.get<CollisionComponent>(id);
        box->offsetZ = base;
        box->sizeZ = height;
        return id;
    }
}

TEST_SUITE("CollisionQuery")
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
        CHECK_FALSE(CollisionQuery::isAreaBlocked(registry, index, Volume{box}, self));
        CHECK(CollisionQuery::isAreaBlocked(registry, index, Volume{box}));
        CHECK_FALSE(CollisionQuery::isAreaBlocked(registry, index, Volume{AABB{2 * T, T, T, T}}));
    }

    TEST_CASE("volumeOf puts the footprint where resolve does and the span from z + offsetZ up by sizeZ")
    {
        CollisionComponent box{2.f, -3.f, 20.f, 10.f};
        box.offsetZ = 4.f;
        box.sizeZ = 16.f;
        const Volume volume = CollisionQuery::volumeOf(box, 100.f, 50.f, 8.f);
        CHECK(volume.footprint.x == box.resolve(100.f, 50.f).x);
        CHECK(volume.footprint.y == box.resolve(100.f, 50.f).y);
        CHECK(volume.footprint.width == 20.f);
        CHECK(volume.footprint.height == 10.f);
        CHECK(volume.span.bottom == 12.f);
        CHECK(volume.span.top == 28.f);
    }

    TEST_CASE("a collider without a height reaches every z, and no collider is an unbounded point")
    {
        const Volume tall = CollisionQuery::volumeOf(CollisionComponent{0.f, 0.f, 20.f, 10.f}, 0.f, 0.f, 5.f);
        CHECK(tall.span.bottom == 5.f);
        CHECK(tall.span.top == kUnbounded);

        const Volume point = CollisionQuery::volumeOf(nullptr, 7.f, 9.f, 3.f);
        CHECK(point.footprint.x == 7.f);
        CHECK(point.footprint.y == 9.f);
        CHECK(point.footprint.width == 0.f);
        CHECK(point.footprint.height == 0.f);
        CHECK(point.span.bottom == 3.f);
        CHECK(point.span.top == kUnbounded);
        CHECK(CollisionQuery::spanOf(nullptr, 3.f).top == kUnbounded);
    }

    TEST_CASE("bodyOf is the collider at the entity's position and height")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id, 100.f, 50.f);
        CollisionComponent &box = registry.add<CollisionComponent>(id, 2.f, -3.f, 20.f, 10.f);
        box.offsetZ = 4.f;
        box.sizeZ = 16.f;
        const AABB footprint = box.resolve(100.f, 50.f);

        const std::optional<Volume> grounded = CollisionQuery::bodyOf(registry, id); // no elevation: z 0
        REQUIRE(grounded);
        CHECK(grounded->span.bottom == 4.f);
        CHECK(grounded->span.top == 20.f);

        registry.add<ElevationComponent>(id).z = 8.f;
        const std::optional<Volume> raised = CollisionQuery::bodyOf(registry, id);
        REQUIRE(raised);
        CHECK(raised->footprint.x == footprint.x);
        CHECK(raised->footprint.y == footprint.y);
        CHECK(raised->footprint.width == 20.f);
        CHECK(raised->footprint.height == 10.f);
        CHECK(raised->span.bottom == 12.f);
        CHECK(raised->span.top == 28.f);
    }

    TEST_CASE("bodyOf is a point of every height without a collider, and none without a position")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id).z = 3.f;
        CHECK_FALSE(CollisionQuery::bodyOf(registry, id));
        registry.add<CollisionComponent>(id, 0.f, 0.f, T, T);
        CHECK_FALSE(CollisionQuery::bodyOf(registry, id)); // a collider alone is nowhere
        registry.remove<CollisionComponent>(id);

        registry.add<PositionComponent>(id, 7.f, 9.f);
        const std::optional<Volume> point = CollisionQuery::bodyOf(registry, id);
        REQUIRE(point);
        CHECK(point->footprint.x == 7.f);
        CHECK(point->footprint.y == 9.f);
        CHECK(point->footprint.width == 0.f);
        CHECK(point->footprint.height == 0.f);
        CHECK(point->span.bottom == 3.f);
        CHECK(point->span.top == kUnbounded);
    }

    TEST_CASE("a box with a top blocks only the volumes its span overlaps")
    {
        Map map{4, 4, T};
        Registry registry;
        SpatialIndex index;
        addLowBox(registry, T * 1.5f, T * 2.f, 16.f);               // a low fence: z 0 to 16
        addLowBox(registry, T * 2.5f, T * 2.f, 16.f, /*base=*/40.f); // a sign: z 40 to 56
        SessionSpatial::rebuild(index, registry, map);

        const AABB fence{T, T, T, T};
        CHECK(CollisionQuery::isAreaBlocked(registry, index, Volume{fence}));                  // unbounded mover
        CHECK(CollisionQuery::isAreaBlocked(registry, index, Volume{fence, ZSpan{0.f, 8.f}})); // under the top
        CHECK_FALSE(CollisionQuery::isAreaBlocked(registry, index, Volume{fence, ZSpan{16.f, kUnbounded}})); // on it
        CHECK_FALSE(CollisionQuery::isAreaBlocked(registry, index, Volume{fence, ZSpan{20.f, kUnbounded}})); // above

        const AABB sign{2 * T, T, T, T};
        CHECK_FALSE(CollisionQuery::isAreaBlocked(registry, index, Volume{sign, ZSpan{0.f, 40.f}})); // under it
        CHECK(CollisionQuery::isAreaBlocked(registry, index, Volume{sign, ZSpan{0.f, 41.f}}));
        CHECK_FALSE(CollisionQuery::isAreaBlocked(registry, index, Volume{sign, ZSpan{56.f, kUnbounded}}));
    }

    TEST_CASE("an unbounded box blocks at every height")
    {
        Map map{4, 4, T};
        Registry registry;
        SpatialIndex index;
        addBox(registry, T * 1.5f, T * 2.f);
        SessionSpatial::rebuild(index, registry, map);

        for (float z : {0.f, 64.f, 10000.f})
        {
            CAPTURE(z);
            CHECK(CollisionQuery::isAreaBlocked(registry, index, Volume{AABB{T, T, T, T}, ZSpan{z, z + 32.f}}));
        }
    }

    TEST_CASE("floorUnder is the highest finite top at or below the feet, under the footprint")
    {
        Map map{6, 4, T};
        Registry registry;
        SpatialIndex index;
        const EntityID fence = addLowBox(registry, T * 1.5f, T * 2.f, 16.f); // x T..2T, y T..2T, top 16
        registry.add<SpriteAssetComponent>(fence, "fence", RenderLayer::Characters).sortOffset = -10.f;
        const EntityID crate = addLowBox(registry, T * 2.5f, T * 2.f, 40.f); // x 2T..3T, top 40, no sprite
        addBox(registry, T * 3.5f, T * 2.f);                                 // x 3T..4T, unbounded
        const EntityID loose = addLowBox(registry, T * 4.5f, T * 2.f, 8.f);  // x 4T..5T, not solid
        registry.get<CollisionComponent>(loose)->solid = false;
        SessionSpatial::rebuild(index, registry, map);

        auto floorAt = [&](float x, float feet, EntityID self = NullEntity)
        { return CollisionQuery::floorUnder(registry, index, Volume{AABB{x, T + 8.f, 16.f, 16.f}, ZSpan{feet}}, self); };

        const Floor onFence = floorAt(T + 8.f, 20.f);
        CHECK(onFence.z == 16.f);
        CHECK(onFence.depth == 2 * T - 10.f); // the fence's sprite depth
        CHECK(floorAt(T + 8.f, 16.f).z == 16.f); // standing exactly on it
        CHECK(floorAt(T + 8.f, 15.f).z == 0.f);  // a top above the feet is in the way, not under them
        CHECK(floorAt(T + 8.f, 20.f, fence).z == 0.f); // never its own

        // Over both: the higher top under the feet wins.
        CHECK(floorAt(2 * T - 8.f, 50.f).z == 40.f);
        CHECK(floorAt(2 * T - 8.f, 50.f).depth == 2 * T); // the crate's position y: no sprite
        CHECK(floorAt(2 * T - 8.f, 30.f).z == 16.f);

        const Floor ground = floorAt(3 * T + 8.f, 100.f); // an unbounded box has no top
        CHECK(ground.z == 0.f);
        CHECK(ground.depth == -std::numeric_limits<float>::infinity());
        CHECK(floorAt(4 * T + 8.f, 20.f).z == 0.f); // a non-solid box isn't stood on
        CHECK(floorAt(5 * T + 8.f, 20.f).z == 0.f); // nothing there
        (void)crate;
    }

    TEST_CASE("another entity's box spans from its elevation")
    {
        Map map{4, 4, T};
        Registry registry;
        SpatialIndex index;
        const EntityID jumper = addLowBox(registry, T * 1.5f, T * 2.f, 32.f);
        registry.add<ElevationComponent>(jumper).z = 40.f; // its box: z 40 to 72
        SessionSpatial::rebuild(index, registry, map);

        const AABB under{T, T, T, T};
        CHECK_FALSE(CollisionQuery::isAreaBlocked(registry, index, Volume{under, ZSpan{0.f, 40.f}}));
        CHECK(CollisionQuery::isAreaBlocked(registry, index, Volume{under, ZSpan{0.f, 41.f}}));
    }

    TEST_CASE("a mover's top is no floor, and one overlapped already doesn't block the way out")
    {
        Map map{4, 4, T};
        Registry registry;
        SpatialIndex index;
        const EntityID creature = addLowBox(registry, T * 1.5f, T * 2.f, 40.f); // x T..2T, y T..2T
        registry.add<ElevationComponent>(creature);
        SessionSpatial::rebuild(index, registry, map);
        const auto at = [](float x, float z) { return Volume{AABB{x, T, 16.f, 16.f}, ZSpan{z, z + 20.f}}; };

        CHECK(CollisionQuery::floorUnder(registry, index, at(T, 50.f)).z == 0.f);
        CHECK_FALSE(CollisionQuery::isAreaBlocked(registry, index, at(T, 40.f))); // over it

        const Volume outside = at(T - 16.f, 0.f);
        const Volume inside = at(T + 4.f, 0.f);
        const Volume fartherIn = at(T + 8.f, 0.f);
        CHECK(CollisionQuery::isAreaBlocked(registry, index, inside, NullEntity, &outside));
        CHECK_FALSE(CollisionQuery::isAreaBlocked(registry, index, fartherIn, NullEntity, &inside));
        CHECK(CollisionQuery::isAreaBlocked(registry, index, fartherIn)); // FreeSpot still sees the overlap

        registry.remove<ElevationComponent>(creature); // a prop: never let through
        CHECK(CollisionQuery::isAreaBlocked(registry, index, fartherIn, NullEntity, &inside));
    }

    TEST_CASE("who is in the battle and a Pokemon outside it pass through each other - every other pair blocks (D181)")
    {
        enum class Kind { Fighter, Reserve, Outsider, Plain }; // Plain: a prop, or an NPC like the fox
        const auto blocks = [](Kind self, Kind other)
        {
            Map map{4, 4, T};
            Registry registry;
            SpatialIndex index;
            const auto add = [&registry](Kind kind)
            {
                const EntityID id = addBox(registry, T * 1.5f, T * 2.f);
                if (kind != Kind::Plain)
                    registry.add<ElevationComponent>(id);
                if (kind == Kind::Fighter)
                    registry.add<CombatantComponent>(id);
                if (kind == Kind::Reserve)
                    registry.add<ReserveComponent>(id);
                return id;
            };
            const EntityID mover = add(self);
            add(other);
            SessionSpatial::rebuild(index, registry, map);
            return CollisionQuery::isAreaBlocked(registry, index, Volume{AABB{T, T, T, T}}, mover);
        };

        for (Kind inBattle : {Kind::Fighter, Kind::Reserve})
        {
            CHECK_FALSE(blocks(inBattle, Kind::Outsider));
            CHECK_FALSE(blocks(Kind::Outsider, inBattle));
            CHECK(blocks(inBattle, Kind::Fighter));
            CHECK(blocks(inBattle, Kind::Reserve));
            CHECK(blocks(inBattle, Kind::Plain));
            CHECK(blocks(Kind::Plain, inBattle));
        }
        CHECK(blocks(Kind::Outsider, Kind::Outsider));
        CHECK(blocks(Kind::Outsider, Kind::Plain));
        CHECK(blocks(Kind::Plain, Kind::Outsider));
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
        CHECK_FALSE(CollisionQuery::isAreaBlocked(registry, index, Volume{AABB{T, T, T, T}}));
    }
}

} // namespace pokemon_rpg
