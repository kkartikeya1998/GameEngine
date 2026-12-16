#pragma once
#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "engine/assets/AssetError.h"
#include "engine/assets/source/IMetadataSource.h"
#include "engine/ecs/ComponentRegistry.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/SpawnContext.h"
#include "engine/math/Vec2.h"
#include "engine/utility/Result.h"
#include "external/json.hpp"

namespace engine
{
class AssetDatabase;

// ---------------------------------------------------------------------------
// PrefabLibrary — every prefab of the game, loaded once at startup (D41).
//
// A prefab is one "<id>.prefab.json" file:
//   { "extends": "<id>", "template": true, "components": { "<name>": {...} } }
//
// "extends" (optional) names one parent. The prefab's components are merged
// onto the parent's with JSON Merge Patch (RFC 7396): objects merge key by
// key, other values replace, null removes. "template" (optional, not
// inherited) marks a prefab that isn't complete alone: required keys may be
// missing from it, but not from what is built on it.
//
// A library only exists if every prefab is valid, and it never changes.
// ---------------------------------------------------------------------------
class PrefabLibrary
{
public:
    // Loads every prefab under `folder` (see findAssetFiles). On failure the
    // error lists every problem of every file as "<file>: <path>: <message>".
    // A problem inherited from a parent is listed for the parent only.
    //
    // The library keeps references to `components` and `assets` (finalized);
    // both must outlive it.
    static Result<PrefabLibrary, std::vector<std::string>> load(const std::filesystem::path &folder,
                                                                const IMetadataSource &source,
                                                                const ComponentRegistry &components,
                                                                const AssetDatabase &assets);

    bool contains(std::string_view id) const { return prefabs_.find(id) != prefabs_.end(); }
    std::size_t size() const { return prefabs_.size(); }

    // Creates an entity from a prefab, with its PositionComponent at
    // `position` (world pixels, bottom centre). Fails for an unknown id or a
    // template, creating nothing. Reads no JSON.
    Result<EntityID, AssetError> spawn(Registry &registry, std::string_view id, Vec2f position) const;

    // As above, from the definitions compile() returned.
    EntityID spawn(Registry &registry, const ComponentDefs &defs, Vec2f position) const;

    // Adds the components of `defs` to an existing entity, replacing any of the
    // same types it has; its other components (position included) stay. For
    // swapping one look for another.
    void apply(Registry &registry, EntityID entity, const ComponentDefs &defs) const;

    // The definitions of a prefab (or template) with `overrides` merged onto
    // its components, for one placement that stands at `path` in its file. The
    // errors are "<path>.prefab: ..." and "<path>.components...: ...". Parses
    // JSON, so call it while loading and keep the result.
    Result<ComponentDefs, std::vector<std::string>> compile(std::string_view id, const nlohmann::json &overrides,
                                                            const std::string &path) const;

private:
    class Loader;

    struct Prefab
    {
        bool isTemplate = false;
        nlohmann::json components; // merged with every parent's; kept for compile()
        ComponentDefs defs;        // empty for a template
    };

    PrefabLibrary(const ComponentRegistry &components, const AssetDatabase &assets)
        : components_(components), assets_(assets)
    {
    }

    // Application-lifetime objects that outlive the library (see load()).
    const ComponentRegistry &components_;
    const AssetDatabase &assets_;
    std::map<std::string, Prefab, std::less<>> prefabs_;
};

} // namespace engine
