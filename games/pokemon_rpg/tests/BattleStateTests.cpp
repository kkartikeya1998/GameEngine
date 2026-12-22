// Tests for BattleState and ExplorationState (pokemon_rpg/state/), one of which has
// the player's controls, and how GameplayState swaps them (D179, D180, D182, D199): the stack of a running game without a
// window, frame by frame as Application drives it, on fixtures/session/, drawn
// into a recorder where a test asks for it. Battles start through a script of
// fixtures/scripts/, as in the game.
#include <doctest/doctest.h>

#include <algorithm>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "FrameRecorder.h"
#include "TestSession.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/events/EventBus.h"
#include "engine/input/InputManager.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "engine/state/StateMachine.h"
#include "engine/time/FrameTime.h"
#include "engine/time/GameClock.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/interaction/DropBounce.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/BattleState.h"
#include "pokemon_rpg/state/DialogueState.h"
#include "pokemon_rpg/state/ExplorationState.h"
#include "pokemon_rpg/state/GameplayState.h"
#include "pokemon_rpg/state/InventoryState.h"
#include "pokemon_rpg/state/PauseState.h"
#include "pokemon_rpg/state/StateFactory.h"
#include "pokemon_rpg/state/TeamState.h"

namespace pokemon_rpg
{
using engine::CameraView;
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EngineServices;
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::GameClock;
using engine::IGameState;
using engine::InputManager;
using engine::Key;
using engine::MouseButton;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderSystem;
using engine::ResourceCache;
using engine::StateMachine;
using engine::Subscription;
using engine::Vec2f;
using engine::Vec2i;
using engine::Vec2u;
using engine::VelocityComponent;
using engine::WindowEvent;

namespace
{
    using Stack = std::vector<std::string>;

    GameConfig testConfig()
    {
        GameConfig config;
        config.tileSize = TestSession::kTileSize;
        config.battle.ending = 0.f; // a battle ends with the last faint
        config.battle.aimMarker.color = kAimColor;
        return config;
    }

    std::string nameOf(IGameState *state)
    {
        if (dynamic_cast<GameplayState *>(state))
            return "Gameplay";
        if (dynamic_cast<BattleState *>(state))
            return "Battle";
        if (dynamic_cast<ExplorationState *>(state))
            return "Exploration";
        if (dynamic_cast<DialogueState *>(state))
            return "Dialogue";
        if (dynamic_cast<PauseState *>(state))
            return "Pause";
        if (dynamic_cast<InventoryState *>(state))
            return "Inventory";
        if (dynamic_cast<TeamState *>(state))
            return "Team";
        return "?";
    }

    // GameplayState on the stack, with a wild Pokemon 100 px right of the player
    // that never attacks, and an entity that counts the world's time.
    struct Fixture
    {
        TestSession content{TestSession::kEvolutions};
        InputManager input;
        GameClock clock;
        ResourceCache resources{content.assets.resolver()};
        EventBus events;
        GameConfig config = testConfig();
        StateMachine<IGameState> states;
        GameContext ctx{EngineServices{input, content.assets, states, clock, resources}, events, config, content.random,
                        content.manifest, content.content};
        Frame drawn; // by draw()
        RenderSystem renderSystem{std::make_unique<FrameRecorder>(drawn), resources, TestSession::kTileSize};
        GameplayState *gameplay = nullptr; // on the stack
        EntityID wild;
        EntityID timer;
        float timeLeft = 1000.f;    // the timer's, at the last call of steps()
        std::vector<Key> toRelease; // pressed in the last frame
        std::vector<MouseButton> buttonsToRelease;

        Fixture()
        {
            input.handleEvent(WindowEvent::Resized{Vec2u{1024u, 576u}});
            auto state = std::make_unique<GameplayState>(ctx, "no_such_font.ttf"); // the placeholder font
            gameplay = state.get();
            states.push(std::move(state));
            states.update(FrameTime{}); // enters it, and the state it pushes as it is entered
            REQUIRE(gameplay->session() != nullptr);
            REQUIRE(stack() == Stack{"Gameplay", "Exploration"});

            const EntityID player = session().player();
            arm(player);
            const PositionComponent at = *registry().get<PositionComponent>(player);
            wild = registry().create();
            registry().add<PositionComponent>(wild, at.x + 100.f, at.y);
            registry().add<CollisionComponent>(wild, -8.f, -16.f, 16.f, 16.f, false);
            registry().add<HealthComponent>(wild, 19, 19);
            registry().add<VelocityComponent>(wild);
            registry().add<DirectionComponent>(wild);
            registry().add<MovementStateComponent>(wild);
            registry().add<ActorIntentComponent>(wild);
            registry().add<WildComponent>(wild);
            arm(wild);
            registry().get<MovesetComponent>(wild)->count = 0;
            timer = registry().create();
            registry().add<LifetimeComponent>(timer).remainingSeconds = timeLeft;
        }

