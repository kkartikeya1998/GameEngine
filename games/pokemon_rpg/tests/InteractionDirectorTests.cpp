// Tests for InteractionDirector (pokemon_rpg/domain/interaction/InteractionDirector.h):
// scripts started by InteractionRequested on the EventBus, dialogue through
// the presenter port (TestPresenter), battles through BattleDirector (B06), grants through InventoryService,
// Wait steps on update() time, aborts on MapLoaded, once per target unless
// repeatable (InteractionFlags), step types added by a test (TestSteps.h), and
// branches: choice and if run nested step lists (A11, D46), the pick menu
// of a request with several candidates (B04, D53), and who was beaten (D154).
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "TestAssets.h"
#include "TestBattleStage.h"
#include "TestPresenter.h"
#include "TestSteps.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/events/EventBus.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/content/metadata/StepRegistry.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/interaction/InteractionDirector.h"
#include "pokemon_rpg/domain/interaction/InteractionFlags.h"
#include "pokemon_rpg/domain/interaction/StepHandlers.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/domain/inventory/InventoryService.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/inventory/InventoryComponent.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/events/WorldEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;

namespace
{
    struct Fixture
    {
        std::unique_ptr<AssetDatabase> assets = TestAssets::makeItemAssets();
        Registry registry;
        EventBus events;
        HealthService health{registry};
        InventoryService inventory{registry, health, *assets, events, 128.f};
        TestPresenter presenter;
        InteractionFlags flags;
        GameConfig config;
        Random random{1};
        TestBattleStage stage;
        BattleDirector battles{registry, health, *assets, events, random, config, stage};
        std::unique_ptr<InteractionDirector> director =
            std::make_unique<InteractionDirector>(registry, *assets, events, inventory, battles, presenter, flags);
        EntityID player = registry.create();
        EntityID npc = registry.create();

        Fixture()
        {
            config.battle.ending = 0.f; // a battle ends with the last faint
            registry.add<InventoryComponent>(player);
        }

        int potions() const { return inventory.count(player, "potion"); }
        int balls() const { return inventory.count(player, "ball"); }

        // The player and the npc can battle: creatures with 20 HP, 1 tile apart.
        void makeCreatures()
        {
            for (EntityID id : {player, npc})
            {
                registry.add<CreatureComponent>(id);
                registry.add<HealthComponent>(id, 20, 20);
            }
            registry.add<PositionComponent>(player, 0.f, 0.f);
            registry.add<PositionComponent>(npc, config.tileSize, 0.f);
        }

        // The same with the npc as the leader of a team: itself alone, as the
        // stage here makes nobody. Its battle has a field, and so all the phases.
        void makeLeader()
        {
            makeCreatures();
            registry.add<TeamComponent>(npc).field = {{-320.f, -320.f}, {640.f, 640.f}};
            stage.party = {npc};
        }

        // Steps the battle until `done()`; whether it was in time.
        template <typename Done>
        bool battleUntil(Done done)
        {
            for (int i = 0; i < 1200 && !done(); ++i)
                battles.update(1.f / 60.f);
            return done();
        }
        bool battleInto(BattlePhase phase)
        {
            return battleUntil([&] { return battles.phase() == phase; });
        }

        // The running battle to its end: `loser` faints. Both have full HP afterwards.
        void fight(EntityID loser)
        {
            REQUIRE(battleInto(BattlePhase::Fighting));
            registry.get<HealthComponent>(loser)->currentHP = 0;
            REQUIRE(battleUntil([&] { return !battles.isRunning(); }));
            registry.get<HealthComponent>(loser)->currentHP = 20;
        }

        // Ends the running battle as the director would see it in its next step.
        void knockOut(EntityID id)
        {
            registry.get<HealthComponent>(id)->currentHP = 0;
            battles.update(1.f / 60.f);
        }

        void give(const char *item, int quantity) { (void)inventory.grant(player, item, quantity); } // can't fail here

        // InteractionSystem's request, delivered as in PokemonGame::onFrameEnd.
        // targetKey: the npc's placement (MapSpawner); "" = not tracked.
        void request(const std::string &interactionId, const std::string &targetKey = "1/map_objects/0")
        {
            events.publish(InteractionRequested::one(player, npc, interactionId, targetKey));
            events.dispatch();
        }

