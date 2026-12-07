// Tests for InventoryService (game/domain/inventory/InventoryService.h), the
// only code that mutates InventoryComponent (D1).
#include <doctest/doctest.h>

#include <type_traits>
#include <vector>

#include "TestAssets.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "game/domain/inventory/InventoryService.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/ecs/tbd/HealthComponent.h"
#include "game/ecs/tbd/LifetimeComponent.h"

namespace
{
    constexpr float kTileSize = 64.f; // not the game's 128, so the popup test sees the injected value

    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        Registry registry;
        EventQueue<GameEvent> events;
        InventoryService inventory{registry, *assets, events, kTileSize};
        EntityID owner = registry.create();

        Fixture() { registry.add<InventoryComponent>(owner); }

        // Drains the queue and returns the events of type E.
        template <typename E>
        std::vector<E> drain()
        {
            std::vector<E> out;
            events.Drain([&](const auto &e)
                         {
                if constexpr (std::is_same_v<std::decay_t<decltype(e)>, E>)
                    out.push_back(e); });
            return out;
        }

        void give(const char *itemId, int quantity)
        {
            REQUIRE(inventory.grant(owner, itemId, quantity).ok());
            (void)drain<ItemPickedUp>(); // setup only: discard the grant's fact
        }
    };
}

TEST_SUITE("InventoryService")
{
    TEST_CASE("grant adds the items and pushes exactly one ItemPickedUp")
    {
        Fixture f;
        auto granted = f.inventory.grant(f.owner, "potion", 2);
        REQUIRE(granted.ok());
        CHECK(granted.value() == 2);
        CHECK(f.inventory.count(f.owner, "potion") == 2);

        auto facts = f.drain<ItemPickedUp>();
        REQUIRE(facts.size() == 1);
        CHECK(facts[0].owner == f.owner);
        CHECK(facts[0].itemId == "potion");
        CHECK(facts[0].quantity == 2);
    }

    TEST_CASE("grant to an entity without an inventory fails with no side effects")
    {
        Fixture f;
        EntityID other = f.registry.create();
        auto granted = f.inventory.grant(other, "potion", 1);
        REQUIRE_FALSE(granted.ok());
        CHECK(granted.error().code == InventoryErrorCode::NoInventory);
        CHECK(f.drain<ItemPickedUp>().empty());
    }

    TEST_CASE("grant of a quantity below 1 fails with no side effects")
    {
        Fixture f;
        auto granted = f.inventory.grant(f.owner, "potion", 0);
        REQUIRE_FALSE(granted.ok());
        CHECK(granted.error().code == InventoryErrorCode::InvalidQuantity);
        CHECK(f.inventory.stacks(f.owner).empty());
        CHECK(f.drain<ItemPickedUp>().empty());
    }

    TEST_CASE("use removes one, heals up to max HP, spawns a timed popup and pushes ItemConsumed")
    {
        Fixture f;
        f.give("potion", 2);
        f.registry.add<HealthComponent>(f.owner, 15, 20);
        f.registry.add<PositionComponent>(f.owner, 0.f, 0.f);

        auto used = f.inventory.use(f.owner, "potion");
        REQUIRE(used.ok());
        CHECK(used.value().itemId == "potion");
        CHECK(used.value().healed == 5);
        CHECK(f.inventory.count(f.owner, "potion") == 1);
        CHECK(f.registry.get<HealthComponent>(f.owner)->currentHP == 20);
        CHECK(f.registry.view<LifetimeComponent>().size() == 1);

        auto facts = f.drain<ItemConsumed>();
        REQUIRE(facts.size() == 1);
        CHECK(facts[0].owner == f.owner);
        CHECK(facts[0].itemId == "potion");
    }

    TEST_CASE("the heal popup starts half a tile above the owner, using the injected tile size")
    {
        Fixture f;
        f.give("potion", 1);
        f.registry.add<HealthComponent>(f.owner, 15, 20);
        f.registry.add<PositionComponent>(f.owner, 200.f, 100.f);

        REQUIRE(f.inventory.use(f.owner, "potion").ok());

        auto popups = f.registry.view<LifetimeComponent, PositionComponent>();
        REQUIRE(popups.size() == 1);
        const auto *pos = f.registry.get<PositionComponent>(popups[0]);
        CHECK(pos->x == doctest::Approx(200.f));
        CHECK(pos->y == doctest::Approx(100.f - kTileSize * 0.5f));
    }

    TEST_CASE("use of a non-healing item only removes it")
    {
        Fixture f;
        f.give("ball", 1);
        f.registry.add<HealthComponent>(f.owner, 5, 20);

        auto used = f.inventory.use(f.owner, "ball");
        REQUIRE(used.ok());
        CHECK(used.value().healed == 0);
        CHECK(f.inventory.stacks(f.owner).empty());
        CHECK(f.registry.get<HealthComponent>(f.owner)->currentHP == 5);
    }

    TEST_CASE("use with no HealthComponent removes the item and drops the heal")
    {
        Fixture f;
        f.give("potion", 1);

        auto used = f.inventory.use(f.owner, "potion");
        REQUIRE(used.ok());
        CHECK(used.value().healed == 0);
        CHECK(f.inventory.stacks(f.owner).empty());
        CHECK(f.registry.view<LifetimeComponent>().empty());
    }

    // Was a should_fail test in S02 (handleItemConsumed healed with nothing to
    // spend). Fixed in S04: use() removes first and fails if none is left.
    TEST_CASE("use with none of the item left fails and does not heal")
    {
        Fixture f;
        f.registry.add<HealthComponent>(f.owner, 5, 20);

        auto used = f.inventory.use(f.owner, "potion");
        REQUIRE_FALSE(used.ok());
        CHECK(used.error().code == InventoryErrorCode::NotInInventory);
        CHECK(f.registry.get<HealthComponent>(f.owner)->currentHP == 5);
        CHECK(f.drain<ItemConsumed>().empty());
    }

    TEST_CASE("using the last potion succeeds once, then fails")
    {
        Fixture f;
        f.give("potion", 1);
        f.registry.add<HealthComponent>(f.owner, 5, 20);

        CHECK(f.inventory.use(f.owner, "potion").ok());
        CHECK(f.inventory.count(f.owner, "potion") == 0);
        CHECK_FALSE(f.inventory.use(f.owner, "potion").ok());
        CHECK(f.registry.get<HealthComponent>(f.owner)->currentHP == 15);
    }

    TEST_CASE("use by an entity without an inventory fails")
    {
        Fixture f;
        EntityID other = f.registry.create();
        auto used = f.inventory.use(other, "potion");
        REQUIRE_FALSE(used.ok());
        CHECK(used.error().code == InventoryErrorCode::NoInventory);
    }

    TEST_CASE("stacks and count read the owner's inventory, and are empty without one")
    {
        Fixture f;
        f.give("potion", 2);
        f.give("ball", 1);

        auto stacks = f.inventory.stacks(f.owner);
        REQUIRE(stacks.size() == 2);
        CHECK(stacks[0].itemId == "potion");
        CHECK(stacks[1].itemId == "ball");
        CHECK(f.inventory.count(f.owner, "ball") == 1);

        EntityID other = f.registry.create();
        CHECK(f.inventory.stacks(other).empty());
        CHECK(f.inventory.count(other, "potion") == 0);
    }
}
