// Tests for FeedbackPopups (pokemon_rpg/state/FeedbackPopups.h, R13): the
// popups a hit, an exp gain and a level up make, on a bus and a session on the
// scene "start" of fixtures/session/ (see TestSession.h; 64 px tiles).
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "TestPresenter.h"
#include "TestSession.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/animation/FloatingTextComponent.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/DamagePopup.h"
#include "pokemon_rpg/state/FeedbackPopups.h"

namespace pokemon_rpg
{
using engine::Color;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::Vec2f;

namespace
{
    struct Popup
    {
        EntityID owner;
        std::string text;
        Color color;
        Vec2f position;
    };

    struct Fixture
    {
        TestSession loaded;
        EventBus events;
        GameConfig config;
        TestPresenter presenter; // outlives the session, as GameplayState's does
        std::unique_ptr<GameSession> session;
        std::optional<FeedbackPopups> popups; // after the session, as in GameplayState

        Fixture()
        {
            config.tileSize = TestSession::kTileSize;
            session = std::make_unique<GameSession>(
                SessionDeps{loaded.assets, events, config, loaded.random, presenter, presenter, loaded.content},
                "start");
            popups.emplace(events, *session, config);
        }

        // Every floating text in the session, in the order it was made.
        std::vector<Popup> shown()
        {
            std::vector<Popup> out;
            session->world().registry().each<FloatingTextComponent, TextRenderComponent, PositionComponent>(
                [&](EntityID, const FloatingTextComponent &floating, const TextRenderComponent &text,
                    const PositionComponent &pos)
            {
                out.push_back({floating.owner, text.text, text.color, {pos.x, pos.y}});
            });
            return out;
        }
    };
}

TEST_SUITE("FeedbackPopups")
{
    TEST_CASE("a hit, an exp gain and a level up each pop up half a tile above the position they carry")
    {
        Fixture fixture;
        const EntityID player = fixture.session->player();
        REQUIRE(fixture.shown().empty());

        CombatantDamaged hit;
        hit.target = player;
        hit.amount = 12;
        hit.effectiveness = 2.f;
        hit.position = {100.f, 200.f};
        fixture.events.publish(hit);
        fixture.events.publish(ExperienceGained{.entity = player, .amount = 30, .position = {100.f, 200.f}});
        fixture.events.publish(LeveledUp{.entity = player, .level = 6, .position = {100.f, 200.f}});
        fixture.events.dispatch();

        const std::vector<Popup> popups = fixture.shown();
        REQUIRE(popups.size() == 3);
        const DamagePopup::Text damage = DamagePopup::of(12, 2.f);
        CHECK(popups[0].owner == player);
        CHECK(popups[0].text == damage.text);
        CHECK(popups[0].color == damage.color);
        CHECK(popups[0].position == Vec2f{100.f, 168.f}); // half a tile (32 px) above
        CHECK(popups[1].owner == player);
        CHECK(popups[1].text == "+30 Exp");
        CHECK(popups[1].color == Color{120, 200, 255, 255});
        CHECK(popups[1].position == Vec2f{100.f, 168.f});
        CHECK(popups[2].owner == player);
        CHECK(popups[2].text == "Lv. 6!");
        CHECK(popups[2].color == Color{255, 215, 64, 255});
        CHECK(popups[2].position == Vec2f{100.f, 152.f}); // and a quarter tile (16 px) higher
    }

    TEST_CASE("popups appear when the bus dispatches, and no longer once FeedbackPopups is gone")
    {
        Fixture fixture;
        const EntityID player = fixture.session->player();

        fixture.events.publish(ExperienceGained{.entity = player, .amount = 5, .position = {0.f, 0.f}});
        CHECK(fixture.shown().empty()); // published, not yet delivered
        fixture.events.dispatch();
        CHECK(fixture.shown().size() == 1);

        fixture.popups.reset();
        fixture.events.publish(ExperienceGained{.entity = player, .amount = 5, .position = {0.f, 0.f}});
        fixture.events.publish(LeveledUp{.entity = player, .level = 2, .position = {0.f, 0.f}});
        fixture.events.dispatch();
        CHECK(fixture.shown().size() == 1);
    }
}

} // namespace pokemon_rpg
