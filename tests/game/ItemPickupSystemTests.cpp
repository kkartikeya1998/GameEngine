// Characterization tests for ItemPickupSystem (game/ecs/interaction/ItemPickupSystem.h),
// including the pickup -> GameplayEventHandler path.
#include <doctest/doctest.h>

#include "TestAssets.h"
#include "engine/ecs/Registry.h"
#include "engine/input/InputManager.h"
#include "engine/state/StateMachine.h"
#include "engine/time/GameClock.h"
#include "game/core/GameContext.h"
#include "game/ecs/interaction/InteractionManager.h"
#include "game/ecs/interaction/ItemPickupSystem.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/ecs/inventory/InventorySystem.h"
#include "game/events/GameplayEventHandler.h"

namespace
{
    struct PickupFixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        Registry registry;
        EventQueue<GameEvent> events;
        EntityID player = registry.create();
        EntityID worldItem = registry.create();

        PickupFixture()
        {
            registry.add<InventoryComponent>(player);
            registry.add<WorldItemComponent>(worldItem, "potion", 2);
        }

        int potions() { return InventorySystem::countItem(*registry.get<InventoryComponent>(player), "potion"); }
    };
}

TEST_SUITE("ItemPickupSystem")
{
    TEST_CASE("pickup adds the item, pushes ItemPickedUp and destroys the world item")
    {
        PickupFixture f;
        ItemPickupSystem::pickup(f.registry, *f.assets, f.events, f.player, f.worldItem);

        CHECK(f.potions() == 2);
        CHECK_FALSE(f.registry.alive(f.worldItem));

        std::vector<ItemPickedUp> picked;
        f.events.Drain([&](const auto &e)
                       {
            if constexpr (std::is_same_v<std::decay_t<decltype(e)>, ItemPickedUp>)
                picked.push_back(e); });
        REQUIRE(picked.size() == 1);
        CHECK(picked[0].owner == f.player);
        CHECK(picked[0].itemId == "potion");
        CHECK(picked[0].quantity == 2);
    }

    TEST_CASE("pickup by an entity without an inventory does nothing")
    {
        PickupFixture f;
        EntityID noInventory = f.registry.create();
        ItemPickupSystem::pickup(f.registry, *f.assets, f.events, noInventory, f.worldItem);

        CHECK(f.registry.alive(f.worldItem));
        int events = 0;
        f.events.Drain([&](const auto &)
                       { ++events; });
        CHECK(events == 0);
    }

    // Known bug, fixed in S04 (D1: ItemPickedUp becomes a fact). Today pickup()
    // adds the item and GameplayEventHandler adds it again on ItemPickedUp.
    TEST_CASE("a pickup grants exactly once after the frame's events are processed" * doctest::should_fail())
    {
        PickupFixture f;
        InputManager input;
        StateMachine<IGameState> states;
        GameClock clock;
        GameContext ctx{EngineServices{input, *f.assets, states, clock}, f.events};
        InteractionManager interactions(ctx);
        GameplayEventHandler handler(f.events, *f.assets, f.registry, interactions);

        ItemPickupSystem::pickup(f.registry, *f.assets, f.events, f.player, f.worldItem);
        handler.Process();

        CHECK(f.potions() == 2);
    }
}
