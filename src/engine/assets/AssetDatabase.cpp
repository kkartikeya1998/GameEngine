#include "engine/assets/AssetDatabase.h"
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

    // Startup-only: every id here comes from mandatory content, so
    // duplicates shouldn't be propagated into our system. Keep only the first one.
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
{
    LOG_INFO("Initializing Asset Database...");

    // Engine-owned sections.
    registerSection<RenderAssetMetadata>(
        "Render",
        [tileSize = config.tileSize](const std::string &id, const nlohmann::json &entry)
        { return RenderAssetMetadata::fromJson(id, entry, tileSize); },
        FileDefaults::Apply);
    registerSection<CollisionAssetMetadata>("Collision");
    registerSection<AnimationAssetMetadata>("Animation", FileDefaults::Apply);
    addSection("archetypes", SectionScope::Root, std::type_index(typeid(ArchetypeDefinition)), FileDefaults::Ignore,
               [](const nlohmann::json &entries) -> std::unique_ptr<IAssetRepository>
               { return std::make_unique<ComponentAssetRepository<ArchetypeDefinition>>(entries); });
}

void AssetDatabase::addSection(std::string name, SectionScope scope, std::type_index type, FileDefaults defaults,
                               RepositoryBuilder build)
{
    ENGINE_ASSERT_MSG(!finalized_, "AssetDatabase: section '" + name + "' registered after finalize()");
    ENGINE_ASSERT_MSG(!sections_.contains(name), "AssetDatabase: section '" + name + "' registered twice");
    for (const auto &[otherName, other] : sections_)
        ENGINE_ASSERT_MSG(other.type != type, "AssetDatabase: section '" + name + "' reuses the metadata type of '" +
                                                  otherName + "'");

    sections_.emplace(std::move(name), Section{scope, type, defaults, std::move(build)});
}

void AssetDatabase::loadFile(const std::filesystem::path &path, const IMetadataSource &source)
{
    ENGINE_ASSERT_MSG(!finalized_, "AssetDatabase: loadFile(" + path.string() + ") after finalize()");
    LOG_DEBUG(std::format("Loading metadata file: {}", path.string()));

    // Every file loaded through this path is mandatory startup content, so
    // a Result::Err here becomes a thrown AssetLoadException right at this
    // boundary. IMetadataSource itself stays exception-free by design — this
    // is the one call site that decides "for me, a miss is fatal." A future
    // runtime metadata reload (mod support, hot-reload) would call
    // source.load() directly and handle the Result without throwing.
    Result<nlohmann::json, AssetError> loaded = source.load(path);
    if (!loaded)
        throw AssetLoadException("AssetDatabase: " + loaded.error().toString());

    const nlohmann::json root = std::move(loaded.value());
    const nlohmann::json defaults = root.value("defaults", nlohmann::json::object());
    const nlohmann::json components = root.value("components", nlohmann::json::object());

    for (auto &[name, section] : sections_)
    {
        const nlohmann::json &container = section.scope == SectionScope::Components ? components : root;
        auto it = container.find(name);
        if (it == container.end())
            continue;

        if (section.defaults == FileDefaults::Apply)
        {
            nlohmann::json entries = *it;
            applyDefaults(entries, defaults);
            accumulate(section.entries, entries);
        }
        else
        {
            accumulate(section.entries, *it);
        }
    }

    for (auto it = components.begin(); it != components.end(); ++it)
    {
        auto section = sections_.find(it.key());
        if (section == sections_.end() || section->second.scope != SectionScope::Components)
            LOG_DEBUG(std::format("AssetDatabase: skipping unregistered section '{}' in {}", it.key(), path.string()));
    }
}

void AssetDatabase::finalize()
{
    ENGINE_ASSERT_MSG(!finalized_, "AssetDatabase: finalize() called twice");
    LOG_INFO("Finalizing Asset Database repositories...");

    for (auto &[name, section] : sections_)
    {
        LOG_DEBUG(std::format("AssetDatabase: section '{}' has {} entries", name, section.entries.size()));
        repositories_.emplace(section.type, section.build(section.entries));
        section.entries = nlohmann::json(); // raw JSON is no longer needed
    }
    finalized_ = true;
}

const IAssetRepository *AssetDatabase::findRepository(std::type_index type) const
{
    auto it = repositories_.find(type);
    return it == repositories_.end() ? nullptr : it->second.get();
}
