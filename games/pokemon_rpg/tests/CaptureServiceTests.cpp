// Tests for CaptureService (pokemon_rpg/domain/capture/CaptureService.h, wild_pokemon
// WP08-WP10) in a GameSession: what a throw uses up, when there is none and what the
// player is told, how the ball becomes an item again, and who is caught. The prefabs and scenes are
// written to a temp folder, beside the assets of TestSession (item "ball").
#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "TempFolder.h"
#include "TestEvents.h"
#include "TestPresenter.h"
#include "TestSession.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/events/EventBus.h"
#include "engine/time/FrameTime.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/capture/ThrownBallComponent.h"
#include "pokemon_rpg/ecs/graphics/CatchEffect.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/CaptureEvents.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/session/GameSession.h"

namespace pokemon_rpg
{
using engine::Direction;
using engine::DirectionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::PositionComponent;
using engine::Registry;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::TempFolder;
using engine::Vec2f;

namespace
{
    std::string scene(const std::string &entities)
    {
        std::string rows;
        for (int y = 0; y < 12; ++y)
        {
            rows += y == 0 ? "[" : ", [";
            for (int x = 0; x < 20; ++x)
                rows += x == 0 ? "0" : ", 0";
            rows += "]";
        }
        return R"({"name": "S", "size": [20, 12], "spawns": {"default": [7, 6]},
                   "layers": [{"name": "ground", "tileset": "grass", "tiles": [)" + rows + "]}], \"entities\": [" +
               entities + "]}";
    }

    // The player stands at (448, 384) with three balls; a wild Pokemon two tiles to its right.
    struct Fixture
    {
        TempFolder root;
        TestSession loaded;
        ContentManifest manifest = loaded.manifest;
        SessionContent content;
        EventBus events;
        GameConfig config = tuned();
        TestPresenter presenter;
        GameSession session;
        Registry &registry = session.world().registry();

        explicit Fixture(const std::string &name)
            : root(name), content(load()),
              session(SessionDeps{loaded.assets, events, config, loaded.random, presenter, presenter, content}, "start")
        {
            REQUIRE(session.inventory().grant(session.player(), "ball", 3).ok());
            events.dispatch();
        }

        static GameConfig tuned()
        {
            GameConfig config;
            config.tileSize = TestSession::kTileSize;
            config.battle.ending = 0.f;
            config.capture.item = "ball";
            return config;
        }

        SessionContent load()
        {
            const std::string body = R"("collider": {"size": [0.25, 0.25, 0.5], "unit": "tiles"},
                "movement": {"speed": 128}, "creature": {"species": "bulbasaur", "level": [5, 5]})";
            root.write("prefabs/items/ball.prefab.json", R"({"components": {
                "collider": {"size": [0.5, 0.5], "unit": "tiles", "solid": false}, "worldItem": {"item": "ball"}}})");
            root.write("prefabs/player.prefab.json",
                       "{\"components\": {" + body + R"(, "playerControl": {}, "inventory": {}}})");
            root.write("prefabs/wild.prefab.json", "{\"components\": {" + body + ", \"wild\": {}}}");
            root.write("scenes/start.scene.json", scene(R"({"prefab": "wild", "at": [9, 6]})"));
            root.write("scenes/second.scene.json", scene(""));
            manifest.capture.item = "ball";
            return loaded.loadFrom(root.path(), manifest);
        }

        int balls() { return session.inventory().count(session.player(), "ball"); }

        Vec2f playerAt() const
        {
            const auto &at = *session.world().registry().get<PositionComponent>(session.player());
            return {at.x, at.y};
        }

        // The balls in the world that are on their way, or lie still.
        std::vector<EntityID> thrown() { return registry.collect<ThrownBallComponent>(); }
        std::vector<EntityID> lying()
        {
            std::vector<EntityID> out;
            for (const EntityID id : registry.collect<WorldItemComponent>())
                if (!registry.has<ThrownBallComponent>(id))
                    out.push_back(id);
            return out;
        }

        static FrameTime time()
        {
            FrameTime frame;
            frame.dt = frame.fixedDt = 1.0 / 60.0;
            frame.fixedSteps = 1;
            return frame;
        }
        void frame(const ActorIntentComponent &input = {}) { session.tick(time(), input); }
        void throwAt(Vec2f aim)
        {
            ActorIntentComponent input;
            input.throwBall = aim;
            frame(input);
        }
        void untilStill()
        {
            for (int i = 0; i < 300 && !thrown().empty(); ++i)
                frame();
            REQUIRE(thrown().empty());
        }

        // At the wild Pokemon's body.
        void throwAtWild()
        {
            const PositionComponent at = *registry.get<PositionComponent>(wild());
            throwAt({at.x, at.y - 20.f});
        }
        // Until the ball in the air has hit something or landed.
        void untilHit()
        {
            for (int i = 0; i < 120 && !thrown().empty() &&
                            registry.get<ThrownBallComponent>(thrown().front())->phase == BallPhase::Flying;
                 ++i)
                frame();
            REQUIRE(thrown().size() == 1);
            REQUIRE(registry.get<ThrownBallComponent>(thrown().front())->phase == BallPhase::Falling);
        }
        // A battle with `opponent`, by a script.
        void fight(EntityID opponent)
        {
            events.publish(InteractionRequested::one(session.player(), opponent, "battleThenGift"));
            events.dispatch();
            REQUIRE(session.battles().isRunning());
        }
        std::size_t team() { return session.party().size(session.player()); }

        std::vector<ThrowRefusal> refusals()
        {
            std::vector<ThrowRefusal> out;
            for (const ThrowRefused &refused : TestEvents::drain<ThrowRefused>(events))
            {
                CHECK(refused.thrower == session.player());
                out.push_back(refused.reason);
            }
            return out;
        }

        EntityID wild()
        {
            for (const EntityID id : registry.collect<CreatureComponent>())
                if (id != session.player())
                    return id;
            FAIL("no wild Pokemon");
            return {};
        }
    };
}

