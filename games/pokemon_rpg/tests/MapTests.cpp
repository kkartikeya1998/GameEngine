// Characterization tests for Map (pokemon_rpg/world/Map.h). Out-of-bounds boxes
// assert in tile_at, so callers guard isPassable with inBounds
// (SessionNavigation::isPassable does). Also its layers (A05).
#include <doctest/doctest.h>

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::IntRect;

namespace
{
    constexpr float T = 128.f; // the game's tile size (GameConfig::tileSize)

    // A box exactly covering tile (x, y).
    AABB tileBox(int x, int y) { return AABB{x * T, y * T, T, T}; }

    Map makeMap()
    {
        // 4x2: (1,0) wall, (2,0) water, (3,0) ground that only allows surfing.
        Map map(4, 2, T);
        map.tile_at(1, 0).setTerrain(TerrainType::Wall);
        map.tile_at(2, 0).setTerrain(TerrainType::Water);
        map.tile_at(3, 0).setMovementFlags(Traversal::Surfing);
        return map;
    }

    // A layer whose tileset has three tiles: 0 ground, 1 wall, 2 water.
    TileLayer layerOf(std::vector<int> cells)
    {
        TileLayer layer;
        layer.tileset.tiles = {{IntRect{{0, 0}, {16, 16}}, TerrainType::Ground},
                               {IntRect{{16, 0}, {16, 16}}, TerrainType::Wall},
                               {IntRect{{32, 0}, {16, 16}}, TerrainType::Water}};
        layer.cells = std::move(cells);
        return layer;
    }
}

