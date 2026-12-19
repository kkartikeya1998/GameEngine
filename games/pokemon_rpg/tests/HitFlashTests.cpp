// Tests for HitFlash (pokemon_rpg/ecs/graphics/HitFlash.h, D190): how white somebody is
// after a hit. That it is drawn, beside an evolution's flash: GameplayRendererTests.
#include <doctest/doctest.h>

#include <memory>

#include "TestAssets.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/graphics/HitFlash.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeSystem.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::IntRect;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;

namespace
{
    struct Fixture
    {
        BattleConfig config; // 0.2 s hurt, 0.08 s white
        Registry registry;
        EntityID fighter = registry.create();

        Fixture() { registry.add<ActionComponent>(fighter); }

        ActionComponent &action() { return *registry.get<ActionComponent>(fighter); }
        void hit() { (void)ActorAction::hurt(action(), config.hurtTime); } // no dash, so no place to go back to
        float white() const { return HitFlash::whiteOf(registry, fighter, config); }
        float whiteAfter(float seconds)
        {
            ActorAction::recover(action(), seconds);
            return white();
        }
    };

    doctest::Approx about(float value) { return doctest::Approx(value).epsilon(0.001); }
}

TEST_SUITE("HitFlash")
{
    TEST_CASE("it is white at the hit and fades evenly to its own colours, while it is still hurt")
    {
        Fixture f;
        CHECK(f.white() == 0.f);
        f.hit();
        CHECK(f.white() == 1.f);
        CHECK(f.whiteAfter(0.02f) == about(0.75f));
        CHECK(f.whiteAfter(0.02f) == about(0.5f));
        CHECK(f.whiteAfter(0.05f) == 0.f);
        CHECK(ActorAction::isHurt(&f.action()));
        CHECK(f.whiteAfter(0.2f) == 0.f);
        CHECK_FALSE(ActorAction::isHurt(&f.action()));
    }

    TEST_CASE("a second hit starts it again, and the end of its battle ends it")
    {
        Fixture f;
        f.hit();
        CHECK(f.whiteAfter(0.1f) == 0.f);
        f.hit();
        CHECK(f.white() == 1.f);
        (void)ActorAction::interrupt(f.action(), InterruptReason::BattleEnded);
        CHECK(f.white() == 0.f);
    }

    TEST_CASE("hitFlash 0 turns it off, and one longer than the hurt fades within the hurt")
    {
        Fixture f;
        f.hit();
        f.config.hitFlash = 0.f;
        CHECK(f.white() == 0.f);
        f.config.hitFlash = 5.f;
        CHECK(f.white() == 1.f);
        CHECK(f.whiteAfter(0.1f) == about(0.5f));
    }

    TEST_CASE("the picture of a beaten one flashes once, not at its blinks")
    {
        Fixture f;
        const std::unique_ptr<engine::AssetDatabase> assets = TestAssets::makeAssets({"jump_clip"});
        f.registry.add<PositionComponent>(f.fighter, 100.f, 200.f);
        f.registry.add<SpriteAssetComponent>(f.fighter, "hopper", RenderLayer::Characters);
        f.registry.add<SpriteFrameComponent>(f.fighter, "old", "old.png", IntRect{{0, 0}, {32, 32}}, 32);
        const EntityID picture = FaintEffect::spawn(f.registry, *assets, f.fighter, f.config);
        REQUIRE(picture != engine::NullEntity);
        const auto whiteAfter = [&](float seconds)
        {
            LifetimeSystem::update(f.registry, seconds);
            REQUIRE(f.registry.alive(picture));
            return HitFlash::whiteOf(f.registry, picture, f.config);
        };
        CHECK(whiteAfter(0.f) == about(1.f));
        CHECK(whiteAfter(0.04f) == about(0.5f));
        CHECK(whiteAfter(0.05f) == 0.f);
        for (int i = 0; i < 8; ++i)
            CHECK(whiteAfter(0.1f) == 0.f); // to 0.89 of its 0.92 s
    }

    TEST_CASE("nobody else is white: one that can't be hurt, or another effect with a life of its own")
    {
        Fixture f;
        const EntityID effect = f.registry.create();
        CHECK(HitFlash::whiteOf(f.registry, effect, f.config) == 0.f);
        f.registry.add<LifetimeComponent>(effect).remainingSeconds = FaintEffect::seconds(f.config);
        CHECK(HitFlash::whiteOf(f.registry, effect, f.config) == 0.f);
    }
}

} // namespace pokemon_rpg
