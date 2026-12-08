// Tests for the game's EntityFactory field builders
// (game/ecs/factories/GameEntityFactory.h). S19: the pmdAnimation field picks
// the PMD set the entity animates from, instead of the set being looked up by
// the sprite's asset id. Fixtures: pmd.json ("walker") and pmd_archetype.json
// ("walkingStatue": render "statue", pmdAnimation "walker").
#include <doctest/doctest.h>

#include "TestAssets.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "game/ecs/animation/PmdClipResolver.h"
#include "game/ecs/factories/GameEntityFactory.h"

TEST_SUITE("GameEntityFactory")
{
    TEST_CASE("the pmdAnimation field makes the entity play that PMD set, not one named like its sprite")
    {
        auto assets = TestAssets::makeAssets({"pmd.json", "pmd_archetype.json"});
        EntityFactory factory = makeGameEntityFactory(*assets);
        Registry registry;
        EntityID e = registry.create();
        REQUIRE(factory.populate(registry, e, "walkingStatue", 0.f, 0.f));

        REQUIRE(registry.has<AnimationComponent>(e));
        CHECK(registry.get<AnimationComponent>(e)->clipSet == "walker");
        CHECK(registry.get<SpriteAssetComponent>(e)->assetId == "statue");

        registry.add<DirectionComponent>(e, Direction::DOWN);
        registry.get<AnimationComponent>(e)->play("Walk");
        AnimationSystem system(*assets, PmdClipResolver::make(*assets));
        system.update(registry, 0.f);

        const SpriteFrameComponent &frame = *registry.get<SpriteFrameComponent>(e);
        CHECK(frame.texturePath == "creature-walk.png"); // walker's Walk clip, 32x40 frames
        CHECK(frame.textureRect.size.x == 32);
        CHECK(frame.textureRect.size.y == 40);
    }
}