TEST_SUITE("Map")
{
    TEST_CASE("construction requires positive dimensions and tile size")
    {
        CHECK_THROWS_AS(Map(0, 3, T), std::invalid_argument);
        CHECK_THROWS_AS(Map(3, -1, T), std::invalid_argument);
        CHECK_THROWS_AS(Map(3, 2, 0.f), std::invalid_argument);
        CHECK_THROWS_AS(Map(3, 2, -1.f), std::invalid_argument);

        Map map(3, 2, T);
        CHECK(map.getWidth() == 3);
        CHECK(map.getHeight() == 2);
        CHECK(map.getTileSize() == T);
    }

    TEST_CASE("isPassable maps world pixels to tiles with the map's own tile size")
    {
        // 2x1 with a wall at (1,0). At 32 px per tile, x = 40 is in the wall
        // tile; at the game's 128 it would still be in tile 0.
        Map map(2, 1, 32.f);
        map.tile_at(1, 0).setTerrain(TerrainType::Wall);
        CHECK(map.isWalkable(AABB{0.f, 0.f, 32.f, 32.f}));
        CHECK_FALSE(map.isWalkable(AABB{40.f, 0.f, 8.f, 8.f}));
    }

    TEST_CASE("default tiles are walkable ground")
    {
        Map map = makeMap();
        CHECK(map.tile_at(0, 1).getTerrain() == TerrainType::Ground);
        CHECK(map.isWalkable(tileBox(0, 0)));
        CHECK(map.isPassable(tileBox(0, 1), Traversal::Walking));
    }

    TEST_CASE("ground passes only movers whose modes overlap the tile's flags")
    {
        Map map = makeMap();
        CHECK_FALSE(map.isPassable(tileBox(0, 0), Traversal::Surfing));
        CHECK_FALSE(map.isPassable(tileBox(0, 0), Traversal::Flying));
        CHECK(map.isPassable(tileBox(0, 0), Traversal::Walking | Traversal::Flying));

        CHECK_FALSE(map.isWalkable(tileBox(3, 0)));
        CHECK(map.isPassable(tileBox(3, 0), Traversal::Surfing));
    }

    TEST_CASE("walls block every movement mode")
    {
        Map map = makeMap();
        const auto all = Traversal::Walking | Traversal::Surfing | Traversal::Flying;
        CHECK_FALSE(map.isWalkable(tileBox(1, 0)));
        CHECK_FALSE(map.isPassable(tileBox(1, 0), Traversal::Flying));
        CHECK_FALSE(map.isPassable(tileBox(1, 0), all));
    }

    TEST_CASE("water blocks walkers and passes surfers and flyers")
    {
        Map map = makeMap();
        CHECK_FALSE(map.isWalkable(tileBox(2, 0)));
        CHECK(map.isPassable(tileBox(2, 0), Traversal::Surfing));
        CHECK(map.isPassable(tileBox(2, 0), Traversal::Flying));
    }

    TEST_CASE("a box spanning several tiles is blocked if any covered tile blocks")
    {
        Map map = makeMap();
        AABB acrossGroundAndWall{T * 0.5f, 0.f, T, T * 0.5f}; // covers (0,0) and (1,0)
        CHECK_FALSE(map.isWalkable(acrossGroundAndWall));

        AABB acrossTwoGround{T * 0.5f, T, T, T * 0.5f}; // covers (0,1) and (1,1)
        CHECK(map.isWalkable(acrossTwoGround));
    }

    TEST_CASE("a box ending exactly on a tile edge does not touch the next tile")
    {
        Map map = makeMap();
        AABB upToWall{0.f, 0.f, T, T}; // right edge == left edge of the wall tile
        CHECK(map.isWalkable(upToWall));

        AABB intoWall{0.f, 0.f, T + 1.f, T};
        CHECK_FALSE(map.isWalkable(intoWall));
    }

    TEST_CASE("a cell gets the strongest terrain of all its layers, whichever is on top")
    {
        Map map(5, 1, T);
        REQUIRE(map.addLayer(layerOf({1, 2, 2, 0, -1})).ok());
        REQUIRE(map.addLayer(layerOf({0, 1, 0, -1, -1})).ok());
        CHECK(map.tile_at(0, 0).getTerrain() == TerrainType::Wall); // below ground
        CHECK(map.tile_at(1, 0).getTerrain() == TerrainType::Wall); // above water
        CHECK(map.tile_at(2, 0).getTerrain() == TerrainType::Water);
        CHECK(map.tile_at(3, 0).getTerrain() == TerrainType::Ground);
        CHECK(map.tile_at(4, 0).getTerrain() == TerrainType::Ground); // empty everywhere
        CHECK_FALSE(map.isWalkable(tileBox(0, 0)));

        REQUIRE(map.layers().size() == 2);
        CHECK(map.tileOf(map.layers()[0], 1, 0)->rect == IntRect{{32, 0}, {16, 16}});
        CHECK(map.tileOf(map.layers()[1], 1, 0)->rect == IntRect{{16, 0}, {16, 16}});
        CHECK(map.tileOf(map.layers()[1], 3, 0) == nullptr);
    }

    TEST_CASE("a layer with indexes out of range or the wrong size is an error and changes nothing")
    {
        Map map(2, 2, T);
        const auto range = map.addLayer(layerOf({1, 3, -2, 0}));
        REQUIRE_FALSE(range.ok());
        CHECK(range.error() == std::vector<std::string>{"tile (1, 0): 3 is out of range, the tileset has 3 tiles",
                                                        "tile (0, 1): -2 is out of range, the tileset has 3 tiles"});
        const auto size = map.addLayer(layerOf({0, 0, 0}));
        REQUIRE_FALSE(size.ok());
        CHECK(size.error() == std::vector<std::string>{"has 3 tiles, a 2x2 map needs 4"});
        CHECK(map.layers().empty());
        CHECK(map.tile_at(0, 0).getTerrain() == TerrainType::Ground);
    }

    // Moved from MovementSystemTests in S15 (was MovementSystem::mapBoundsCheck).
    TEST_CASE("inBounds accepts boxes inside the map, including ones touching the far edges")
    {
        Map map(3, 2, T);

        CHECK(map.inBounds(AABB{0.f, 0.f, T, T}));
        CHECK(map.inBounds(AABB{2 * T, T, T, T}));
        CHECK(map.inBounds(AABB{0.f, 0.f, 3 * T, 2 * T}));
    }

    TEST_CASE("inBounds rejects boxes past any edge")
    {
        Map map(3, 2, T);

        CHECK_FALSE(map.inBounds(AABB{-0.5f, 0.f, T, T}));
        CHECK_FALSE(map.inBounds(AABB{0.f, -0.5f, T, T}));
        CHECK_FALSE(map.inBounds(AABB{2 * T + 0.5f, 0.f, T, T}));
        CHECK_FALSE(map.inBounds(AABB{0.f, T + 0.5f, T, T}));
    }

    TEST_CASE("inBounds measures the map with its own tile size")
    {
        Map map(3, 2, 32.f); // 96 x 64 px
        CHECK(map.inBounds(AABB{86.f, 54.f, 10.f, 10.f}));
        CHECK_FALSE(map.inBounds(AABB{90.f, 0.f, 10.f, 10.f}));
        CHECK_FALSE(map.inBounds(AABB{0.f, 60.f, 10.f, 10.f}));
    }
}

} // namespace pokemon_rpg
