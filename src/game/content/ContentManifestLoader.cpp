#include "game/content/ContentManifestLoader.h"

#include <format>
#include <optional>
#include <string>
#include <vector>

#include "engine/assets/IAssetResolver.h"
#include "engine/assets/JsonReader.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/logging/Logger.h"
#include "engine/utility/EngineExceptions.h"

ContentManifest ContentManifestLoader::load(const IAssetResolver &resolver)
{
    const std::filesystem::path path = resolver.resolve(ContentManifest::kFile);
    const std::string file = path.generic_string();
    LOG_INFO(std::format("Loading content manifest: {}", file));
    const Result<nlohmann::json, AssetError> loaded = JsonMetadataSource{}.load(path);
    if (!loaded)
        throw AssetLoadException("ContentManifest: " + loaded.error().toString());

    std::vector<std::string> errors;
    ContentManifest manifest;
    JsonReader in(loaded.value(), "", errors);
    if (in.ok()) // else it isn't an object: there is nothing to read
    {
        manifest.startScene = in.required<std::string>("startScene");
        manifest.player = in.required<std::string>("player");
        JsonReader fonts = in.child("fonts");
        const auto font = fonts.required<std::string>("ui");
        if (fonts.ok())
        {
            if (const std::optional<std::string> problem = resolver.check(font))
                fonts.error("ui", *problem);
            manifest.uiFont = resolver.resolve(font);
        }
        fonts.finish();
        in.finish();
    }
    if (errors.empty())
        return manifest;

    std::string message = std::format("ContentManifest: {} error{}:", errors.size(), errors.size() == 1 ? "" : "s");
    for (const std::string &error : errors)
        message += std::format("\n  {}: {}", file, error);
    throw AssetLoadException(message);
}
