// Tests for PokemonGame (pokemon_rpg/app/PokemonGame.h): the engine config is
// derived from GameConfig (S05), the first state needs the prefabs and scenes,
// and onFrameEnd dispatches the game's EventBus (S12, D5). None opens a window.
// The game runs on the asset root fixtures/content/.
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

#include "HeadlessRenderer.h"
#include "engine/core/Application.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/events/EventBus.h"
#include "engine/input/InputManager.h"
#include "engine/resources/ResourceCache.h"
#include "engine/services/EngineServices.h"
#include "engine/state/IGameState.h"
#include "engine/state/StateMachine.h"
#include "engine/time/FrameTime.h"
#include "engine/time/GameClock.h"
#include "TestAssets.h"
#include "pokemon_rpg/app/PokemonGame.h"
#include "pokemon_rpg/events/InventoryEvents.h"

namespace pokemon_rpg
{
using engine::Application;
using engine::AssetDatabase;
using engine::EngineConfig;
using engine::EngineServices;
using engine::EntityID;
using engine::EventBus;
using engine::FrameTime;
using engine::GameClock;
using engine::HeadlessRun;
using engine::IGameState;
using engine::InputManager;
using engine::Key;
using engine::RenderSystem;
using engine::ResourceCache;
using engine::StateMachine;
using engine::Subscription;
using engine::WindowEvent;
using engine::headless;

namespace
{
    // Records its updates; optionally publishes ItemUsed on each one (as InventoryState does via the service).
    class RecordingState : public IGameState
    {
    public:
        RecordingState(std::string name, std::vector<std::string> &log, EventBus *publishTo = nullptr)
            : name_(std::move(name)), log_(log), publishTo_(publishTo) {}

        void update(const FrameTime &) override
        {
            log_.push_back(name_ + ".Update");
            if (publishTo_)
                publishTo_->publish(ItemUsed{EntityID{}, "potion"});
        }
        void render(RenderSystem &, const FrameTime &) override {}

    private:
        std::string name_;
        std::vector<std::string> &log_;
        EventBus *publishTo_;
    };
}

TEST_SUITE("PokemonGame")
{
    TEST_CASE("config derives the engine config from GameConfig")
    {
        PokemonGame game(TestAssets::fixture("content"));
        const GameConfig &config = game.gameConfig();
        const EngineConfig engine = game.config();

        CHECK(engine.windowTitle == config.windowTitle);
        CHECK(engine.windowWidth == config.resolutionWidth);
        CHECK(engine.windowHeight == config.resolutionHeight);
        CHECK(engine.frameRateLimit == config.frameRateLimit);
        CHECK(engine.tileSize == static_cast<int>(config.tileSize));
        CHECK(engine.windowWidth == 1024u);
        CHECK(engine.windowHeight == 576u);
    }

    TEST_CASE("config takes the asset root, and game.json names the start scene and the player")
    {
        const std::filesystem::path root = TestAssets::fixture("content");
        PokemonGame game(root);
        const EngineConfig engine = game.config();

        CHECK(engine.assetRoot == root);
        CHECK(game.content().startScene == "start");
        CHECK(game.content().player == "player");
    }

    TEST_CASE("a prefab may use the engine's and the game's components")
    {
        PokemonGame game(TestAssets::fixture("content"));
        for (const char *name : {"sprite", "animation", "collider", "movement", "traversal", "wander", "creature",
                                 "wild", "health", "inventory", "playerControl", "interactable", "worldItem"})
        {
            CAPTURE(name);
            CHECK(game.components().contains(name));
        }
    }

    // The start as Application does it, without a window.
    TEST_CASE("the first state starts a session in the start scene")
    {
        PokemonGame game(TestAssets::fixture("content"));
        AssetDatabase assets(game.config());
        game.registerAssets(assets);
        assets.finalize();
        InputManager input;
        GameClock clock;
        ResourceCache resources{assets.resolver()};
        StateMachine<IGameState> states;

        states.push(game.createInitialState(EngineServices{input, assets, states, clock, resources}));
        CHECK_NOTHROW(states.update(FrameTime{})); // onEnter: throws if the scene can't be entered
        CHECK_FALSE(states.empty());
        states.clear();
    }

    TEST_CASE("an event published under a blocking overlay is delivered in the same frame's onFrameEnd")
    {
        PokemonGame game(TestAssets::fixture("content"));
        std::vector<std::string> log;
        int delivered = 0;
        Subscription sub = game.events().subscribe<ItemUsed>([&](const ItemUsed &)
                                                             { log.push_back("delivered"); ++delivered; });

        StateMachine<IGameState> states;
        states.push(std::make_unique<RecordingState>("gameplay", log));
        states.push(std::make_unique<RecordingState>("overlay", log, &game.events())); // blocks updates below
        states.update(FrameTime{}); // applies the pushes
        log.clear();

        // One frame as Application::run drives it.
        const FrameTime frame{};
        states.update(frame);
        game.onFrameEnd(frame);

        CHECK(log == std::vector<std::string>{"overlay.Update", "delivered"}); // gameplay frozen, event still delivered
        CHECK(delivered == 1);
        CHECK(game.events().pendingCount() == 0);
    }

    // The whole game through Application's loop, on a backend without a window (R15).
    TEST_CASE("the game runs headless: the session draws, Escape opens the pause menu, and it quits cleanly")
    {
        HeadlessRun run;
        run.frames = 5;
        run.events[2] = {WindowEvent{WindowEvent::KeyPressed{Key::Escape}}};
        run.events[3] = {WindowEvent{WindowEvent::KeyReleased{Key::Escape}}};
        {
            Application app(std::make_unique<PokemonGame>(TestAssets::fixture("content")), headless(run));
            CHECK(app.run() == 0); // the states' onExit and onShutdown ran without throwing
        }

        REQUIRE(run.presented == 5);
        CHECK(run.viewport == engine::Vec2f{1024.f, 576.f});
        for (int frame = 0; frame < 5; ++frame)
        {
            CAPTURE(frame);
            CHECK(run.sprites[static_cast<std::size_t>(frame)] > 0); // the session's tiles, from the first frame
        }
        CHECK(run.screenRects[1] == 0); // no overlay yet (the fixture's player has no creature: no HUD)
        CHECK(run.screenRects[2] > 0);  // pushed in frame 2's update, drawn in its render
        CHECK(run.screenRects[4] > 0);  // and still open
    }
}

} // namespace pokemon_rpg
