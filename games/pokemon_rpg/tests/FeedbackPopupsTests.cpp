// Tests for FeedbackPopups (pokemon_rpg/state/FeedbackPopups.h, R13): the
// popups a hit, an exp gain and an item make (a level up makes none: LevelUpNotice),
// and the marker of an alert, on a bus and a session on the
// scene "start" of fixtures/session/ (see TestSession.h; 64 px tiles).
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "TestPresenter.h"
#include "TestSession.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/ecs/battle/HealthBarAnchorComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/animation/FloatingTextComponent.h"
#include "pokemon_rpg/ecs/graphics/HeadHeight.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/CaptureEvents.h"
#include "pokemon_rpg/events/InventoryEvents.h"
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
using engine::Registry;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::Vec2f;

namespace
{
    struct Popup
    {
        EntityID owner;
        std::string text;
        Color color;
        Vec2f position;
        unsigned int size;
        TextEdge edge;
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
            popups.emplace(events, *session, loaded.assets, config.battle.healthBar);
        }

        // The top of the health bar (its outline) of one at `y` whose head is `head` px above it.
        float barTop(float y, float head) const
        {
            return HealthBarRenderer::barRects({0.f, y}, head, 1.f, config.battle.healthBar).border.position.y;
        }

        // Every floating text in the session, in the order it was made.
        std::vector<Popup> shown()
        {
            std::vector<Popup> out;
            session->world().registry().each<FloatingTextComponent, TextRenderComponent, PositionComponent>(
                [&](EntityID, const FloatingTextComponent &floating, const TextRenderComponent &text,
                    const PositionComponent &pos)
            {
                out.push_back({floating.owner, text.text, text.color, {pos.x, pos.y}, text.characterSize, text.edge});
            });
            return out;
        }
    };
}

