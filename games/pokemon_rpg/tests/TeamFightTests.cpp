// The player's team in a battle (wild_pokemon WP12, D217, D218, D231) in a whole
// GameSession: the next one comes in for the one that fainted, a battle is lost only
// when nobody is left, who gets the exp, and the team after the battle or a map
// change. On the scenes of TestSession.h, against a wild Charmander; the team is a
// larva (level 5, leads), a moth (level 9) and a Bulbasaur (level 8). The parts by
// themselves: BattleDirectorTests, PartyServiceTests. In a field: TeamBattleTests.
#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "TestPresenter.h"
#include "TestSession.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/events/EventBus.h"
#include "engine/time/FrameTime.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/session/GameSession.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::PositionComponent;
using engine::Registry;
using engine::Subscription;
using engine::VelocityComponent;

namespace
{
    using Ids = std::vector<std::string>;

    GameConfig testConfig()
    {
        GameConfig config;
        config.tileSize = TestSession::kTileSize;
        config.battle.ending = 0.f;
        return config; // battle.sendOut: 1 s
    }

    struct Fixture
    {
        TestSession loaded{TestSession::kEvolutions};
        EventBus events;
        GameConfig config = testConfig();
        TestPresenter presenter;
        GameSession session{SessionDeps{loaded.assets, events, config, loaded.random, presenter, presenter, loaded.content},
                            "start"};
        Registry &registry = session.world().registry();
        EntityID wild{};
        Ids sentOut;                       // by every PlayerSentOut
        std::vector<BattleOutcome> ended;  // by every BattleEnded
        Subscription sentOutSub = events.subscribe<PlayerSentOut>([this](const PlayerSentOut &e)
                                                                  { sentOut.push_back(loaded.assets.idOf(e.species)); });
        Subscription endedSub = events.subscribe<BattleEnded>([this](const BattleEnded &e) { ended.push_back(e.outcome); });

        Fixture()
        {
            record("larva", 5).putOn(registry, session.player());
            registry.add<ActionComponent>(session.player());
            REQUIRE(session.party().add(session.player(), record("moth", 9)));
            REQUIRE(session.party().add(session.player(), record("bulbasaur", 8)));
        }
        Fixture(const Fixture &) = delete; // the callbacks capture `this`
        Fixture &operator=(const Fixture &) = delete;

        CreatureRecord record(const char *species, int level) const
        {
            return CreatureRecord::make(loaded.assets, loaded.assets.handle<Species>(species), level);
        }

        // Against a wild Charmander two tiles to the right, with no move.
        void startBattle()
        {
            const PositionComponent at = *registry.get<PositionComponent>(session.player());
            wild = registry.create();
            registry.add<PositionComponent>(wild, at.x + 128.f, at.y);
            registry.add<CreatureComponent>(wild, loaded.assets.handle<Species>("charmander"), 3);
            registry.add<HealthComponent>(wild, 10, 10);
            registry.add<WildComponent>(wild);
            events.publish(InteractionRequested::one(session.player(), wild, "battleThenGift"));
            events.dispatch();
            REQUIRE(session.battles().phase() == BattlePhase::Fighting);
        }

        // A frame of `steps` fixed steps, its events delivered at its end.
        void tick(const ActorIntentComponent &input = {}, int steps = 1)
        {
            FrameTime frame;
            frame.fixedDt = 1.0 / 60.0;
            frame.dt = frame.fixedDt * steps;
            frame.fixedSteps = steps;
            session.tick(frame, input);
            events.dispatch();
        }

        int &hp(EntityID id) { return registry.get<HealthComponent>(id)->currentHP; }
        int maxHp(EntityID id) const { return registry.get<HealthComponent>(id)->maxHP; }

        // The player's Pokemon has no HP left; until the next one has come in, if one does.
        void faint()
        {
            hp(session.player()) = 0;
            tick();
        }
        void faintAndReplace()
        {
            faint();
            REQUIRE(session.battles().isPlayerDown());
            for (int i = 0; i < 120 && session.battles().isPlayerDown(); ++i)
                tick();
            REQUIRE_FALSE(session.battles().isPlayerDown());
        }

