#pragma once
// The content of fixtures/session/ for tests that need a GameSession or a
// GameContext, with the items and interactions of fixtures/scripts/. A world of
// 64 px tiles, all grass. Scenes: "start" (20x12; spawns "default" at its
// centre and "sign", on the interactable "gift_sign" that starts giftPotion)
// and "second" (10x8; spawns "default" and "corner", which is on the warp
// "to_start" back to the default spawn of "start"). The player is "player".
// The sheet "fx" has a frame "shadow" (20 x 8 px, 64 px a tile), for a
// manifest's or config's shadow; the manifest here names none.
// The moves, species and types of fixtures/creatures/ are loaded too (Tackle).
// With kEvolutions, so are the species of fixtures/evolving/: "larva"
// (mediumFast, normal) evolves into "moth" (grass and fire) at level 7. Their
// forms are fixtures/session/prefabs/forms/larva and moth: a collider of a
// quarter tile and of half a tile.
#include <filesystem>

#include "TestAssets.h"
#include "engine/ecs/ComponentRegistry.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/ecs/GameComponents.h"
#include "pokemon_rpg/session/SessionContent.h"

namespace pokemon_rpg
{
struct TestSession
{
    static constexpr int kTileSize = 64;

    static constexpr bool kEvolutions = true;

    explicit TestSession(bool evolutions = false) : evolutions_(evolutions), assets(config()), content(load()) {}

    // The prefabs and scenes under `root`, checked against this fixture's assets.
    SessionContent loadFrom(const std::filesystem::path &root, const ContentManifest &manifest) const
    {
        return SessionContent::load(root, manifest, engine::JsonMetadataSource{}, components, assets);
    }

private:
    bool evolutions_; // first: load() reads it

public:
    ContentManifest manifest{"start", "player", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}};
    engine::AssetDatabase assets;
    engine::Random random{1};
    engine::ComponentRegistry components;
    SessionContent content; // after the members load() fills and it refers to

private:
    static engine::EngineConfig config()
    {
        engine::EngineConfig config; // no asset root: the image doesn't exist
        config.tileSize = kTileSize;
        return config;
    }

    SessionContent load()
    {
        GameAssets::registerSections(assets);
        TestAssets::load(assets, {"scripts", "session", "creatures"});
        if (evolutions_)
            TestAssets::load(assets, {"evolving"});
        assets.finalize();
        engine::registerEngineComponents(components);
        registerGameComponents(components, random);
        return loadFrom(TestAssets::fixture("session"), manifest);
    }
};

} // namespace pokemon_rpg
