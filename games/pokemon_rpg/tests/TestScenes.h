#pragma once
// The assets, components and prefabs of fixtures/scenes/, for the scene tests.
// A world of 128 px tiles. Tileset "summer": tiles 0 and 1 are ground, 2 is a
// wall, 3 is water. Prefabs: "tree", "sign" (interactable), "creature" (wanders)
// and the templates "pickup" (needs an item) and "flock" (a swarm, needs its members). Types and species come from
// fixtures/creatures/.
#include <doctest/doctest.h>

#include <string>
#include <utility>

#include "TestAssets.h"
#include "engine/ecs/ComponentRegistry.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/ecs/GameComponents.h"

namespace pokemon_rpg
{
struct TestScenes
{
    TestScenes() : assets(config()), prefabs(loadPrefabs()) {}

    static engine::EngineConfig config()
    {
        engine::EngineConfig config; // no asset root: the images don't exist
        config.tileSize = 128;
        return config;
    }

    engine::AssetDatabase assets;
    engine::Random random{1};
    engine::ComponentRegistry components;
    engine::PrefabLibrary prefabs; // after the members loadPrefabs() fills and it refers to

private:
    engine::PrefabLibrary loadPrefabs()
    {
        GameAssets::registerSections(assets);
        TestAssets::load(assets, {"scenes", "creatures"});
        assets.finalize();
        engine::registerEngineComponents(components);
        registerGameComponents(components, random);
        auto library =
            engine::PrefabLibrary::load(TestAssets::fixture("scenes/prefabs"), engine::JsonMetadataSource{}, components, assets);
        const std::string first = library.ok() ? "" : library.error().front();
        REQUIRE_MESSAGE(library.ok(), first);
        return std::move(library.value());
    }
};

} // namespace pokemon_rpg
