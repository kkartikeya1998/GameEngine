// Tests for InventoryService (pokemon_rpg/domain/inventory/InventoryService.h), the
// only code that mutates InventoryComponent (D1), and the item effects use()
// applies (ItemEffectHandlers, D32).
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "TestAssets.h"
#include "TestEvents.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/content/metadata/ItemEffects.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/inventory/InventoryService.h"
#include "pokemon_rpg/domain/items/ItemEffectHandlers.h"
#include "pokemon_rpg/ecs/inventory/InventoryComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/events/InventoryEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EntityID;
using engine::EventBus;
using engine::JsonReader;
using engine::PositionComponent;
using engine::Registry;

namespace
{
    constexpr float kTileSize = 64.f; // not the game's 128, so the popup test sees the injected value

    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        Registry registry;
        EventBus events;
        HealthService health{registry};
        InventoryService inventory{registry, health, *assets, events, kTileSize};
        EntityID owner = registry.create();

        Fixture() { registry.add<InventoryComponent>(owner); }

        // Dispatches the bus and returns the delivered events of type E.
        template <typename E>
        std::vector<E> drain() { return TestEvents::drain<E>(events); }

        void give(const char *itemId, int quantity)
        {
            REQUIRE(inventory.grant(owner, itemId, quantity).ok());
            (void)drain<ItemGranted>(); // setup only: discard the grant's fact
        }
    };
}

