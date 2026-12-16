// Tests for the sparse-set ComponentPool (engine/ecs/ComponentPool.h, S28, D38).
#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "engine/ecs/ComponentPool.h"

namespace engine
{
namespace
{
    struct Pos
    {
        int x = 0;
        int y = 0;
    };

    struct Name
    {
        std::string value;
    };

    std::vector<EntityID> idsOf(const ComponentPool<Pos> &pool)
    {
        std::vector<EntityID> ids;
        pool.forEachId([&ids](EntityID id) { ids.push_back(id); });
        return ids;
    }
}

TEST_SUITE("ComponentPool")
{
    TEST_CASE("add, get, has and remove one entity")
    {
        ComponentPool<Pos> pool;
        const EntityID e{3, 0};
        CHECK_FALSE(pool.has(e));
        CHECK(pool.get(e) == nullptr);

        Pos &added = pool.add(e, 4, 5);
        CHECK(added.x == 4);
        CHECK(pool.has(e));
        REQUIRE(pool.get(e) != nullptr);
        CHECK(pool.get(e)->y == 5);
        CHECK(pool.size() == 1);

        pool.remove(e);
        CHECK_FALSE(pool.has(e));
        CHECK(pool.get(e) == nullptr);
        CHECK(pool.size() == 0);
    }

    TEST_CASE("add on an entity that is already there replaces its value")
    {
        ComponentPool<Pos> pool;
        const EntityID e{0, 0};
        pool.add(e, 1, 1);
        pool.add(e, 2, 3);
        CHECK(pool.size() == 1);
        CHECK(pool.get(e)->x == 2);
        CHECK(pool.get(e)->y == 3);
    }

    TEST_CASE("an entity can be added again after it was removed")
    {
        ComponentPool<Pos> pool;
        const EntityID e{7, 0};
        pool.add(e, 1, 0);
        pool.remove(e);
        pool.add(e, 9, 0);
        CHECK(pool.size() == 1);
        REQUIRE(pool.get(e) != nullptr);
        CHECK(pool.get(e)->x == 9);
    }

    TEST_CASE("removing an entity keeps every other entity's value (swap-and-pop)")
    {
        ComponentPool<Name> pool;
        std::vector<EntityID> ids;
        for (uint32_t i = 0; i < 5; ++i)
        {
            ids.push_back(EntityID{i, 0});
            pool.add(ids.back(), Name{"e" + std::to_string(i)});
        }

        pool.remove(ids[1]); // the middle: the last entry moves into its slot
        pool.remove(ids[0]); // the first
        pool.remove(ids[4]); // whatever is last now

        CHECK(pool.size() == 2);
        CHECK_FALSE(pool.has(ids[0]));
        CHECK_FALSE(pool.has(ids[1]));
        CHECK_FALSE(pool.has(ids[4]));
        REQUIRE(pool.get(ids[2]) != nullptr);
        REQUIRE(pool.get(ids[3]) != nullptr);
        CHECK(pool.get(ids[2])->value == "e2");
        CHECK(pool.get(ids[3])->value == "e3");
    }

    TEST_CASE("removing an entity that is not there changes nothing")
    {
        ComponentPool<Pos> pool;
        const EntityID e{1, 0};
        pool.add(e, 5, 5);
        pool.remove(EntityID{2, 0});    // never added
        pool.remove(EntityID{9000, 0}); // page never allocated
        pool.remove(NullEntity);
        CHECK(pool.size() == 1);
        CHECK(pool.get(e)->x == 5);
    }

    TEST_CASE("a stale generation misses after its index is reused")
    {
        ComponentPool<Pos> pool;
        const EntityID oldId{4, 0};
        const EntityID newId{4, 1};
        pool.add(oldId, 1, 1);
        pool.remove(oldId);
        pool.add(newId, 2, 2);

        CHECK_FALSE(pool.has(oldId));
        CHECK(pool.get(oldId) == nullptr);
        pool.remove(oldId); // a stale remove must not take the new entry
        CHECK(pool.has(newId));
        CHECK(pool.get(newId)->x == 2);
    }

    TEST_CASE("a newer generation misses while the pool holds the older one")
    {
        ComponentPool<Pos> pool;
        pool.add(EntityID{4, 0}, 1, 1);
        CHECK_FALSE(pool.has(EntityID{4, 1}));
        CHECK(pool.get(EntityID{4, 1}) == nullptr);
    }

    TEST_CASE("indices on different pages, past the first 4096, are kept apart")
    {
        ComponentPool<Pos> pool;
        const EntityID low{4095, 0};
        const EntityID high{4096, 0};
        const EntityID far{3 * 4096 + 17, 0};
        pool.add(low, 1, 0);
        pool.add(high, 2, 0);
        pool.add(far, 3, 0);

        CHECK(pool.get(low)->x == 1);
        CHECK(pool.get(high)->x == 2);
        CHECK(pool.get(far)->x == 3);
        CHECK_FALSE(pool.has(EntityID{2 * 4096, 0})); // an unallocated page in between
        CHECK_FALSE(pool.has(EntityID{4097, 0}));     // same page as high, not added

        pool.remove(low);
        CHECK(pool.get(high)->x == 2);
        CHECK(pool.get(far)->x == 3);
    }

    TEST_CASE("the null id is never found")
    {
        ComponentPool<Pos> pool;
        pool.add(EntityID{0, 0});
        CHECK_FALSE(pool.has(NullEntity));
        CHECK(pool.get(NullEntity) == nullptr);
    }

    TEST_CASE("forEachId visits each entity once and size counts them")
    {
        ComponentPool<Pos> pool;
        std::vector<EntityID> expected;
        for (uint32_t i = 0; i < 10; ++i)
        {
            expected.push_back(EntityID{i * 1000, 0}); // spans three pages
            pool.add(expected.back());
        }
        pool.remove(expected[3]);
        pool.remove(expected[8]);
        expected.erase(expected.begin() + 8);
        expected.erase(expected.begin() + 3);

        std::vector<EntityID> visited = idsOf(pool);
        CHECK(pool.size() == expected.size());
        REQUIRE(visited.size() == expected.size());
        for (EntityID id : expected)
            CHECK(std::count(visited.begin(), visited.end(), id) == 1);
    }

    TEST_CASE("a const pool offers get, has, forEachId and size")
    {
        ComponentPool<Pos> pool;
        pool.add(EntityID{1, 0}, 6, 7);
        const ComponentPool<Pos> &view = pool;
        REQUIRE(view.get(EntityID{1, 0}) != nullptr);
        CHECK(view.get(EntityID{1, 0})->y == 7);
        CHECK(view.has(EntityID{1, 0}));
        CHECK(view.size() == 1);
        CHECK(idsOf(view).size() == 1);
    }
}

} // namespace engine
