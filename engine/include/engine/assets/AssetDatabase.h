#pragma once
#include <concepts>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>
#include "engine/core/EngineConfig.h"
#include "engine/assets/source/IMetadataSource.h"
#include "engine/assets/repositories/ComponentAssetRepository.h"
#include "engine/assets/ValidationContext.h"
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
//                                   registered section are accumulated, each
//                                   remembering the file it came from.
//   3. finalize()                 — parses every entry, then runs each
//                                   section's validator on every parsed entry.
//                                   Any parse or validation error → one
//                                   AssetLoadException listing every
//                                   "<file>:<id>: <Section>: <message>".
//                                   Otherwise builds one
//                                   ComponentAssetRepository<T> per section and
//                                   releases the raw JSON.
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

    // Registers a "components.<section>" section parsed by TMetadata::fromJson(id, entry),
    // without a validator.
    template <typename TMetadata>
    void registerSection(std::string section, FileDefaults defaults = FileDefaults::Ignore)
    {
        registerSection<TMetadata>(std::move(section), [](const std::string &id, const nlohmann::json &entry)
                                   { return TMetadata::fromJson(id, entry); }, defaults);
    }

    // As above, with a custom parser: parse(id, entry) must return a TMetadata.
    // A parser reports bad content by throwing; finalize() lists the message.
    template <typename TMetadata, typename Parser>
    void registerSection(std::string section, Parser parse, FileDefaults defaults = FileDefaults::Ignore)
    {
        registerSection<TMetadata>(std::move(section), std::move(parse),
                                   [](const TMetadata &, ValidationContext &) {}, defaults);
    }

    // As above, with a validator: validate(meta, ctx) reports each problem of
    // one parsed entry through ctx.error() (see ValidationContext).
    template <typename TMetadata, typename Parser, typename Validator>
        requires std::invocable<Validator &, const TMetadata &, ValidationContext &>
    void registerSection(std::string section, Parser parse, Validator validate,
                         FileDefaults defaults = FileDefaults::Ignore)
    {
        addSection(std::move(section), SectionScope::Components, std::type_index(typeid(TMetadata)), defaults,
                   makeBuilder<TMetadata>(std::move(parse), std::move(validate)));
    }

    // Throws AssetLoadException if the file can't be loaded.
    void loadFile(const std::filesystem::path &path, const IMetadataSource &source);

    // Call once after all loadFile() calls. Throws AssetLoadException listing
    // every parse and validation error; the database is unusable then.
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

    // One section's accumulated entries, as finalize() hands them to its builder.
    struct SectionInput
    {
        const std::string &name;
        const nlohmann::json &entries;                              // id -> entry
        const std::unordered_map<std::string, std::string> &files; // id -> source file

        const std::string &fileOf(const std::string &id) const { return files.at(id); }
    };

    // Parses and validates one section, appending every error; returns the repository.
    using RepositoryBuilder =
        std::function<std::unique_ptr<IAssetRepository>(const SectionInput &in, std::vector<std::string> &errors)>;

    struct Section
    {
        SectionScope scope;
        std::type_index type;
        FileDefaults defaults;
        RepositoryBuilder build;
        nlohmann::json entries = nlohmann::json::object();  // accumulated until finalize()
        std::unordered_map<std::string, std::string> files; // id -> the file its entry came from
    };

    // Parse every entry (a throwing parser becomes an error), then validate
    // every parsed entry, both in id order.
    template <typename TMetadata, typename Parser, typename Validator>
    static RepositoryBuilder makeBuilder(Parser parse, Validator validate)
    {
        return [parse = std::move(parse), validate = std::move(validate)](
                   const SectionInput &in, std::vector<std::string> &errors) -> std::unique_ptr<IAssetRepository>
        {
            std::unordered_map<std::string, TMetadata> parsed;
            for (auto it = in.entries.begin(); it != in.entries.end(); ++it)
            {
                try
                {
                    parsed.emplace(it.key(), parse(it.key(), it.value()));
                }
                catch (const std::exception &e)
                {
                    errors.push_back(ValidationContext::format(in.fileOf(it.key()), in.name, it.key(), e.what()));
                }
            }
            for (auto it = in.entries.begin(); it != in.entries.end(); ++it)
            {
                auto found = parsed.find(it.key());
                if (found == parsed.end())
                    continue;
                ValidationContext ctx(in.fileOf(it.key()), in.name, it.key());
                validate(std::as_const(found->second), ctx);
                errors.insert(errors.end(), ctx.errors().begin(), ctx.errors().end());
            }
            return std::make_unique<ComponentAssetRepository<TMetadata>>(std::move(parsed));
        };
    }

    void addSection(std::string name, SectionScope scope, std::type_index type, FileDefaults defaults,
                    RepositoryBuilder build);
    const IAssetRepository *findRepository(std::type_index type) const;

    std::unordered_map<std::string, Section> sections_;
    std::unordered_map<std::type_index, std::unique_ptr<IAssetRepository>> repositories_;
    bool finalized_ = false;
};
