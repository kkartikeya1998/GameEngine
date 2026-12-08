#include "engine/assets/AssetDatabase.h"

#include <algorithm>
#include <format>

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
    // Records the source file of each kept entry.
    void accumulate(nlohmann::json &dest, std::unordered_map<std::string, std::string> &files,
                    const nlohmann::json &src, const std::string &file)
    {
        for (auto it = src.begin(); it != src.end(); ++it)
        {
            if (dest.contains(it.key()))
            {
                LOG_WARNING(std::format("AssetDatabase: duplicate asset id '{}' in {} (kept the one from {})",
                                        it.key(), file, files.at(it.key())));
                continue;
            }
            dest[it.key()] = it.value();
            files.emplace(it.key(), file);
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
        &RenderAssetMetadata::validate, FileDefaults::Apply);
    registerSection<CollisionAssetMetadata>("Collision", &CollisionAssetMetadata::fromJson,
                                            &CollisionAssetMetadata::validate);
    registerSection<AnimationAssetMetadata>("Animation", &AnimationAssetMetadata::fromJson,
                                            &AnimationAssetMetadata::validate, FileDefaults::Apply);
    addSection("archetypes", SectionScope::Root, std::type_index(typeid(ArchetypeDefinition)), FileDefaults::Ignore,
               makeBuilder<ArchetypeDefinition>(&ArchetypeDefinition::fromJson,
                                                [](const ArchetypeDefinition &, ValidationContext &) {}));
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
    const std::string file = path.generic_string();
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
            accumulate(section.entries, section.files, entries, file);
        }
        else
        {
            accumulate(section.entries, section.files, *it, file);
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

    // Sections in name order, so the error list doesn't depend on hashing.
    std::vector<std::string> names;
    for (const auto &[name, section] : sections_)
        names.push_back(name);
    std::sort(names.begin(), names.end());

    // Parse and validate everything before giving up, so one run lists
    // every content error.
    std::vector<std::string> errors;
    std::vector<std::pair<std::type_index, std::unique_ptr<IAssetRepository>>> built;
    for (const std::string &name : names)
    {
        const Section &section = sections_.at(name);
        LOG_DEBUG(std::format("AssetDatabase: section '{}' has {} entries", name, section.entries.size()));
        built.emplace_back(section.type, section.build(SectionInput{name, section.entries, section.files}, errors));
    }

    if (!errors.empty())
    {
        std::string message = std::format("AssetDatabase: {} content error{}:", errors.size(),
                                          errors.size() == 1 ? "" : "s");
        for (const std::string &error : errors)
            message += "\n  " + error;
        throw AssetLoadException(message);
    }

    for (auto &[type, repository] : built)
        repositories_.emplace(type, std::move(repository));
    for (auto &[name, section] : sections_)
    {
        section.entries = nlohmann::json(); // raw JSON is no longer needed
        section.files.clear();
    }
    finalized_ = true;
}

const IAssetRepository *AssetDatabase::findRepository(std::type_index type) const
{
    auto it = repositories_.find(type);
    return it == repositories_.end() ? nullptr : it->second.get();
}
