// Characterization tests for Registry (engine/ecs/Registry.h).
#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

#include "engine/ecs/Registry.h"

namespace
{
    struct Pos
    {
        int x = 0;
        int y = 0;
    };

    struct Tag
    {
    };

    bool contains(const std::vector<EntityID> &ids, EntityID id)
    {
        return std::find(ids.begin(), ids.end(), id) != ids.end();
    }
}

TEST_SUITE("Registry")
{
    TEST_CASE("create hands out sequential indices at generation 0")
    {
        Registry registry;
        EntityID a = registry.create();
        EntityID b = registry.create();

        CHECK(a.index == 0);
        CHECK(a.generation == 0);
        CHECK(b.index == 1);
        CHECK(b.generation == 0);
        CHECK(registry.alive(a));
        CHECK(registry.alive(b));
    }

    TEST_CASE("destroy kills the id and the slot is reused with a bumped generation")
    {
        Registry registry;
        EntityID a = registry.create();
        registry.destroy(a);

        CHECK_FALSE(registry.alive(a));

        EntityID reused = registry.create();
        CHECK(reused.index == a.index);
        CHECK(reused.generation == a.generation + 1);
        CHECK(registry.alive(reused));
        CHECK_FALSE(registry.alive(a));
    }

    TEST_CASE("destroying a dead id is a no-op and does not free the slot twice")
    {
        Registry registry;
        EntityID a = registry.create();
        registry.destroy(a);
        registry.destroy(a);

        EntityID first = registry.create();
        EntityID second = registry.create();
        CHECK(first.index != second.index);
        CHECK(registry.alive(first));
        CHECK(registry.alive(second));
    }

    TEST_CASE("alive rejects indices that were never created")
    {
        Registry registry;
        CHECK_FALSE(registry.alive(EntityID{5, 0}));
        CHECK_FALSE(registry.alive(NullEntity));
    }

    // Changed in S03: a default EntityID{} used to be {0, 0} and aliased the
    // first created entity.
    TEST_CASE("a default EntityID{} is NullEntity and never alive")
    {
        Registry registry;
        EntityID first = registry.create();
        CHECK(EntityID{} == NullEntity);
        CHECK_FALSE(EntityID{} == first);
        CHECK_FALSE(registry.alive(EntityID{}));
        CHECK(registry.get<Pos>(EntityID{}) == nullptr);
    }

    TEST_CASE("add, get, has and remove a component")
    {
        Registry registry;
        EntityID e = registry.create();

        CHECK(registry.get<Pos>(e) == nullptr);
        CHECK_FALSE(registry.has<Pos>(e));

        Pos &added = registry.add<Pos>(e, Pos{3, 4});
        CHECK(added.x == 3);
        REQUIRE(registry.get<Pos>(e) != nullptr);
        CHECK(registry.get<Pos>(e)->y == 4);
        CHECK(registry.has<Pos>(e));

        registry.remove<Pos>(e);
        CHECK_FALSE(registry.has<Pos>(e));
        CHECK(registry.get<Pos>(e) == nullptr);

        // Removing a type that has no pool is harmless.
        registry.remove<Tag>(e);
    }

    TEST_CASE("add on an entity that already has the component replaces it")
    {
        Registry registry;
        EntityID e = registry.create();
        registry.add<Pos>(e, Pos{1, 1});
        registry.add<Pos>(e, Pos{7, 8});

        REQUIRE(registry.get<Pos>(e) != nullptr);
        CHECK(registry.get<Pos>(e)->x == 7);
        CHECK(registry.view<Pos>().size() == 1);
    }

    TEST_CASE("destroy removes the entity's components, and a stale id does not see the reused slot's data")
    {
        Registry registry;
        EntityID old = registry.create();
        registry.add<Pos>(old, Pos{1, 2});
        registry.destroy(old);

        CHECK(registry.get<Pos>(old) == nullptr);

        EntityID reused = registry.create();
        REQUIRE(reused.index == old.index);
        registry.add<Pos>(reused, Pos{9, 9});

        CHECK(registry.get<Pos>(old) == nullptr);
        CHECK_FALSE(registry.has<Pos>(old));
        REQUIRE(registry.get<Pos>(reused) != nullptr);
        CHECK(registry.get<Pos>(reused)->x == 9);
    }

    TEST_CASE("clear invalidates every id, drops all components and reuses the slots")
    {
        Registry registry;
        EntityID a = registry.create();
        EntityID b = registry.create();
        registry.add<Pos>(a);
        registry.add<Tag>(b);

        registry.clear();

        CHECK_FALSE(registry.alive(a));
        CHECK_FALSE(registry.alive(b));
        CHECK(registry.view<Pos>().empty());
        CHECK(registry.view<Tag>().empty());

        EntityID c = registry.create();
        EntityID d = registry.create();
        CHECK(registry.alive(c));
        CHECK(registry.alive(d));
        // Slots are reused, not appended.
        CHECK(c.index < 2);
        CHECK(d.index < 2);
        CHECK(c.index != d.index);
        // New ids never alias pre-clear ids.
        CHECK_FALSE(c == a);
        CHECK_FALSE(c == b);
        CHECK_FALSE(d == a);
        CHECK_FALSE(d == b);
        CHECK(registry.get<Pos>(c) == nullptr);
    }

    TEST_CASE("view returns only entities that have every listed component")
    {
        Registry registry;
        EntityID both = registry.create();
        EntityID posOnly = registry.create();
        EntityID tagOnly = registry.create();
        registry.add<Pos>(both);
        registry.add<Tag>(both);
        registry.add<Pos>(posOnly);
        registry.add<Tag>(tagOnly);

        auto withPos = registry.view<Pos>();
        CHECK(withPos.size() == 2);
        CHECK(contains(withPos, both));
        CHECK(contains(withPos, posOnly));

        auto withBoth = registry.view<Pos, Tag>();
        REQUIRE(withBoth.size() == 1);
        CHECK(withBoth.front() == both);

        auto withBothReversed = registry.view<Tag, Pos>();
        REQUIRE(withBothReversed.size() == 1);
        CHECK(withBothReversed.front() == both);
    }

    TEST_CASE("view on a type with no pool is empty")
    {
        Registry registry;
        registry.create();
        CHECK(registry.view<Pos>().empty());
        CHECK(registry.view<Pos, Tag>().empty());
    }

    TEST_CASE("view is a snapshot: destroying entities while iterating it is safe")
    {
        Registry registry;
        std::vector<EntityID> created;
        for (int i = 0; i < 16; ++i)
        {
            EntityID e = registry.create();
            registry.add<Pos>(e, Pos{i, i});
            created.push_back(e);
        }

        auto snapshot = registry.view<Pos>();
        REQUIRE(snapshot.size() == 16);

        int visited = 0;
        for (EntityID e : snapshot)
        {
            ++visited;
            registry.destroy(e);
        }

        CHECK(visited == 16);
        CHECK(registry.view<Pos>().empty());
        for (EntityID e : created)
            CHECK_FALSE(registry.alive(e));
    }

    // Discovered issue (PROGRESS.md): add<T>() does not check alive(), so a
    // component can be attached to a dead id and view<T>() then returns it.
    TEST_CASE("add on a dead id is rejected" * doctest::should_fail())
    {
        Registry registry;
        EntityID e = registry.create();
        registry.destroy(e);

        registry.add<Pos>(e);

        CHECK_FALSE(registry.has<Pos>(e));
        CHECK(registry.view<Pos>().empty());
    }
}