        ~Fixture() { states.clear(); } // as Application's shutdown

        Fixture(const Fixture &) = delete;
        Fixture &operator=(const Fixture &) = delete;

        GameSession &session() { return *gameplay->session(); }
        Registry &registry() { return session().world().registry(); }
        bool fighting() { return session().battles().isRunning(); }

        // What a fighter needs: a species, stats, an action, Tackle in slot 0.
        void arm(EntityID id)
        {
            registry().add<CreatureComponent>(id, content.assets.handle<Species>("bulbasaur"), 5);
            registry().add<ActionComponent>(id);
            registry().add<StatsComponent>(id, StatsComponent{10, 10, 10, 10, 10, {}});
            MovesetComponent &moves = registry().add<MovesetComponent>(id);
            moves.slots[0] = content.assets.handle<MoveMetadata>("tackle");
            moves.count = 1;
        }

        // One frame of one fixed step as Application runs it, without drawing:
        // `pressed` and `clicked` go down in it and up in the next.
        void frame(std::initializer_list<Key> pressed = {}, std::initializer_list<MouseButton> clicked = {})
        {
            input.beginFrame();
            for (Key key : toRelease)
                input.handleEvent(WindowEvent::KeyReleased{key});
            for (Key key : pressed)
                input.handleEvent(WindowEvent::KeyPressed{key});
            toRelease = pressed;
            for (MouseButton button : buttonsToRelease)
                input.handleEvent(WindowEvent::MouseReleased{button});
            for (MouseButton button : clicked)
                input.handleEvent(WindowEvent::MousePressed{button});
            buttonsToRelease = clicked;
            FrameTime time;
            time.dt = time.fixedDt = 1.0 / 60.0;
            time.fixedSteps = 1;
            states.update(time);
            checkOneInControl();
            events.dispatch(); // PokemonGame::onFrameEnd
        }

        // After every update, whatever began or ended in it: one state has the player's
        // controls, right above GameplayState.
        void checkOneInControl() const
        {
            const Stack names = stack();
            REQUIRE(names.size() >= 2);
            CHECK(names[0] == "Gameplay");
            const auto inControl = [](const std::string &name) { return name == "Exploration" || name == "Battle"; };
            CHECK(inControl(names[1]));
            CHECK(std::ranges::count_if(names, inControl) == 1);
        }

        // The stack as it is drawn now.
        const Frame &draw()
        {
            drawn = Frame{};
            states.render(renderSystem, FrameTime{});
            return drawn;
        }

        // A hit on `target` that took half its health, delivered as at a frame's end.
        void hit(EntityID target)
        {
            CombatantDamaged damaged;
            damaged.target = target;
            damaged.used = content.assets.handle<MoveMetadata>("tackle");
            damaged.hpLost = 10;
            damaged.hpMax = 20;
            events.publish(damaged);
            events.dispatch();
        }

        // How far the world is drawn now from where the session's camera is.
        Vec2f shake()
        {
            const CameraView view = draw().worldView;
            const CameraView still = session().cameraView().value();
            return {view.centerX - still.centerX, view.centerY - still.centerY};
        }

        // Whether the line at a led team's next Pokemon is drawn now.
        bool lineShown()
        {
            const std::vector<std::string> &texts = draw().hudTexts; // first: drawing replaces them
            return std::ranges::find(texts, "Charmander joins in!") != texts.end();
        }

        // The states from the bottom up.
        Stack stack() const
        {
            Stack names;
            (void)states.findFirst([&names](IGameState *state) -> IGameState *
            {
                names.insert(names.begin(), nameOf(state));
                return nullptr; // all of them
            });
            return names;
        }

        // The player's request for `script` on the wild one, delivered as at a frame's end.
        void request(const std::string &script)
        {
            events.publish(InteractionRequested::one(session().player(), wild, script));
            events.dispatch();
        }

        void startBattle()
        {
            request("battleThenGift");
            REQUIRE(fighting());
            frame();
            REQUIRE(stack() == Stack{"Gameplay", "Battle"});
        }

