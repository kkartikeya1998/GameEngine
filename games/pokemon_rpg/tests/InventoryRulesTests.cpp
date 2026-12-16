// Characterization tests for InventoryRules (pokemon_rpg/ecs/inventory/InventoryRules.h),
// the stacking rules InventoryService applies. Item use is tested in
// InventoryServiceTests.cpp.
#include <doctest/doctest.h>

#include "TestAssets.h"
#include "TestUnvalidatedAssets.h"
#include "pokemon_rpg/ecs/inventory/InventoryComponent.h"
#include "pokemon_rpg/ecs/inventory/InventoryRules.h"

namespace pokemon_rpg
{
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

TEST_SUITE("InventoryRules")
{
    TEST_CASE("addItem opens a stack in an empty inventory")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;

        CHECK(InventoryRules::addItem(inv, *assets, "potion", 2) == 0);
        CHECK(quantities(inv, "potion") == std::vector<int>{2});
    }

    TEST_CASE("addItem tops up an existing stack before opening a new one")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventoryRules::addItem(inv, *assets, "ball", 2);
        InventoryRules::addItem(inv, *assets, "ball", 2);

        CHECK(quantities(inv, "ball") == std::vector<int>{3, 1});
    }

    TEST_CASE("addItem splits a large grant into maxStack-sized stacks")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;

        InventoryRules::addItem(inv, *assets, "ball", 7);
        CHECK(quantities(inv, "ball") == std::vector<int>{3, 3, 1});
        CHECK(InventoryRules::countItem(inv, "ball") == 7);
    }

    TEST_CASE("addItem has no capacity limit and always returns 0 overflow")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        CHECK(InventoryRules::addItem(inv, *assets, "ball", 300) == 0);
        CHECK(InventoryRules::countItem(inv, "ball") == 300);
    }

    TEST_CASE("addItem on an item id missing from metadata stacks to 99")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventoryRules::addItem(inv, *assets, "unknown", 100);
        CHECK(quantities(inv, "unknown") == std::vector<int>{99, 1});
    }

    // S03 guard: maxStack 0 used to loop forever (every new stack took 0).
    // Validation rejects it at load (S18); the guard stays for metadata that
    // skips validation (D28), so this loads the broken fixture unvalidated.
    TEST_CASE("addItem treats maxStack 0 as 1 instead of hanging")
    {
        auto assets = TestAssets::makeUnvalidatedAssets({"broken/values"});
        InventoryComponent inv;
        CHECK(InventoryRules::addItem(inv, *assets, "zeroStack", 3) == 0);
        CHECK(quantities(inv, "zeroStack") == std::vector<int>{1, 1, 1});
    }

    TEST_CASE("addItem treats a negative maxStack as 1")
    {
        auto assets = TestAssets::makeUnvalidatedAssets({"broken/values"});
        InventoryComponent inv;
        InventoryRules::addItem(inv, *assets, "negativeStack", 1);
        InventoryRules::addItem(inv, *assets, "negativeStack", 1);
        CHECK(quantities(inv, "negativeStack") == std::vector<int>{1, 1});
    }

    TEST_CASE("different items keep separate stacks")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventoryRules::addItem(inv, *assets, "potion", 1);
        InventoryRules::addItem(inv, *assets, "ball", 1);

        CHECK(inv.items.size() == 2);
        CHECK(InventoryRules::countItem(inv, "potion") == 1);
        CHECK(InventoryRules::countItem(inv, "ball") == 1);
    }

    TEST_CASE("removeItem takes across stacks, erases emptied stacks and returns the amount removed")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventoryRules::addItem(inv, *assets, "ball", 7); // 3, 3, 1

        CHECK(InventoryRules::removeItem(inv, "ball", 4) == 4);
        CHECK(quantities(inv, "ball") == std::vector<int>{2, 1});
    }

    TEST_CASE("removeItem removes only what is there")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        InventoryRules::addItem(inv, *assets, "potion", 2);

        CHECK(InventoryRules::removeItem(inv, "potion", 5) == 2);
        CHECK(inv.items.empty());
        CHECK(InventoryRules::removeItem(inv, "potion", 1) == 0);
        CHECK(InventoryRules::removeItem(inv, "missing", 1) == 0);
    }

    TEST_CASE("hasItem and countItem")
    {
        auto assets = TestAssets::makeItemAssets();
        InventoryComponent inv;
        CHECK_FALSE(InventoryRules::hasItem(inv, "potion"));
        CHECK(InventoryRules::countItem(inv, "potion") == 0);

        InventoryRules::addItem(inv, *assets, "potion", 3);
        CHECK(InventoryRules::hasItem(inv, "potion"));
        CHECK(InventoryRules::countItem(inv, "potion") == 3);
    }
}

} // namespace pokemon_rpg
