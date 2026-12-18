// Tests for ItemPickup (pokemon_rpg/ecs/interaction/ItemPickup.h) and the
// two grant paths (world pickup, interaction GrantItem step) through
// InventoryService and the EventBus.
#include <doctest/doctest.h>

#include <vector>

#include "TestAssets.h"
#include "TestBattleStage.h"
#include "TestEvents.h"
#include "engine/ecs/Registry.h"
#include "engine/utility/Random.h"
#include "TestPresenter.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/interaction/InteractionDirector.h"
#include "pokemon_rpg/domain/interaction/InteractionFlags.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/inventory/InventoryService.h"
#include "pokemon_rpg/ecs/interaction/ItemPickup.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/ecs/inventory/InventoryComponent.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/events/InventoryEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EntityID;
using engine::EventBus;
using engine::Random;
using engine::Registry;

namespace
{
    struct PickupFixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        Registry registry;
        EventBus events;
        HealthService health{registry};
        InventoryService inventory{registry, health, *assets, events, 128.f};
        // What GameSession::itemGrant() does, minus the logging.
        ItemGrantFn grant = [this](EntityID owner, const std::string &itemId, int quantity)
        { return inventory.grant(owner, itemId, quantity).ok(); };
        EntityID player = registry.create();
        EntityID worldItem = registry.create();

        PickupFixture()
        {
            registry.add<InventoryComponent>(player);
            registry.add<WorldItemComponent>(worldItem, "potion", 2);
        }

        int potions() { return inventory.count(player, "potion"); }

        std::vector<ItemGranted> drainPickups() { return TestEvents::drain<ItemGranted>(events); }
    };

    // The session-side objects that react to a frame's events.
    struct Session
    {
        TestPresenter presenter;
        InteractionFlags flags;
        GameConfig config;
        Random random{1};
        TestBattleStage stage;
        BattleDirector battles;
        InteractionDirector interactions;

        explicit Session(PickupFixture &f)
            : battles(f.registry, f.health, *f.assets, f.events, random, config, stage),
              interactions(f.registry, *f.assets, f.events, f.inventory, battles, presenter, flags)
        {
        }
    };
}

TEST_SUITE("ItemPickup")
{
    TEST_CASE("pickup grants the item, publishes ItemGranted and destroys the world item")
    {
        PickupFixture f;
        ItemPickup::pickup(f.registry, f.grant, f.player, f.worldItem);

        CHECK(f.potions() == 2);
        CHECK_FALSE(f.registry.alive(f.worldItem));

        auto picked = f.drainPickups();
        REQUIRE(picked.size() == 1);
        CHECK(picked[0].owner == f.player);
        CHECK(picked[0].itemId == "potion");
        CHECK(picked[0].quantity == 2);
    }

    TEST_CASE("pickup by an entity without an inventory does nothing")
    {
        PickupFixture f;
        EntityID noInventory = f.registry.create();
        ItemPickup::pickup(f.registry, f.grant, noInventory, f.worldItem);

        CHECK(f.registry.alive(f.worldItem));
        CHECK(f.drainPickups().empty());
    }

    TEST_CASE("pickup of an entity that is not a world item does nothing")
    {
        PickupFixture f;
        EntityID notAnItem = f.registry.create();
        ItemPickup::pickup(f.registry, f.grant, f.player, notAnItem);

        CHECK(f.registry.alive(notAnItem));
        CHECK(f.potions() == 0);
    }

    // Was a should_fail test in S02 (the event handler added the item again
    // on the pickup event). Fixed in S04: ItemGranted is a fact (D1).
    TEST_CASE("a pickup grants exactly once after the frame's events are processed")
    {
        PickupFixture f;
        Session session(f);

        ItemPickup::pickup(f.registry, f.grant, f.player, f.worldItem);
        f.events.dispatch();

        CHECK(f.potions() == 2);
    }

    TEST_CASE("an interaction GrantItem step grants exactly once after the frame's events are processed")
    {
        PickupFixture f;
        Session session(f);

        f.events.publish(InteractionRequested::one(f.player, f.worldItem, "giftPotion", ""));
        f.events.dispatch(); // runs the script (its only step grants 1 potion) and delivers ItemGranted

        CHECK(f.potions() == 1);
    }
}

} // namespace pokemon_rpg