        void losePlayer() { registry().get<HealthComponent>(session().player())->currentHP = 0; }

        float playerX() { return registry().get<PositionComponent>(session().player())->x; }

        const DashState *dash()
        {
            return ActorAction::motion<DashState>(registry().get<ActionComponent>(session().player()));
        }

        // What may play out under an overlay: a popup over the player, and an item that
        // was just dropped. Both last longer than a test's few frames.
        struct Effects
        {
            EntityID popup;
            EntityID item;
        };

        Effects leaveEffects()
        {
            const std::vector<EntityID> before = registry().collect<LifetimeComponent>();
            session().popUp(session().player(), {100.f, 100.f}, "-12", engine::Color{255, 255, 255, 255});
            Effects effects;
            for (const EntityID id : registry().collect<LifetimeComponent>())
                if (std::ranges::find(before, id) == before.end())
                    effects.popup = id;
            REQUIRE(registry().alive(effects.popup));
            effects.item = registry().create();
            registry().add<DropBounceComponent>(effects.item);
            return effects;
        }

        // Runs `count` frames and checks that both effects went on by `played` fixed steps.
        void checkPlayed(const Effects &effects, int count, int played)
        {
            const float left = registry().get<LifetimeComponent>(effects.popup)->remainingSeconds;
            const float age = registry().get<DropBounceComponent>(effects.item)->age;
            for (int i = 0; i < count; ++i)
                frame();
            REQUIRE(registry().has<LifetimeComponent>(effects.popup));
            REQUIRE(registry().has<DropBounceComponent>(effects.item));
            const float seconds = static_cast<float>(played) / 60.f;
            CHECK(left - registry().get<LifetimeComponent>(effects.popup)->remainingSeconds == doctest::Approx(seconds));
            CHECK(registry().get<DropBounceComponent>(effects.item)->age - age == doctest::Approx(seconds));
        }

        // The fixed steps the world has run since the last call.
        int steps()
        {
            const float left = registry().get<LifetimeComponent>(timer)->remainingSeconds;
            const float passed = timeLeft - left;
            timeLeft = left;
            return static_cast<int>(passed * 60.f + 0.5f);
        }
    };
}

TEST_SUITE("BattleState")
{
    TEST_CASE("a battle begun as events are delivered has its state after the next update, which still has exploration's keys")
    {
        Fixture f;
        f.request("battleThenGift");
        REQUIRE(f.fighting());
        CHECK(f.stack() == Stack{"Gameplay", "Exploration"});

        f.frame({}, {MouseButton::Left}); // a frame behind: no attack yet, and no harm
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});
        CHECK(f.dash() == nullptr);

