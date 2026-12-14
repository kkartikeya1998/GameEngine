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
#include "engine/assets/AssetHandle.h"
#include "engine/assets/IAssetResolver.h"
#include "engine/assets/JsonReader.h"
#include "engine/assets/source/IMetadataSource.h"
#include "engine/assets/repositories/ComponentAssetRepository.h"
#include "engine/assets/ValidationContext.h"
#include "engine/assets/metadata/RenderAssetMetadata.h"
#include "engine/assets/metadata/CollisionAssetMetadata.h"
#include "engine/assets/metadata/AnimationAssetMetadata.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/assets/metadata/ArchetypeDefinition.h"
#include "engine/assets/metadata/Sheet.h"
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
//   3. finalize()                 — parses every entry of every section,
//                                   then runs each section's validator on
//                                   every parsed entry. Validators may check
//                                   references to other sections
//                                   (ValidationContext::require, the link
//                                   phase); archetypes check their engine
//                                   fields and every registered archetype
//                                   field, and reject unregistered ones.
//                                   Any parse, validation or link error → one
//                                   AssetLoadException listing every
//                                   "<file>:<id>: <Section>: <message>".
//                                   Otherwise builds one
//                                   ComponentAssetRepository<T> per section and
//                                   releases the raw JSON.
//   4. find<T>(id) / handle<T>(id) + get<T>(handle) / repository<T>()
//
// Read-only after finalize(): pointers from find() and handles stay valid
// for the database's lifetime.
//
// A metadata file looks like:
//   { "defaults": {...}, "components": { "<Section>": { "<id>": {...} } },
//     "archetypes": { "<id>": {...} } }
// New asset kinds are added by registering a section, without changing
// this class.
//
// The new format (docs/assets/FORMAT.md) has one file per asset instead:
// registerFiles<T>(name, folder, suffix, read, validate) registers such a kind
// and loadFolder(root, source) loads the files of every one, before finalize().
// Their errors are "<file>: <path>: <message>" in the same list. Lookups are
// the same for both, and entries of one may refer to entries of the other.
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

    // Checks one value of a game-defined archetype field at finalize(),
    // reporting problems through ctx (usually ctx.require<T>(value, field)).
    using ArchetypeFieldLink = std::function<void(const std::string &value, ValidationContext &ctx)>;

    // Resolves asset references under config.assetRoot
    // (FileSystemAssetResolver). Texture paths in Render and Animation
    // metadata are resolved when parsed.
    explicit AssetDatabase(const EngineConfig &config);

    // Turns asset references in content into file paths. Game parsers use it
    // for their own texture paths; lives as long as the database.
    const IAssetResolver &resolver() const { return *resolver_; }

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
                   makeParser<TMetadata>(std::move(parse), std::move(validate)));
    }

    // Registers a kind with one file per asset: every "<folder>/<id><suffix>"
    // under the root given to loadFolder() (see findAssetFiles). read(JsonReader &,
    // const std::string &id) returns a TMetadata and reports problems to the
    // reader; unread keys are errors.
    template <typename TMetadata, typename Read>
    void registerFiles(std::string section, std::string folder, std::string suffix, Read read)
    {
        registerFiles<TMetadata>(std::move(section), std::move(folder), std::move(suffix), std::move(read),
                                 [](const TMetadata &, ValidationContext &) {});
    }

    // As above, with a validator like registerSection's, which may check
    // references. It runs on the files that were read without a problem.
    template <typename TMetadata, typename Read, typename Validator>
        requires std::convertible_to<std::invoke_result_t<Read &, JsonReader &, const std::string &>, TMetadata> &&
                 std::invocable<Validator &, const TMetadata &, ValidationContext &>
    void registerFiles(std::string section, std::string folder, std::string suffix, Read read, Validator validate)
    {
        Section &added = addSection(std::move(section), SectionScope::Files, std::type_index(typeid(TMetadata)),
                                    FileDefaults::Ignore,
                                    makeFileParser<TMetadata>(std::move(read), std::move(validate)));
        added.folder = std::move(folder);
        added.suffix = std::move(suffix);
    }

    // Declares an archetype field the game understands (e.g. the field an
    // EntityFactory field builder reads) and how its value is checked. An
    // archetype with a string field that is neither an engine field (render,
    // collision, animation) nor registered here fails finalize().
    void registerArchetypeField(std::string field, ArchetypeFieldLink link);

    // Throws AssetLoadException if the file can't be loaded. A section of a kind
    // that has one file per asset is an error, listed by finalize().
    void loadFile(const std::filesystem::path &path, const IMetadataSource &source);

    // Loads the files of every kind registered with registerFiles(). A folder
    // that doesn't exist is empty. A file that can't be loaded is listed by
    // finalize().
    void loadFolder(const std::filesystem::path &root, const IMetadataSource &source);

    // Call once after all loadFile() and loadFolder() calls. Throws AssetLoadException listing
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

    // Invalid when the id is unknown. Look ids up once and keep the handle.
    template <typename TMetadata>
    AssetHandle<TMetadata> handle(const std::string &id) const { return repository<TMetadata>().handle(id); }

    // `handle` must be valid and come from this database.
    template <typename TMetadata>
    const TMetadata &get(AssetHandle<TMetadata> handle) const { return repository<TMetadata>().get(handle); }

    // The name TMetadata's section was registered with, for messages.
    template <typename TMetadata>
    const std::string &sectionName() const { return sectionNameOf(std::type_index(typeid(TMetadata))); }

    // World pixels per tile (EngineConfig::tileSize), the basis of every scale.
    int tileSize() const { return tileSize_; }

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
        Root,       // root[name] (engine-owned "archetypes")
        Files       // not in metadata files: one file per entry
    };

    // One section's accumulated entries, as finalize() hands them to its builder.
    struct SectionInput
    {
        const std::string &name;
        const nlohmann::json &entries;                              // id -> entry
        const std::unordered_map<std::string, std::string> &files; // id -> source file

        const std::string &fileOf(const std::string &id) const { return files.at(id); }
    };

    // One section's parsed entries, between parsing and building.
    class ParsedSection
    {
    public:
        virtual ~ParsedSection() = default;
        // Runs the validator on every parsed entry, in id order.
        virtual void validate(const SectionInput &in, const AssetLookup &lookup,
                              std::vector<std::string> &errors) const = 0;
        virtual std::unique_ptr<IAssetRepository> build() = 0;
    };

    template <typename TMetadata>
    class ParsedSectionOf final : public ParsedSection
    {
    public:
        using Validator = std::function<void(const TMetadata &, ValidationContext &)>;

        // wholeFile: every entry is a file of its own (registerFiles).
        explicit ParsedSectionOf(Validator validate, bool wholeFile = false)
            : validate_(std::move(validate)), wholeFile_(wholeFile)
        {
        }

        void validate(const SectionInput &in, const AssetLookup &lookup,
                      std::vector<std::string> &errors) const override
        {
            for (auto it = in.entries.begin(); it != in.entries.end(); ++it)
            {
                auto found = entries.find(it.key());
                if (found == entries.end())
                    continue; // failed to parse; its error is listed already
                ValidationContext ctx =
                    wholeFile_ ? ValidationContext::forFile(in.fileOf(it.key()), in.name, it.key(), &lookup)
                               : ValidationContext(in.fileOf(it.key()), in.name, it.key(), &lookup);
                validate_(found->second, ctx);
                errors.insert(errors.end(), ctx.errors().begin(), ctx.errors().end());
            }
        }

        std::unique_ptr<IAssetRepository> build() override
        {
            return std::make_unique<ComponentAssetRepository<TMetadata>>(std::move(entries));
        }

        std::unordered_map<std::string, TMetadata> entries;

    private:
        Validator validate_;
        bool wholeFile_;
    };

    // Parses one section, appending an error per entry whose parser throws.
    using SectionParser =
        std::function<std::unique_ptr<ParsedSection>(const SectionInput &in, std::vector<std::string> &errors)>;

    struct Section
    {
        SectionScope scope;
        std::type_index type;
        FileDefaults defaults;
        SectionParser parse;
        nlohmann::json entries = nlohmann::json::object();  // accumulated until finalize()
        std::unordered_map<std::string, std::string> files; // id -> the file its entry came from
        std::string folder; // SectionScope::Files only
        std::string suffix; // SectionScope::Files only
    };

    // Parses every entry in id order (a throwing parser becomes an error);
    // the result validates with `validate` later.
    template <typename TMetadata, typename Parser, typename Validator>
    static SectionParser makeParser(Parser parse, Validator validate)
    {
        return [parse = std::move(parse), validate = std::move(validate)](
                   const SectionInput &in, std::vector<std::string> &errors) -> std::unique_ptr<ParsedSection>
        {
            auto parsed = std::make_unique<ParsedSectionOf<TMetadata>>(validate);
            for (auto it = in.entries.begin(); it != in.entries.end(); ++it)
            {
                try
                {
                    parsed->entries.emplace(it.key(), parse(it.key(), it.value()));
                }
                catch (const std::exception &e)
                {
                    errors.push_back(ValidationContext::format(in.fileOf(it.key()), in.name, it.key(), e.what()));
                }
            }
            return parsed;
        };
    }

    // As makeParser, for registerFiles(): every problem of a file is listed.
    template <typename TMetadata, typename Read, typename Validator>
    static SectionParser makeFileParser(Read read, Validator validate)
    {
        return [read = std::move(read), validate = std::move(validate)](
                   const SectionInput &in, std::vector<std::string> &errors) -> std::unique_ptr<ParsedSection>
        {
            auto parsed = std::make_unique<ParsedSectionOf<TMetadata>>(validate, true);
            for (auto it = in.entries.begin(); it != in.entries.end(); ++it)
            {
                std::vector<std::string> problems;
                JsonReader reader(it.value(), "", problems);
                TMetadata metadata = read(reader, it.key());
                reader.finish();
                if (problems.empty())
                    parsed->entries.emplace(it.key(), std::move(metadata));
                for (const std::string &problem : problems)
                    errors.push_back(in.fileOf(it.key()) + ": " + problem);
            }
            return parsed;
        };
    }

    class Lookup;

    const std::string &sectionNameOf(std::type_index type) const;
    Section &addSection(std::string name, SectionScope scope, std::type_index type, FileDefaults defaults,
                    SectionParser parse);
    using ArchetypeFieldTable = std::unordered_map<std::string, ArchetypeFieldLink>;

    // Engine fields, then each field in name order: fields in `fields` are
    // linked, others are errors.
    static void validateArchetype(const ArchetypeFieldTable &fields, const ArchetypeDefinition &archetype,
                                  ValidationContext &ctx);
    const IAssetRepository *findRepository(std::type_index type) const;

    // On the heap: parsers capture it, and the database may be moved.
    std::unique_ptr<IAssetResolver> resolver_;
    std::unordered_map<std::string, Section> sections_;
    // On the heap: the archetype section's validator holds it, and the
    // database may be moved (Application returns it from a function).
    std::shared_ptr<ArchetypeFieldTable> archetypeFields_ = std::make_shared<ArchetypeFieldTable>();
    std::unordered_map<std::type_index, std::unique_ptr<IAssetRepository>> repositories_;
    std::vector<std::string> loadErrors_; // from loadFolder(), listed by finalize()
    int tileSize_;
    bool finalized_ = false;
};
