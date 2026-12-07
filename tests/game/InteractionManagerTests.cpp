// Tests for InteractionManager (game/ecs/interaction/InteractionManager.h) on
// the EventBus (S12): it subscribes itself, and a script advances in the
// dispatch that delivers DialogueFinished, while the dialogue is still on top.
#include <doctest/doctest.h>

#include <memory>

#include "TestAssets.h"
#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "engine/input/InputManager.h"
#include "engine/state/StateMachine.h"
#include "engine/time/FrameTime.h"
#include "engine/time/GameClock.h"
#include "game/core/GameConfig.h"
#include "game/core/GameContext.h"
#include "game/core/Random.h"
#include "game/domain/inventory/InventoryService.h"
#include "game/ecs/interaction/InteractionManager.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/state/DialogueState.h"

namespace
{
    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        Registry registry;
        EventBus events;
        InventoryService inventory{registry, *assets, events, 128.f};
        InputManager input;
        StateMachine<IGameState> states;
        GameClock clock;
        GameConfig config;
        Random random{1};
        GameContext ctx{EngineServices{input, *assets, states, clock}, events, config, random};
        EntityID player = registry.create();
        EntityID npc = registry.create();
        std::unique_ptr<InteractionManager> interactions = std::make_unique<InteractionManager>(
            ctx, [this](EntityID owner, const std::string &itemId, int quantity)
            { return inventory.grant(owner, itemId, quantity).ok(); });

        Fixture() { registry.add<InventoryComponent>(player); }

        int potions() const { return inventory.count(player, "potion"); }

        // The dialogue on top of the stack, or null.
        const DialogueState *topDialogue() const { return dynamic_cast<const DialogueState *>(states.Top()); }

        // Applies queued stack operations, as the end of a frame's Update does.
        void applyStack() { states.Update(FrameTime{}); }
    };
}

TEST_SUITE("InteractionManager")
{
    TEST_CASE("it subscribes on construction and unsubscribes when destroyed")
    {
        Fixture f;
        CHECK(f.events.subscriberCount<InteractionRequested>() == 1);
        CHECK(f.events.subscriberCount<DialogueFinished>() == 1);
        CHECK(f.events.subscriberCount<BattleFinished>() == 1);
        CHECK(f.events.subscriberCount<MapLoaded>() == 1);

        f.interactions.reset(); // GameplayState::OnExit

        CHECK(f.events.subscriberCount<InteractionRequested>() == 0);
        CHECK(f.events.subscriberCount<DialogueFinished>() == 0);
        CHECK(f.events.subscriberCount<BattleFinished>() == 0);
        CHECK(f.events.subscriberCount<MapLoaded>() == 0);
        f.events.publish(InteractionRequested{f.player, f.npc, "giftPotion"});
        CHECK_NOTHROW(f.events.dispatch()); // nobody left to run it
        CHECK(f.potions() == 0);
    }

    TEST_CASE("DialogueFinished published while an overlay is on top advances the script in the same dispatch")
    {
        Fixture f;
        f.events.publish(InteractionRequested{f.player, f.npc, "dialogueThenGift"});
        f.events.dispatch(); // frame N, OnFrameEnd: the first dialogue is queued
        f.applyStack();      // frame N+1, end of Update: it is pushed
        REQUIRE(f.topDialogue() != nullptr);
        CHECK(f.potions() == 0);

        // Published with the dialogue still on top (and gameplay frozen below).
        f.events.publish(DialogueFinished{});
        f.events.dispatch();

        CHECK(f.potions() == 1);             // the grant step ran in this dispatch
        CHECK(f.topDialogue() != nullptr);   // without waiting for the overlay to pop
    }

    TEST_CASE("the gift script runs dialogue, grant, dialogue in real frame order")
    {
        Fixture f;
        f.events.publish(InteractionRequested{f.player, f.npc, "dialogueThenGift"});
        f.events.dispatch();
        f.applyStack();
        const DialogueState *first = f.topDialogue();
        REQUIRE(first != nullptr);

        // DialogueState::Update on confirm: publish, then pop (applied at the
        // end of Update); PokemonGame::OnFrameEnd then dispatches.
        f.events.publish(DialogueFinished{});
        f.states.Pop();
        f.applyStack();
        CHECK(f.states.Empty());
        f.events.dispatch();
        CHECK(f.potions() == 1);

        f.applyStack(); // next frame: the second dialogue is pushed
        const DialogueState *second = f.topDialogue();
        REQUIRE(second != nullptr);

        f.events.publish(DialogueFinished{});
        f.states.Pop();
        f.applyStack();
        f.events.dispatch(); // the script ends
        f.applyStack();
        CHECK(f.states.Empty());
        CHECK(f.potions() == 1);

        f.events.publish(InteractionRequested{f.player, f.npc, "giftPotion"});
        f.events.dispatch(); // a new script can start
        CHECK(f.potions() == 2);
    }

    TEST_CASE("the battle stub's BattleFinished is delivered in a later round of the same dispatch")
    {
        Fixture f;
        f.events.publish(InteractionRequested{f.player, f.npc, "battleThenGift"});
        f.events.dispatch();
        CHECK(f.potions() == 1);
        CHECK(f.events.pendingCount() == 0);
    }

    TEST_CASE("DialogueFinished with no script waiting does nothing")
    {
        Fixture f;
        f.events.publish(DialogueFinished{});
        f.events.dispatch();
        CHECK(f.potions() == 0);
        CHECK(f.states.Empty());
    }

    TEST_CASE("MapLoaded aborts the active script, and its dialogue's DialogueFinished no longer resumes it")
    {
        Fixture f;
        f.events.publish(InteractionRequested{f.player, f.npc, "dialogueThenGift"});
        f.events.dispatch();
        f.applyStack();
        REQUIRE(f.topDialogue() != nullptr); // waiting on the first dialogue
        REQUIRE(f.interactions->isRunning());

        // GameSession applied a map change: the old player and npc ids are dead.
        f.registry.clear();
        const EntityID newPlayer = f.registry.create();
        f.registry.add<InventoryComponent>(newPlayer);
        f.events.publish(MapLoaded{2, newPlayer, f.registry.create()});
        f.events.dispatch();
        CHECK_FALSE(f.interactions->isRunning());

        f.events.publish(DialogueFinished{}); // the open dialogue is closed
        f.events.dispatch();
        CHECK_FALSE(f.interactions->isRunning());
        CHECK(f.inventory.count(newPlayer, "potion") == 0); // the grant step never ran

        // A new script starts from the beginning with the new actor.
        f.events.publish(InteractionRequested{newPlayer, f.npc, "giftPotion"});
        f.events.dispatch();
        CHECK(f.inventory.count(newPlayer, "potion") == 1);
    }
}
