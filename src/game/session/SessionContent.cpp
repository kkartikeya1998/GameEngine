#include "game/session/SessionContent.h"
#include <format>
#include <string>
#include <utility>
#include <vector>
#include "engine/logging/Logger.h"
#include "engine/utility/EngineExceptions.h"
#include "external/json.hpp"
#include "game/core/ContentManifest.h"

namespace
{
    [[noreturn]] void fail(const char *stage, const std::vector<std::string> &errors)
    {
        std::string message =
            std::format("{}: {} content error{}:", stage, errors.size(), errors.size() == 1 ? "" : "s");
        for (const std::string &error : errors)
            message += "\n  " + error;
        throw AssetLoadException(message);
    }
}

SessionContent SessionContent::load(const std::filesystem::path &assetRoot, const ContentManifest &manifest,
                                    const IMetadataSource &source, const ComponentRegistry &components,
                                    const AssetDatabase &assets)
{
    auto prefabs = PrefabLibrary::load(assetRoot / "prefabs", source, components, assets);
    if (!prefabs.ok())
        fail("Prefabs", prefabs.error());

    std::vector<std::string> errors;
    auto scenes = SceneLibrary::load(assetRoot / "scenes", source, prefabs.value(), assets);
    if (!scenes.ok())
        errors = scenes.error(); // a start scene that isn't found may be one of these
    else if (!scenes.value().find(manifest.startScene))
        errors.push_back(std::format("{}: startScene: unknown scene '{}'", ContentManifest::kFile, manifest.startScene));

    // compile() and not a lookup, so that a template is reported too.
    auto player = prefabs.value().compile(manifest.player, nlohmann::json::object(), "player");
    if (!player.ok())
        for (const std::string &error : player.error())
            errors.push_back(std::format("{}: {}", ContentManifest::kFile, error));
    if (!errors.empty())
        fail("Scenes", errors);

    LOG_INFO(std::format("SessionContent: {} prefabs, {} scenes", prefabs.value().size(), scenes.value().size()));
    return SessionContent{std::move(prefabs).value(), std::move(scenes).value(), std::move(player).value()};
}
