// Tests for SessionNavigation (pokemon_rpg/session/SessionNavigation.h), the session's
// INavigationQuery: bounds and tiles from the Map, blocking and the floor from the registry.
#include <doctest/doctest.h>

#include <limits>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::SpatialIndex;
using engine::SpriteAssetComponent;
using engine::Volume;
using engine::ZSpan;

namespace
{
    constexpr float T = 64.f;

    AABB tileBox(int x, int y) { return AABB{x * T, y * T, T, T}; }

    // 4x2: (1,0) wall, (2,0) water, (3,0) ground that only allows surfing.
    Map makeMap()
    {
        Map map(4, 2, T);
        map.tile_at(1, 0).setTerrain(TerrainType::Wall);
        map.tile_at(2, 0).setTerrain(TerrainType::Water);
        map.tile_at(3, 0).setMovementFlags(Traversal::Surfing);
        return map;
    }

    // An entity whose collision box covers tile (x, y). Positions are the
    // feet (bottom centre): CollisionComponent::resolve builds the box from them.
    EntityID addTileBox(Registry &registry, int x, int y, bool solid = true)
    {
        EntityID id = registry.create();
        registry.add<PositionComponent>(id, x * T + T / 2.f, (y + 1) * T);
        registry.add<CollisionComponent>(id, 0.f, 0.f, T, T, solid);
        return id;
    }
}

TEST_SUITE("SessionNavigation")
{
    TEST_CASE("inBounds follows the map's size in pixels")
    {
        Map map = makeMap();
        Registry registry;
        SpatialIndex index;
        SessionNavigation nav{map, registry, index};

        CHECK(nav.inBounds(tileBox(0, 0)));
        CHECK(nav.inBounds(AABB{0.f, 0.f, 4 * T, 2 * T}));
        CHECK_FALSE(nav.inBounds(AABB{-1.f, 0.f, T, T}));
        CHECK_FALSE(nav.inBounds(AABB{3 * T + 1.f, 0.f, T, T}));
        CHECK_FALSE(nav.inBounds(AABB{0.f, T + 1.f, T, T}));
    }

    TEST_CASE("isPassable checks the tiles for each traversal")
    {
        Map map = makeMap();
        Registry registry;
        SpatialIndex index;
        SessionNavigation nav{map, registry, index};

        // plain ground: walking only
        CHECK(nav.isPassable(tileBox(0, 1), Traversal::Walking));
        CHECK_FALSE(nav.isPassable(tileBox(0, 1), Traversal::Surfing));
        // wall: nothing
        CHECK_FALSE(nav.isPassable(tileBox(1, 0), Traversal::Walking | Traversal::Surfing | Traversal::Flying));
        // water: surfing or flying
        CHECK_FALSE(nav.isPassable(tileBox(2, 0), Traversal::Walking));
        CHECK(nav.isPassable(tileBox(2, 0), Traversal::Surfing));
        CHECK(nav.isPassable(tileBox(2, 0), Traversal::Flying));
        // surf-only ground
        CHECK(nav.isPassable(tileBox(3, 0), Traversal::Surfing));
        CHECK_FALSE(nav.isPassable(tileBox(3, 0), Traversal::Walking));
    }

    TEST_CASE("isPassable is false out of bounds instead of reading past the map")
    {
        Map map = makeMap();
        Registry registry;
        SpatialIndex index;
        SessionNavigation nav{map, registry, index};

        CHECK_FALSE(nav.isPassable(AABB{-T, 0.f, T, T}, Traversal::Walking));
        CHECK_FALSE(nav.isPassable(AABB{0.f, 2 * T, T, T}, Traversal::Walking));
    }

    TEST_CASE("isBlocked finds solid boxes other than self")
    {
        Map map = makeMap();
        Registry registry;
        SpatialIndex index;
        SessionNavigation nav{map, registry, index};
        EntityID self = addTileBox(registry, 0, 1);
        EntityID other = addTileBox(registry, 2, 1);
        addTileBox(registry, 3, 1, /*solid=*/false);
        SessionSpatial::rebuild(index, registry, map); // what the first fixed-step system does

        CHECK_FALSE(nav.isBlocked(Volume{tileBox(0, 1)}, self)); // only itself there
        CHECK(nav.isBlocked(Volume{tileBox(0, 1)}, other));
        CHECK(nav.isBlocked(Volume{tileBox(2, 1)}, self));
        CHECK_FALSE(nav.isBlocked(Volume{tileBox(3, 1)}, self)); // non-solid trigger
        CHECK_FALSE(nav.isBlocked(Volume{tileBox(1, 0)}, self)); // empty
    }

    TEST_CASE("floorUnder is the support's top, as deep as the support is drawn")
    {
        Map map = makeMap();
        Registry registry;
        SpatialIndex index;
        SessionNavigation nav{map, registry, index};
        const EntityID fence = addTileBox(registry, 0, 0);
        registry.get<CollisionComponent>(fence)->sizeZ = 16.f;
        registry.add<SpriteAssetComponent>(fence, "fence", RenderLayer::Characters).sortOffset = -10.f;
        const EntityID crate = addTileBox(registry, 2, 0); // no sprite
        registry.get<CollisionComponent>(crate)->sizeZ = 40.f;
        SessionSpatial::rebuild(index, registry, map);

        const Floor onFence = nav.floorUnder(Volume{tileBox(0, 0), ZSpan{20.f}}, engine::NullEntity);
        CHECK(onFence.z == 16.f);
        CHECK(onFence.depth == T - 10.f); // the fence's sprite depth

        const Floor onCrate = nav.floorUnder(Volume{tileBox(2, 0), ZSpan{50.f}}, engine::NullEntity);
        CHECK(onCrate.z == 40.f);
        CHECK(onCrate.depth == T); // the crate's position y

        const Floor ground = nav.floorUnder(Volume{tileBox(0, 0), ZSpan{20.f}}, fence); // never its own
        CHECK(ground.z == 0.f);
        CHECK(ground.depth == -std::numeric_limits<float>::infinity());
    }

    TEST_CASE("queries see the map's new contents after it is replaced in place")
    {
        Map map = makeMap();
        Registry registry;
        SpatialIndex index;
        SessionNavigation nav{map, registry, index};

        map = Map(8, 8, T); // what World::replaceMap does to its active map
        CHECK(nav.inBounds(tileBox(7, 7)));
        CHECK(nav.isPassable(tileBox(1, 0), Traversal::Walking));
    }
}

} // namespace pokemon_rpg
