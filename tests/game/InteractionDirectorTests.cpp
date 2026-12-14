// Tests for InteractionDirector (game/domain/interaction/InteractionDirector.h):
// scripts started by InteractionRequested on the EventBus, dialogue and battle
// through the presenter port (TestPresenter), grants through InventoryService,
// Wait steps on update() time, aborts on MapLoaded, once per target unless
// repeatable (InteractionFlags), and step types added by a test (TestSteps.h).
#include <doctest/doctest.h>

#include <memory>

#include "TestAssets.h"
#include "TestPresenter.h"
#include "TestSteps.h"
#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "game/domain/interaction/InteractionDirector.h"
#include "game/domain/interaction/InteractionFlags.h"
#include "game/domain/inventory/InventoryService.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/events/GameEvents.h"

namespace
{
    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        Registry registry;
        EventBus events;
        InventoryService inventory{registry, *assets, events, 128.f};
        TestPresenter presenter;
        InteractionFlags flags;
        std::unique_ptr<InteractionDirector> director =
            std::make_unique<InteractionDirector>(registry, *assets, events, inventory, presenter, flags);
        EntityID player = registry.create();
        EntityID npc = registry.create();

        Fixture() { registry.add<InventoryComponent>(player); }

        int potions() const { return inventory.count(player, "potion"); }

        // InteractionSystem's request, delivered as in PokemonGame::OnFrameEnd.
        // targetKey: the npc's placement (MapSpawner); "" = not tracked.
        void request(const std::string &interactionId, const std::string &targetKey = "1/map_objects/0")
        {
            events.publish(InteractionRequested{player, npc, interactionId, targetKey});
            events.dispatch();
        }
    };
}