        std::string leader() const
        {
            return loaded.assets.idOf(registry.get<CreatureComponent>(session.player())->species);
        }
        Ids waiting()
        {
            Ids ids;
            for (const CreatureRecord &other : session.party().others(session.player()))
                ids.push_back(loaded.assets.idOf(other.creature.species));
            return ids;
        }
        std::vector<int> waitingHp()
        {
            std::vector<int> all;
            for (const CreatureRecord &other : session.party().others(session.player()))
                all.push_back(other.health.currentHP);
            return all;
        }
    };

    ActorIntentComponent walkAndAttack()
    {
        ActorIntentComponent input;
        input.move = {1.f, 0.f};
        input.attack = AttackRequest{0, {0.f, 0.f}};
        return input;
    }

    ActorIntentComponent switchTo(std::size_t place)
    {
        ActorIntentComponent input;
        input.switchTo = place;
        return input;
    }
}

TEST_SUITE("TeamFight")
{
    TEST_CASE("the player's Pokemon faints: a pause in which nobody acts, then the first who waits is there in its place")
    {
        Fixture f;
        const EntityID player = f.session.player();
        f.registry.add<engine::SpriteAssetComponent>(player, "no_set", engine::RenderLayer::Characters);
        f.registry.add<engine::SpriteFrameComponent>(player, "still", "still.png", engine::IntRect{{0, 0}, {16, 16}}, 16);
        f.startBattle();
        const PositionComponent at = *f.registry.get<PositionComponent>(player);
        f.registry.get<CombatantComponent>(player)->cooldowns.fill(5.f);

        f.faint();
        CHECK(f.session.battles().phase() == BattlePhase::SendOut);
        CHECK(f.session.battles().isPlayerDown());
        CHECK(f.leader() == "larva"); // not yet
        CHECK(FaintEffect::isHidden(f.registry, player));
        CHECK(f.registry.collect<FaintComponent>().size() == 1); // it is seen fainting
        CHECK_FALSE(f.registry.has<HealthBarComponent>(player));

        for (int i = 0; i < 30; ++i)
            f.tick(walkAndAttack());
        CHECK(f.registry.get<PositionComponent>(player)->x == at.x);
        CHECK(f.session.battles().isPlayerDown());
        CHECK(f.sentOut.empty());

        for (int i = 0; i < 60 && f.session.battles().isPlayerDown(); ++i)
            f.tick();
        CHECK(f.session.battles().phase() == BattlePhase::Fighting);
        CHECK(f.sentOut == Ids{"moth"});
        CHECK(f.session.player() == player); // the same entity
        CHECK(f.leader() == "moth");
        CHECK(f.registry.get<CollisionComponent>(player)->width == 32.f); // its form
        CHECK(f.hp(player) == f.maxHp(player));
        CHECK(f.registry.get<PositionComponent>(player)->x == at.x);
        CHECK_FALSE(FaintEffect::isHidden(f.registry, player));
        CHECK(f.registry.has<HealthBarComponent>(player));
        CHECK(f.registry.get<CombatantComponent>(player)->cooldowns[0] == 0.f);
        CHECK(f.waiting() == Ids{"larva", "bulbasaur"});
        CHECK(f.waitingHp()[0] == 0);
        CHECK(f.session.party().ableToFight(player) == 2);

        ActorIntentComponent walk;
        walk.move = {1.f, 0.f};
        f.tick(walk);
        CHECK(f.registry.get<PositionComponent>(player)->x > at.x); // it can walk
        CHECK(ActorAction::usingMove(f.registry.get<ActionComponent>(player)) == nullptr);
        f.tick(walkAndAttack());
        CHECK(ActorAction::usingMove(f.registry.get<ActionComponent>(player)) != nullptr); // and attack
        CHECK(f.session.changeLeader(0).error() == LeadError::InBattle);
    }

    TEST_CASE("the player switches: the other is there at once in its place, with the cooldowns as they were (D233)")
    {
        Fixture f;
        const EntityID player = f.session.player();
        f.startBattle();
        const float x = f.registry.get<PositionComponent>(player)->x;
        const int larvaHp = f.hp(player) = 5;
        f.registry.get<CombatantComponent>(player)->cooldowns.fill(5.f);

        f.tick(switchTo(2));
        CHECK(f.leader() == "bulbasaur");
        CHECK(f.session.battles().phase() == BattlePhase::Fighting); // no pause
        CHECK(f.sentOut == Ids{"bulbasaur"});
        CHECK(f.waiting() == Ids{"moth", "larva"});
        CHECK(f.registry.get<PositionComponent>(player)->x == x);
        CHECK(f.registry.get<CombatantComponent>(player)->cooldowns[0] > 4.f);
        CHECK(f.registry.get<HealthBarComponent>(player)->shown == 1.f);

        f.tick(switchTo(2)); // is out
        f.tick(switchTo(5)); // nobody there
        CHECK(f.sentOut.size() == 1);
        f.tick(switchTo(0));
        CHECK(f.leader() == "larva");
        CHECK(f.hp(player) == larvaHp);
        f.tick(switchTo(1));
        CHECK(f.leader() == "moth");

        f.hp(f.wild) = 0;
        for (int i = 0; i < 60 && f.session.battles().isRunning(); ++i)
            f.tick();
        CHECK(f.ended == std::vector<BattleOutcome>{BattleOutcome::Won});
        CHECK(f.leader() == "larva");
        CHECK(f.waiting() == Ids{"moth", "bulbasaur"});
    }

    TEST_CASE("no switch in a move, while hurt, in the pause after a faint, or to one that has fainted (D233)")
    {
        Fixture f;
        const EntityID player = f.session.player();
        f.startBattle();
        SUBCASE("in a move")
        {
            f.tick(walkAndAttack());
            REQUIRE(ActorAction::usingMove(f.registry.get<ActionComponent>(player)) != nullptr);
            f.tick(switchTo(1));
            CHECK(f.leader() == "larva");
        }
        SUBCASE("hurt")
        {
            (void)ActorAction::hurt(*f.registry.get<ActionComponent>(player), 1.f);
            f.tick(switchTo(1));
            CHECK(f.leader() == "larva");
        }
        SUBCASE("after a faint")
        {
            f.faint();
            f.tick(switchTo(2));
            CHECK(f.leader() == "larva");
            for (int i = 0; i < 120 && f.session.battles().isPlayerDown(); ++i)
                f.tick();
            REQUIRE(f.leader() == "moth"); // the first who waits, as ever
            f.tick(switchTo(0));
            CHECK(f.leader() == "moth");
        }
    }

    TEST_CASE("won with the second: it gets the exp, the leader leads again in its old form, and stands up with 1 HP")
    {
        Fixture f;
        const EntityID player = f.session.player();
        const int larvaExp = f.registry.get<ExperienceComponent>(player)->exp;
        f.startBattle();
        f.faintAndReplace();
        const int mothExp = f.registry.get<ExperienceComponent>(player)->exp;
        const int before = f.hp(player) = 5;

        f.hp(f.wild) = 0;
        for (int i = 0; i < 60 && f.session.battles().isRunning(); ++i)
            f.tick();
        CHECK(f.ended == std::vector<BattleOutcome>{BattleOutcome::Won});
        CHECK(f.leader() == "larva");
        CHECK(f.hp(player) == 1);
        CHECK(f.registry.get<CollisionComponent>(player)->width == 16.f);
        CHECK(f.registry.get<ExperienceComponent>(player)->exp == larvaExp);
        CHECK(f.waiting() == Ids{"moth", "bulbasaur"});
        CHECK(f.session.party().others(player)[0].experience.exp > mothExp);
        CHECK(f.waitingHp()[0] >= before); // no healing but by a level
        CHECK(f.waitingHp()[0] < f.session.party().others(player)[0].health.maxHP);
        CHECK(f.presenter.dialogues == Ids{"You won!"});
    }

    TEST_CASE("the exp is the second's too when the battle is over in the frame of the defeat")
    {
        Fixture f;
        const EntityID player = f.session.player();
        const int larvaExp = f.registry.get<ExperienceComponent>(player)->exp;
        f.startBattle();
        f.faintAndReplace();
        const int mothExp = f.registry.get<ExperienceComponent>(player)->exp;
        f.hp(f.wild) = 0;
        f.tick({}, 5); // the events come only after all five steps
        for (int i = 0; i < 60 && f.session.battles().isRunning(); ++i)
            f.tick({}, 5);
        REQUIRE_FALSE(f.session.battles().isRunning());
        CHECK(f.leader() == "larva");
        CHECK(f.registry.get<ExperienceComponent>(player)->exp == larvaExp);
        CHECK(f.session.party().others(player)[0].experience.exp > mothExp);
    }

    TEST_CASE("lost only when all have fainted: then everybody is healed and the leader leads again (D218)")
    {
        Fixture f;
        const EntityID player = f.session.player();
        f.startBattle();
        f.faintAndReplace();
        f.faintAndReplace();
        CHECK(f.sentOut == Ids{"moth", "bulbasaur"}); // the larva, with 0 HP, is passed over
        CHECK(f.session.party().ableToFight(player) == 1);
        CHECK(f.ended.empty());

        f.faint();
        CHECK(f.ended == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK(f.leader() == "larva");
        CHECK(f.waiting() == Ids{"moth", "bulbasaur"});
        CHECK(f.hp(player) == f.maxHp(player));
        for (const CreatureRecord &other : f.session.party().others(player))
            CHECK(other.health.currentHP == other.health.maxHP);
        CHECK(f.presenter.dialogues == Ids{"You lost..."});
        CHECK_FALSE(FaintEffect::isHidden(f.registry, player));
    }

    TEST_CASE("one that joins in the battle waits behind the others afterwards")
    {
        Fixture f;
        f.startBattle();
        f.faintAndReplace();
        REQUIRE(f.session.party().add(f.session.player(), f.record("charmander", 3)));
        f.faintAndReplace();
        CHECK(f.sentOut == Ids{"moth", "bulbasaur"});
        f.hp(f.wild) = 0;
        for (int i = 0; i < 60 && f.session.battles().isRunning(); ++i)
            f.tick();
        CHECK(f.leader() == "larva");
        CHECK(f.waiting() == Ids{"moth", "bulbasaur", "charmander"});
        CHECK(f.waitingHp()[0] == 1);
    }

    TEST_CASE("the last opponent and the player's Pokemon out in one step: won, and it stands up with 1 HP")
    {
        Fixture f;
        f.startBattle();
        f.hp(f.wild) = 0;
        f.faint();
        CHECK(f.ended == std::vector<BattleOutcome>{BattleOutcome::Won});
        CHECK(f.sentOut.empty());
        CHECK(f.leader() == "larva");
        CHECK(f.hp(f.session.player()) == 1);
    }

    TEST_CASE("a map change in the battle: the leader arrives, nobody has 0 HP, and the order is the old one")
    {
        Fixture f;
        f.startBattle();
        bool down = false;
        SUBCASE("with the second out") { f.faintAndReplace(); }
        SUBCASE("in the pause")
        {
            f.faintAndReplace();
            f.faint();
            down = true;
        }
        REQUIRE(f.session.battles().isPlayerDown() == down);
        f.session.requestMapChange("second");
        f.tick();
        CHECK_FALSE(f.session.battles().isRunning());
        CHECK_FALSE(f.session.battles().isPlayerDown());
        CHECK(f.leader() == "larva");
        CHECK(f.hp(f.session.player()) == 1);
        CHECK(f.waiting() == Ids{"moth", "bulbasaur"});
        CHECK(std::ranges::count(f.waitingHp(), 0) == 0);
        CHECK_FALSE(FaintEffect::isHidden(f.registry, f.session.player()));
        CHECK(f.session.changeLeader(0).ok()); // the battle has let go of the team
    }

    TEST_CASE("who reached its level before it fainted evolves after the battle, not the one that came in for it")
    {
        Fixture f;
        const EntityID player = f.session.player();
        f.startBattle();
        const Species &larva = *f.loaded.assets.find<Species>("larva");
        REQUIRE(f.session.progression().grant(player, Experience::at(larva.growth, 7) - Experience::at(larva.growth, 5)) > 0);
        f.faintAndReplace();
        f.hp(f.wild) = 0;
        for (int i = 0; i < 60 && f.session.battles().isRunning(); ++i)
            f.tick();
        CHECK(f.presenter.evolutions.empty()); // the script's dialogue is open
        while (f.presenter.finishDialogue())
            f.tick();
        for (int i = 0; i < 5; ++i)
            f.tick();
        REQUIRE(f.presenter.evolutions.size() == 1);
        CHECK(f.presenter.evolutions[0].fromName == larva.name);
        REQUIRE(f.presenter.finishEvolution());
        CHECK(f.leader() == "moth");
        CHECK(f.hp(player) >= 1);
        CHECK(f.waiting() == Ids{"moth", "bulbasaur"});
    }
}

} // namespace pokemon_rpg
