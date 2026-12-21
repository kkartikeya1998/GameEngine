// Tests for LevelUpNotice (pokemon_rpg/state/LevelUpNotice.h): the HUD's
// "Lv. N!" after the player levels up, on a bus and a session on the scene
// "start" of fixtures/session/ (see TestSession.h).
#include <doctest/doctest.h>

#include <memory>
#include <optional>

#include "TestPresenter.h"
#include "TestSession.h"
#include "engine/events/EventBus.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/events/PartyEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/LevelUpNotice.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::EventBus;

namespace
{
    struct Fixture
    {
        TestSession loaded;
        EventBus events;
        GameConfig config;
        TestPresenter presenter; // outlives the session, as GameplayState's does
        std::unique_ptr<GameSession> session;
        std::optional<LevelUpNotice> notice; // after the session, as in GameplayState

        Fixture()
        {
            config.tileSize = TestSession::kTileSize;
            session = std::make_unique<GameSession>(
                SessionDeps{loaded.assets, events, config, loaded.random, presenter, presenter, loaded.content},
                "start");
            notice.emplace(events, *session);
        }

        void levelUp(EntityID entity, int level)
        {
            events.publish(LeveledUp{.entity = entity, .level = level, .position = {0.f, 0.f}});
            events.dispatch();
        }
    };
}

TEST_SUITE("LevelUpNotice")
{
    TEST_CASE("the player's level up shows its level for kSeconds of update time, from progress 0 to 1")
    {
        Fixture f;
        CHECK_FALSE(f.notice->shown().has_value());

        f.levelUp(f.session->player(), 6);
        std::optional<PlayerHudRenderer::Notice> shown = f.notice->shown();
        REQUIRE(shown.has_value());
        CHECK(shown->level == 6);
        CHECK(shown->progress == 0.f);

        f.notice->update(LevelUpNotice::kSeconds / 2.f);
        shown = f.notice->shown();
        REQUIRE(shown.has_value());
        CHECK(shown->progress == doctest::Approx(0.5f));

        f.notice->update(LevelUpNotice::kSeconds / 2.f);
        CHECK_FALSE(f.notice->shown().has_value());
    }

    TEST_CASE("a later level up starts the notice again with the new level")
    {
        Fixture f;
        f.levelUp(f.session->player(), 6);
        f.notice->update(LevelUpNotice::kSeconds * 0.9f);
        f.levelUp(f.session->player(), 7);
        const std::optional<PlayerHudRenderer::Notice> shown = f.notice->shown();
        REQUIRE(shown.has_value());
        CHECK(shown->level == 7);
        CHECK(shown->progress == 0.f);
    }

    TEST_CASE("the notice ends when another of the team leads, not when one joins")
    {
        Fixture f;
        f.levelUp(f.session->player(), 6);
        f.events.publish(PartyChanged{f.session->player(), PartyChange::Joined, {}});
        f.events.dispatch();
        CHECK(f.notice->shown().has_value());
        f.events.publish(PartyChanged{f.session->player(), PartyChange::Leads, {}});
        f.events.dispatch();
        CHECK_FALSE(f.notice->shown().has_value());
    }

    TEST_CASE("another entity's level up shows nothing, and nothing shows once the notice is gone")
    {
        Fixture f;
        const EntityID other = f.session->world().registry().create();
        f.levelUp(other, 9);
        CHECK_FALSE(f.notice->shown().has_value());

        f.notice.reset();
        f.levelUp(f.session->player(), 6); // no handler left to call
        CHECK(f.events.subscriberCount<LeveledUp>() == 0);
    }
}

} // namespace pokemon_rpg