TEST_SUITE("CaptureService")
{
    TEST_CASE("a throw takes a ball from the inventory, which lies at the aim and is an item again once it does")
    {
        Fixture f("capture_throw");
        const Vec2f from = f.playerAt();
        const Vec2f aim{from.x, from.y + 160.f};
        f.throwAt(aim);
        CHECK(f.balls() == 2);
        REQUIRE(f.thrown().size() == 1);
        CHECK(f.lying().empty());
        CHECK(f.registry.get<DirectionComponent>(f.session.player())->facing == Direction::DOWN);

        f.untilStill();
        REQUIRE(f.lying().size() == 1);
        const EntityID ball = f.lying().front();
        CHECK(f.registry.get<PositionComponent>(ball)->x == doctest::Approx(aim.x));
        CHECK(f.registry.get<PositionComponent>(ball)->y == doctest::Approx(aim.y));
        CHECK(f.registry.get<WorldItemComponent>(ball)->itemId == "ball");
        CHECK(f.registry.get<WorldItemComponent>(ball)->quantity == 1);
        CHECK(f.refusals().empty());

        ActorIntentComponent down;
        down.move = {0.f, 1.f};
        for (int i = 0; i < 120 && f.registry.alive(ball); ++i)
            f.frame(down);
        CHECK_FALSE(f.registry.alive(ball));
        CHECK(f.balls() == 3);
    }

    TEST_CASE("one that falls at the player's feet is picked up only when it lies still")
    {
        Fixture f("capture_feet");
        f.throwAt(f.playerAt());
        for (int i = 0; i < 10; ++i)
            f.frame();
        REQUIRE(f.thrown().size() == 1); // it bounces in the player's box
        CHECK(f.balls() == 2);
        f.untilStill();
        f.frame();
        CHECK(f.balls() == 3);
        CHECK(f.lying().empty());
    }

    TEST_CASE("without a ball, or with a full team, there is no throw, and the player is told why (D215)")
    {
        Fixture f("capture_refused");
        const EntityID player = f.session.player();
        const Vec2f aim = f.playerAt() + Vec2f{0.f, 100.f};
        const auto one = [&]
        { return CreatureRecord::make(f.loaded.assets, f.loaded.assets.handle<Species>("bulbasaur"), 5); };
        while (!f.session.party().isFull(player))
            REQUIRE(f.session.party().add(player, one()));
        f.throwAt(aim);
        CHECK(f.refusals() == std::vector<ThrowRefusal>{ThrowRefusal::TeamFull});
        CHECK(f.balls() == 3);
        CHECK(f.thrown().empty());

        REQUIRE(f.session.party().release(player, 0));
        REQUIRE(f.session.inventory().take(player, "ball", 3).ok());
        f.throwAt(aim);
        CHECK(f.refusals() == std::vector<ThrowRefusal>{ThrowRefusal::NoBall});
        CHECK(f.thrown().empty());
    }

    TEST_CASE("one ball at a time, and none while hurt, but in a jump one can throw")
    {
        Fixture f("capture_when");
        const EntityID player = f.session.player();
        const Vec2f aim = f.playerAt() + Vec2f{0.f, 100.f};
        (void)ActorAction::hurt(*f.registry.get<ActionComponent>(player), 10.f);
        f.throwAt(aim);
        CHECK(f.thrown().empty());
        CHECK(f.refusals().empty()); // nothing to tell
        ActorAction::finish(*f.registry.get<ActionComponent>(player));

        ActorIntentComponent jump;
        jump.jump = true;
        f.frame(jump);
        REQUIRE(f.registry.get<ElevationComponent>(player)->airborne());
        f.throwAt(aim);
        CHECK(f.thrown().size() == 1);
        f.throwAt(aim);
        CHECK(f.thrown().size() == 1);
        CHECK(f.balls() == 2);
        f.untilStill();
        f.throwAt(aim);
        CHECK(f.thrown().size() == 1);
        CHECK(f.balls() == 1);
    }

    TEST_CASE("without \"capture\" in game.json a press does nothing")
    {
        Fixture f("capture_off");
        f.config.capture.item.clear();
        f.throwAt(f.playerAt());
        CHECK(f.thrown().empty());
        CHECK(f.refusals().empty());
        CHECK(f.balls() == 3);
    }

    TEST_CASE("a ball goes on under an overlay, and a map change leaves it behind")
    {
        Fixture f("capture_overlay");
        f.throwAt(f.playerAt() + Vec2f{0.f, 160.f});
        REQUIRE(f.thrown().size() == 1);
        for (int i = 0; i < 300 && !f.thrown().empty(); ++i)
            f.session.tickUnderOverlay(Fixture::time());
        CHECK(f.lying().size() == 1);

        f.throwAt(f.playerAt() + Vec2f{100.f, 160.f});
        f.session.requestMapChange("second");
        f.frame();
        CHECK(f.thrown().empty());
        CHECK(f.lying().empty());
        CHECK(f.balls() == 1);
    }

    TEST_CASE("in a battle it falls off an opponent that isn't wild, who fights on, and can be picked up (D185)")
    {
        Fixture f("capture_battle");
        const EntityID opponent = f.wild();
        f.registry.remove<WildComponent>(opponent);
        f.fight(opponent);
        const int health = f.registry.get<HealthComponent>(opponent)->currentHP;

        f.throwAtWild();
        REQUIRE(f.thrown().size() == 1);
        const EntityID ball = f.thrown().front();
        f.untilStill();
        CHECK(f.session.battles().isRunning());
        CHECK(f.registry.alive(opponent));
        CHECK(f.registry.get<HealthComponent>(opponent)->currentHP == health);
        CHECK(f.balls() == 2);
        CHECK(f.team() == 1);

        // Put at the player's feet, as if it had walked there.
        REQUIRE(f.registry.alive(ball));
        const Vec2f at = f.playerAt();
        *f.registry.get<PositionComponent>(ball) = PositionComponent{at.x, at.y};
        f.frame();
        CHECK(f.session.battles().isRunning());
        CHECK_FALSE(f.registry.alive(ball));
        CHECK(f.balls() == 3);
    }

    TEST_CASE("the last opponent is caught: the battle ends once the ball lies still, without exp, and names it (WP10)")
    {
        Fixture f("capture_battle_catch");
        const EntityID wild = f.wild();
        f.fight(wild);
        (void)TestEvents::drain<OpponentDefeated>(f.events);
        f.throwAtWild();
        f.untilHit();
        CHECK_FALSE(f.registry.alive(wild));
        CHECK(f.team() == 2);
        CHECK(f.session.battles().isRunning());
        f.frame();
        CHECK(f.session.battles().phase() == BattlePhase::Ending);
        CHECK(f.presenter.dialogues.empty());

        f.untilStill();
        f.frame();
        CHECK_FALSE(f.session.battles().isRunning());
        const std::string name = f.loaded.assets.find<Species>("bulbasaur")->name;
        CHECK(f.presenter.dialogues == std::vector<std::string>{name + " is caught!"});
        CHECK(TestEvents::drain<OpponentDefeated>(f.events).empty());
        CHECK(f.balls() == 2);
    }

    TEST_CASE("a flock goes on without the one that is caught, whether it fought or waited in reserve (WP10)")
    {
        Fixture f("capture_battle_flock");
        const EntityID first = f.wild();
        const Vec2f player = f.playerAt();
        const auto spawned = f.content.prefabs.spawn(f.registry, "wild", {player.x, player.y + 150.f});
        REQUIRE(spawned.ok());
        const EntityID second = spawned.value();
        const EntityID swarm = f.registry.create();
        f.registry.add<PositionComponent>(swarm, player.x, player.y);
        SwarmComponent &flock = f.registry.add<SwarmComponent>(swarm);
        flock.leader = second;
        flock.members = {first};
        flock.fightAtOnce = 1;
        f.registry.add<SwarmMemberComponent>(first).swarm = swarm;
        f.registry.add<SwarmMemberComponent>(second).swarm = swarm;
        f.fight(first);
        REQUIRE(f.registry.has<ReserveComponent>(second));

        EntityID caught = first;
        EntityID left = second;
        SUBCASE("it fought") {}
        SUBCASE("it waited") { std::swap(caught, left); }
        // Both held where they are: they walk, and could get in the way.
        const PositionComponent at = *f.registry.get<PositionComponent>(caught);
        const PositionComponent other = *f.registry.get<PositionComponent>(left);
        f.throwAt({at.x, at.y - 20.f});
        for (int i = 0; i < 60 && f.registry.alive(caught); ++i)
        {
            *f.registry.get<PositionComponent>(caught) = at;
            *f.registry.get<PositionComponent>(left) = other;
            f.frame();
        }
        CHECK_FALSE(f.registry.alive(caught));
        CHECK(f.team() == 2);
        f.frame();
        CHECK(f.session.battles().phase() == BattlePhase::Fighting);
        CHECK(f.registry.has<CombatantComponent>(left)); // it fights on, or joined
        CHECK_FALSE(f.registry.has<ReserveComponent>(left));
        CHECK(f.presenter.dialogues.empty());
    }

    TEST_CASE("an overlay holds a battle and the ball thrown in it, which catches once it is closed")
    {
        Fixture f("capture_battle_overlay");
        const EntityID wild = f.wild();
        f.fight(wild);
        f.throwAtWild();
        for (int i = 0; i < 120; ++i)
            f.session.tickUnderOverlay(Fixture::time());
        CHECK(f.registry.alive(wild));
        CHECK(f.team() == 1);
        REQUIRE(f.thrown().size() == 1);

        f.untilHit();
        CHECK_FALSE(f.registry.alive(wild));
        CHECK(f.team() == 2);
        CHECK(f.presenter.dialogues.empty());
        f.untilStill();
        f.frame();
        CHECK_FALSE(f.session.battles().isRunning());
        CHECK(f.presenter.dialogues.size() == 1);
    }

    TEST_CASE("a wild Pokemon that is hit is in the team as it is and out of the world in that step (WP09)")
    {
        Fixture f("capture_catch");
        const EntityID wild = f.wild();
        f.registry.get<HealthComponent>(wild)->currentHP = 3;
        f.registry.add<SpriteAssetComponent>(wild, "wild", engine::RenderLayer::Characters);
        f.registry.add<SpriteFrameComponent>(wild, "wild", "wild.png", engine::IntRect{{0, 0}, {16, 24}}, 16);
        const PositionComponent stood = *f.registry.get<PositionComponent>(wild);
        f.throwAtWild();
        f.untilHit();

        CHECK_FALSE(f.registry.alive(wild));
        REQUIRE(f.team() == 2);
        const CreatureRecord &caught = f.session.party().others(f.session.player()).front();
        CHECK(caught.creature.species == f.loaded.assets.handle<Species>("bulbasaur"));
        CHECK(caught.creature.level == 5);
        CHECK(caught.health.currentHP == 3);
        CHECK(caught.moves.count == 1);

        const std::vector<PokemonCaught> facts = TestEvents::drain<PokemonCaught>(f.events);
        REQUIRE(facts.size() == 1);
        CHECK(facts[0].catcher == f.session.player());
        CHECK(facts[0].caught == wild);
        CHECK(facts[0].species == caught.creature.species);
        CHECK(facts[0].position == Vec2f{stood.x, stood.y});
        CHECK(facts[0].head == 24.f);

        // Half a second it is seen going into the ball, which waits for it.
        const EntityID ball = f.thrown().front();
        const float z = f.registry.get<ThrownBallComponent>(ball)->z;
        REQUIRE(f.registry.collect<CaughtComponent>().size() == 1);
        for (int i = 0; i < 25; ++i)
            f.frame();
        CHECK(f.registry.collect<CaughtComponent>().size() == 1);
        CHECK(f.registry.get<ThrownBallComponent>(ball)->z == z);
        for (int i = 0; i < 10; ++i)
            f.frame();
        CHECK(f.registry.collect<CaughtComponent>().empty());

        // The ball is used up: no item, and gone soon after it lies still.
        f.untilStill();
        CHECK(f.lying().empty());
        CHECK(f.registry.alive(ball));
        for (int i = 0; i < 40; ++i)
            f.frame();
        CHECK_FALSE(f.registry.alive(ball));
        CHECK(f.balls() == 2);
        CHECK(f.team() == 2);
    }

    TEST_CASE("the ball falls off one that isn't wild and off the leader of a team")
    {
        Fixture f("capture_trained");
        const EntityID wild = f.wild();
        SUBCASE("not wild") { f.registry.remove<WildComponent>(wild); }
        SUBCASE("it leads a team") { f.registry.add<TeamComponent>(wild); }
        f.throwAtWild();
        f.untilHit();
        CHECK(f.registry.alive(wild));
        CHECK(f.team() == 1);
        CHECK(TestEvents::drain<PokemonCaught>(f.events).empty());
        f.untilStill();
        CHECK(f.lying().size() == 1);
    }

    TEST_CASE("nobody is caught if the team is full by the time the ball hits")
    {
        Fixture f("capture_full");
        const EntityID wild = f.wild();
        f.throwAtWild();
        while (!f.session.party().isFull(f.session.player()))
            REQUIRE(f.session.party().add(
                f.session.player(),
                CreatureRecord::make(f.loaded.assets, f.loaded.assets.handle<Species>("bulbasaur"), 5)));
        f.untilHit();
        CHECK(f.registry.alive(wild));
        f.untilStill();
        CHECK(f.lying().size() == 1);
    }

    TEST_CASE("one is caught under an overlay too")
    {
        Fixture f("capture_catch_overlay");
        const EntityID wild = f.wild();
        f.throwAtWild();
        for (int i = 0; i < 60; ++i)
            f.session.tickUnderOverlay(Fixture::time());
        CHECK_FALSE(f.registry.alive(wild));
        CHECK(f.team() == 2);
    }

    TEST_CASE("no script starts with a Pokemon in the step in which it is caught")
    {
        Fixture f("capture_script_step");
        const EntityID wild = f.wild();
        const Vec2f player = f.playerAt();
        *f.registry.get<PositionComponent>(wild) = PositionComponent{player.x + 22.f, player.y}; // in reach
        f.registry.add<InteractableComponent>(wild, "no_such_script");
        ActorIntentComponent press;
        press.interact = true;
        press.throwBall = Vec2f{player.x + 22.f, player.y - 4.f};
        int requests = 0;
        for (int i = 0; i < 30 && f.registry.alive(wild); ++i)
        {
            f.frame(press);
            const std::size_t asked = TestEvents::drain<InteractionRequested>(f.events).size();
            CHECK(asked == (f.registry.alive(wild) ? 1u : 0u));
            requests += static_cast<int>(asked);
        }
        CHECK_FALSE(f.registry.alive(wild));
        CHECK(requests > 0);
    }

    TEST_CASE("a script that waits to start a battle with one that is caught ends without the battle")
    {
        Fixture f("capture_script_waits");
        const EntityID wild = f.wild();
        f.throwAtWild();
        for (int i = 0; i < 11; ++i)
            f.frame();
        REQUIRE(f.registry.alive(wild)); // the ball needs about 15 steps
        f.events.publish(InteractionRequested::one(f.session.player(), wild, "waitThenBattle")); // after 0.1 s
        f.events.dispatch();
        REQUIRE(f.session.interactions().isRunning());
        for (int i = 0; i < 20; ++i)
            f.frame();
        CHECK_FALSE(f.registry.alive(wild));
        CHECK_FALSE(f.session.battles().isRunning());
        CHECK_FALSE(f.session.interactions().isRunning());
        CHECK(f.team() == 2);
    }

    TEST_CASE("a swarm whose leader is caught has the next one lead (D121)")
    {
        Fixture f("capture_swarm");
        const EntityID wild = f.wild();
        const EntityID other = f.registry.create();
        f.registry.add<PositionComponent>(other, 900.f, 600.f);
        const EntityID swarm = f.registry.create();
        f.registry.add<PositionComponent>(swarm, 900.f, 600.f);
        SwarmComponent &flock = f.registry.add<SwarmComponent>(swarm);
        flock.leader = wild;
        flock.members = {other};
        f.throwAtWild();
        f.untilHit();
        REQUIRE_FALSE(f.registry.alive(wild));
        f.frame();
        CHECK(f.registry.get<SwarmComponent>(swarm)->leader == other);
        CHECK(f.registry.get<SwarmComponent>(swarm)->members.empty());
    }
}

} // namespace pokemon_rpg
