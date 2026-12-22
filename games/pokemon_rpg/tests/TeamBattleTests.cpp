// A whole battle against a led team in a GameSession (trainer_battle T06a): the
// script's battle step, BattleDirector, BattleStage and ProgressionService
// together, on the scenes of TestTeam.h. Who stood where before and after, what
// each is left with, that nothing of the battle stays behind, and that a beaten
// leader only talks (T07). The parts by
// themselves: BattleDirectorTests, BattleStageTests, ProgressionServiceTests.
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "TestPresenter.h"
#include "TestTeam.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/events/EventBus.h"
#include "engine/time/FrameTime.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/presence/AwayComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/SendOutNotice.h"

namespace pokemon_rpg
{
using engine::CameraComponent;
using engine::CollisionComponent;
using engine::Direction;
using engine::DirectionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::NullEntity;
using engine::PositionComponent;
using engine::Registry;
using engine::Subscription;
using engine::Vec2f;

namespace
{
    constexpr int kLongEnough = 60 * 20; // ticks: for what must happen at some time

    GameConfig testConfig()
    {
        GameConfig config;
        config.tileSize = TestSession::kTileSize;
        config.battle.ending = 0.f; // the Outro comes at once, but for a faint that is seen
        return config;
    }

    ActorIntentComponent walking(float x, float y)
    {
        ActorIntentComponent input;
        input.move = {x, y};
        return input;
    }

    struct Fixture
    {
        TestTeam team;
        EventBus events;
        GameConfig config = testConfig(); // fades of 0.3 s, 1 s to send out
        TestPresenter presenter;
        GameSession session;
        Registry &registry = session.world().registry();
        EntityID leader = at(TestTeam::kLeader);
        EntityID wildInside = at(TestTeam::kWildInside);
        EntityID npcInside = at(TestTeam::kNpcInside);
        std::vector<int> exp;                // every ExperienceGained's amount
        std::vector<OpponentDefeated> beaten;
        std::vector<BattleOutcome> ended;
        Subscription expSub = events.subscribe<ExperienceGained>([this](const ExperienceGained &e) { exp.push_back(e.amount); });
        Subscription beatenSub = events.subscribe<OpponentDefeated>([this](const OpponentDefeated &e) { beaten.push_back(e); });
        Subscription endedSub = events.subscribe<BattleEnded>([this](const BattleEnded &e) { ended.push_back(e.outcome); });

        explicit Fixture(const std::string &folder)
            : team(folder),
              session(SessionDeps{team.loaded.assets, events, config, team.loaded.random, presenter, presenter, team.content},
                      "start")
        {
            registry.get<DirectionComponent>(session.player())->facing = Direction::UP; // to the leader
        }
        Fixture(const Fixture &) = delete; // the callbacks capture `this`
        Fixture &operator=(const Fixture &) = delete;

        // Who stands exactly at `place`, or NullEntity.
        EntityID at(Vec2f place) const
        {
            EntityID found = NullEntity;
            session.world().registry().each<PositionComponent>([&](EntityID id, const PositionComponent &position)
            {
                if (position.x == place.x && position.y == place.y)
                    found = id;
            });
            return found;
        }

        void tick(const ActorIntentComponent &input = {})
        {
            FrameTime frame;
            frame.dt = frame.fixedDt = 1.0 / 60.0;
            frame.fixedSteps = 1;
            session.tick(frame, input);
            events.dispatch();
        }

        // Ticks with `input` until `done()`; whether it was in time.
        template <typename Done>
        bool tickUntil(Done done, const ActorIntentComponent &input = {})
        {
            for (int i = 0; i < kLongEnough && !done(); ++i)
                tick(input);
            return done();
        }
        bool tickInto(BattlePhase phase)
        {
            return tickUntil([&] { return session.battles().phase() == phase; });
        }
        bool tickToTheEnd()
        {
            return tickUntil([&] { return !session.battles().isRunning(); });
        }

        // The leader's script, as a press would start it; not tracked as a one-shot.
        void talk()
        {
            events.publish(InteractionRequested::one(session.player(), leader, "battleThenGift"));
            events.dispatch();
        }

