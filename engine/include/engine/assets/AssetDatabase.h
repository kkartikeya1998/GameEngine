#pragma once
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <typeindex>
#include <unordered_map>
#include "engine/core/EngineConfig.h"
#include "engine/assets/source/IMetadataSource.h"
#include "engine/assets/repositories/ComponentAssetRepository.h"
#include "engine/assets/metadata/RenderAssetMetadata.h"
#include "engine/assets/metadata/CollisionAssetMetadata.h"
#include "engine/assets/metadata/AnimationAssetMetadata.h"
#include "engine/assets/metadata/ArchetypeDefinition.h"
#include "engine/utility/Assert.h"

// ---------------------------------------------------------------------------
// AssetDatabase — owns every metadata repository, keyed by metadata type.
//
// Lifecycle (startup only; read-only afterwards):
//   1. registerSection<T>(name)   — the engine registers its own sections in
//                                   the ctor; the game registers the rest.
//   2. loadFile(path, source)     — any number of times. Entries of each
//                                   registered section are accumulated.
//   3. finalize()                 — builds one ComponentAssetRepository<T>
//                                   per section and releases the raw JSON.
//   4. find<T>(id) / repository<T>()
//
// A metadata file looks like:
//   { "defaults": {...}, "components": { "<Section>": { "<id>": {...} } },
//     "archetypes": { "<id>": {...} } }
// New asset kinds are added by registering a section, without changing
// this class.
// ---------------------------------------------------------------------------
class AssetDatabase
{
public:
    // Whether a file's top-level "defaults" object is merged into each
    // entry of the section (per-entry values win).
    enum class FileDefaults
    {
        Ignore,
        Apply
    };

    explicit AssetDatabase(const EngineConfig &config);

    // Registers a "components.<section>" section parsed by TMetadata::fromJson(id, entry).
    template <typename TMetadata>
    void registerSection(std::string section, FileDefaults defaults = FileDefaults::Ignore)
    {
        registerSection<TMetadata>(std::move(section), [](const std::string &id, const nlohmann::json &entry)
                                   { return TMetadata::fromJson(id, entry); }, defaults);
    }

    // As above, with a custom parser: parse(id, entry) must return a TMetadata.
    template <typename TMetadata, typename Parser>
    void registerSection(std::string section, Parser parse, FileDefaults defaults = FileDefaults::Ignore)
    {
        addSection(std::move(section), SectionScope::Components, std::type_index(typeid(TMetadata)), defaults,
                   [parse = std::move(parse)](const nlohmann::json &entries) -> std::unique_ptr<IAssetRepository>
                   { return std::make_unique<ComponentAssetRepository<TMetadata>>(entries, parse); });
    }

    // Throws AssetLoadException if the file can't be loaded.
    void loadFile(const std::filesystem::path &path, const IMetadataSource &source);

    // Call once after all loadFile() calls.
    void finalize();

    template <typename TMetadata>
    const ComponentAssetRepository<TMetadata> &repository() const
    {
        const IAssetRepository *repo = findRepository(std::type_index(typeid(TMetadata)));
        ENGINE_ASSERT_MSG(repo != nullptr,
                          std::string("AssetDatabase: no repository for ") + typeid(TMetadata).name() +
                              " (section not registered, or finalize() not called)");
        // Safe: repositories_ only maps typeid(T) to a ComponentAssetRepository<T>.
        return static_cast<const ComponentAssetRepository<TMetadata> &>(*repo);
    }

    template <typename TMetadata>
    const TMetadata *find(const std::string &id) const { return repository<TMetadata>().find(id); }

    // Shorthands for the engine's own metadata types.
    const ComponentAssetRepository<RenderAssetMetadata> &renderRepository() const { return repository<RenderAssetMetadata>(); }
    const RenderAssetMetadata *findRender(const std::string &id) const { return find<RenderAssetMetadata>(id); }
    const CollisionAssetMetadata *findCollision(const std::string &id) const { return find<CollisionAssetMetadata>(id); }
    const AnimationAssetMetadata *findAnimation(const std::string &id) const { return find<AnimationAssetMetadata>(id); }
    const ArchetypeDefinition *findArchetype(const std::string &id) const { return find<ArchetypeDefinition>(id); }

private:
    // Where a section lives in a metadata file.
    enum class SectionScope
    {
        Components, // root["components"][name]
        Root        // root[name] (engine-owned "archetypes")
    };

    using RepositoryBuilder = std::function<std::unique_ptr<IAssetRepository>(const nlohmann::json &entries)>;

    struct Section
    {
        SectionScope scope;
        std::type_index type;
        FileDefaults defaults;
        RepositoryBuilder build;
        nlohmann::json entries = nlohmann::json::object(); // accumulated until finalize()
    };

    void addSection(std::string name, SectionScope scope, std::type_index type, FileDefaults defaults,
                    RepositoryBuilder build);
    const IAssetRepository *findRepository(std::type_index type) const;

    std::unordered_map<std::string, Section> sections_;
    std::unordered_map<std::type_index, std::unique_ptr<IAssetRepository>> repositories_;
    bool finalized_ = false;
};
