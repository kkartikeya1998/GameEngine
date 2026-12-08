#include "game/content/GameAssets.h"

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "game/content/ArchetypeFields.h"
#include "game/content/AssetPaths.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/content/metadata/ItemMetadata.h"
#include "game/content/metadata/PmdAnimationSetMetadata.h"

namespace GameAssets
{
    void registerSections(AssetDatabase &assets)
    {
        assets.registerSection<PmdAnimationSetMetadata>("PmdAnimation", &PmdAnimationSetMetadata::fromJson,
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

    void registerAndLoad(AssetDatabase &assets)
    {
        registerSections(assets);

        JsonMetadataSource jsonSource;
        assets.loadFile(Assets::Maps::OBJECT_METADATA, jsonSource);
        assets.loadFile(Assets::Maps::TILESET_METADATA, jsonSource);
        assets.loadFile(Assets::Items::ITEM_METADATA, jsonSource);
        assets.loadFile(Assets::Characters::CHARACTERS_METADATA, jsonSource);
        assets.loadFile(Assets::Characters::SPECIES_METADATA, jsonSource);
        // Application calls assets.finalize() after this returns.
    }
}