        // A press on the leader with the script "teamBattle", with its key as the
        // scene gave it. The leader is looked up: a map change makes a new one.
        void visit()
        {
            leader = at(TestTeam::kLeader);
            REQUIRE(leader != NullEntity);
            const std::string key = registry.get<InteractableComponent>(leader)->targetKey;
            CHECK(key == "start/leader");
            events.publish(InteractionRequested::one(session.player(), leader, "teamBattle", key));
            events.dispatch();
        }

        // The battle until its last opponent has fainted, each with full HP before.
        void beatAll()
        {
            const std::vector<EntityID> party = opponents();
            REQUIRE(party.size() == 3);
            for (EntityID id : party)
            {
                CHECK(health(id).currentHP == health(id).maxHP);
                REQUIRE(tickInto(BattlePhase::Fighting));
                faint(id);
            }
            CHECK(session.battles().phase() == BattlePhase::Outro);
        }

        void changeMap(const std::string &sceneId)
        {
            session.requestMapChange(sceneId);
            tick();
            REQUIRE(session.sceneId() == sceneId);
        }

        // The lines shown since the last call; closes the one that is open.
        std::vector<std::string> lines()
        {
            while (presenter.finishDialogue())
            {
            }
            return std::exchange(presenter.dialogues, {});
        }

        // The running battle's opponents, in order.
        std::vector<EntityID> opponents() const
        {
            std::vector<EntityID> ids;
            for (const Opponent &opponent : session.battles().opponents())
                ids.push_back(opponent.id);
            return ids;
        }

        bool present(EntityID id) const { return registry.has<PositionComponent>(id); }
        Vec2f where(EntityID id) const
        {
            const auto *position = registry.get<PositionComponent>(id);
            REQUIRE(position != nullptr);
            return {position->x, position->y};
        }
        Direction facing(EntityID id) const { return registry.get<DirectionComponent>(id)->facing; }
        HealthComponent &health(EntityID id) const { return *registry.get<HealthComponent>(id); }

        // Takes `id`'s last HP away and lets a step see it.
        void faint(EntityID id)
        {
            health(id).currentHP = 0;
            tick();
        }

