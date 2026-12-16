// Tests for SpatialIndex (pokemon_rpg/world/SpatialIndex.h): the uniform-grid broad
// phase used for collision, pickup and interaction queries (S29, D39).
#include <doctest/doctest.h>

#include <vector>

#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::EntityID;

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

    AABB tile(int x, int y) { return AABB{x * T + 1.f, y * T + 1.f, T - 2.f, T - 2.f}; }
}

TEST_SUITE("SpatialIndex")
{
    TEST_CASE("an empty index finds nothing")
    {
        SpatialIndex index;
        index.reset(4, 4, T);
        CHECK(found(index, AABB{0.f, 0.f, 4 * T, 4 * T}).empty());
        CHECK(index.size() == 0);
    }

    TEST_CASE("a query finds entities in the cells it covers and not those elsewhere")
    {
        SpatialIndex index;
        index.reset(8, 8, T);
        const EntityID near{1, 0};
        const EntityID far{2, 0};
        index.insert(near, tile(1, 1));
        index.insert(far, tile(6, 6));

        CHECK(found(index, tile(1, 1)) == std::vector<EntityID>{near});
        CHECK(found(index, tile(6, 6)) == std::vector<EntityID>{far});
        CHECK(found(index, tile(3, 3)).empty());
        CHECK(index.size() == 2);
        CHECK(index.contains(near));
    }

    TEST_CASE("an entity spanning several cells is reported once")
    {
        SpatialIndex index;
        index.reset(8, 8, T);
        const EntityID big{5, 0};
        index.insert(big, AABB{10.f, 10.f, 3 * T, 3 * T});
        CHECK(found(index, AABB{0.f, 0.f, 8 * T, 8 * T}) == std::vector<EntityID>{big});
    }

    TEST_CASE("inserting an indexed entity again moves it")
    {
        SpatialIndex index;
        index.reset(8, 8, T);
        const EntityID e{0, 0};
        index.insert(e, tile(0, 0));
        index.insert(e, tile(5, 5));
        CHECK(found(index, tile(0, 0)).empty());
        CHECK(found(index, tile(5, 5)) == std::vector<EntityID>{e});
        CHECK(index.size() == 1);
    }

    TEST_CASE("remove drops an entity, and removing an unknown one does nothing")
    {
        SpatialIndex index;
        index.reset(4, 4, T);
        const EntityID a{0, 0};
        const EntityID b{1, 0};
        index.insert(a, tile(1, 1));
        index.insert(b, tile(1, 1));
        index.remove(a);
        index.remove(EntityID{9, 0});
        CHECK(found(index, tile(1, 1)) == std::vector<EntityID>{b});
        CHECK_FALSE(index.contains(a));
    }

    TEST_CASE("candidates come in ascending index then generation order")
    {
        SpatialIndex index;
        index.reset(4, 4, T);
        index.insert(EntityID{7, 0}, tile(0, 0));
        index.insert(EntityID{2, 3}, tile(1, 0));
        index.insert(EntityID{2, 1}, tile(0, 1));
        index.insert(EntityID{4, 0}, tile(1, 1));
        CHECK(found(index, AABB{0.f, 0.f, 2 * T, 2 * T}) ==
              std::vector<EntityID>{EntityID{2, 1}, EntityID{2, 3}, EntityID{4, 0}, EntityID{7, 0}});
    }

    TEST_CASE("returning true from the callback stops the query")
    {
        SpatialIndex index;
        index.reset(4, 4, T);
        for (uint32_t i = 0; i < 5; ++i)
            index.insert(EntityID{i, 0}, tile(0, 0));
        int calls = 0;
        const bool stopped = index.query(tile(0, 0), [&calls](EntityID) { return ++calls == 2; });
        CHECK(stopped);
        CHECK(calls == 2);
        CHECK_FALSE(index.query(tile(3, 3), [](EntityID) { return true; }));
    }

    TEST_CASE("boxes off the grid are clamped to its border cells")
    {
        SpatialIndex index;
        index.reset(4, 4, T);
        const EntityID left{0, 0};
        const EntityID farAway{1, 0};
        index.insert(left, AABB{-3 * T, T, T, T});
        index.insert(farAway, AABB{1e9f, 1e9f, T, T});

        CHECK(found(index, AABB{-2 * T, T, T, T}) == std::vector<EntityID>{left});
        CHECK(found(index, tile(0, 1)) == std::vector<EntityID>{left}); // same border cell
        CHECK(found(index, AABB{5e8f, 5e8f, T, T}) == std::vector<EntityID>{farAway});
        CHECK(found(index, tile(2, 2)).empty());
    }

    TEST_CASE("reset resizes and empties, clear empties and keeps the grid")
    {
        SpatialIndex index;
        index.reset(4, 4, T);
        index.insert(EntityID{0, 0}, tile(1, 1));
        index.clear();
        CHECK(index.size() == 0);
        CHECK(index.cols() == 4);
        CHECK(found(index, tile(1, 1)).empty());

        index.insert(EntityID{0, 0}, tile(1, 1));
        index.reset(10, 6, 32.f);
        CHECK(index.size() == 0);
        CHECK(index.cols() == 10);
        CHECK(index.rows() == 6);
        CHECK(index.cellSize() == 32.f);
    }

    TEST_CASE("a default index is one cell and still finds everything")
    {
        SpatialIndex index;
        index.insert(EntityID{0, 0}, AABB{0.f, 0.f, 10.f, 10.f});
        index.insert(EntityID{1, 0}, AABB{5000.f, 5000.f, 10.f, 10.f});
        CHECK(found(index, AABB{0.f, 0.f, 1.f, 1.f}).size() == 2);
    }
}

} // namespace pokemon_rpg
