#include "game/content/GameAssets.h"

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "game/content/ArchetypeFields.h"
#include "game/core/ContentManifest.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/content/metadata/ItemMetadata.h"
#include "game/content/metadata/PmdAnimationSetMetadata.h"
#include "game/content/metadata/StepRegistry.h"

namespace GameAssets
{
    void registerSections(AssetDatabase &assets, std::shared_ptr<const StepRegistry> steps)
    {
        if (!steps)
            steps = std::make_shared<const StepRegistry>(StepRegistry::withBuiltinSteps());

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
        // The parser and validator share the registry; the database may be
        // moved (Application::LoadAssets returns it), so they hold it, not `this`.
        assets.registerSection<InteractionAssetMetadata>(
            "Interaction",
            [steps](const std::string &id, const nlohmann::json &entry)
            { return InteractionAssetMetadata::fromJson(id, entry, *steps); },
            [steps](const InteractionAssetMetadata &meta, ValidationContext &ctx)
            { InteractionAssetMetadata::validate(meta, ctx, *steps); });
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