        f.frame(); // the button goes up
        f.frame({}, {MouseButton::Left});
        CHECK(f.dash() != nullptr);
    }

    TEST_CASE("a battle begun by a script within the tick has its state in the same frame")
    {
        Fixture f;
        f.request("waitThenBattle"); // 0.1 s
        int frames = 0;
        while (!f.fighting() && frames < 30)
        {
            CHECK(f.stack() == Stack{"Gameplay", "Exploration"});
            f.frame();
            ++frames;
        }
        REQUIRE(f.fighting());
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});
    }

    TEST_CASE("a battle begun by the end of a dialogue has its state one frame later")
    {
        Fixture f;
        f.request("dialogueThenBattle");
        f.frame();
        REQUIRE(f.stack() == Stack{"Gameplay", "Exploration", "Dialogue"});
        f.frame({Key::Enter});
        REQUIRE(f.fighting());
        CHECK(f.stack() == Stack{"Gameplay", "Exploration"});
        f.frame();
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});
    }

    TEST_CASE("2 switches to the second of the team in a battle and 1 back, and neither does anything outside one (D233)")
    {
        Fixture f;
        const EntityID player = f.session().player();
        const auto species = [&f, player] { return f.content.assets.idOf(f.registry().get<CreatureComponent>(player)->species); };
        CreatureRecord::make(f.content.assets, f.content.assets.handle<Species>("bulbasaur"), 5).putOn(f.registry(), player);
        REQUIRE(f.session().party().add(player, CreatureRecord::make(f.content.assets, f.content.assets.handle<Species>("moth"), 9)));
        f.frame({Key::Num2});
        CHECK(species() == "bulbasaur");
        f.frame();

        f.startBattle();
        f.frame({Key::Num2});
        CHECK(species() == "moth");
        f.frame({Key::Num1});
        CHECK(species() == "bulbasaur");
        CHECK(f.dash() == nullptr);
    }

    TEST_CASE("an attack aims at the mouse in the world")
    {
        Fixture f;
        f.startBattle();
        f.input.handleEvent(WindowEvent::MouseMoved{Vec2i{0, 288}}); // the left edge, at half the height
        f.frame({}, {MouseButton::Left});
        REQUIRE(f.dash() != nullptr);
        CHECK(f.dash()->dir.x < -0.9f); // away from the opponent, which is on the right
    }

    TEST_CASE("a throw aims at the mouse in the world, in a battle and outside one (WP08)")
    {
        for (const bool battle : {false, true})
        {
            CAPTURE(battle);
            Fixture f;
            if (battle)
                f.startBattle();
            f.input.handleEvent(WindowEvent::MouseMoved{Vec2i{0, 288}}); // the left edge, at half the height
            const CameraView view = f.session().cameraView().value();
            f.input.beginFrame();
            f.input.handleEvent(WindowEvent::KeyPressed{Key::P});
            FrameTime time; // no fixed step, so the press isn't used up
            time.dt = time.fixedDt = 1.0 / 60.0;
            f.states.update(time);
            const std::optional<Vec2f> aim = f.session().playerInput().pending().throwBall;
            REQUIRE(aim.has_value());
            CHECK(aim->x == doctest::Approx(view.centerX - view.viewWidth / 2.f));
            CHECK(aim->y == doctest::Approx(view.centerY));
        }
    }

    TEST_CASE("a hit on the player shakes what is drawn and not the camera, for a moment - one on another doesn't (D191)")
    {
        Fixture f;
        f.startBattle();
        const CameraView still = f.session().cameraView().value();
        f.hit(f.wild);
        f.frame();
        CHECK(f.shake() == Vec2f{});

        f.events.publish(MoveHadNoEffect{f.wild, f.session().player()}); // nor one that did nothing (D193)
        f.events.dispatch();
        f.frame();
        CHECK(f.shake() == Vec2f{});

        f.hit(f.session().player());
        f.frame();
        CHECK(f.shake() != Vec2f{});
        CHECK(f.session().cameraView()->centerX == still.centerX); // the aim goes through it
        CHECK(f.session().cameraView()->centerY == still.centerY);
        for (int i = 0; i < 20; ++i) // it lasts 0.3 s
            f.frame();
        CHECK(f.shake() == Vec2f{});
    }

    TEST_CASE("a shake runs out under a dialogue and a menu (D191)")
    {
        Fixture f;
        f.content.manifest.uiFont = "no_such_font.ttf"; // theirs, as they are drawn here: the placeholder
        f.startBattle();
        f.hit(f.session().player());
        SUBCASE("dialogue")
        {
            f.states.push(StateFactory::makeDialogue(uiContextOf(f.ctx), "Hey."));
            f.frame();
            REQUIRE(f.stack() == Stack{"Gameplay", "Battle", "Dialogue"});
        }
        SUBCASE("pause")
        {
            f.frame({Key::Escape});
            REQUIRE(f.stack() == Stack{"Gameplay", "Battle", "Pause"});
        }
        CHECK(f.shake() != Vec2f{});
        for (int i = 0; i < 20; ++i)
            f.frame();
        CHECK(f.stack().size() == 3);
        CHECK(f.shake() == Vec2f{});
    }

    TEST_CASE("popups and a bouncing item hold under a menu and go on after it (D199)")
    {
        Fixture f;
        Key key = Key::Escape;
        std::string menu = "Pause";
        SUBCASE("pause") {}
        SUBCASE("inventory")
        {
            key = Key::I;
            menu = "Inventory";
        }
        SUBCASE("team")
        {
            key = Key::T;
            menu = "Team";
        }
        const Fixture::Effects effects = f.leaveEffects();
        f.checkPlayed(effects, 3, 3);
        const float age = f.registry().get<DropBounceComponent>(effects.item)->age;

        f.frame({key}); // from this frame on
        REQUIRE(f.stack() == Stack{"Gameplay", "Exploration", menu});
        f.checkPlayed(effects, 10, 0);
        f.frame({key}); // the menu closes itself
        REQUIRE(f.stack() == Stack{"Gameplay", "Exploration"});
        CHECK(f.registry().get<DropBounceComponent>(effects.item)->age == age);
        f.checkPlayed(effects, 3, 3);
    }

    TEST_CASE("popups and a bouncing item play on under a dialogue (D199)")
    {
        Fixture f;
        f.states.push(StateFactory::makeDialogue(uiContextOf(f.ctx), "Hey."));
        f.frame(); // the push is applied at its end
        REQUIRE(f.stack() == Stack{"Gameplay", "Exploration", "Dialogue"});
        const Fixture::Effects effects = f.leaveEffects();
        f.checkPlayed(effects, 10, 10);
        CHECK(f.stack() == Stack{"Gameplay", "Exploration", "Dialogue"});
    }

    TEST_CASE("the state goes as the battle ends, and the player has exploration's keys again")
    {
        Fixture f;
        f.startBattle();
        f.registry().get<PositionComponent>(f.wild)->x += 400.f; // beyond the flee distance, 6 tiles of 64 px
        f.frame();
        CHECK_FALSE(f.fighting());
        CHECK(f.stack() == Stack{"Gameplay", "Exploration"});

        const float x = f.playerX();
        f.frame({Key::D}, {MouseButton::Left});
        CHECK(f.playerX() > x);
        CHECK(f.dash() == nullptr);
        f.frame();
        f.frame({Key::Escape});
        CHECK(f.stack() == Stack{"Gameplay", "Exploration", "Pause"});
    }

    TEST_CASE("the world runs each fixed step once a frame, before, in and after a battle")
    {
        Fixture f;
        f.frame();
        CHECK(f.steps() == 1);
        f.request("battleThenGift");
        f.frame(); // the state is pushed
        CHECK(f.steps() == 1);
        for (int i = 0; i < 5; ++i)
        {
            f.frame();
            CHECK(f.steps() == 1);
        }
        REQUIRE(f.stack() == Stack{"Gameplay", "Battle"});
        f.registry().get<PositionComponent>(f.wild)->x += 400.f;
        f.frame(); // it is removed
        CHECK(f.steps() == 1);
        REQUIRE(f.stack() == Stack{"Gameplay", "Exploration"});
        f.frame();
        CHECK(f.steps() == 1);
    }

    TEST_CASE("the player moves as fast in a battle as outside one")
    {
        Fixture f;
        const float start = f.playerX();
        f.frame({Key::D});
        const float outside = f.playerX() - start;
        REQUIRE(outside > 0.f);
        f.frame();
        f.startBattle();
        const float before = f.playerX();
        f.frame({Key::D});
        CHECK(f.playerX() - before == doctest::Approx(outside));
    }

    TEST_CASE("the dialogue a loss opens stays, without the battle's state under it")
    {
        Fixture f;
        SUBCASE("at once") {}
        SUBCASE("after the battle's Ending") { f.config.battle.ending = 0.1f; }
        f.startBattle();
        f.losePlayer();
        f.frame();
        for (int i = 0; i < 30 && f.fighting(); ++i)
        {
            CHECK(f.stack() == Stack{"Gameplay", "Battle"}); // the Ending is the battle's
            f.frame();
        }
        REQUIRE_FALSE(f.fighting());
        REQUIRE(f.stack() == Stack{"Gameplay", "Exploration", "Dialogue"});
        CHECK(dynamic_cast<DialogueState *>(f.states.top())->text() == "You lost...");

        f.frame({Key::Enter});
        CHECK(f.stack() == Stack{"Gameplay", "Exploration"});
        const float x = f.playerX();
        f.frame({Key::D});
        CHECK(f.playerX() > x);
    }

    TEST_CASE("the dialogue a win opens stays, over exploration's state")
    {
        Fixture f;
        f.startBattle();
        f.registry().get<HealthComponent>(f.wild)->currentHP = 0;
        f.frame();
        REQUIRE_FALSE(f.fighting());
        REQUIRE(f.stack() == Stack{"Gameplay", "Exploration", "Dialogue"});
        CHECK(dynamic_cast<DialogueState *>(f.states.top())->text() == "You won!");
    }

    TEST_CASE("the next battle of a script begins as the last one ends: the state stays")
    {
        Fixture f;
        int started = 0;
        Subscription sub = f.events.subscribe<BattleStarted>([&](const BattleStarted &) { ++started; });
        f.request("battleTwice");
        f.frame();
        REQUIRE(f.stack() == Stack{"Gameplay", "Battle"});
        const IGameState *battle = f.states.top();
        f.losePlayer(); // the opponent stays, so the second one can start
        f.frame();
        CHECK(f.fighting());
        CHECK(started == 2);
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});
        CHECK(f.states.top() == battle);
    }

    TEST_CASE("a map change closes it a frame later, and the player can walk all the while")
    {
        Fixture f;
        f.startBattle();
        f.session().requestMapChange("second");
        f.frame(); // the change is applied at the tick's end, the battle ends as MapLoaded is delivered
        REQUIRE(f.session().sceneId() == "second");
        REQUIRE_FALSE(f.fighting());
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});

        SUBCASE("walking and attacking in that frame")
        {
            const float x = f.playerX();
            f.frame({Key::D}, {MouseButton::Left});
            CHECK(f.stack() == Stack{"Gameplay", "Exploration"});
            const float second = f.playerX();
            CHECK(second > x);
            f.frame();
            f.frame({Key::D});
            CHECK(f.playerX() > second);
        }
        SUBCASE("opening a menu in that frame: effects hold from then on, as under any menu (D199)")
        {
            const Fixture::Effects effects = f.leaveEffects();
            f.frame({Key::Escape});
            CHECK(f.stack() == Stack{"Gameplay", "Battle", "Pause"});
            CHECK(f.registry().get<DropBounceComponent>(effects.item)->age == 0.f);
            f.checkPlayed(effects, 5, 0);
            f.frame({Key::Escape});
            f.frame();
            CHECK(f.stack() == Stack{"Gameplay", "Exploration"});
        }
    }

    TEST_CASE("a menu opened in a battle stops the world from that frame on, and closes to the battle")
    {
        Fixture f;
        f.startBattle();
        (void)f.steps();
        Key key = Key::Escape;
        std::string menu = "Pause";
        SUBCASE("pause") {}
        SUBCASE("inventory")
        {
            key = Key::I;
            menu = "Inventory";
        }

        f.frame({key});
        CHECK(f.stack() == Stack{"Gameplay", "Battle", menu}); // one menu, not one per state
        f.frame();
        f.frame();
        CHECK(f.steps() == 0);
        f.frame({key}); // the menu closes itself
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});
        CHECK(f.fighting());
        CHECK(f.steps() == 0);
        f.frame();
        CHECK(f.steps() == 1);
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});
    }

    TEST_CASE("Escape and I in the same frame open the pause menu only, in a battle and outside one")
    {
        Fixture f;
        Stack below{"Gameplay", "Exploration"};
        SUBCASE("outside") {}
        SUBCASE("in a battle")
        {
            f.startBattle();
            below.back() = "Battle";
        }
        Stack withPause = below;
        withPause.push_back("Pause");

        f.frame({Key::I, Key::Escape});
        CHECK(f.stack() == withPause);
        f.frame();
        CHECK(f.stack() == withPause);
        f.frame({Key::Escape});
        CHECK(f.stack() == below);
    }

    TEST_CASE("T opens the team's screen outside a battle only, not in the frame in which one has just begun either (WP11)")
    {
        Fixture f;
        f.frame({Key::T});
        CHECK(f.stack() == Stack{"Gameplay", "Exploration", "Team"});
        f.frame({Key::T});
        REQUIRE(f.stack() == Stack{"Gameplay", "Exploration"});
        f.frame();

        f.frame({Key::T, Key::I}); // one menu
        CHECK(f.stack() == Stack{"Gameplay", "Exploration", "Inventory"});
        f.frame({Key::I});
        f.frame();

        f.request("battleThenGift");
        REQUIRE(f.fighting());
        f.frame({Key::T}); // still exploration's keys
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});
        f.frame();
        f.frame({Key::T});
        f.frame();
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});
    }

    TEST_CASE("a menu opened before a battle that just began has its state: both wait for the menu")
    {
        Fixture f;
        f.request("battleThenGift");
        f.frame({Key::Escape}); // still exploration's
        CHECK(f.stack() == Stack{"Gameplay", "Exploration", "Pause"});
        f.frame();
        CHECK(f.stack() == Stack{"Gameplay", "Exploration", "Pause"});
        f.frame({Key::Escape});
        CHECK(f.stack() == Stack{"Gameplay", "Exploration"});
        CHECK(f.fighting());
        CHECK(f.steps() == 0);
        f.frame();
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});
        CHECK(f.steps() == 1);
    }

    TEST_CASE("a key held through a battle's begin and end moves the player in every frame")
    {
        Fixture f;
        float x = f.playerX();
        const auto walk = [&](int frames)
        {
            for (int i = 0; i < frames; ++i)
            {
                f.frame();
                CHECK(f.playerX() > x);
                x = f.playerX();
            }
        };
        f.input.handleEvent(WindowEvent::KeyPressed{Key::D});
        walk(2);
        f.request("battleThenGift");
        walk(3);
        REQUIRE(f.stack() == Stack{"Gameplay", "Battle"});
        f.registry().get<PositionComponent>(f.wild)->x += 400.f;
        walk(3);
        CHECK(f.stack() == Stack{"Gameplay", "Exploration"});
    }

    TEST_CASE("a left click closes a dialogue as E does, and is neither an attack nor an interaction")
    {
        Fixture f;
        bool battle = false;
        SUBCASE("outside a battle") {}
        SUBCASE("in a battle")
        {
            f.startBattle();
            battle = true;
        }
        int done = 0;
        f.states.push(StateFactory::makeDialogue(uiContextOf(f.ctx), "Hey.", [&done] { ++done; }));
        f.frame();
        REQUIRE(f.stack().back() == "Dialogue");
        f.frame({}, {MouseButton::Left});
        CHECK(done == 1);
        CHECK(f.stack() == Stack{"Gameplay", battle ? "Battle" : "Exploration"});
        f.frame();
        CHECK(done == 1);
        CHECK(f.dash() == nullptr);
        CHECK(f.stack() == Stack{"Gameplay", battle ? "Battle" : "Exploration"});
    }

    TEST_CASE("a dialogue over a battle stops it")
    {
        Fixture f;
        f.startBattle();
        f.states.push(StateFactory::makeDialogue(uiContextOf(f.ctx), "Hey."));
        f.frame(); // the push is applied at its end
        REQUIRE(f.stack() == Stack{"Gameplay", "Battle", "Dialogue"});
        // Tackle on the right button too: a left click would close the dialogue.
        MovesetComponent &moves = *f.registry().get<MovesetComponent>(f.session().player());
        moves.slots[1] = moves.slots[0];
        moves.count = 2;
        (void)f.steps();
        f.frame({}, {MouseButton::Right});
        f.frame();
        CHECK(f.steps() == 0);
        f.frame({Key::Enter});
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});
        f.frame();
        CHECK(f.steps() == 1);
        CHECK(f.fighting());
        CHECK(f.dash() == nullptr); // the press under the dialogue is gone
    }

    TEST_CASE("the battle's HUD is drawn while its state is there and the battle runs")
    {
        Fixture f;
        const std::vector<std::string> before = f.draw().calls;
        CHECK(f.drawn.bars.empty());

        f.request("battleThenGift");
        CHECK(f.draw().calls == before); // a frame behind
        f.frame();
        const std::vector<std::string> &calls = f.draw().calls;
        CHECK(std::ranges::find(calls, "ring") != calls.end());
        CHECK(std::ranges::find(calls, "aim") != calls.end());
        CHECK(f.drawn.bars.size() == 6); // outline, background and fill of both
        CHECK(f.drawn.hudTexts.size() == 2);

        SUBCASE("a battle that ends in the tick")
        {
            f.registry().get<PositionComponent>(f.wild)->x += 400.f;
            f.frame();
            REQUIRE(f.stack() == Stack{"Gameplay", "Exploration"});
            CHECK(f.draw().bars.empty());
        }
        SUBCASE("one ended by a map change: the state is still there in the first frame of the new map")
        {
            f.session().requestMapChange("second");
            f.frame();
            REQUIRE(f.stack() == Stack{"Gameplay", "Battle"});
            CHECK(f.draw().bars.empty());
            CHECK(f.drawn.rings.empty());
            CHECK(f.drawn.hudTexts.size() == 1); // the player's own
        }
    }

    TEST_CASE("the line at the next Pokemon holds under a menu and a dialogue, and goes after its time")
    {
        Fixture f;
        f.startBattle();
        CHECK_FALSE(f.lineShown());
        f.events.publish(OpponentSentOut{f.session().player(), f.wild, f.content.assets.handle<Species>("charmander")});
        f.events.dispatch();
        CHECK(f.lineShown());
        const auto frames = [&f](int count)
        {
            for (int i = 0; i < count; ++i)
                f.frame();
        };
        frames(60); // 1 of its 2 s

        SUBCASE("a menu")
        {
            f.frame({Key::Escape});
            REQUIRE(f.stack() == Stack{"Gameplay", "Battle", "Pause"});
            frames(150);
            f.frame({Key::Escape});
        }
        SUBCASE("a dialogue")
        {
            f.states.push(StateFactory::makeDialogue(uiContextOf(f.ctx), "Hey."));
            f.frame();
            REQUIRE(f.stack() == Stack{"Gameplay", "Battle", "Dialogue"});
            frames(150);
            f.frame({Key::Enter});
        }
        REQUIRE(f.stack() == Stack{"Gameplay", "Battle"});
        frames(50);
        CHECK(f.lineShown());
        frames(15);
        CHECK_FALSE(f.lineShown());
        CHECK(f.fighting());
    }

