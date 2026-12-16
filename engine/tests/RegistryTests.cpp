// Characterization tests for Registry (engine/ecs/Registry.h).
#include <doctest/doctest.h>

#include <algorithm>
#include <type_traits>
#include <vector>

#include "engine/ecs/Registry.h"

namespace engine
{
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

    struct Vel
    {
        int dx = 0;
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
        CHECK(registry.collect<Pos>().size() == 1);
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
        CHECK(registry.collect<Pos>().empty());
        CHECK(registry.collect<Tag>().empty());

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

    TEST_CASE("collect returns only entities that have every listed component")
    {
        Registry registry;
        EntityID both = registry.create();
        EntityID posOnly = registry.create();
        EntityID tagOnly = registry.create();
        registry.add<Pos>(both);
        registry.add<Tag>(both);
        registry.add<Pos>(posOnly);
        registry.add<Tag>(tagOnly);

        auto withPos = registry.collect<Pos>();
        CHECK(withPos.size() == 2);
        CHECK(contains(withPos, both));
        CHECK(contains(withPos, posOnly));

        auto withBoth = registry.collect<Pos, Tag>();
        REQUIRE(withBoth.size() == 1);
        CHECK(withBoth.front() == both);

        auto withBothReversed = registry.collect<Tag, Pos>();
        REQUIRE(withBothReversed.size() == 1);
        CHECK(withBothReversed.front() == both);
    }

    TEST_CASE("collect on a type with no pool is empty")
    {
        Registry registry;
        registry.create();
        CHECK(registry.collect<Pos>().empty());
        CHECK(registry.collect<Pos, Tag>().empty());
    }

    TEST_CASE("collect is a snapshot: destroying entities while iterating it is safe")
    {
        Registry registry;
        std::vector<EntityID> created;
        for (int i = 0; i < 16; ++i)
        {
            EntityID e = registry.create();
            registry.add<Pos>(e, Pos{i, i});
            created.push_back(e);
        }

        auto snapshot = registry.collect<Pos>();
        REQUIRE(snapshot.size() == 16);

        int visited = 0;
        for (EntityID e : snapshot)
        {
            ++visited;
            registry.destroy(e);
        }

        CHECK(visited == 16);
        CHECK(registry.collect<Pos>().empty());
        for (EntityID e : created)
            CHECK_FALSE(registry.alive(e));
    }

    TEST_CASE("each visits exactly the entities that have every listed component")
    {
        Registry registry;
        EntityID all = registry.create();
        EntityID posTag = registry.create();
        EntityID posOnly = registry.create();
        EntityID tagVel = registry.create();
        registry.add<Pos>(all);
        registry.add<Tag>(all);
        registry.add<Vel>(all);
        registry.add<Pos>(posTag);
        registry.add<Tag>(posTag);
        registry.add<Pos>(posOnly);
        registry.add<Tag>(tagVel);
        registry.add<Vel>(tagVel);

        std::vector<EntityID> seen;
        registry.each<Pos, Tag>([&](EntityID id, Pos &, Tag &) { seen.push_back(id); });
        CHECK(seen.size() == 2);
        CHECK(contains(seen, all));
        CHECK(contains(seen, posTag));

        seen.clear();
        registry.each<Pos, Tag, Vel>([&](EntityID id, Pos &, Tag &, Vel &) { seen.push_back(id); });
        REQUIRE(seen.size() == 1);
        CHECK(seen.front() == all);

        seen.clear();
        registry.each<Pos>([&](EntityID id, Pos &) { seen.push_back(id); });
        CHECK(seen.size() == 3);
        CHECK_FALSE(contains(seen, tagVel));
    }