TEST_SUITE("FeedbackPopups")
{
    TEST_CASE("a hit pops up above the target's health bar, an exp gain half a tile up, a level up not at all")
    {
        Fixture fixture;
        const EntityID player = fixture.session->player();
        REQUIRE(fixture.shown().empty());

        CombatantDamaged hit;
        hit.target = player;
        hit.amount = 12;
        hit.effectiveness = 2.f;
        hit.position = {100.f, 200.f};
        hit.head = 50.f;
        fixture.events.publish(hit);
        fixture.events.publish(ExperienceGained{.entity = player, .amount = 30, .position = {100.f, 200.f}});
        fixture.events.publish(LeveledUp{.entity = player, .level = 6, .position = {100.f, 200.f}});
        fixture.events.dispatch();

        const std::vector<Popup> popups = fixture.shown();
        REQUIRE(popups.size() == 3); // the level is the HUD's (LevelUpNotice)
        const DamagePopup::HitPopup damage = DamagePopup::of({12, 2.f});
        CHECK(popups[0].owner == player);
        CHECK(popups[0].text == damage.number);
        CHECK(popups[0].color == damage.color);
        CHECK(popups[0].size == damage.size);
        CHECK(popups[0].edge == TextEdge::Border);
        const float line = fixture.barTop(200.f, 50.f) - 2.f - static_cast<float>(DamagePopup::kLabelSize);
        CHECK(popups[0].position == Vec2f{100.f, line - 2.f - static_cast<float>(damage.size)}); // above its line
        CHECK(popups[1].owner == player);
        CHECK(popups[1].text == damage.label);
        CHECK(popups[1].color == damage.color);
        CHECK(popups[1].size == DamagePopup::kLabelSize);
        CHECK(popups[1].edge == TextEdge::Border);
        CHECK(popups[1].position == Vec2f{100.f, line}); // which ends just above the bar
        CHECK(popups[2].owner == player);
        CHECK(popups[2].text == "+30 Exp");
        CHECK(popups[2].color == Color{120, 200, 255, 255});
        CHECK(popups[2].edge == TextEdge::Shadow); // the border is the damage's
        CHECK(popups[2].position == Vec2f{100.f, 168.f}); // half a tile (32 px) above
    }

    TEST_CASE("a plain hit shows only its number and one without effect only its line, both just above the bar (EI04)")
    {
        for (const bool effect : {true, false})
        {
            CAPTURE(effect);
            Fixture fixture;
            const EntityID player = fixture.session->player();
            if (effect)
            {
                CombatantDamaged hit;
                hit.target = player;
                hit.amount = 12;
                hit.position = {100.f, 200.f};
                hit.head = 50.f;
                fixture.events.publish(hit);
            }
            else
                fixture.events.publish(
                    MoveHadNoEffect{{}, player, {}, NoEffectReason::Flying, {100.f, 200.f}, 50.f});
            fixture.events.dispatch();

            const std::vector<Popup> popups = fixture.shown();
            REQUIRE(popups.size() == 1);
            CHECK(popups[0].owner == player);
            CHECK(popups[0].text == (effect ? "-12" : "No effect"));
            CHECK(popups[0].position ==
                  Vec2f{100.f, fixture.barTop(200.f, 50.f) - 2.f - static_cast<float>(popups[0].size)});
        }
    }

    TEST_CASE("under the map's top edge the damage of a tall one stays on the map, its number still above its line (D232)")
    {
        Fixture fixture;
        CombatantDamaged hit;
        hit.target = fixture.session->player();
        hit.amount = 12;
        hit.effectiveness = 2.f;
        hit.position = {100.f, 90.f};
        hit.head = 180.f;
        fixture.events.publish(hit);
        fixture.events.dispatch();

        const std::vector<Popup> popups = fixture.shown();
        REQUIRE(popups.size() == 2);
        CHECK(popups[0].position.y == doctest::Approx(0.f));
        CHECK(popups[1].position.y == doctest::Approx(static_cast<float>(popups[0].size) + 2.f));
    }

    TEST_CASE("an item got pops up its quantity and name above whoever got it (D188)")
    {
        Fixture fixture;
        const EntityID player = fixture.session->player();
        const PositionComponent at = *fixture.session->world().registry().get<PositionComponent>(player);
        REQUIRE(fixture.session->inventory().grant(player, "potion", 2).ok());
        CHECK(fixture.shown().empty()); // not before the event is delivered
        fixture.events.dispatch();
        fixture.events.publish(ItemGranted{player, "no_such_item", 1});
        fixture.events.publish(ItemGranted{EntityID{9999, 0}, "potion", 1}); // gone with its map: nothing
        fixture.events.dispatch();

        const std::vector<Popup> popups = fixture.shown();
        REQUIRE(popups.size() == 2);
        CHECK(popups[0].owner == player);
        CHECK(popups[0].text == "+2 Potion");
        CHECK(popups[0].color == Color{255, 240, 160, 255});
        CHECK(popups[0].position == Vec2f{at.x, at.y - 32.f});
        CHECK(popups[1].text == "+1 no_such_item");
    }

    // The fixture's moves have no effects; what one plays is MoveEffectSystemTests'.
    TEST_CASE("a hit by a move without a hit effect shows only its number")
    {
        Fixture fixture;
        CombatantDamaged hit;
        hit.target = fixture.session->player();
        hit.used = fixture.loaded.assets.handle<MoveMetadata>("tackle");
        REQUIRE(hit.used.valid());
        const std::size_t sprites = fixture.session->world().registry().collect<SpriteAssetComponent>().size();
        fixture.events.publish(hit);
        fixture.events.dispatch();
        CHECK(fixture.shown().size() == 1);
        CHECK(fixture.session->world().registry().collect<SpriteAssetComponent>().size() == sprites);
    }

    TEST_CASE("an alert holds a yellow \"!\" over the entity's head for its seconds, without rising or fading")
    {
        Fixture fixture;
        const EntityID player = fixture.session->player();
        Registry &registry = fixture.session->world().registry();
        const PositionComponent at = *registry.get<PositionComponent>(player);
        const float head = headHeight(registry.get<SpriteFrameComponent>(player),
                                      registry.get<SpriteAssetComponent>(player),
                                      registry.get<HealthBarAnchorComponent>(player));
        constexpr auto size = static_cast<float>(FloatingTextSystem::kMarkerCharacterSize);
        const Vec2f expected{at.x, at.y - head - 4.f - size};

        fixture.events.publish(Alerted{player, 1.f});
        fixture.events.dispatch();
        std::vector<Popup> shown = fixture.shown();
        REQUIRE(shown.size() == 1);
        CHECK(shown[0].owner == player);
        CHECK(shown[0].text == "!");
        CHECK(shown[0].color == Color{255, 230, 64, 255});
        CHECK(shown[0].position == expected);

        LifetimeSystem::update(registry, 0.9f);
        FloatingTextSystem::update(registry);
        shown = fixture.shown();
        REQUIRE(shown.size() == 1);
        CHECK(shown[0].color.a == 255); // no fade
        CHECK(shown[0].position == expected); // no rise

        LifetimeSystem::update(registry, 0.2f);
        CHECK(fixture.shown().empty());
    }

    TEST_CASE("an alert's \"!\" follows its entity up and down a jump - a popup stays on the ground")
    {
        Fixture fixture;
        const EntityID player = fixture.session->player();
        Registry &registry = fixture.session->world().registry();
        const PositionComponent at = *registry.get<PositionComponent>(player);
        const float head = headHeight(registry.get<SpriteFrameComponent>(player),
                                      registry.get<SpriteAssetComponent>(player),
                                      registry.get<HealthBarAnchorComponent>(player));
        constexpr auto size = static_cast<float>(FloatingTextSystem::kMarkerCharacterSize);
        const Vec2f grounded{at.x, at.y - head - 4.f - size};
        ElevationComponent &elevation = registry.add<ElevationComponent>(player);
        elevation.z = 20.f;

        fixture.events.publish(Alerted{player, 1.f});
        CombatantDamaged hit;
        hit.target = player;
        hit.amount = 3;
        hit.position = {at.x, at.y};
        fixture.events.publish(hit);
        fixture.events.dispatch();
        std::vector<Popup> shown = fixture.shown();
        REQUIRE(shown.size() == 2);
        CHECK(shown[0].text == "!");
        CHECK(shown[0].position == grounded - Vec2f{0.f, 20.f}); // over the raised head from the start
        const Vec2f popup = shown[1].position;
        CHECK(popup.y < at.y);

        registry.get<ElevationComponent>(player)->z = 8.f;
        FloatingTextSystem::update(registry);
        shown = fixture.shown();
        REQUIRE(shown.size() == 2);
        CHECK(shown[0].position == grounded - Vec2f{0.f, 8.f});
        CHECK(shown[1].position == popup); // no time has passed: it hasn't risen yet
    }

    TEST_CASE("a throw that was refused says why, over who would have thrown")
    {
        Fixture fixture;
        const EntityID player = fixture.session->player();
        fixture.events.publish(ThrowRefused{player, ThrowRefusal::NoBall});
        fixture.events.publish(ThrowRefused{player, ThrowRefusal::TeamFull});
        fixture.events.dispatch();
        const std::vector<Popup> shown = fixture.shown();
        REQUIRE(shown.size() == 2);
        CHECK(shown[0].owner == player);
        CHECK(shown[0].text == "No Pokeballs left");
        CHECK(shown[1].text == "Your team is full");
    }

    TEST_CASE("a catch says who it was, over where its head was")
    {
        Fixture fixture;
        Registry &registry = fixture.session->world().registry();
        const EntityID gone = registry.create();
        registry.destroy(gone);
        fixture.events.publish(PokemonCaught{fixture.session->player(), gone,
                                             fixture.loaded.assets.handle<Species>("bulbasaur"),
                                             Vec2f{100.f, 200.f}, 30.f});
        fixture.events.dispatch();
        std::vector<Popup> shown = fixture.shown();
        REQUIRE(shown.size() == 1);
        CHECK(shown[0].text == "Caught Bulbasaur!");
        CHECK(shown[0].position == Vec2f{100.f, 200.f - 30.f - 2.f - 16.f}); // the text is 16 px high
        FloatingTextSystem::update(registry); // nobody to follow
        CHECK(fixture.shown().size() == 1);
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