        // The scene as it was before the battle, and nothing of the battle left.
        void checkRestored(const std::vector<EntityID> &members)
        {
            CHECK(where(session.player()) == TestTeam::kPlayer);
            CHECK(facing(session.player()) == Direction::UP);
            REQUIRE(registry.alive(leader));
            CHECK(where(leader) == TestTeam::kLeader);
            CHECK(facing(leader) == Direction::DOWN);
            CHECK(health(leader).currentHP == 19);
            CHECK(where(wildInside) == TestTeam::kWildInside);
            CHECK(where(npcInside) == TestTeam::kNpcInside);
            for (EntityID id : members)
                CHECK_FALSE(registry.alive(id));
            CHECK(registry.collect<AwayComponent>().empty());
            CHECK(registry.collect<CombatantComponent>().empty());
            CHECK(registry.collect<ReserveComponent>().empty());
            CHECK(registry.collect<BattleAIComponent>().empty());
            CHECK(registry.collect<CreatureComponent>().size() == 4); // the player, the leader, two wild ones
        }
    };
}

TEST_SUITE("TeamBattle")
{
    TEST_CASE("won: a field of two, each of the team in its turn, then everything as it was, with exp for each")
    {
        Fixture f("team_battle_won");
        const EntityID player = f.session.player();
        const EntityID item = f.at(TestTeam::kItemInside);
        const EntityID wildOutside = f.at(TestTeam::kWildOutside);
        f.tick();

        f.talk();
        REQUIRE(f.session.battles().isRunning());
        CHECK(f.session.battles().phase() == BattlePhase::Intro);
        const std::vector<EntityID> party = f.opponents();
        REQUIRE(party.size() == 3);
        CHECK(party[0] == f.leader);
        const std::vector<EntityID> members{party[1], party[2]};
        CHECK(f.where(f.leader) == TestTeam::kLeader); // the screen is still fading
        CHECK(f.where(player) == TestTeam::kPlayer);
        CHECK(f.present(f.wildInside));
        CHECK_FALSE(f.present(party[1]));

        REQUIRE(f.tickUntil([&] { return f.session.battles().area().has_value(); })); // black
        CHECK(f.session.battles().area()->bounds() == TestTeam::kField);
        CHECK(f.where(player) == TestTeam::kPlayerPlace);
        CHECK(f.where(f.leader) == TestTeam::kOpponentPlace);
        CHECK(f.facing(player) == Direction::LEFT);
        CHECK(f.facing(f.leader) == Direction::RIGHT);
        for (EntityID id : {f.wildInside, f.npcInside, party[1], party[2]})
            CHECK_FALSE(f.present(id));
        CHECK(f.where(item) == TestTeam::kItemInside);
        CHECK(f.where(wildOutside) == TestTeam::kWildOutside);

        for (std::size_t i = 0; i < party.size(); ++i)
        {
            CAPTURE(i);
            REQUIRE(f.tickInto(BattlePhase::Fighting));
            CHECK(f.present(party[i]));
            if (i > 0)
            {
                CHECK(f.where(party[i]) == TestTeam::kOpponentPlace);
                CHECK(f.facing(party[i]) == Direction::RIGHT);
            }
            for (std::size_t other = 0; other < party.size(); ++other)
                if (other != i)
                    CHECK_FALSE(f.present(party[other]));
            CHECK(f.exp.size() == i);
            f.health(player).currentHP = 11;
            f.faint(party[i]);
            CHECK(f.registry.alive(party[i])); // it may be the leader: until the end nobody is destroyed
            CHECK_FALSE(f.present(party[i]));  // gone at once
        }
        CHECK(f.session.battles().phase() == BattlePhase::Outro);
        CHECK(f.exp == std::vector<int>{35, 42, 50}); // 50 * level / 7, for 5, 6 and 7; as each faints

        REQUIRE(f.tickToTheEnd());
        f.checkRestored(members);
        CHECK(f.health(player).currentHP == 11); // what was left
        CHECK(f.ended == std::vector<BattleOutcome>{BattleOutcome::Won});
        CHECK(f.beaten.size() == 3);
        CHECK(f.presenter.dialogues == std::vector<std::string>{"You won!"}); // after all of it
        CHECK(f.where(item) == TestTeam::kItemInside);
        CHECK(f.where(wildOutside) == TestTeam::kWildOutside);
        for (int i = 0; i < 30; ++i)
            f.tick();
        CHECK(f.where(f.leader) == TestTeam::kLeader);
    }

    TEST_CASE("each is seen fainting where it was, gone before the next one comes and before the fade (D176, D177, D186)")
    {
        Fixture f("team_battle_faint");
        f.talk();
        const std::vector<EntityID> party = f.opponents();
        REQUIRE(party.size() == 3);
        for (EntityID id : party)
        {
            f.registry.add<engine::SpriteAssetComponent>(id, "no_set", engine::RenderLayer::Characters);
            f.registry.add<engine::SpriteFrameComponent>(id, "still", "still.png", engine::IntRect{{0, 0}, {16, 16}}, 16);
        }
        const auto pictures = [&] { return f.registry.collect<FaintComponent>(); };
        for (std::size_t i = 0; i < party.size(); ++i)
        {
            CAPTURE(i);
            REQUIRE(f.tickInto(BattlePhase::Fighting));
            CHECK(pictures().empty());
            f.faint(party[i]);
            CHECK_FALSE(f.present(party[i]));
            REQUIRE(pictures().size() == 1);
            const auto *away = f.registry.get<AwayComponent>(party[i]);
            REQUIRE(away != nullptr);
            CHECK(f.where(pictures()[0]) == Vec2f{away->position.x, away->position.y});
        }
        CHECK(f.exp.size() == 3); // at once
        const Vec2f stands = f.where(f.session.player());
        while (!pictures().empty())
        {
            REQUIRE(f.session.battles().phase() == BattlePhase::Ending);
            f.tick(walking(1.f, 0.f)); // it is decided: nobody walks
        }
        CHECK(f.where(f.session.player()) == stands);
        f.tick();
        CHECK(f.session.battles().phase() == BattlePhase::Outro);
        CHECK(f.session.battles().phaseProgress() < 0.1f);
        REQUIRE(f.tickToTheEnd());
        f.checkRestored({party[1], party[2]});
        CHECK(f.presenter.dialogues == std::vector<std::string>{"You won!"});
    }

    TEST_CASE("nobody leaves the field while the battle runs - afterwards the player walks into it")
    {
        Fixture f("team_battle_edge");
        const EntityID player = f.session.player();
        f.talk();
        REQUIRE(f.tickInto(BattlePhase::Fighting));
        f.health(player) = HealthComponent{5000, 5000}; // the leader attacks meanwhile
        const auto x = [&] { return f.where(player).x; };
        CHECK(f.tickUntil([&] { return x() > 880.f; }, walking(1.f, 0.f)));
        for (int i = 0; i < 60; ++i)
            f.tick(walking(1.f, 0.f));
        CHECK(f.session.battles().phase() == BattlePhase::Fighting);
        CHECK(x() <= 888.f); // half a box from the edge, at 896

        for (EntityID id : f.opponents())
        {
            REQUIRE(f.tickInto(BattlePhase::Fighting));
            f.faint(id);
        }
        REQUIRE(f.tickToTheEnd());
        CHECK(f.where(player) == TestTeam::kPlayer);
        CHECK(f.tickUntil([&] { return x() > 560.f; }, walking(1.f, 0.f))); // the edge was at 512
    }

    TEST_CASE("the camera rests on the field while the player walks in it, and is back on the player afterwards")
    {
        Fixture f("team_battle_camera"); // the view is 16 x 9 tiles here, so the field fits
        const EntityID player = f.session.player();
        const auto camera = [&]
        {
            const auto *cam = f.registry.get<CameraComponent>(f.session.camera());
            return Vec2f{cam->centerX, cam->centerY};
        };
        const Vec2f middle{704.f, 352.f};
        f.tick();
        const Vec2f before = camera();
        CHECK(before.y == TestTeam::kPlayer.y);

        f.talk();
        f.tick();
        CHECK(camera() == before);
        REQUIRE(f.tickUntil([&] { return f.session.battles().atVenue(); }));
        CHECK(camera() == middle);
        REQUIRE(f.tickInto(BattlePhase::Fighting));
        f.health(player) = HealthComponent{5000, 5000}; // the leader attacks meanwhile
        CHECK(f.tickUntil([&] { return f.where(player).x > 860.f; }, walking(1.f, 0.f)));
        CHECK(camera() == middle);

        f.faint(player);
        REQUIRE(f.tickUntil([&] { return !f.session.battles().atVenue(); }));
        CHECK(f.session.battles().isRunning()); // black
        CHECK(camera() == before);
    }

    TEST_CASE("each member is named as it is sent out, the leader isn't")
    {
        Fixture f("team_battle_notice");
        const SendOutNotice notice(f.events, f.team.loaded.assets);
        const auto lines = [&]
        {
            const auto shown = notice.shown();
            return shown ? std::vector<std::string>{shown->lines.begin(), shown->lines.end()} : std::vector<std::string>{};
        };
        f.talk();
        REQUIRE(f.tickInto(BattlePhase::Fighting));
        CHECK(lines().empty());
        f.faint(f.leader);
        CHECK(lines().empty()); // not before it is there
        REQUIRE(f.tickInto(BattlePhase::Fighting));
        CHECK(lines() == std::vector<std::string>{"Charmander joins in!"});
    }

    TEST_CASE("lost: the player has full HP and is back, and so is the leader, beaten before or not")
    {
        Fixture f("team_battle_lost");
        const EntityID player = f.session.player();
        f.talk();
        const std::vector<EntityID> party = f.opponents();
        REQUIRE(party.size() == 3);
        REQUIRE(f.tickInto(BattlePhase::Fighting));
        std::vector<int> exp;
        SUBCASE("to the leader") { f.health(f.leader).currentHP = 4; }
        SUBCASE("to its first member")
        {
            f.faint(f.leader);
            REQUIRE(f.tickInto(BattlePhase::Fighting));
            exp = {35};
        }
        f.faint(player);
        CHECK(f.session.battles().phase() == BattlePhase::Outro);
        REQUIRE(f.tickToTheEnd());
        f.checkRestored({party[1], party[2]});
        CHECK(f.health(player).currentHP == 29);
        CHECK(f.exp == exp);
        CHECK(f.ended == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK(f.presenter.dialogues == std::vector<std::string>{"You lost..."});
    }

    TEST_CASE("after a battle the same team fights again, all of it")
    {
        Fixture f("team_battle_again");
        for (int round = 0; round < 2; ++round)
        {
            CAPTURE(round);
            f.talk();
            const std::vector<EntityID> party = f.opponents();
            REQUIRE(party.size() == 3);
            for (EntityID id : party)
            {
                CHECK(f.health(id).currentHP == f.health(id).maxHP);
                REQUIRE(f.tickInto(BattlePhase::Fighting));
                f.faint(id);
            }
            REQUIRE(f.tickToTheEnd());
            f.checkRestored({party[1], party[2]});
            REQUIRE(f.presenter.finishDialogue());
            CHECK_FALSE(f.session.interactions().isRunning());
        }
        CHECK(f.beaten.size() == 6);
    }

    TEST_CASE("lost, the leader fights again with all of its team - beaten it only talks, after a map change too")
    {
        using Lines = std::vector<std::string>;
        Fixture f("team_battle_beaten");
        const auto beaten = [&] { return f.session.interactionFlags().beaten("start/leader"); };

        f.visit();
        CHECK(f.lines() == Lines{"Let's see!"}); // closed, the battle begins
        REQUIRE(f.session.battles().isRunning());
        REQUIRE(f.tickInto(BattlePhase::Fighting));
        f.faint(f.leader);
        REQUIRE(f.tickInto(BattlePhase::Fighting));
        f.faint(f.session.player()); // to the first member
        REQUIRE(f.tickToTheEnd());
        CHECK(f.lines() == Lines{"Come back."});
        CHECK_FALSE(beaten());

        f.visit();
        CHECK(f.lines() == Lines{"Let's see!"});
        REQUIRE(f.session.battles().isRunning());
        f.beatAll();
        CHECK_FALSE(beaten()); // not before the battle is over
        REQUIRE(f.tickToTheEnd());
        CHECK(beaten());
        CHECK(f.lines() == Lines{"Well fought!"});
        CHECK(f.ended == std::vector<BattleOutcome>{BattleOutcome::Lost, BattleOutcome::Won});

        const auto onlyTalks = [&]
        {
            f.visit();
            CHECK_FALSE(f.session.battles().isRunning());
            CHECK(f.lines() == Lines{"You are strong!"});
            CHECK_FALSE(f.session.battles().isRunning());
            CHECK_FALSE(f.session.interactions().isRunning());
        };
        onlyTalks();
        f.changeMap("second");
        CHECK(beaten());
        f.changeMap("start");
        onlyTalks();
        CHECK(f.ended.size() == 2);
        CHECK(f.session.interactionFlags().size() == 0); // no one-shot
    }

    TEST_CASE("a map change while a won battle fades out: the leader doesn't count as beaten")
    {
        using Lines = std::vector<std::string>;
        Fixture f("team_battle_won_map");
        f.visit();
        CHECK(f.lines() == Lines{"Let's see!"});
        f.beatAll();
        f.changeMap("second");
        CHECK(f.ended == std::vector<BattleOutcome>{BattleOutcome::Aborted});
        CHECK_FALSE(f.session.interactionFlags().beaten("start/leader"));
        f.changeMap("start");
        f.visit();
        CHECK(f.lines() == Lines{"Let's see!"});
        CHECK(f.session.battles().isRunning());
    }

    TEST_CASE("a map change in the middle: nothing of the battle in the new map, not even its edge for the player's form")
    {
        Fixture f("team_battle_map");
        f.talk();
        BattlePhase phase = BattlePhase::Intro;
        SUBCASE("before the field is there") {}
        SUBCASE("while they fight") { phase = BattlePhase::Fighting; }
        SUBCASE("while the next one is to come")
        {
            REQUIRE(f.tickInto(BattlePhase::Fighting));
            f.faint(f.leader);
            phase = BattlePhase::SendOut;
        }
        SUBCASE("while it fades out")
        {
            REQUIRE(f.tickInto(BattlePhase::Fighting));
            f.faint(f.session.player());
            phase = BattlePhase::Outro;
        }
        REQUIRE(f.tickInto(phase));
        // An evolved player: entering the scene gives it its form, which looks for a free spot.
        f.registry.get<CreatureComponent>(f.session.player())->species =
            f.team.loaded.assets.handle<Species>("charmander");
        f.session.requestMapChange("second");
        f.tick();

        REQUIRE(f.session.sceneId() == "second");
        const EntityID player = f.session.player();
        CHECK(f.registry.get<CollisionComponent>(player)->width == 32.f); // the form's
        CHECK(f.where(player) == TestTeam::kSecondSpawn); // inside the old field, at its edge
        CHECK_FALSE(f.session.battles().isRunning());
        CHECK_FALSE(f.session.interactions().isRunning());
        CHECK(f.ended == std::vector<BattleOutcome>{BattleOutcome::Aborted});
        CHECK(f.registry.collect<CreatureComponent>() == std::vector<EntityID>{player});
        CHECK(f.registry.collect<AwayComponent>().empty());
        CHECK(f.tickUntil([&] { return f.where(player).x > 600.f; }, walking(1.f, 0.f)));
        CHECK(f.presenter.dialogues.empty());
    }

    TEST_CASE("a refused start: the made members go again, nobody is moved, and the next one starts as ever")
    {
        Fixture f("team_battle_refused");
        f.health(f.leader).currentHP = 0;
        f.talk();
        CHECK_FALSE(f.session.battles().isRunning());
        CHECK_FALSE(f.session.interactions().isRunning()); // the script went on, to its end
        CHECK(f.session.inventory().count(f.session.player(), "potion") == 1);
        CHECK(f.registry.collect<CreatureComponent>().size() == 4);
        CHECK(f.registry.collect<AwayComponent>().empty());
        CHECK(f.where(f.session.player()) == TestTeam::kPlayer);
        CHECK(f.where(f.leader) == TestTeam::kLeader);
        CHECK(f.where(f.wildInside) == TestTeam::kWildInside);

        f.health(f.leader).currentHP = 19;
        f.talk();
        CHECK(f.session.battles().isRunning());
        CHECK(f.opponents().size() == 3);
        CHECK(f.registry.collect<AwayComponent>().size() == 2);
    }

    TEST_CASE("in a field the player's next one comes in beside the leader's next, and who led is back where it stood (WP12)")
    {
        Fixture f("team_battle_player_team");
        const EntityID player = f.session.player();
        const auto speciesOf = [&f](EntityID id)
        { return f.team.loaded.assets.idOf(f.registry.get<CreatureComponent>(id)->species); };
        REQUIRE(f.session.party().add(player, CreatureRecord::make(f.team.loaded.assets,
                                                                  f.team.loaded.assets.handle<Species>("charmander"), 9)));
        const Vec2f stood = f.where(player);
        f.talk();
        REQUIRE(f.tickInto(BattlePhase::Fighting));
        const std::vector<EntityID> opponents = f.opponents();

        f.faint(f.leader); // both in one step
        f.faint(player);
        f.tick();
        CHECK(f.session.battles().phase() == BattlePhase::SendOut);
        CHECK(f.session.battles().isPlayerDown());
        REQUIRE(f.tickInto(BattlePhase::Fighting));
        CHECK(speciesOf(player) == "charmander");
        CHECK(f.registry.has<CombatantComponent>(opponents[1]));

        f.faint(player); // nobody is left
        REQUIRE(f.tickToTheEnd());
        CHECK(f.ended == std::vector<BattleOutcome>{BattleOutcome::Lost});
        CHECK(speciesOf(player) == "bulbasaur");
        CHECK(f.health(player).currentHP == f.health(player).maxHP);
        CHECK(f.where(player) == stood);
    }
}

} // namespace pokemon_rpg
