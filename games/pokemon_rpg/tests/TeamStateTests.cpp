// Tests for TeamState (pokemon_rpg/state/TeamState.h, wild_pokemon WP11): the
// team's screen over a session of fixtures/session/, key by key. That T opens it,
// and only outside a battle, is in BattleStateTests.
#include <doctest/doctest.h>

#include <algorithm>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

#include "FrameRecorder.h"
#include "TestEvents.h"
#include "TestPresenter.h"
#include "TestSession.h"
#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "engine/input/InputManager.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "engine/state/StateMachine.h"
#include "engine/time/FrameTime.h"
#include "engine/time/GameClock.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/events/PartyEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/StateFactory.h"
#include "pokemon_rpg/state/TeamState.h"

namespace pokemon_rpg
{
using engine::EngineServices;
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::GameClock;
using engine::IGameState;
using engine::InputManager;
using engine::Key;
using engine::Registry;
using engine::RenderSystem;
using engine::ResourceCache;
using engine::StateMachine;
using engine::WindowEvent;

namespace
{
    using Ids = std::vector<std::string>;
    using Mode = TeamState::Mode;

    GameConfig testConfig()
    {
        GameConfig config;
        config.tileSize = TestSession::kTileSize;
        return config;
    }

    // A larva leads; those of `waiting` wait, at level 9.
    struct Fixture
    {
        TestSession content{TestSession::kEvolutions};
        InputManager input;
        GameClock clock;
        ResourceCache resources{content.assets.resolver()};
        EventBus events;
        GameConfig config = testConfig();
        TestPresenter presenter; // outlives the session
        StateMachine<IGameState> states;
        GameContext ctx{EngineServices{input, content.assets, states, clock, resources}, events, config, content.random,
                        content.manifest, content.content};
        GameSession session{SessionDeps{content.assets, events, config, content.random, presenter, presenter,
                                        content.content},
                            "start"};
        Frame drawn; // by texts()
        RenderSystem renderSystem{std::make_unique<FrameRecorder>(drawn), resources, TestSession::kTileSize};
        TeamState *team = nullptr; // on the stack
        std::vector<Key> toRelease;

        explicit Fixture(std::initializer_list<const char *> waiting = {"moth", "bulbasaur", "charmander"})
        {
            content.manifest.uiFont = "no_such_font.ttf"; // the placeholder
            record("larva", 5).putOn(registry(), session.player());
            for (const char *id : waiting)
                REQUIRE(session.party().add(session.player(), record(id, 9)));
            (void)TestEvents::drain<PartyChanged>(events);
            auto state = StateFactory::makeTeam(ctx, session);
            team = dynamic_cast<TeamState *>(state.get());
            REQUIRE(team != nullptr);
            states.push(std::move(state));
            states.update(FrameTime{});
        }

        ~Fixture() { states.clear(); } // before the session

        Fixture(const Fixture &) = delete;
        Fixture &operator=(const Fixture &) = delete;

        Registry &registry() { return session.world().registry(); }

        CreatureRecord record(const char *id, int level) const
        {
            return CreatureRecord::make(content.assets, content.assets.handle<Species>(id), level);
        }

        // Each key in a frame of its own.
        void press(std::initializer_list<Key> keys)
        {
            for (const Key key : keys)
            {
                input.beginFrame();
                for (const Key up : toRelease)
                    input.handleEvent(WindowEvent::KeyReleased{up});
                input.handleEvent(WindowEvent::KeyPressed{key});
                toRelease = {key};
                states.update(FrameTime{});
            }
        }

        // The whole team, the leader first.
        Ids ids()
        {
            Ids all{content.assets.idOf(registry().get<CreatureComponent>(session.player())->species)};
            for (const CreatureRecord &other : session.party().others(session.player()))
                all.push_back(content.assets.idOf(other.creature.species));
            return all;
        }

        const std::vector<std::string> &texts()
        {
            drawn = Frame{};
            renderSystem.beginFrame();
            states.render(renderSystem, FrameTime{});
            renderSystem.endFrame();
            return drawn.hudTexts;
        }

