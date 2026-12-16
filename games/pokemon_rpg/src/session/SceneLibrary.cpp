#include "pokemon_rpg/session/SceneLibrary.h"
#include <utility>
#include "engine/assets/AssetFiles.h"
#include "engine/assets/source/IMetadataSource.h"
#include "pokemon_rpg/session/SceneParser.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::AssetFile;
using engine::findAssetFiles;
using engine::IMetadataSource;
using engine::PrefabLibrary;
using engine::Result;

Result<SceneLibrary, std::vector<std::string>> SceneLibrary::load(const std::filesystem::path &folder,
                                                                  const IMetadataSource &source,
                                                                  const PrefabLibrary &prefabs,
                                                                  const AssetDatabase &assets)
{
    using LoadResult = Result<SceneLibrary, std::vector<std::string>>;

    SceneLibrary library;
    std::vector<std::string> errors;
    for (const AssetFile &file : findAssetFiles(folder, ".scene.json"))
    {
        const std::string name = file.path.generic_string();
        const auto document = source.load(file.path);
        if (!document.ok())
        {
            errors.push_back(name + ": " + document.error().context);
            continue;
        }
        auto scene = SceneParser::parse(document.value(), file.id, prefabs, assets);
        if (scene.ok())
            library.scenes_.emplace(file.id, std::move(scene).value());
        else
            for (const std::string &error : scene.error())
                errors.push_back(name + ": " + error);
    }
    if (!errors.empty())
        return LoadResult::Err(std::move(errors));
    return LoadResult::Ok(std::move(library));
}

void SceneLibrary::forEach(const std::function<void(const Scene &)> &fn) const
{
    for (const auto &[id, scene] : scenes_)
        fn(scene);
}

const Scene *SceneLibrary::find(std::string_view id) const
{
    const auto found = scenes_.find(id);
    return found == scenes_.end() ? nullptr : &found->second;
}

} // namespace pokemon_rpg
