// Characterization tests for InventorySystem (game/ecs/inventory/InventorySystem.h).
#include <doctest/doctest.h>

#include "TestAssets.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/ecs/inventory/InventorySystem.h"
#include "game/ecs/tbd/HealthComponent.h"
#include "game/ecs/tbd/LifetimeComponent.h"

namespace
{
    std::vector<int> quantities(const InventoryComponent &inv, const std::string &itemId)
    {
        std::vector<int> out;
        for (const auto &s : inv.items)
            if (s.itemId == itemId)
                out.push_back(s.quantity);
        return out;
    }
}

TEST_SUITE("InventorySystem")
{
    TEST_CASE("addItem opens a stack in an empty inventory")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;

        CHECK(InventorySystem::addItem(inv, *assets, "potion", 2) == 0);
        CHECK(quantities(inv, "potion") == std::vector<int>{2});
    }

    TEST_CASE("addItem tops up an existing stack before opening a new one")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventorySystem::addItem(inv, *assets, "ball", 2);
        InventorySystem::addItem(inv, *assets, "ball", 2);

        CHECK(quantities(inv, "ball") == std::vector<int>{3, 1});
    }

    TEST_CASE("addItem splits a large grant into maxStack-sized stacks")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;

        InventorySystem::addItem(inv, *assets, "ball", 7);
        CHECK(quantities(inv, "ball") == std::vector<int>{3, 3, 1});
        CHECK(InventorySystem::countItem(inv, "ball") == 7);
    }

    TEST_CASE("addItem has no capacity limit and always returns 0 overflow")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        CHECK(InventorySystem::addItem(inv, *assets, "ball", 300) == 0);
        CHECK(InventorySystem::countItem(inv, "ball") == 300);
    }

    TEST_CASE("addItem on an item id missing from metadata stacks to 99")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventorySystem::addItem(inv, *assets, "unknown", 100);
        CHECK(quantities(inv, "unknown") == std::vector<int>{99, 1});
    }

    // S03 guard: maxStack 0 used to loop forever (every new stack took 0).
    TEST_CASE("addItem treats maxStack 0 as 1 instead of hanging")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        CHECK(InventorySystem::addItem(inv, *assets, "zeroStack", 3) == 0);
        CHECK(quantities(inv, "zeroStack") == std::vector<int>{1, 1, 1});
    }

    TEST_CASE("addItem treats a negative maxStack as 1")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventorySystem::addItem(inv, *assets, "negativeStack", 1);
        InventorySystem::addItem(inv, *assets, "negativeStack", 1);
        CHECK(quantities(inv, "negativeStack") == std::vector<int>{1, 1});
    }

    TEST_CASE("different items keep separate stacks")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventorySystem::addItem(inv, *assets, "potion", 1);
        InventorySystem::addItem(inv, *assets, "ball", 1);

        CHECK(inv.items.size() == 2);
        CHECK(InventorySystem::countItem(inv, "potion") == 1);
        CHECK(InventorySystem::countItem(inv, "ball") == 1);
    }

    TEST_CASE("removeItem takes across stacks, erases emptied stacks and returns the amount removed")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventorySystem::addItem(inv, *assets, "ball", 7); // 3, 3, 1

        CHECK(InventorySystem::removeItem(inv, "ball", 4) == 4);
        CHECK(quantities(inv, "ball") == std::vector<int>{2, 1});
    }

    TEST_CASE("removeItem removes only what is there")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventorySystem::addItem(inv, *assets, "potion", 2);

        CHECK(InventorySystem::removeItem(inv, "potion", 5) == 2);
        CHECK(inv.items.empty());
        CHECK(InventorySystem::removeItem(inv, "potion", 1) == 0);
        CHECK(InventorySystem::removeItem(inv, "missing", 1) == 0);
    }

    TEST_CASE("hasItem and countItem")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        CHECK_FALSE(InventorySystem::hasItem(inv, "potion"));
        CHECK(InventorySystem::countItem(inv, "potion") == 0);

        InventorySystem::addItem(inv, *assets, "potion", 3);
        CHECK(InventorySystem::hasItem(inv, "potion"));
        CHECK(InventorySystem::countItem(inv, "potion") == 3);
    }

    TEST_CASE("handleItemConsumed removes one, heals up to max HP and spawns a timed popup")
    {
        auto assets = TestAssets::makeItemAssets();
        Registry registry;
        EntityID owner = registry.create();
        auto &inv = registry.add<InventoryComponent>(owner);
        InventorySystem::addItem(inv, *assets, "potion", 2);
        registry.add<HealthComponent>(owner, 15, 20);
        registry.add<PositionComponent>(owner, 0.f, 0.f);

        InventorySystem::handleItemConsumed(registry, *assets, ItemConsumed{owner, "potion"});

        CHECK(InventorySystem::countItem(*registry.get<InventoryComponent>(owner), "potion") == 1);
        CHECK(registry.get<HealthComponent>(owner)->currentHP == 20);
        CHECK(registry.view<LifetimeComponent>().size() == 1);
    }

    TEST_CASE("handleItemConsumed on a non-healing item only removes it")
    {
        auto assets = TestAssets::makeItemAssets();
        Registry registry;
        EntityID owner = registry.create();
        auto &inv = registry.add<InventoryComponent>(owner);
        InventorySystem::addItem(inv, *assets, "ball", 1);
        registry.add<HealthComponent>(owner, 5, 20);

        InventorySystem::handleItemConsumed(registry, *assets, ItemConsumed{owner, "ball"});

        CHECK(registry.get<InventoryComponent>(owner)->items.empty());
        CHECK(registry.get<HealthComponent>(owner)->currentHP == 5);
    }

    TEST_CASE("handleItemConsumed with no HealthComponent removes the item and drops the heal")
    {
        auto assets = TestAssets::makeItemAssets();
        Registry registry;
        EntityID owner = registry.create();
        auto &inv = registry.add<InventoryComponent>(owner);
        InventorySystem::addItem(inv, *assets, "potion", 1);

        InventorySystem::handleItemConsumed(registry, *assets, ItemConsumed{owner, "potion"});

        CHECK(registry.get<InventoryComponent>(owner)->items.empty());
        CHECK(registry.view<LifetimeComponent>().empty());
    }

    // Known bug, fixed in S04 (InventoryService::use removes first and fails if
    // none is left). Today the heal is applied whether or not an item was removed.
    TEST_CASE("handleItemConsumed with none of the item left does not heal" * doctest::should_fail())
    {
        auto assets = TestAssets::makeItemAssets();
        Registry registry;
        EntityID owner = registry.create();
        registry.add<InventoryComponent>(owner);
        registry.add<HealthComponent>(owner, 5, 20);

        InventorySystem::handleItemConsumed(registry, *assets, ItemConsumed{owner, "potion"});

        CHECK(registry.get<HealthComponent>(owner)->currentHP == 5);
    }
}
