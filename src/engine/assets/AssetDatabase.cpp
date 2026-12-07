#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/AssetPaths.h"
#include "engine/utility/EngineExceptions.h"
#include "engine/logging/Logger.h"

namespace
{
    // File-level "defaults" (e.g. shared texture path) get merged into
    // every entry in a section before that entry is handed to fromJson,
    // so per-entry overrides still win. Mirrors what MapObjectRepository
    // used to do inline with j.value("texture", "").
    void applyDefaults(nlohmann::json &section, const nlohmann::json &defaults)
    {
        for (auto &[id, entry] : section.items())
        {
            nlohmann::json merged = defaults;
            merged.merge_patch(entry);
            entry = merged;
        }
    }

    // Startup-only: every id here comes from mandatory engine content, so a
    // duplicates shouldn't be propagated into our system. Keep only first one.
    void accumulate(nlohmann::json &dest, const nlohmann::json &src)
    {
        for (auto it = src.begin(); it != src.end(); ++it)
        {
            if (dest.contains(it.key()))
            {
                LOG_WARNING("AssetDatabase: duplicate asset id: " + it.key());
                continue;
            }
            dest[it.key()] = it.value();
        }
    }
}

AssetDatabase::AssetDatabase(const EngineConfig &config)
    : worldTileSize_(config.tileSize)
{
    LOG_INFO("Initializing Asset Database...");
    JsonMetadataSource jsonSource;

    loadFile(Assets::Maps::OBJECT_METADATA, jsonSource);
    loadFile(Assets::Maps::TILESET_METADATA, jsonSource);
    loadFile(Assets::Items::ITEM_METADATA, jsonSource);

    loadFile(Assets::Characters::CHARACTERS_METADATA, jsonSource);
    loadFile(Assets::Characters::SPECIES_METADATA, jsonSource);

    finalize();
}

void AssetDatabase::loadFile(const std::filesystem::path &path, const IMetadataSource &source)
{
    LOG_DEBUG(std::format("Loading metadata file: {}", path.string()));

    // Every file loaded through this path (see the ctor above) is
    // mandatory startup content, so a Result::Err here becomes a thrown
    // AssetLoadException right at this boundary. IMetadataSource itself
    // stays exception-free by design — this is the one call site that
    // decides "for me, a miss is fatal." A future runtime metadata reload
    // (mod support, hot-reload) would call source.load() directly and
    // handle the Result without throwing.
    Result<nlohmann::json, AssetError> loaded = source.load(path);
    if (!loaded)
        throw AssetLoadException("AssetDatabase: " + loaded.error().toString());

    nlohmann::json root = std::move(loaded.value());
    nlohmann::json defaults = root.value("defaults", nlohmann::json::object());

    if (root.contains("components"))
    {
        auto &components = root["components"];

        if (components.contains("Render"))
        {
            auto section = components["Render"];
            applyDefaults(section, defaults);
            accumulate(renderSection_, section);
        }
        if (components.contains("Collision"))
        {
            accumulate(collisionSection_, components["Collision"]);
        }
        if (components.contains("Animation"))
        {
            auto section = components["Animation"];
            applyDefaults(section, defaults);
            accumulate(animationSection_, section);
        }

        if (components.contains("PmdAnimation"))
        {
            accumulate(
                pmdAnimationSection_,
                components["PmdAnimation"]);
        }

        if (components.contains("Interaction"))
        {
            accumulate(interactionSection_, components["Interaction"]);
        }

        if (components.contains("Item"))
        {
            accumulate(itemSection_, components["Item"]);
        }
    }

    if (root.contains("archetypes"))
        accumulate(archetypeSection_, root["archetypes"]);
}

void AssetDatabase::finalize()
{
    LOG_INFO("Finalizing Asset Database repositories...");
    archetypeRepo_ = std::make_unique<ComponentAssetRepository<ArchetypeDefinition>>(archetypeSection_);
    renderRepo_ = std::make_unique<ComponentAssetRepository<RenderAssetMetadata>>(
        renderSection_, [tileSize = worldTileSize_](const std::string &id, const nlohmann::json &entry)
        { return RenderAssetMetadata::fromJson(id, entry, tileSize); });
    collisionRepo_ = std::make_unique<ComponentAssetRepository<CollisionAssetMetadata>>(collisionSection_);
    animationRepo_ = std::make_unique<ComponentAssetRepository<AnimationAssetMetadata>>(animationSection_);
    pmdAnimationRepo_ = std::make_unique<ComponentAssetRepository<PmdAnimationSetMetadata>>(pmdAnimationSection_);
    interactionRepo_ = std::make_unique<ComponentAssetRepository<InteractionAssetMetadata>>(interactionSection_);
    itemRepo_ = std::make_unique<ComponentAssetRepository<ItemMetadata>>(itemSection_);

    LOG_TRACE("Animation repo:\n" + animationRepo_->debugString());
    LOG_TRACE("PmdAnimation repo:\n" + pmdAnimationRepo_->debugString());
    // Add as needed for debugging...
}