TEST_SUITE("InventoryService")
{
    TEST_CASE("grant adds the items and publishes exactly one ItemGranted")
    {
        Fixture f;
        auto granted = f.inventory.grant(f.owner, "potion", 2);
        REQUIRE(granted.ok());
        CHECK(granted.value() == 2);
        CHECK(f.inventory.count(f.owner, "potion") == 2);

        auto facts = f.drain<ItemGranted>();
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
        CHECK(f.drain<ItemGranted>().empty());
    }

    TEST_CASE("grant of a quantity below 1 fails with no side effects")
    {
        Fixture f;
        auto granted = f.inventory.grant(f.owner, "potion", 0);
        REQUIRE_FALSE(granted.ok());
        CHECK(granted.error().code == InventoryErrorCode::InvalidQuantity);
        CHECK(f.inventory.stacks(f.owner).empty());
        CHECK(f.drain<ItemGranted>().empty());
    }

    TEST_CASE("take removes the quantity, from every stack it needs, and publishes nothing")
    {
        Fixture f;
        f.give("potion", 3);
        f.give("ball", 1);
        auto taken = f.inventory.take(f.owner, "potion", 2);
        REQUIRE(taken.ok());
        CHECK(taken.value() == 2);
        CHECK(f.inventory.count(f.owner, "potion") == 1);
        CHECK(f.inventory.count(f.owner, "ball") == 1);
        CHECK(f.drain<ItemGranted>().empty());
        CHECK(f.drain<ItemUsed>().empty());

        REQUIRE(f.inventory.take(f.owner, "potion", 1).ok()); // the last one
        CHECK(f.inventory.count(f.owner, "potion") == 0);
    }

    TEST_CASE("take is all or nothing: too few, a quantity below 1 or no inventory change nothing")
    {
        Fixture f;
        f.give("potion", 1);
        auto tooMany = f.inventory.take(f.owner, "potion", 2);
        REQUIRE_FALSE(tooMany.ok());
        CHECK(tooMany.error().code == InventoryErrorCode::NotEnough);
        CHECK(f.inventory.count(f.owner, "potion") == 1);

        auto none = f.inventory.take(f.owner, "ball", 1);
        REQUIRE_FALSE(none.ok());
        CHECK(none.error().code == InventoryErrorCode::NotEnough);

        auto zero = f.inventory.take(f.owner, "potion", 0);
        REQUIRE_FALSE(zero.ok());
        CHECK(zero.error().code == InventoryErrorCode::InvalidQuantity);

        auto noInventory = f.inventory.take(f.registry.create(), "potion", 1);
        REQUIRE_FALSE(noInventory.ok());
        CHECK(noInventory.error().code == InventoryErrorCode::NoInventory);
        CHECK(f.inventory.count(f.owner, "potion") == 1);
    }

    TEST_CASE("use removes one, heals up to max HP, spawns a timed popup and publishes ItemUsed")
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
        CHECK(f.registry.collect<LifetimeComponent>().size() == 1);

        auto facts = f.drain<ItemUsed>();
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

        auto popups = f.registry.collect<LifetimeComponent, PositionComponent>();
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
        CHECK(f.registry.collect<LifetimeComponent>().empty());
    }

    // Was a should_fail test in S02 (handleItemUsed healed with nothing to
    // spend). Fixed in S04: use() removes first and fails if none is left.
    TEST_CASE("use with none of the item left fails and does not heal")
    {
        Fixture f;
        f.registry.add<HealthComponent>(f.owner, 5, 20);

        auto used = f.inventory.use(f.owner, "potion");
        REQUIRE_FALSE(used.ok());
        CHECK(used.error().code == InventoryErrorCode::NotInInventory);
        CHECK(f.registry.get<HealthComponent>(f.owner)->currentHP == 5);
        CHECK(f.drain<ItemUsed>().empty());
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

    TEST_CASE("an item's effects apply in order and the heals add up")
    {
        Fixture f;
        f.give("doubleHeal", 1);
        f.registry.add<HealthComponent>(f.owner, 5, 20);

        auto used = f.inventory.use(f.owner, "doubleHeal");
        REQUIRE(used.ok());
        CHECK(used.value().healed == 7);
        CHECK(f.registry.get<HealthComponent>(f.owner)->currentHP == 12);
    }

    TEST_CASE("an interaction effect requests its script with the user as actor and no target key")
    {
        Fixture f;
        f.give("giftBox", 1);

        REQUIRE(f.inventory.use(f.owner, "giftBox").ok());
        const auto requests = f.drain<InteractionRequested>();
        REQUIRE(requests.size() == 1);
        CHECK(requests[0].actor == f.owner);
        REQUIRE(requests[0].candidates.size() == 1);
        CHECK(requests[0].candidates[0].interactionId == "giftPotion");
        CHECK(requests[0].candidates[0].targetKey.empty()); // not tracked: runs on every use
        CHECK(f.inventory.count(f.owner, "giftBox") == 0);
    }

    // S22: a new effect type needs no change to InventoryService.
    TEST_CASE("an effect type added by a test is applied, and one without a handler is skipped")
    {
        struct ShoutEffect : ItemEffect
        {
            std::string text;
        };
        ItemEffectRegistry types = ItemEffectRegistry::withBuiltinEffects();
        types.add<ShoutEffect>("shout",
                               [](JsonReader &in)
                               {
                                   ShoutEffect e;
                                   e.text = in.required<std::string>("text");
                                   return e;
                               });
        auto assets = TestAssets::makeAssets({"custom_effects"}, StepRegistry::withBuiltinSteps(), types);

        std::vector<std::string> shouts;
        ItemEffectHandlers handlers = ItemEffectHandlers::withBuiltinEffects();
        handlers.add<ShoutEffect>([&shouts](const ShoutEffect &e, ItemUseContext &) { shouts.push_back(e.text); });

        for (bool withHandler : {true, false})
        {
            CAPTURE(withHandler);
            Registry registry;
            EventBus events;
            HealthService health{registry};
            InventoryService inventory = withHandler
                                             ? InventoryService{registry, health, *assets, events, kTileSize, handlers}
                                             : InventoryService{registry, health, *assets, events, kTileSize};
            const EntityID owner = registry.create();
            registry.add<InventoryComponent>(owner);
            registry.add<HealthComponent>(owner, 5, 20);
            REQUIRE(inventory.grant(owner, "horn", 1).ok());

            auto used = inventory.use(owner, "horn");
            REQUIRE(used.ok());
            CHECK(used.value().healed == 2); // the heal after the shout still applies
        }
        CHECK(shouts == std::vector<std::string>{"Hey!"}); // only the run with the handler
    }

    TEST_CASE("every built-in item effect type has a built-in handler")
    {
        const auto types = ItemEffectRegistry::withBuiltinEffects().types();
        REQUIRE_FALSE(types.empty());
        CHECK(ItemEffectHandlers::withBuiltinEffects().missing(types) == std::vector<std::string>{});
    }
}

} // namespace pokemon_rpg