#ifdef ENGINE_DEBUG
    // The fixture has two forms: "larva" and "moth".
    TEST_CASE("Debug F9 adds one species after the other at the leader's level, F10 has each lead in turn, not in a battle (WP07)")
    {
        Fixture f;
        CreatureRecord::make(f.content.assets, f.content.assets.handle<Species>("bulbasaur"), 5)
            .putOn(f.registry(), f.session().player());
        const auto idsWaiting = [&f]
        {
            Stack ids;
            for (const CreatureRecord &other : f.session().party().others(f.session().player()))
                ids.push_back(f.content.assets.idOf(other.creature.species));
            return ids;
        };
        const auto leader = [&f]
        { return f.content.assets.idOf(f.registry().get<CreatureComponent>(f.session().player())->species); };

        f.frame({Key::F10}); // alone
        CHECK(leader() == "bulbasaur");
        f.frame();
        f.frame({Key::F9});
        f.frame();
        f.frame({Key::F9});
        f.frame();
        CHECK(idsWaiting() == Stack{"larva", "moth"});
        CHECK(f.session().party().others(f.session().player())[0].creature.level == 5);

        Stack led;
        for (int i = 0; i < 4; ++i)
        {
            f.frame({Key::F10});
            f.frame();
            led.push_back(leader());
        }
        CHECK(led == Stack{"larva", "moth", "bulbasaur", "larva"});

        const Stack before = idsWaiting();
        f.startBattle();
        f.frame({Key::F10});
        f.frame();
        CHECK(leader() == "larva");
        CHECK(idsWaiting() == before);
    }

    TEST_CASE("Debug F9 in a full team puts the next one in the place of the first who waits (WP07)")
    {
        Fixture f;
        const PartyService &party = f.session().party();
        const EntityID player = f.session().player();
        for (int i = 0; i < 5; ++i)
        {
            f.frame({Key::F9});
            f.frame();
        }
        REQUIRE(party.isFull(player)); // larva, moth, larva, moth, larva
        f.frame({Key::F9});
        f.frame();
        REQUIRE(party.others(player).size() == 5);
        CHECK(f.content.assets.idOf(party.others(player)[0].creature.species) == "moth");
        CHECK(f.content.assets.idOf(party.others(player)[4].creature.species) == "moth");
    }
