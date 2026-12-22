// Tests for SendOutNotice and SendOutNoticeRenderer (pokemon_rpg/state/, trainer_battle
// T06b): the line at a led team's next Pokemon, on a bus and the species of
// TestSession.h. That the event comes for the right ones: BattleDirectorTests.
#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <vector>

#include "TestSession.h"
#include "engine/events/EventBus.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/state/SendOutNotice.h"

namespace pokemon_rpg
{
using engine::Color;
using engine::EntityID;
using engine::EventBus;
using engine::Vec2f;

namespace
{
    struct Fixture
    {
        TestSession loaded;
        EventBus events;
        std::optional<SendOutNotice> notice{std::in_place, events, loaded.assets};

        void sendOut(const std::vector<std::string> &species)
        {
            for (const std::string &id : species)
                events.publish(OpponentSentOut{EntityID{}, EntityID{}, loaded.assets.handle<Species>(id)});
            events.dispatch();
        }

        std::vector<std::string> lines() const
        {
            const std::optional<SendOutNoticeRenderer::Notice> shown = notice->shown();
            if (!shown)
                return {};
            return {shown->lines.begin(), shown->lines.end()};
        }
    };
}

TEST_SUITE("SendOutNotice")
{
    TEST_CASE("the one sent out is named for kSeconds of update time, from progress 0 to 1")
    {
        Fixture f;
        CHECK_FALSE(f.notice->shown().has_value());

        f.sendOut({"charmander"});
        CHECK(f.lines() == std::vector<std::string>{"Charmander joins in!"});
        CHECK(f.notice->shown()->progress == 0.f);
        f.notice->update(SendOutNotice::kSeconds / 2.f);
        REQUIRE(f.notice->shown().has_value());
        CHECK(f.notice->shown()->progress == doctest::Approx(0.5f));
        f.notice->update(SendOutNotice::kSeconds / 2.f);
        CHECK_FALSE(f.notice->shown().has_value());
    }

    TEST_CASE("those sent out at once are named together, and a later one replaces them (D158)")
    {
        Fixture f;
        f.sendOut({"charmander", "bulbasaur"});
        CHECK(f.lines() == std::vector<std::string>{"Charmander joins in!", "Bulbasaur joins in!"});

        f.notice->update(SendOutNotice::kSeconds / 2.f); // still there
        f.sendOut({"bulbasaur"});
        CHECK(f.lines() == std::vector<std::string>{"Bulbasaur joins in!"});
        CHECK(f.notice->shown()->progress == 0.f);

        f.notice->update(SendOutNotice::kSeconds); // gone
        f.sendOut({"charmander"});
        CHECK(f.lines() == std::vector<std::string>{"Charmander joins in!"});
    }

    TEST_CASE("the player's own next one has a line of its own, beside an opponent's of the same moment (D231)")
    {
        Fixture f;
        f.events.publish(PlayerSentOut{EntityID{}, f.loaded.assets.handle<Species>("bulbasaur")});
        f.sendOut({"charmander"});
        CHECK(f.lines() == std::vector<std::string>{"Go, Bulbasaur!", "Charmander joins in!"});
    }

    TEST_CASE("one without a species shows nothing, and no handler is left once the notice is gone")
    {
        Fixture f;
        f.events.publish(OpponentSentOut{});
        f.events.dispatch();
        CHECK_FALSE(f.notice->shown().has_value());

        f.notice.reset();
        CHECK(f.events.subscriberCount<OpponentSentOut>() == 0);
        CHECK(f.events.subscriberCount<PlayerSentOut>() == 0);
    }

    TEST_CASE("the line is centred at the top, the next one under it, and fades in the second half")
    {
        PlayerHudConfig config;
        config.marginY = 10.f;
        config.textSize = 20;
        config.gap = 4.f;
        config.text = Color{250, 240, 230, 200};

        CHECK(SendOutNoticeRenderer::text("Charmander") == "Charmander joins in!");
        CHECK(SendOutNoticeRenderer::position({1000.f, 500.f}, 200.f, 0, config) == Vec2f{400.f, 10.f});
        CHECK(SendOutNoticeRenderer::position({1000.f, 500.f}, 100.f, 1, config) == Vec2f{450.f, 34.f});

        CHECK(SendOutNoticeRenderer::color(0.f, config) == config.text);
        CHECK(SendOutNoticeRenderer::color(0.5f, config) == config.text);
        CHECK(SendOutNoticeRenderer::color(0.75f, config) == Color{250, 240, 230, 100});
        CHECK(SendOutNoticeRenderer::color(1.f, config).a == 0);
    }
}

} // namespace pokemon_rpg
