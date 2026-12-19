// Tests for DropBounce (pokemon_rpg/ecs/interaction/DropBounce.h, D195): the curve and
// the component's end. That it is drawn: GameplayRendererTests; that the pickup waits for
// the landing: DropServiceTests and GameSessionTests.
#include <doctest/doctest.h>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/interaction/DropBounce.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

namespace
{
    doctest::Approx about(float value) { return doctest::Approx(value).epsilon(0.001); }
}

TEST_SUITE("DropBounce")
{
    TEST_CASE("it rises, lands and bounces twice, each time shorter and lower, and then lies still")
    {
        const DropBounceConfig config; // 0.4 tiles in 0.4 s, keeping 0.6 of its speed
        const auto at = [&](float age) { return DropBounce::heightAt(age, config); };
        CHECK(at(0.f) == 0.f);
        CHECK(at(0.1f) == about(0.3f));
        CHECK(at(0.2f) == about(0.4f));
        CHECK(at(0.3f) == about(0.3f));
        CHECK(at(0.4f) == doctest::Approx(0.f));
        CHECK(at(0.52f) == about(0.144f));       // the middle of 0.24 s
        CHECK(at(0.64f + 0.072f) == about(0.05184f)); // and of 0.144 s
        CHECK(DropBounce::seconds(config) == about(0.784f));
        CHECK(at(0.79f) == 0.f);
        CHECK(at(100.f) == 0.f);
        for (float age = 0.f; age < 1.f; age += 0.01f)
        {
            CAPTURE(age);
            CHECK(at(age) >= 0.f);
            CHECK(at(age) <= 0.4001f);
        }
    }

    TEST_CASE("without bounces it only jumps, and without an air time it lies still at once")
    {
        DropBounceConfig config;
        config.bounces = 0;
        CHECK(DropBounce::seconds(config) == config.airTime);
        CHECK(DropBounce::heightAt(0.2f, config) == about(0.4f));
        CHECK(DropBounce::heightAt(0.5f, config) == 0.f);

        config = DropBounceConfig{};
        config.airTime = 0.f;
        CHECK(DropBounce::seconds(config) == 0.f);
        CHECK(DropBounce::heightAt(0.f, config) == 0.f);
        CHECK(DropBounce::hasLanded(DropBounceComponent{}, config));
    }

    TEST_CASE("update raises each by its age in world px, and takes the component off what lies still")
    {
        const DropBounceConfig config;
        Registry registry;
        const EntityID older = registry.create();
        const EntityID item = registry.create();
        registry.add<DropBounceComponent>(older).age = 0.6f;
        registry.add<DropBounceComponent>(item);

        DropBounce::update(registry, config, 100.f, 0.2f); // the older one is at 0.8 s
        CHECK_FALSE(registry.has<DropBounceComponent>(older));
        CHECK(registry.alive(older));
        REQUIRE(registry.has<DropBounceComponent>(item));
        CHECK(registry.get<DropBounceComponent>(item)->z == about(40.f));
        CHECK_FALSE(DropBounce::hasLanded(*registry.get<DropBounceComponent>(item), config));

        DropBounce::update(registry, config, 100.f, 0.32f);
        CHECK(registry.get<DropBounceComponent>(item)->z == about(14.4f));
        CHECK(DropBounce::hasLanded(*registry.get<DropBounceComponent>(item), config));

        DropBounce::update(registry, config, 100.f, 0.5f);
        CHECK_FALSE(registry.has<DropBounceComponent>(item));
    }
}

} // namespace pokemon_rpg