#endif

    TEST_CASE("while the next of the team is about to come in the inventory stays shut, and the line says who it is (D231)")
    {
        Fixture f;
        const EntityID player = f.session().player();
        CreatureRecord::make(f.content.assets, f.content.assets.handle<Species>("larva"), 5).putOn(f.registry(), player);
        REQUIRE(f.session().party().add(
            player, CreatureRecord::make(f.content.assets, f.content.assets.handle<Species>("moth"), 5)));
        f.startBattle();
        f.registry().get<HealthComponent>(player)->currentHP = 0;
        f.frame();
        REQUIRE(f.session().battles().isPlayerDown());
        f.frame({Key::I});
        f.frame();
        CHECK(f.stack() == Stack{"Gameplay", "Battle"});

        for (int i = 0; i < 90 && f.session().battles().isPlayerDown(); ++i)
            f.frame();
        const std::string name = f.content.assets.find<Species>("moth")->name;
        const std::vector<std::string> &texts = f.draw().hudTexts;
        CHECK(std::ranges::find(texts, "Go, " + name + "!") != texts.end());
        f.frame({Key::I});
        f.frame();
        CHECK(f.stack().size() == 3);
    }

    TEST_CASE("the game can quit in the middle of a battle")
    {
        Fixture f;
        f.startBattle();
        f.states.clear();
        CHECK(f.states.empty());
    }
}

} // namespace pokemon_rpg
