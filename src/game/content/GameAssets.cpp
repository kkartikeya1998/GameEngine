#include "game/content/GameAssets.h"

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "game/content/ArchetypeFields.h"
#include "game/core/ContentManifest.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/content/metadata/ItemMetadata.h"
#include "game/content/metadata/PmdAnimationSetMetadata.h"
#include "game/content/metadata/StepRegistry.h"
#include "game/content/metadata/Tileset.h"

namespace GameAssets
{
    void registerSections(AssetDatabase &assets, std::shared_ptr<const StepRegistry> steps,
                          std::shared_ptr<const ItemEffectRegistry> effects)
    {
        if (!steps)
            steps = std::make_shared<const StepRegistry>(StepRegistry::withBuiltinSteps());
        if (!effects)
            effects = std::make_shared<const ItemEffectRegistry>(ItemEffectRegistry::withBuiltinEffects());

        // Clip textures are asset references; the renderer gets file paths. A
        // reference that leaves the root or names a missing file fails the load.
        const IAssetResolver &resolver = assets.resolver(); // lives as long as `assets`
        assets.registerSection<PmdAnimationSetMetadata>(
            "PmdAnimation",
            [&resolver](const std::string &id, const nlohmann::json &entry)
            {
                PmdAnimationSetMetadata set = PmdAnimationSetMetadata::fromJson(id, entry);
                for (auto &[name, clip] : set.clips)
                    clip.texturePath =
                        resolver.resolveChecked(clip.texturePath, "clip '" + name + "' texture").generic_string();
                return set;
            },
            &PmdAnimationSetMetadata::validate);
        // Each parser and validator share their registry; the database may be
        // moved (Application::LoadAssets returns it), so they hold it, not `this`.
        assets.registerSection<InteractionAssetMetadata>(
            "Interaction",
            [steps](const std::string &id, const nlohmann::json &entry)
            { return InteractionAssetMetadata::fromJson(id, entry, *steps); },
            [steps](const InteractionAssetMetadata &meta, ValidationContext &ctx)
            { InteractionAssetMetadata::validate(meta, ctx, *steps); });
        assets.registerSection<ItemMetadata>(
            "Item",
            [effects](const std::string &id, const nlohmann::json &entry)
            { return ItemMetadata::fromJson(id, entry, *effects); },
            [effects](const ItemMetadata &meta, ValidationContext &ctx) { ItemMetadata::validate(meta, ctx, *effects); });

        assets.registerFiles<Tileset>("Tileset", "tilesets", ".tileset.json",
                                      [&resolver, tileSize = assets.tileSize()](JsonReader &in)
                                      { return Tileset::read(in, resolver, tileSize); });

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
