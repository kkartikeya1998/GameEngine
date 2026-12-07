#include "game/assets/GameAssets.h"

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "game/assets/AssetPaths.h"
#include "game/assets/metadata/InteractionAssetMetadata.h"
#include "game/assets/metadata/ItemMetadata.h"
#include "game/assets/metadata/PmdAnimationSetMetadata.h"

namespace GameAssets
{
    void registerAndLoad(AssetDatabase &assets)
    {
        assets.registerSection<PmdAnimationSetMetadata>("PmdAnimation");
        assets.registerSection<InteractionAssetMetadata>("Interaction");
        assets.registerSection<ItemMetadata>("Item");

        JsonMetadataSource jsonSource;
        assets.loadFile(Assets::Maps::OBJECT_METADATA, jsonSource);
        assets.loadFile(Assets::Maps::TILESET_METADATA, jsonSource);
        assets.loadFile(Assets::Items::ITEM_METADATA, jsonSource);
        assets.loadFile(Assets::Characters::CHARACTERS_METADATA, jsonSource);
        assets.loadFile(Assets::Characters::SPECIES_METADATA, jsonSource);
        // Application calls assets.finalize() after this returns.
    }
}