TEST_SUITE("InteractionDirector")
{
    TEST_CASE("it subscribes on construction and unsubscribes when destroyed")
    {
        Fixture f;
        CHECK(f.events.subscriberCount<InteractionRequested>() == 1);
        CHECK(f.events.subscriberCount<MapLoaded>() == 1);

        f.director.reset(); // GameSession destroyed

        CHECK(f.events.subscriberCount<InteractionRequested>() == 0);
        CHECK(f.events.subscriberCount<MapLoaded>() == 0);
        f.request("giftPotion"); // nobody left to run it
        CHECK(f.potions() == 0);
    }

    TEST_CASE("the gift script shows a dialogue, grants after it ends, then shows the next")
    {
        Fixture f;
        f.request("dialogueThenGift");
        REQUIRE(f.presenter.dialogues == std::vector<std::string>{"Take this."});
        CHECK(f.director->isRunning());
        CHECK(f.potions() == 0); // waits on the dialogue

        REQUIRE(f.presenter.finishDialogue());
        CHECK(f.potions() == 1);
        CHECK(f.presenter.dialogues == std::vector<std::string>{"Take this.", "Good luck."});
        CHECK(f.director->isRunning());

        REQUIRE(f.presenter.finishDialogue());
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.potions() == 1);

        f.request("giftPotion"); // a new script can start
        CHECK(f.potions() == 2);
    }

    TEST_CASE("a battle that finishes inside startBattle continues the script without recursion")
    {
        Fixture f;
        f.request("battleThenGift");
        CHECK(f.presenter.battles == std::vector<std::string>{"rival"});
        CHECK(f.potions() == 1);
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("a Wait step advances only with time passed to update")
    {
        Fixture f;
        f.request("waitThenGift"); // waits 0.5 s
        CHECK(f.director->isRunning());

        f.director->update(0.3f);
        CHECK(f.potions() == 0);
        f.events.dispatch(); // frames where gameplay is frozen call no update: nothing moves
        CHECK(f.potions() == 0);

        f.director->update(0.3f);
        CHECK(f.potions() == 1);
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("a request while a script runs is ignored")
    {
        Fixture f;
        f.request("dialogueThenGift");
        f.request("giftPotion");
        CHECK(f.potions() == 0);
        CHECK(f.presenter.dialogues.size() == 1);
    }

    TEST_CASE("an unknown interaction id starts nothing")
    {
        Fixture f;
        f.request("noSuchInteraction");
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.presenter.dialogues.empty());
    }

    TEST_CASE("MapLoaded aborts the running script, and its open dialogue no longer resumes it")
    {
        Fixture f;
        f.request("dialogueThenGift");
        REQUIRE(f.presenter.openDialogues() == 1);

        // GameSession applied a map change: the old player and npc ids are dead.
        f.registry.clear();
        const EntityID newPlayer = f.registry.create();
        f.registry.add<InventoryComponent>(newPlayer);
        f.events.publish(MapLoaded{"second", newPlayer, f.registry.create()});
        f.events.dispatch();
        CHECK_FALSE(f.director->isRunning());

        REQUIRE(f.presenter.finishDialogue()); // the dialogue that was open closes
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.presenter.dialogues.size() == 1); // the script did not continue

        f.events.publish(InteractionRequested{newPlayer, f.npc, "giftPotion", "1/map_objects/0"});
        f.events.dispatch(); // a new script starts with the new actor
        CHECK(f.inventory.count(newPlayer, "potion") == 1);
    }

    TEST_CASE("a request whose actor died in a map load is ignored")
    {
        Fixture f;
        // InteractionSystem published it in the tick that then applied a map change.
        f.events.publish(InteractionRequested{f.player, f.npc, "dialogueThenGift", "1/map_objects/0"});
        f.registry.clear();
        f.events.dispatch();

        CHECK_FALSE(f.director->isRunning());
        CHECK(f.presenter.dialogues.empty());
    }

    TEST_CASE("a dialogue that ends after the director is destroyed does nothing")
    {
        Fixture f;
        f.request("dialogueThenGift");
        REQUIRE(f.presenter.openDialogues() == 1);

        f.director.reset();
        CHECK(f.presenter.finishDialogue()); // must not touch the destroyed director
        CHECK(f.potions() == 0);
    }

    TEST_CASE("a one-shot script does not run again for the same target")
    {
        Fixture f;
        f.request("giftPotion");
        CHECK(f.potions() == 1);
        CHECK(f.flags.completed("1/map_objects/0", "giftPotion"));

        f.request("giftPotion"); // E on the same target again: nothing
        CHECK(f.potions() == 1);
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.flags.size() == 1);
    }

    TEST_CASE("a one-shot script runs once for each target")
    {
        Fixture f;
        f.request("giftPotion", "1/map_objects/0");
        f.request("giftPotion", "1/wild_pokemon/0");
        f.request("giftPotion", "1/wild_pokemon/0");
        CHECK(f.potions() == 2);
        CHECK(f.flags.size() == 2);
    }

    TEST_CASE("a repeatable script runs again for the same target")
    {
        Fixture f;
        f.request("repeatableGift");
        f.request("repeatableGift");
        CHECK(f.potions() == 2);
        CHECK(f.flags.size() == 0);
    }

    TEST_CASE("a request without a target key is not tracked")
    {
        Fixture f;
        f.request("giftPotion", "");
        f.request("giftPotion", "");
        CHECK(f.potions() == 2);
        CHECK(f.flags.size() == 0);
    }

    TEST_CASE("a one-shot is completed when its last step ends, not when it starts")
    {
        Fixture f;
        f.request("dialogueThenGift");
        REQUIRE(f.presenter.finishDialogue());
        CHECK(f.flags.size() == 0); // granted, but the last dialogue is still open

        REQUIRE(f.presenter.finishDialogue());
        CHECK(f.flags.completed("1/map_objects/0", "dialogueThenGift"));
    }

    TEST_CASE("an aborted one-shot is not completed and runs again, and completion survives MapLoaded")
    {
        Fixture f;
        f.request("giftPotion"); // completed before the map change
        f.request("dialogueThenGift");
        f.events.publish(MapLoaded{"second", f.player, f.registry.create()});
        f.events.dispatch();
        REQUIRE_FALSE(f.director->isRunning());

        f.request("dialogueThenGift");
        CHECK(f.director->isRunning());
        CHECK(f.presenter.dialogues.size() == 2); // shown again

        CHECK(f.flags.completed("1/map_objects/0", "giftPotion"));
        REQUIRE(f.presenter.finishDialogue()); // the aborted script's dialogue: ignored
        REQUIRE(f.presenter.finishDialogue());
        REQUIRE(f.presenter.finishDialogue());
        CHECK(f.potions() == 2);
        CHECK_FALSE(f.director->isRunning());
    }

    // S21's "done when": the director has no case for "count" or "signal".
    TEST_CASE("step types added by a test run without changes to the director")
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"custom_steps"}, TestSteps::registry());
        Registry registry;
        EventBus events;
        InventoryService inventory{registry, *assets, events, 128.f};
        TestPresenter presenter;
        InteractionFlags flags;
        TestSteps::Log log;
        InteractionDirector director(registry, *assets, events, inventory, presenter, flags, TestSteps::handlers(log));
        const EntityID player = registry.create();
        registry.add<InventoryComponent>(player);

        events.publish(InteractionRequested{player, registry.create(), "countThenSignal", "1/map_objects/0"});
        events.dispatch();
        CHECK(log.count == 2);
        REQUIRE(log.signals.size() == 1);
        CHECK(director.isRunning()); // the signal step is Running

        log.signals[0]();
        CHECK(log.count == 5);
        CHECK_FALSE(director.isRunning());
        CHECK(flags.completed("1/map_objects/0", "countThenSignal"));
    }

    TEST_CASE("a step type without a handler is skipped and the script goes on")
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeAssets({"custom_steps"}, TestSteps::registry());
        Registry registry;
        EventBus events;
        InventoryService inventory{registry, *assets, events, 128.f};
        TestPresenter presenter;
        InteractionFlags flags;
        InteractionDirector director(registry, *assets, events, inventory, presenter, flags); // built-in handlers only
        const EntityID player = registry.create();
        registry.add<InventoryComponent>(player);

        events.publish(InteractionRequested{player, registry.create(), "countThenGift", "1/map_objects/0"});
        events.dispatch();
        CHECK(inventory.count(player, "potion") == 1);
        CHECK_FALSE(director.isRunning());
    }
}