        bool shows(const std::string &text)
        {
            const std::vector<std::string> &all = texts(); // first: drawing replaces them
            return std::ranges::find(all, text) != all.end();
        }
    };
}

TEST_SUITE("TeamState")
{
    TEST_CASE("it shows name, level and HP of each, and how many there are")
    {
        Fixture f({"moth"});
        HealthComponent &health = *f.registry().get<HealthComponent>(f.session.player());
        health.currentHP = 3;
        CHECK(f.shows("Team  2/6"));
        CHECK(f.shows("Larva  Lv. 5"));
        CHECK(f.shows("Moth  Lv. 9"));
        CHECK(f.shows("3/" + std::to_string(health.maxHP)));
        const HealthComponent &waits = f.session.party().others(f.session.player())[0].health;
        CHECK(f.shows(std::to_string(waits.maxHP) + "/" + std::to_string(waits.maxHP)));
        CHECK(f.shows("Enter: choose, T: close"));
        CHECK(f.drawn.hudSprites.empty()); // the fixture's forms have no picture
        CHECK(f.drawn.sprites.empty());
    }

    TEST_CASE("Up and Down choose one and wrap")
    {
        Fixture f;
        CHECK(f.team->selected() == 0);
        f.press({Key::Up});
        CHECK(f.team->selected() == 3);
        f.press({Key::Down, Key::Down});
        CHECK(f.team->selected() == 1);
    }

    TEST_CASE("Escape and T close it from the list, and go one step back from anywhere else")
    {
        Fixture f;
        Key back = Key::Escape;
        SUBCASE("Escape") {}
        SUBCASE("T") { back = Key::T; }
        f.press({Key::Down, Key::Enter});
        REQUIRE(f.team->mode() == Mode::Actions);
        f.press({Key::Down, Key::Down, Key::Enter});
        REQUIRE(f.team->mode() == Mode::Releasing);
        f.press({back});
        CHECK(f.team->mode() == Mode::Actions);
        f.press({back});
        CHECK(f.team->mode() == Mode::Team);
        CHECK(f.ids() == Ids{"larva", "moth", "bulbasaur", "charmander"});
        f.press({back});
        CHECK(f.states.empty());
    }

    TEST_CASE("the leader offers nothing, and a line says that it leads")
    {
        Fixture f;
        f.press({Key::Enter});
        CHECK(f.team->mode() == Mode::Team);
        CHECK(f.team->line() == "Larva leads the team.");
        f.press({Key::Down}); // the next key ends the line
        CHECK(f.team->line() == "Enter: choose, T: close");
    }

    TEST_CASE("one can be made the leader, and the old one waits in its place")
    {
        Fixture f;
        f.press({Key::Down, Key::Down, Key::Enter});
        CHECK(f.shows("> Make leader"));
        f.press({Key::Enter});
        CHECK(f.ids() == Ids{"bulbasaur", "moth", "larva", "charmander"});
        CHECK(f.team->mode() == Mode::Team);
        CHECK(f.team->selected() == 0);
        CHECK(f.team->line() == "Bulbasaur leads the team now.");
    }

    TEST_CASE("it opens in a jump and while the player is hurt, and says why the leader can't change then (D230)")
    {
        Fixture f;
        std::string why;
        SUBCASE("in a jump")
        {
            f.registry().add<ElevationComponent>(f.session.player()).mode = Airborne{0.f, 100.f, 0.f};
            why = "Not now: your Pokemon is in the air.";
        }
        SUBCASE("hurt")
        {
            f.registry().add<ActionComponent>(f.session.player()).state = Hurt{0.1f};
            why = "Not now: your Pokemon was just hit.";
        }
        f.press({Key::Down, Key::Enter, Key::Enter});
        CHECK(f.team->line() == why);
        CHECK(f.shows(why));
        CHECK(f.team->mode() == Mode::Actions);
        CHECK(f.ids() == Ids{"larva", "moth", "bulbasaur", "charmander"});

        // The order can change, and one can go.
        f.press({Key::Down, Key::Enter, Key::Down, Key::Enter});
        CHECK(f.ids() == Ids{"larva", "bulbasaur", "moth", "charmander"});
        f.press({Key::Enter, Key::Down, Key::Down, Key::Enter, Key::Down, Key::Enter});
        CHECK(f.ids() == Ids{"larva", "bulbasaur", "charmander"});
    }

    TEST_CASE("one that waits is moved among those who wait, not into the leader's place or past the end")
    {
        Fixture f;
        f.press({Key::Down, Key::Enter, Key::Down, Key::Enter});
        REQUIRE(f.team->mode() == Mode::Moving);
        f.press({Key::Up});
        CHECK(f.ids() == Ids{"larva", "moth", "bulbasaur", "charmander"});
        f.press({Key::Down, Key::Down, Key::Down});
        CHECK(f.ids() == Ids{"larva", "bulbasaur", "charmander", "moth"});
        CHECK(f.team->selected() == 3);
        SUBCASE("Enter leaves it there")
        {
            f.press({Key::Enter});
            CHECK(f.ids() == Ids{"larva", "bulbasaur", "charmander", "moth"});
            CHECK(f.team->selected() == 3);
        }
        SUBCASE("Escape puts it back")
        {
            f.press({Key::Escape});
            CHECK(f.ids() == Ids{"larva", "moth", "bulbasaur", "charmander"});
            CHECK(f.team->selected() == 1);
        }
        CHECK(f.team->mode() == Mode::Team);
    }

    TEST_CASE("the only one that waits can't be moved")
    {
        Fixture f({"moth"});
        f.press({Key::Down, Key::Enter});
        CHECK(f.shows("> Make leader"));
        CHECK_FALSE(f.shows("  Move"));
        CHECK(f.shows("  Release"));
    }

    TEST_CASE("releasing asks first, with No chosen")
    {
        Fixture f;
        f.press({Key::Up, Key::Enter, Key::Down, Key::Down, Key::Enter});
        REQUIRE(f.team->mode() == Mode::Releasing);
        CHECK(f.team->line() == "Release Charmander? It won't come back.");
        CHECK(f.shows("> No"));
        SUBCASE("No")
        {
            f.press({Key::Enter});
            CHECK(f.team->mode() == Mode::Actions);
            CHECK(f.ids().size() == 4);
        }
        SUBCASE("Yes")
        {
            f.press({Key::Down, Key::Enter});
            CHECK(f.team->mode() == Mode::Team);
            CHECK(f.ids() == Ids{"larva", "moth", "bulbasaur"});
            CHECK(f.team->selected() == 2); // the last one there is
            CHECK(f.team->line() == "Charmander was released. Bye, Charmander!");
        }
    }

    TEST_CASE("alone, there is only the leader")
    {
        Fixture f({});
        f.press({Key::Down, Key::Up, Key::Enter});
        CHECK(f.team->selected() == 0);
        CHECK(f.team->mode() == Mode::Team);
        CHECK(f.shows("Team  1/6"));
    }
}

} // namespace pokemon_rpg
