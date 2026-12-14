#include "engine/assets/AssetDatabase.h"

#include <algorithm>
#include <format>

#include "engine/assets/AssetFiles.h"
#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/utility/EngineExceptions.h"
#include "engine/logging/Logger.h"

namespace
{
    // File-level "defaults" (e.g. shared texture path) get merged into
    // every entry in a section before that entry is handed to fromJson,
    // so per-entry overrides still win.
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
    : resolver_(std::make_unique<FileSystemAssetResolver>(config.assetRoot)), tileSize_(config.tileSize)
{
    LOG_INFO(std::format("Initializing Asset Database (asset root '{}')...", config.assetRoot.generic_string()));

    // Engine-owned sections. Texture references become file paths here, so
    // the renderer gets paths it can open; a reference that leaves the root
    // or names a missing file is a content error of its entry.
    const IAssetResolver *resolver = resolver_.get();
    registerSection<RenderAssetMetadata>(
        "Render",
        [tileSize = config.tileSize, resolver](const std::string &id, const nlohmann::json &entry)
        {
            RenderAssetMetadata meta = RenderAssetMetadata::fromJson(id, entry, tileSize);
            if (!meta.RenderData.texturePath.empty())
                meta.RenderData.texturePath =
                    resolver->resolveChecked(meta.RenderData.texturePath, "texture").generic_string();
            return meta;
        },
        &RenderAssetMetadata::validate, FileDefaults::Apply);
    registerSection<CollisionAssetMetadata>("Collision", &CollisionAssetMetadata::fromJson,
                                            &CollisionAssetMetadata::validate);
    registerSection<AnimationAssetMetadata>(
        "Animation",
        [resolver](const std::string &id, const nlohmann::json &entry)
        {
            AnimationAssetMetadata meta = AnimationAssetMetadata::fromJson(id, entry);
            if (!meta.texturePath.empty())
                meta.texturePath = resolver->resolveChecked(meta.texturePath, "texture").generic_string();
            return meta;
        },
        &AnimationAssetMetadata::validate, FileDefaults::Apply);
    addSection("archetypes", SectionScope::Root, std::type_index(typeid(ArchetypeDefinition)), FileDefaults::Ignore,
               makeParser<ArchetypeDefinition>(&ArchetypeDefinition::fromJson,
                                               [fields = archetypeFields_](const ArchetypeDefinition &archetype,
                                                                           ValidationContext &ctx)
                                               { validateArchetype(*fields, archetype, ctx); }));

    registerFiles<Sheet>("Sheet", "sheets", ".sheet.json", [tileSize = config.tileSize, resolver](JsonReader &in, const std::string &)
                         { return Sheet::read(in, *resolver, tileSize); });
    registerFiles<AnimationSet>("AnimationSet", "animations", ".anim.json",
                                [tileSize = config.tileSize, resolver](JsonReader &in, const std::string &)
                                { return AnimationSet::read(in, *resolver, tileSize); });
}

// What validators see of the other sections during finalize(): the ids
// accumulated by loadFile, each with the index its entry gets in the
// repository (repositories store entries in id order).
class AssetDatabase::Lookup final : public AssetLookup
{
public:
    explicit Lookup(const std::unordered_map<std::string, Section> &sections)
    {
        for (const auto &[name, section] : sections)
        {
            Ids &ids = byType_[section.type];
            ids.section = &name;
            std::uint32_t index = 0;
            for (auto it = section.entries.begin(); it != section.entries.end(); ++it) // key order
                ids.index.emplace(it.key(), index++);
        }
    }

    const std::string *sectionName(std::type_index type) const override
    {
        auto it = byType_.find(type);
        return it == byType_.end() ? nullptr : it->second.section;
    }

    std::optional<std::uint32_t> indexOf(std::type_index type, const std::string &id) const override
    {
        auto it = byType_.find(type);
        if (it == byType_.end())
            return std::nullopt;
        auto found = it->second.index.find(id);
        return found == it->second.index.end() ? std::nullopt : std::optional<std::uint32_t>(found->second);
    }

