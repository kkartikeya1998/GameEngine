// Tests for PokemonGame (game/app/PokemonGame.h): the engine config is
// derived from GameConfig (S05) and the content manifest (S20), and OnFrameEnd
// dispatches the game's EventBus (S12, D5). Neither opens a window. The game
// reads its manifest from fixtures/content/.
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

#include "engine/events/EventBus.h"
#include "engine/state/IGameState.h"
#include "engine/state/StateMachine.h"
#include "engine/time/FrameTime.h"
#include "TestAssets.h"
#include "game/app/PokemonGame.h"
#include "game/events/GameEvents.h"

namespace
{
    // Records its updates; optionally publishes ItemUsed on each one (as InventoryState does via the service).
    class RecordingState : public IGameState
    {
    public:
        RecordingState(std::string name, std::vector<std::string> &log, EventBus *publishTo = nullptr)
            : name_(std::move(name)), log_(log), publishTo_(publishTo) {}

        void Update(const FrameTime &) override
        {
            log_.push_back(name_ + ".Update");
            if (publishTo_)
                publishTo_->publish(ItemUsed{EntityID{}, "potion"});
        }
        void Render(RenderSystem &, const FrameTime &) override {}

    private:
        std::string name_;
        std::vector<std::string> &log_;
        EventBus *publishTo_;
    };
}

TEST_SUITE("PokemonGame")
{
    TEST_CASE("Config derives the engine config from GameConfig")
    {
        PokemonGame game(TestAssets::fixture("content"));
        const GameConfig &config = game.config();
        const EngineConfig engine = game.Config();

        CHECK(engine.windowTitle == config.windowTitle);
        CHECK(engine.windowWidth == config.resolutionWidth);
        CHECK(engine.windowHeight == config.resolutionHeight);
        CHECK(engine.frameRateLimit == config.frameRateLimit);
        CHECK(engine.tileSize == static_cast<int>(config.tileSize));
        CHECK(engine.windowWidth == 1024u);
        CHECK(engine.windowHeight == 576u);
    }

    TEST_CASE("Config takes the asset root, and the manifest lists the maps")
    {
        const std::filesystem::path root = TestAssets::fixture("content");
        PokemonGame game(root);
        const EngineConfig engine = game.Config();

        CHECK(engine.assetRoot == root);
        REQUIRE(game.content().maps.size() == 1);
        CHECK(game.content().maps[0].id == 910);
    }

    TEST_CASE("a prefab may use the engine's and the game's components")
    {
        PokemonGame game(TestAssets::fixture("content"));
        for (const char *name : {"sprite", "animation", "collider", "movement", "traversal", "wander", "creature",
                                 "health", "inventory", "playerControl", "interactable", "worldItem"})
        {
            CAPTURE(name);
            CHECK(game.components().contains(name));
        }
    }

    TEST_CASE("an event published under a blocking overlay is delivered in the same frame's OnFrameEnd")
    {
        PokemonGame game(TestAssets::fixture("content"));
        std::vector<std::string> log;
        int delivered = 0;
        Subscription sub = game.events().subscribe<ItemUsed>([&](const ItemUsed &)
                                                             { log.push_back("delivered"); ++delivered; });

        StateMachine<IGameState> states;
        states.Push(std::make_unique<RecordingState>("gameplay", log));
        states.Push(std::make_unique<RecordingState>("overlay", log, &game.events())); // blocks updates below
        states.Update(FrameTime{}); // applies the pushes
        log.clear();

        // One frame as Application::Run drives it.
        const FrameTime frame{};
        states.Update(frame);
        game.OnFrameEnd(frame);

        CHECK(log == std::vector<std::string>{"overlay.Update", "delivered"}); // gameplay frozen, event still delivered
        CHECK(delivered == 1);
        CHECK(game.events().pendingCount() == 0);
    }
}