        // A press with several interactions in reach (B04), in this order.
        void offer(std::vector<InteractionCandidate> candidates)
        {
            events.publish(InteractionRequested{player, std::move(candidates)});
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
        CHECK(f.events.subscriberCount<MapLoaded>() == 2); // this director's and the fixture's BattleDirector

        f.director.reset(); // GameSession destroyed

        CHECK(f.events.subscriberCount<InteractionRequested>() == 0);
        CHECK(f.events.subscriberCount<MapLoaded>() == 1); // only the BattleDirector's is left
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

    TEST_CASE("the battle step fights the target - Won runs the won list, then the script goes on")
    {
        Fixture f;
        f.makeCreatures();
        f.request("battleThenGift");
        CHECK(f.battles.isRunning());
        CHECK(f.director->isRunning()); // the script waits on the battle
        CHECK(f.presenter.dialogues.empty());

        f.battles.update(1.f / 60.f); // both have HP, 1 tile apart: it goes on
        CHECK(f.battles.isRunning());

        f.knockOut(f.npc);
        CHECK_FALSE(f.battles.isRunning());
        CHECK(f.presenter.dialogues == std::vector<std::string>{"You won!"});
        CHECK(f.potions() == 0); // after the won list
        REQUIRE(f.presenter.finishDialogue());
        CHECK(f.potions() == 1);
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("Lost runs the lost list, Fled its empty list, and either way the script goes on")
    {
        Fixture f;
        f.makeCreatures();
        f.request("battleThenGift", ""); // not tracked: it may run again
        f.knockOut(f.player);
        CHECK(f.presenter.dialogues == std::vector<std::string>{"You lost..."});
        REQUIRE(f.presenter.finishDialogue());
        CHECK(f.potions() == 1);
        CHECK(f.registry.get<HealthComponent>(f.player)->currentHP == 20); // restored

        f.request("battleThenGift", "");
        REQUIRE(f.battles.isRunning());
        f.registry.get<PositionComponent>(f.player)->x = 8 * f.config.tileSize; // 7 tiles from the npc
        f.battles.update(1.f / 60.f);
        CHECK_FALSE(f.battles.isRunning());
        CHECK(f.presenter.dialogues.size() == 1); // fled: nothing shown
        CHECK(f.potions() == 2);
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("Caught runs the caught list, and then the script goes on (WP10)")
    {
        Fixture f; // creatures without a species, so without a name: the text stays as it is
        f.makeCreatures();
        f.request("battleThenGift");
        REQUIRE(f.battles.canWithdraw(f.npc));
        f.battles.withdraw(f.npc);
        f.registry.destroy(f.npc);
        CHECK(f.presenter.dialogues.empty());
        f.battles.update(1.f / 60.f);
        CHECK(f.presenter.dialogues == std::vector<std::string>{"{caught} is caught!"});
        REQUIRE(f.presenter.finishDialogue());
        CHECK(f.potions() == 1);
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("a battle step whose target can't battle is skipped, and the script goes on")
    {
        Fixture f; // the npc is no creature
        f.registry.add<CreatureComponent>(f.player);
        f.registry.add<HealthComponent>(f.player, 20, 20);
        f.request("battleThenGift");
        CHECK_FALSE(f.battles.isRunning());
        CHECK(f.presenter.dialogues.empty());
        CHECK(f.potions() == 1);
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("a battle that ends because its opponent stopped existing runs no list, and the script goes on")
    {
        Fixture f;
        f.makeCreatures();
        f.request("battleThenGift");
        f.registry.destroy(f.npc);
        f.battles.update(1.f / 60.f);
        CHECK(f.presenter.dialogues.empty());
        CHECK(f.potions() == 1);
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("MapLoaded during a battle aborts it and the script: no list runs, and the battle can start again")
    {
        Fixture f;
        f.makeCreatures();
        f.request("battleThenGift");
        REQUIRE(f.battles.isRunning());
        f.events.publish(MapLoaded{"second", f.player, f.registry.create()});
        f.events.dispatch();
        CHECK_FALSE(f.battles.isRunning());
        CHECK_FALSE(f.director->isRunning());
        f.battles.update(1.f / 60.f);
        CHECK(f.presenter.dialogues.empty());
        CHECK(f.potions() == 0);

        f.request("battleThenGift"); // aborted: not completed
        CHECK(f.battles.isRunning());
    }

    TEST_CASE("a request while a battle runs is dropped: the battle is inside a running script")
    {
        Fixture f;
        f.makeCreatures();
        f.request("battleThenGift");
        f.request("giftPotion", "elsewhere");
        CHECK(f.potions() == 0);
        f.knockOut(f.npc);
        REQUIRE(f.presenter.finishDialogue());
        CHECK(f.potions() == 1); // the battle script's grant only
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

    TEST_CASE("an Alert step publishes Alerted for the target, shows no dialogue and waits its seconds")
    {
        Fixture f;
        std::vector<Alerted> alerts;
        engine::Subscription seen = f.events.subscribe<Alerted>([&](const Alerted &a) { alerts.push_back(a); });
        f.request("alertThenGift"); // alerts for 0.5 s
        f.events.dispatch();
        REQUIRE(alerts.size() == 1);
        CHECK(alerts[0].entity == f.npc);
        CHECK(alerts[0].seconds == 0.5f);
        CHECK(f.presenter.dialogues.empty()); // nothing pushed over gameplay
        CHECK(f.director->isRunning());

        f.director->update(0.3f);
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

        f.events.publish(InteractionRequested::one(newPlayer, f.npc, "giftPotion", "1/map_objects/0"));
        f.events.dispatch(); // a new script starts with the new actor
        CHECK(f.inventory.count(newPlayer, "potion") == 1);
    }

    TEST_CASE("a request whose actor died in a map load is ignored")
    {
        Fixture f;
        // InteractionSystem published it in the tick that then applied a map change.
        f.events.publish(InteractionRequested::one(f.player, f.npc, "dialogueThenGift", "1/map_objects/0"));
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
        HealthService health{registry};
        InventoryService inventory{registry, health, *assets, events, 128.f};
        TestPresenter presenter;
        InteractionFlags flags;
        GameConfig config;
        Random random{1};
        TestBattleStage stage;
        BattleDirector battles{registry, health, *assets, events, random, config, stage};
        TestSteps::Log log;
        InteractionDirector director(registry, *assets, events, inventory, battles, presenter, flags,
                                     TestSteps::handlers(log));
        const EntityID player = registry.create();
        registry.add<InventoryComponent>(player);

        events.publish(InteractionRequested::one(player, registry.create(), "countThenSignal", "1/map_objects/0"));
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
        HealthService health{registry};
        InventoryService inventory{registry, health, *assets, events, 128.f};
        TestPresenter presenter;
        InteractionFlags flags;
        GameConfig config;
        Random random{1};
        TestBattleStage stage;
        BattleDirector battles{registry, health, *assets, events, random, config, stage};
        InteractionDirector director(registry, *assets, events, inventory, battles, presenter, flags); // built-in handlers only
        const EntityID player = registry.create();
        registry.add<InventoryComponent>(player);

        events.publish(InteractionRequested::one(player, registry.create(), "countThenGift", "1/map_objects/0"));
        events.dispatch();
        CHECK(inventory.count(player, "potion") == 1);
        CHECK_FALSE(director.isRunning());
    }

    // FORMAT §8.5, with the fixture's items.
    TEST_CASE("the trade takes the potion and gives a ball, and refuses without a potion")
    {
        Fixture f;
        SUBCASE("with a potion")
        {
            f.give("potion", 1);
            f.request("trade");
            REQUIRE(f.presenter.choices.size() == 1);
            CHECK(f.presenter.choices[0].text == "Trade a Potion for a Ball?");
            CHECK(f.presenter.choices[0].labels == std::vector<std::string>{"Yes", "No"});
            CHECK(f.director->isRunning()); // waits on the choice

            REQUIRE(f.presenter.choose(0));
            CHECK(f.potions() == 0);
            CHECK(f.balls() == 1);
            CHECK(f.presenter.dialogues == std::vector<std::string>{"Deal."});
            REQUIRE(f.presenter.finishDialogue());
            CHECK_FALSE(f.director->isRunning());
        }
        SUBCASE("without a potion")
        {
            f.request("trade");
            REQUIRE(f.presenter.choose(0));
            CHECK(f.balls() == 0);
            CHECK(f.presenter.dialogues == std::vector<std::string>{"No Potion."});
            REQUIRE(f.presenter.finishDialogue());
            CHECK_FALSE(f.director->isRunning());
        }
        SUBCASE("declined")
        {
            f.give("potion", 1);
            f.request("trade");
            REQUIRE(f.presenter.choose(1));
            CHECK(f.potions() == 1);
            CHECK(f.balls() == 0);
            CHECK(f.presenter.dialogues == std::vector<std::string>{"Bye."});
        }
    }

    TEST_CASE("nested branches run in order, and each list goes on after the step that entered it")
    {
        Fixture f;
        SUBCASE("then, then the inner else")
        {
            f.give("potion", 1);
            f.request("nestedBranches");
            REQUIRE(f.presenter.finishDialogue()); // "before"
            REQUIRE(f.presenter.choose(0));
            while (f.presenter.finishDialogue())
            {
            }
            CHECK(f.presenter.dialogues ==
                  std::vector<std::string>{"before", "one potion", "end of then", "end of A", "after"});
        }
        SUBCASE("then, then the inner then")
        {
            f.give("potion", 2);
            f.request("nestedBranches");
            REQUIRE(f.presenter.finishDialogue());
            REQUIRE(f.presenter.choose(0));
            while (f.presenter.finishDialogue())
            {
            }
            CHECK(f.presenter.dialogues ==
                  std::vector<std::string>{"before", "two potions", "end of then", "end of A", "after"});
        }
        SUBCASE("else")
        {
            f.request("nestedBranches");
            REQUIRE(f.presenter.finishDialogue());
            REQUIRE(f.presenter.choose(0));
            while (f.presenter.finishDialogue())
            {
            }
            CHECK(f.presenter.dialogues == std::vector<std::string>{"before", "no potion", "end of A", "after"});
        }
        SUBCASE("an empty option")
        {
            f.request("nestedBranches");
            REQUIRE(f.presenter.finishDialogue());
            REQUIRE(f.presenter.choose(1));
            REQUIRE(f.presenter.finishDialogue());
            CHECK(f.presenter.dialogues == std::vector<std::string>{"before", "after"});
        }
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("a map change inside a branch aborts the whole script, and its open choice no longer resumes it")
    {
        Fixture f;
        f.give("potion", 1);
        f.request("nestedBranches");
        REQUIRE(f.presenter.finishDialogue());
        REQUIRE(f.presenter.choose(0)); // now in "then", on the inner dialogue
        REQUIRE(f.presenter.openDialogues() == 1);

        f.events.publish(MapLoaded{"second", f.player, f.registry.create()});
        f.events.dispatch();
        CHECK_FALSE(f.director->isRunning());
        REQUIRE(f.presenter.finishDialogue());
        CHECK(f.presenter.dialogues == std::vector<std::string>{"before", "one potion"});

        // A choice open when the map changes does nothing when it is answered.
        f.request("trade");
        REQUIRE(f.presenter.openChoices() == 1);
        f.events.publish(MapLoaded{"second", f.player, f.registry.create()});
        f.events.dispatch();
        REQUIRE(f.presenter.choose(0));
        CHECK(f.potions() == 1);
        CHECK(f.balls() == 0);
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("a choice answered twice counts once")
    {
        Fixture f;
        f.give("potion", 2);
        f.request("trade");
        REQUIRE(f.presenter.everyChoice.size() == 1);
        const IInteractionPresenter::ChosenFn answer = f.presenter.everyChoice[0];
        answer(0);
        answer(0); // a presenter that calls back twice
        CHECK(f.balls() == 1);
        CHECK(f.potions() == 1);
        CHECK(f.presenter.dialogues == std::vector<std::string>{"Deal."});
    }

    TEST_CASE("a one-shot script is completed by whichever branch it took")
    {
        Fixture f;
        f.request("declinableGift");
        REQUIRE(f.presenter.choose(1)); // "No"
        CHECK_FALSE(f.director->isRunning());
        CHECK(f.flags.completed("1/map_objects/0", "declinableGift"));
        f.request("declinableGift");
        CHECK(f.presenter.openChoices() == 0); // not offered again
        CHECK(f.potions() == 0);
    }

    TEST_CASE("two candidates open the pick menu with their labels and Cancel, and the picked one runs")
    {
        Fixture f;
        f.offer({{f.npc, "giftPotion", "route/npc", "Fox: Gift"}, {f.npc, "repeatableGift", "route/npc", ""}});
        REQUIRE(f.presenter.choices.size() == 1);
        CHECK(f.presenter.choices[0].text.empty());
        CHECK(f.presenter.choices[0].labels ==
              std::vector<std::string>{"Fox: Gift", "repeatableGift", "Cancel"}); // no label: the interaction id
        CHECK(f.director->isRunning()); // while the menu is open
        CHECK(f.potions() == 0);

        REQUIRE(f.presenter.choose(0));
        CHECK(f.potions() == 1);
        CHECK(f.flags.completed("route/npc", "giftPotion"));
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("Cancel runs nothing, and the next request runs")
    {
        Fixture f;
        f.offer({{f.npc, "giftPotion", "route/npc", "Gift"}, {f.npc, "repeatableGift", "route/npc", "Again"}});
        REQUIRE(f.presenter.choose(2)); // Cancel
        CHECK(f.potions() == 0);
        CHECK(f.flags.size() == 0);
        CHECK_FALSE(f.director->isRunning());

        f.offer({{f.npc, "giftPotion", "route/npc", "Gift"}, {f.npc, "repeatableGift", "route/npc", "Again"}});
        REQUIRE(f.presenter.choose(1));
        CHECK(f.potions() == 1);
    }

    TEST_CASE("completed one-shots are dropped, and a single candidate left runs at once")
    {
        Fixture f;
        f.flags.markCompleted("route/npc", "giftPotion");
        f.offer({{f.npc, "giftPotion", "route/npc", "Gift"},
                 {f.npc, "noSuchInteraction", "route/npc", "Nothing"},
                 {f.npc, "repeatableGift", "route/npc", "Again"}});
        CHECK(f.presenter.choices.empty());
        CHECK(f.potions() == 1); // repeatableGift ran

        f.flags.markCompleted("route/npc", "dialogueThenGift");
        f.offer({{f.npc, "giftPotion", "route/npc", "Gift"}, {f.npc, "dialogueThenGift", "route/npc", "Talk"}});
        CHECK(f.presenter.choices.empty()); // none left: ignored
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("a request while the pick menu is open is dropped")
    {
        Fixture f;
        f.offer({{f.npc, "giftPotion", "route/npc", "Gift"}, {f.npc, "repeatableGift", "route/npc", "Again"}});
        f.request("giftPotion", "other/sign");
        f.offer({{f.npc, "giftPotion", "other/npc", "Gift"}, {f.npc, "repeatableGift", "other/npc", "Again"}});
        CHECK(f.potions() == 0);
        CHECK(f.presenter.choices.size() == 1);
        CHECK(f.presenter.openChoices() == 1);

        REQUIRE(f.presenter.choose(1));
        CHECK(f.potions() == 1);
    }

    TEST_CASE("of more than three candidates the menu shows the first three, then Cancel")
    {
        Fixture f;
        f.offer({{f.npc, "giftPotion", "a", "A"},
                 {f.npc, "repeatableGift", "b", "B"},
                 {f.npc, "dialogueThenGift", "c", "C"},
                 {f.npc, "battleThenGift", "d", "D"}});
        REQUIRE(f.presenter.choices.size() == 1);
        CHECK(f.presenter.choices[0].labels == std::vector<std::string>{"A", "B", "C", "Cancel"});
        REQUIRE(f.presenter.choose(3)); // Cancel, not the fourth candidate
        CHECK_FALSE(f.battles.isRunning());
        CHECK_FALSE(f.director->isRunning());
    }

    TEST_CASE("MapLoaded closes the pick menu: a later answer runs nothing")
    {
        Fixture f;
        f.offer({{f.npc, "giftPotion", "route/npc", "Gift"}, {f.npc, "repeatableGift", "route/npc", "Again"}});
        f.events.publish(MapLoaded{"second", f.player, f.registry.create()});
        f.events.dispatch();
        CHECK_FALSE(f.director->isRunning());

        REQUIRE(f.presenter.choose(0));
        CHECK(f.potions() == 0);
        CHECK_FALSE(f.director->isRunning());
        f.request("giftPotion"); // the director takes requests again
        CHECK(f.potions() == 1);
    }

    TEST_CASE("target() is the target of the candidate that runs")
    {
        Fixture f;
        std::vector<EntityID> targets;
        StepHandlers handlers = StepHandlers::withBuiltinSteps();
        handlers.add<DialogueStep>(
            [&](const DialogueStep &, StepContext &ctx)
            {
                targets.push_back(ctx.target());
                return StepStatus::Done;
            });
        f.director = std::make_unique<InteractionDirector>(f.registry, *f.assets, f.events, f.inventory, f.battles,
                                                           f.presenter, f.flags, std::move(handlers));
        const EntityID sign = f.registry.create();

        f.request("dialogueThenGift"); // the npc
        CHECK(targets == std::vector<EntityID>{f.npc, f.npc});

        targets.clear();
        f.offer({{f.npc, "repeatableGift", "route/npc", "Gift"}, {sign, "dialogueThenGift", "route/sign", "Read"}});
        REQUIRE(f.presenter.choose(1));
        CHECK(targets == std::vector<EntityID>{sign, sign});
    }

    TEST_CASE("a leader fights again after a loss, and once it is beaten only talks, after a map change too")
    {
        using Lines = std::vector<std::string>;
        const std::string key = "start/leader";
        Fixture f;
        f.makeLeader();

        f.request("teamBattle", key);
        REQUIRE(f.presenter.finishDialogue());
        REQUIRE(f.battles.isRunning());
        f.fight(f.player);
        CHECK(f.presenter.dialogues == Lines{"Let's see!", "Come back."});
        REQUIRE(f.presenter.finishDialogue());
        CHECK_FALSE(f.director->isRunning());
        CHECK_FALSE(f.flags.beaten(key));

        f.presenter.dialogues.clear();
        f.request("teamBattle", key);
        REQUIRE(f.presenter.finishDialogue());
        REQUIRE(f.battles.isRunning());
        f.fight(f.npc);
        CHECK(f.presenter.dialogues == Lines{"Let's see!", "Well fought!"});
        CHECK(f.flags.beaten(key));
        REQUIRE(f.presenter.finishDialogue());
        CHECK_FALSE(f.director->isRunning());

        const auto onlyTalks = [&]
        {
            f.presenter.dialogues.clear();
            f.request("teamBattle", key);
            CHECK(f.presenter.dialogues == Lines{"You are strong!"});
            REQUIRE(f.presenter.finishDialogue());
            CHECK_FALSE(f.battles.isRunning());
            CHECK_FALSE(f.director->isRunning());
        };
        onlyTalks();
        f.events.publish(MapLoaded{"second", f.player, f.registry.create()});
        f.events.dispatch();
        onlyTalks();
        CHECK(f.flags.size() == 0); // no one-shot has completed

        f.presenter.dialogues.clear();
        f.request("teamBattle", "start/other"); // another target isn't beaten
        CHECK(f.presenter.dialogues == Lines{"Let's see!"});
    }

    TEST_CASE("only a won battle against a tracked leader counts as beaten, at once for an if in the same script")
    {
        Fixture f;
        std::string key = "start/npc";
        std::string line = "Not beaten.";
        SUBCASE("won")
        {
            f.makeLeader();
            f.request("battleThenAsk", key);
            f.fight(f.npc);
            line = "Beaten.";
        }
        SUBCASE("won, but not placed by a scene")
        {
            key.clear();
            f.makeLeader();
            f.request("battleThenAsk", key);
            f.fight(f.npc);
        }
        SUBCASE("lost")
        {
            f.makeLeader();
            f.request("battleThenAsk", key);
            f.fight(f.player);
        }
        SUBCASE("aborted: the leader stopped existing")
        {
            f.makeLeader();
            f.request("battleThenAsk", key);
            REQUIRE(f.battleInto(BattlePhase::Fighting));
            f.registry.destroy(f.npc);
            REQUIRE(f.battleUntil([&] { return !f.battles.isRunning(); }));
        }
        SUBCASE("refused: the leader has no HP")
        {
            f.makeLeader();
            f.registry.get<HealthComponent>(f.npc)->currentHP = 0;
            f.request("battleThenAsk", key);
            CHECK_FALSE(f.battles.isRunning());
        }
        SUBCASE("won against one that leads no team")
        {
            f.makeCreatures();
            f.request("battleThenAsk", key);
            f.fight(f.npc);
        }
        SUBCASE("fled from one that leads no team")
        {
            f.makeCreatures();
            f.request("battleThenAsk", key);
            REQUIRE(f.battles.isRunning());
            f.registry.get<PositionComponent>(f.player)->x = 8 * f.config.tileSize; // 7 tiles from the npc
            f.battles.update(1.f / 60.f);
            CHECK_FALSE(f.battles.isRunning());
        }
        CHECK(f.presenter.dialogues == std::vector<std::string>{line});
        CHECK(f.flags.beaten(key) == (line == "Beaten."));
        CHECK_FALSE(f.flags.beaten(""));
        CHECK(f.flags.size() == 0);
    }

    TEST_CASE("every built-in step type has a built-in handler")
    {
        const auto types = StepRegistry::withBuiltinSteps().types();
        REQUIRE_FALSE(types.empty());
        CHECK(StepHandlers::withBuiltinSteps().missing(types) == std::vector<std::string>{});
    }
}

} // namespace pokemon_rpg