    bool anyIdStartsWith(std::type_index type, std::string_view prefix) const override
    {
        auto it = byType_.find(type);
        if (it == byType_.end())
            return false;
        return std::ranges::any_of(it->second.index, [prefix](const auto &entry)
                                   { return entry.first.starts_with(prefix); });
    }

private:
    struct Ids
    {
        const std::string *section = nullptr;
        std::unordered_map<std::string, std::uint32_t> index;
    };
    std::unordered_map<std::type_index, Ids> byType_;
};

void AssetDatabase::registerArchetypeField(std::string field, ArchetypeFieldLink link)
{
    ENGINE_ASSERT_MSG(!finalized_, "AssetDatabase: archetype field '" + field + "' registered after finalize()");
    ENGINE_ASSERT_MSG(field != "render" && field != "collision" && field != "animation",
                      "AssetDatabase: archetype field '" + field + "' is an engine field");
    ENGINE_ASSERT_MSG(static_cast<bool>(link), "AssetDatabase: archetype field '" + field + "' has no link check");
    const bool added = archetypeFields_->emplace(field, std::move(link)).second;
    ENGINE_ASSERT_MSG(added, "AssetDatabase: archetype field '" + field + "' registered twice");
}

void AssetDatabase::validateArchetype(const ArchetypeFieldTable &table, const ArchetypeDefinition &archetype,
                                      ValidationContext &ctx)
{
    if (archetype.renderId)
        (void)ctx.require<RenderAssetMetadata>(*archetype.renderId, "render");
    if (archetype.collisionId)
        (void)ctx.require<CollisionAssetMetadata>(*archetype.collisionId, "collision");
    // "animation" names a clip set: packed strips "<set>_<clip>" (AnimationSystem).
    if (archetype.animationId && !ctx.anyIdStartsWith<AnimationAssetMetadata>(*archetype.animationId + "_"))
        ctx.unknownReference("Animation set", *archetype.animationId, "animation");

    std::vector<std::string> fields;
    for (const auto &[field, value] : archetype.fields)
        fields.push_back(field);
    std::sort(fields.begin(), fields.end());
    for (const std::string &field : fields)
    {
        auto link = table.find(field);
        if (link == table.end())
            ctx.error("unknown field '" + field + "'");
        else
            link->second(archetype.fields.at(field), ctx);
    }
}

AssetDatabase::Section &AssetDatabase::addSection(std::string name, SectionScope scope, std::type_index type, FileDefaults defaults,
                               SectionParser parse)
{
    ENGINE_ASSERT_MSG(!finalized_, "AssetDatabase: section '" + name + "' registered after finalize()");
    ENGINE_ASSERT_MSG(!sections_.contains(name), "AssetDatabase: section '" + name + "' registered twice");
    for (const auto &[otherName, other] : sections_)
        ENGINE_ASSERT_MSG(other.type != type, "AssetDatabase: section '" + name + "' reuses the metadata type of '" +
                                                  otherName + "'");

    return sections_.emplace(std::move(name), Section{scope, type, defaults, std::move(parse), {}, {}, {}, {}})
        .first->second;
}

const std::string &AssetDatabase::sectionNameOf(std::type_index type) const
{
    const auto it = std::ranges::find_if(sections_, [type](const auto &entry) { return entry.second.type == type; });
    ENGINE_ASSERT_MSG(it != sections_.end(), std::string("AssetDatabase: no section registered for ") + type.name());
    return it->first;
}

void AssetDatabase::loadFolder(const std::filesystem::path &root, const IMetadataSource &source)
{
    ENGINE_ASSERT_MSG(!finalized_, "AssetDatabase: loadFolder(" + root.string() + ") after finalize()");
    for (auto &[name, section] : sections_)
    {
        if (section.scope != SectionScope::Files)
            continue;
        for (const AssetFile &file : findAssetFiles(root / section.folder, section.suffix))
        {
            const std::string path = file.path.generic_string();
            Result<nlohmann::json, AssetError> loaded = source.load(file.path);
            if (!loaded)
            {
                loadErrors_.push_back(path + ": " + loaded.error().context);
                continue;
            }
            ENGINE_ASSERT_MSG(!section.entries.contains(file.id), "AssetDatabase: loadFolder() found '" + path + "' twice");
            section.entries[file.id] = std::move(loaded).value();
            section.files.emplace(file.id, path);
        }
    }
    std::sort(loadErrors_.begin(), loadErrors_.end()); // sections_ has no order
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
        if (section.scope == SectionScope::Files)
        {
            if (components.contains(name))
                loadErrors_.push_back(std::format("{}: components.{}: has one file per entry: {}/<id>{}", file, name,
                                                  section.folder, section.suffix));
            continue;
        }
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
        if (section == sections_.end() || section->second.scope == SectionScope::Root)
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

    // Parse every section, then validate and link every section, before
    // giving up, so one run lists every content error.
    std::vector<std::string> errors = std::move(loadErrors_);
    std::vector<std::unique_ptr<ParsedSection>> parsed;
    for (const std::string &name : names)
    {
        const Section &section = sections_.at(name);
        LOG_DEBUG(std::format("AssetDatabase: section '{}' has {} entries", name, section.entries.size()));
        parsed.push_back(section.parse(SectionInput{name, section.entries, section.files}, errors));
    }

    const Lookup lookup(sections_);
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        const Section &section = sections_.at(names[i]);
        parsed[i]->validate(SectionInput{names[i], section.entries, section.files}, lookup, errors);
    }

    if (!errors.empty())
    {
        std::string message = std::format("AssetDatabase: {} content error{}:", errors.size(),
                                          errors.size() == 1 ? "" : "s");
        for (const std::string &error : errors)
            message += "\n  " + error;
        throw AssetLoadException(message);
    }

    for (std::size_t i = 0; i < names.size(); ++i)
        repositories_.emplace(sections_.at(names[i]).type, parsed[i]->build());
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
