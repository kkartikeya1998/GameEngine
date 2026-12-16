#pragma once
// The assets, components and prefabs of fixtures/scenes/, for the scene tests.
// A world of 128 px tiles. Tileset "summer": tiles 0 and 1 are ground, 2 is a
// wall, 3 is water. Prefabs: "tree", "sign" (interactable), "creature" (wanders)
// and the template "pickup" (needs an item). Types and species come from
// fixtures/creatures/.
#include <doctest/doctest.h>

#include <string>
#include <utility>

#include "TestAssets.h"
#include "engine/ecs/ComponentRegistry.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/PrefabLibrary.h"
#include "pokemon_rpg/core/Random.h"
#include "pokemon_rpg/ecs/GameComponents.h"

struct TestScenes
{
    TestScenes() : assets(config()), prefabs(loadPrefabs()) {}

    static EngineConfig config()
    {
        EngineConfig config; // no asset root: the images don't exist
        config.tileSize = 128;
        return config;
    }

    AssetDatabase assets;
    Random random{1};
    ComponentRegistry components;
    PrefabLibrary prefabs; // after the members loadPrefabs() fills and it refers to

private:
    PrefabLibrary loadPrefabs()
    {
        GameAssets::registerSections(assets);
        TestAssets::load(assets, {"scenes", "creatures"});
        assets.finalize();
        registerEngineComponents(components);
        registerGameComponents(components, random);
        auto library =
            PrefabLibrary::load(TestAssets::fixture("scenes/prefabs"), JsonMetadataSource{}, components, assets);
        const std::string first = library.ok() ? "" : library.error().front();
        REQUIRE_MESSAGE(library.ok(), first);
        return std::move(library.value());
    }
};