    TEST_CASE("each passes references that change the stored components in place")
    {
        Registry registry;
        EntityID a = registry.create();
        EntityID b = registry.create();
        registry.add<Pos>(a, Pos{1, 1});
        registry.add<Vel>(a, Vel{5});
        registry.add<Pos>(b, Pos{2, 2});

        registry.each<Pos, Vel>([](EntityID, Pos &pos, const Vel &vel) { pos.x += vel.dx; });
        registry.each<Pos>([](EntityID, Pos &pos) { pos.y *= 10; });

        CHECK(registry.get<Pos>(a)->x == 6);
        CHECK(registry.get<Pos>(a)->y == 10);
        CHECK(registry.get<Pos>(b)->x == 2);
        CHECK(registry.get<Pos>(b)->y == 20);
    }

    TEST_CASE("each gives the same entities whichever pool is smallest or listed first")
    {
        Registry registry;
        std::vector<EntityID> tagged;
        for (int i = 0; i < 12; ++i)
        {
            EntityID e = registry.create();
            registry.add<Pos>(e, Pos{i, 0});
            if (i % 4 == 0)
            {
                registry.add<Tag>(e);
                tagged.push_back(e);
            }
        }
        // A Tag-only entity makes neither pool a subset of the other.
        registry.add<Tag>(registry.create());

        auto visit = [&](auto query) {
            std::vector<EntityID> seen;
            query(seen);
            std::sort(seen.begin(), seen.end(), [](EntityID l, EntityID r) { return l.index < r.index; });
            return seen;
        };
        auto posFirst = visit([&](std::vector<EntityID> &out) {
            registry.each<Pos, Tag>([&](EntityID id, Pos &, Tag &) { out.push_back(id); });
        });
        auto tagFirst = visit([&](std::vector<EntityID> &out) {
            registry.each<Tag, Pos>([&](EntityID id, Tag &, Pos &) { out.push_back(id); });
        });

        CHECK(posFirst == tagged);
        CHECK(tagFirst == tagged);
    }

    TEST_CASE("each skips destroyed entities and visits nothing for a type with no pool")
    {
        Registry registry;
        EntityID gone = registry.create();
        EntityID kept = registry.create();
        registry.add<Pos>(gone);
        registry.add<Pos>(kept);
        registry.destroy(gone);

        int calls = 0;
        registry.each<Pos>([&](EntityID id, Pos &) {
            ++calls;
            CHECK(id == kept);
        });
        CHECK(calls == 1);

        registry.each<Tag>([&](EntityID, Tag &) { ++calls; });
        registry.each<Pos, Tag>([&](EntityID, Pos &, Tag &) { ++calls; });
        CHECK(calls == 1);
    }

    TEST_CASE("collect returns the entities each visits")
    {
        Registry registry;
        for (int i = 0; i < 6; ++i)
        {
            EntityID e = registry.create();
            registry.add<Pos>(e);
            if (i % 2 == 0)
                registry.add<Vel>(e);
        }

        std::vector<EntityID> visited;
        registry.each<Vel, Pos>([&](EntityID id, Vel &, Pos &) { visited.push_back(id); });
        CHECK(registry.collect<Vel, Pos>() == visited);
        CHECK(registry.collect<Vel, Pos>().size() == 3);
    }

    TEST_CASE("a const Registry offers get, has, each and collect")
    {
        Registry registry;
        EntityID e = registry.create();
        registry.add<Pos>(e, Pos{4, 5});
        const Registry &readOnly = registry;

        static_assert(std::is_same_v<decltype(readOnly.get<Pos>(e)), const Pos *>);
        REQUIRE(readOnly.get<Pos>(e) != nullptr);
        CHECK(readOnly.get<Pos>(e)->y == 5);
        CHECK(readOnly.get<Tag>(e) == nullptr);
        CHECK(readOnly.has<Pos>(e));
        CHECK_FALSE(readOnly.has<Tag>(e));

        int sum = 0;
        readOnly.each<Pos>([&](EntityID, const Pos &pos) { sum += pos.x + pos.y; });
        CHECK(sum == 9);
        CHECK(readOnly.collect<Pos>() == std::vector<EntityID>{e});
    }
}

} // namespace engine
