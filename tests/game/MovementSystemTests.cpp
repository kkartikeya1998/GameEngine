// Characterization tests for MovementSystem (game/ecs/movement/MovementSystem.h).
// Only mapBoundsCheck for now: it is the guard that keeps Map::isPassable in bounds.
#include <doctest/doctest.h>

#include "game/GameConstants.h"
#include "game/ecs/movement/MovementSystem.h"
#include "game/world/Map.h"

TEST_SUITE("MovementSystem")
{
    TEST_CASE("mapBoundsCheck accepts boxes inside the map, including ones touching the far edges")
    {
        constexpr float T = GameConstants::TILE_SIZE;
        Map map(3, 2);

        CHECK(MovementSystem::mapBoundsCheck(map, AABB{0.f, 0.f, T, T}));
        CHECK(MovementSystem::mapBoundsCheck(map, AABB{2 * T, T, T, T}));
        CHECK(MovementSystem::mapBoundsCheck(map, AABB{0.f, 0.f, 3 * T, 2 * T}));
    }

    TEST_CASE("mapBoundsCheck rejects boxes past any edge")
    {
        constexpr float T = GameConstants::TILE_SIZE;
        Map map(3, 2);

        CHECK_FALSE(MovementSystem::mapBoundsCheck(map, AABB{-0.5f, 0.f, T, T}));
        CHECK_FALSE(MovementSystem::mapBoundsCheck(map, AABB{0.f, -0.5f, T, T}));
        CHECK_FALSE(MovementSystem::mapBoundsCheck(map, AABB{2 * T + 0.5f, 0.f, T, T}));
        CHECK_FALSE(MovementSystem::mapBoundsCheck(map, AABB{0.f, T + 0.5f, T, T}));
    }
}
