#include "pokemon_rpg/content/GameAssets.h"

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "pokemon_rpg/content/metadata/InteractionAssetMetadata.h"
#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/StepRegistry.h"
#include "pokemon_rpg/content/metadata/Tileset.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::JsonMetadataSource;
using engine::JsonReader;
using engine::ValidationContext;

namespace GameAssets
{
    void registerSections(AssetDatabase &assets, std::shared_ptr<const StepRegistry> steps,
                          std::shared_ptr<const ItemEffectRegistry> effects,
                          std::shared_ptr<const MotionRegistry> motions)
    {
        if (!steps)
            steps = std::make_shared<const StepRegistry>(StepRegistry::withBuiltinSteps());
        if (!effects)
            effects = std::make_shared<const ItemEffectRegistry>(ItemEffectRegistry::withBuiltinEffects());
        if (!motions)
            motions = std::make_shared<const MotionRegistry>(MotionRegistry::withBuiltinMotions());

        // Each parser and validator share their registry; the database may be
        // moved (Application::LoadAssets returns it), so they hold it, not `this`.
        assets.registerFiles<InteractionAssetMetadata>(
            "Interaction", "interactions", ".interaction.json",
            [steps](JsonReader &in, const std::string &id) { return InteractionAssetMetadata::read(in, id, *steps); },
            [steps](const InteractionAssetMetadata &meta, ValidationContext &ctx)
            { InteractionAssetMetadata::validate(meta, ctx, *steps); });
        assets.registerFiles<ItemMetadata>(
            "Item", "items", ".item.json",
            [effects](JsonReader &in, const std::string &id) { return ItemMetadata::read(in, id, *effects); },
            [effects](const ItemMetadata &meta, ValidationContext &ctx) { ItemMetadata::validate(meta, ctx, *effects); });

        assets.registerFiles<TypeInfo>("Type", "types", ".type.json", TypeInfo::read, TypeInfo::validate);
        assets.registerFiles<MoveMetadata>(
            "Move", "moves", ".move.json",
            [motions](JsonReader &in, const std::string &id) { return MoveMetadata::read(in, id, *motions); },
            [motions](const MoveMetadata &meta, ValidationContext &ctx) { MoveMetadata::validate(meta, ctx, *motions); });
        assets.registerFiles<Species>("Species", "species", ".species.json", Species::read, Species::validate);

        assets.registerFiles<Tileset>("Tileset", "tilesets", ".tileset.json",
                                      // The resolver lives as long as `assets`.
                                      [&resolver = assets.resolver(), tileSize = assets.tileSize()](JsonReader &in, const std::string &)
                                      { return Tileset::read(in, resolver, tileSize); });
    }

    void registerAndLoad(AssetDatabase &assets, const std::filesystem::path &assetRoot)
    {
        registerSections(assets);
        assets.loadFolder(assetRoot, JsonMetadataSource{});
        // Application calls assets.finalize() after this returns.
    }
}

} // namespace pokemon_rpg
