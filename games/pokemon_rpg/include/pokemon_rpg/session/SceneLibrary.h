#pragma once
#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "engine/utility/Result.h"
#include "pokemon_rpg/session/Scene.h"

class AssetDatabase;
class IMetadataSource;
class PrefabLibrary;

// ---------------------------------------------------------------------------
// SceneLibrary — every "<id>.scene.json" of the game, compiled once at startup
// so that a bad scene stops the start and not a later map change. A library
// only exists if every scene is valid, and it never changes.
// ---------------------------------------------------------------------------
class SceneLibrary
{
public:
    // Loads every scene under `folder` (see findAssetFiles). On failure the
    // error lists every problem of every file as "<file>: <path>: <message>".
    static Result<SceneLibrary, std::vector<std::string>> load(const std::filesystem::path &folder,
                                                               const IMetadataSource &source,
                                                               const PrefabLibrary &prefabs,
                                                               const AssetDatabase &assets);

    // Null for an unknown id. Valid as long as the library.
    const Scene *find(std::string_view id) const;
    std::size_t size() const { return scenes_.size(); }
    // Calls `fn` with every scene, in id order.
    void forEach(const std::function<void(const Scene &)> &fn) const;

private:
    SceneLibrary() = default;

    std::map<std::string, Scene, std::less<>> scenes_;
};
