#pragma once
#include <filesystem>
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/SpawnContext.h"
#include "game/session/SceneLibrary.h"

class AssetDatabase;
class ComponentRegistry;
class IMetadataSource;
struct ContentManifest;

// ---------------------------------------------------------------------------
// SessionContent — what every GameSession is built from: the prefabs, the
// scenes compiled with them, and the player. Loaded once at startup and
// read-only, so entering a scene reads no file and can't find bad content.
// Owned by PokemonGame, which outlives every session.
// ---------------------------------------------------------------------------
struct SessionContent
{
    PrefabLibrary prefabs;
    SceneLibrary scenes;
    ComponentDefs player; // the prefab game.json names

    // Loads prefabs/ and scenes/ under `assetRoot` and resolves what `manifest`
    // names. Throws AssetLoadException listing every problem of one stage:
    // first the prefabs, then the scenes and the manifest, because a scene
    // can't be checked against a broken prefab. `components` and `assets`
    // (finalized) must outlive the result.
    static SessionContent load(const std::filesystem::path &assetRoot, const ContentManifest &manifest,
                               const IMetadataSource &source, const ComponentRegistry &components,
                               const AssetDatabase &assets);
};
