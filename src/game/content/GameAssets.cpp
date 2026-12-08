#include "game/content/GameAssets.h"

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "game/content/ArchetypeFields.h"
#include "game/core/ContentManifest.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/content/metadata/ItemMetadata.h"
#include "game/content/metadata/PmdAnimationSetMetadata.h"

namespace GameAssets
{
    void registerSections(AssetDatabase &assets)
    {
        // Clip textures are asset references; the renderer gets file paths.
        const IAssetResolver &resolver = assets.resolver(); // lives as long as `assets`
        assets.registerSection<PmdAnimationSetMetadata>(
            "PmdAnimation",
            [&resolver](const std::string &id, const nlohmann::json &entry)
            {
                PmdAnimationSetMetadata set = PmdAnimationSetMetadata::fromJson(id, entry);
                for (auto &[name, clip] : set.clips)
                    clip.texturePath = resolver.resolve(clip.texturePath).generic_string();
                return set;
            },
            &PmdAnimationSetMetadata::validate);
        assets.registerSection<InteractionAssetMetadata>("Interaction", &InteractionAssetMetadata::fromJson,
                                                         &InteractionAssetMetadata::validate);
        assets.registerSection<ItemMetadata>("Item", &ItemMetadata::fromJson, &ItemMetadata::validate);

        // Archetype fields read by makeGameEntityFactory's field builders.
        assets.registerArchetypeField(std::string(ArchetypeFields::kInteraction),
                                      [](const std::string &value, ValidationContext &ctx)
                                      { (void)ctx.require<InteractionAssetMetadata>(value, ArchetypeFields::kInteraction); });
        assets.registerArchetypeField(std::string(ArchetypeFields::kPmdAnimation),
                                      [](const std::string &value, ValidationContext &ctx)
                                      { (void)ctx.require<PmdAnimationSetMetadata>(value, ArchetypeFields::kPmdAnimation); });
    }

    void registerAndLoad(AssetDatabase &assets, const ContentManifest &manifest)
    {
        registerSections(assets);

        JsonMetadataSource jsonSource;
        for (const std::filesystem::path &file : manifest.metadata)
            assets.loadFile(file, jsonSource);
        // Application calls assets.finalize() after this returns.
    }
}
