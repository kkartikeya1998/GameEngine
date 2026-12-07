// Tests for ItemPickupSystem (game/ecs/interaction/ItemPickupSystem.h) and the
// two grant paths (world pickup, interaction GrantItem step) through
// InventoryService and GameplayEventHandler.
#include <doctest/doctest.h>

#include <type_traits>
#include <vector>

#include "TestAssets.h"
#include "engine/ecs/Registry.h"
#include "engine/input/InputManager.h"
#include "engine/state/StateMachine.h"
#include "engine/time/GameClock.h"
#include "game/core/GameConfig.h"
#include "game/core/GameContext.h"
#include "game/core/Random.h"
#include "game/domain/inventory/InventoryService.h"
#include "game/ecs/interaction/InteractionManager.h"
#include "game/ecs/interaction/ItemPickupSystem.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/events/GameplayEventHandler.h"

namespace
{
    struct PickupFixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        Registry registry;
        EventQueue<GameEvent> events;
        InventoryService inventory{registry, *assets, events, 128.f};
        // What GameController::itemGrant() does, minus the logging.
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

        std::vector<ItemPickedUp> drainPickups()
        {
            std::vector<ItemPickedUp> picked;
            events.Drain([&](const auto &e)
                         {
                if constexpr (std::is_same_v<std::decay_t<decltype(e)>, ItemPickedUp>)
                    picked.push_back(e); });
            return picked;
        }
    };

    // The gameplay-side objects that process a frame's events.
    struct Session
    {
        InputManager input;
        StateMachine<IGameState> states;
        GameClock clock;
        GameConfig config;
        Random random{1};
        GameContext ctx;
        InteractionManager interactions;
        GameplayEventHandler handler;

        explicit Session(PickupFixture &f)
            : ctx{EngineServices{input, *f.assets, states, clock}, f.events, config, random},
              interactions(ctx, f.grant),
              handler(f.events, interactions)
        {
        }
    };
}

TEST_SUITE("ItemPickupSystem")
{
    TEST_CASE("pickup grants the item, pushes ItemPickedUp and destroys the world item")
    {
        PickupFixture f;
        ItemPickupSystem::pickup(f.registry, f.grant, f.player, f.worldItem);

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
        ItemPickupSystem::pickup(f.registry, f.grant, noInventory, f.worldItem);

        CHECK(f.registry.alive(f.worldItem));
        CHECK(f.drainPickups().empty());
    }

    TEST_CASE("pickup of an entity that is not a world item does nothing")
    {
        PickupFixture f;
        EntityID notAnItem = f.registry.create();
        ItemPickupSystem::pickup(f.registry, f.grant, f.player, notAnItem);

        CHECK(f.registry.alive(notAnItem));
        CHECK(f.potions() == 0);
    }

    // Was a should_fail test in S02 (GameplayEventHandler added the item again
    // on ItemPickedUp). Fixed in S04: ItemPickedUp is a fact (D1).
    TEST_CASE("a pickup grants exactly once after the frame's events are processed")
    {
        PickupFixture f;
        Session session(f);

        ItemPickupSystem::pickup(f.registry, f.grant, f.player, f.worldItem);
        session.handler.Process();

        CHECK(f.potions() == 2);
    }

    TEST_CASE("an interaction GrantItem step grants exactly once after the frame's events are processed")
    {
        PickupFixture f;
        Session session(f);

        f.events.Push(InteractionRequested{f.player, f.worldItem, "giftPotion"});
        session.handler.Process(); // runs the script: its only step grants 1 potion
        session.handler.Process(); // delivers the ItemPickedUp fact

        CHECK(f.potions() == 1);
    }
}
