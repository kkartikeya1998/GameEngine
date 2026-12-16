#include "engine/ecs/PrefabLibrary.h"
#include <algorithm>
#include <format>
#include <optional>
#include <utility>
#include "engine/assets/AssetFiles.h"
#include "engine/assets/JsonReader.h"
#include "engine/ecs/components/PositionComponent.h"

namespace engine
{
namespace
{
    constexpr std::string_view kSuffix = ".prefab.json";
    constexpr const char *kComponents = "components";

    // Merges `patch` onto `components`. A null for a component that doesn't
    // exist would vanish in the merge, so a misspelt name is reported here.
    void mergeComponents(nlohmann::json &components, const nlohmann::json &patch, const ComponentRegistry &registry,
                         const std::string &path, std::vector<std::string> &errors)
    {
        for (auto it = patch.begin(); it != patch.end(); ++it)
            if (it.value().is_null() && !registry.contains(it.key()))
                errors.push_back(std::format("{}.{}: unknown component", path, it.key()));
        components.merge_patch(patch);
    }
}

// ---------------------------------------------------------------------------
// Loader — the state load() needs only while it runs.
// ---------------------------------------------------------------------------
class PrefabLibrary::Loader
{
public:
    explicit Loader(PrefabLibrary &library) : library_(library) {}

    std::vector<std::string> run(const std::filesystem::path &folder, const IMetadataSource &source)
    {
        for (const AssetFile &file : findAssetFiles(folder, kSuffix))
            files_.emplace(file.id, readFile(file, source));
        for (auto &[id, file] : files_)
            resolve(id, file);
        return std::move(errors_);
    }

private:
    enum class State
    {
        Unvisited,
        Visiting,
        Resolved,
        Broken // reported already; whatever extends it is skipped
    };

    struct File
    {
        std::string name; // as shown in errors
        std::optional<std::string> parent;
        bool isTemplate = false;
        nlohmann::json components; // this file's own, then merged with the parent's
        State state = State::Unvisited;
        std::vector<std::string> errors; // of the merged components, the inherited ones included
    };

    void report(const File &file, const std::string &message) { errors_.push_back(file.name + ": " + message); }

    File readFile(const AssetFile &asset, const IMetadataSource &source)
    {
        File file;
        file.name = asset.path.generic_string();
        file.state = State::Broken;

        const auto document = source.load(asset.path);
        if (!document.ok())
        {
            report(file, document.error().context);
            return file;
        }

        std::vector<std::string> errors;
        JsonReader in(document.value(), "", errors);
        if (document.value().contains("extends"))
            file.parent = in.required<std::string>("extends");
        file.isTemplate = in.optional("template", false);
        if (const nlohmann::json *components = in.object(kComponents))
            file.components = *components;
        if (in.ok())
            file.state = State::Unvisited;
        in.finish(); // an unknown key doesn't stop the components from being checked

        for (const std::string &error : errors)
            report(file, error);
        return file;
    }

    // Merges the file with its parents, parents first, then parses the result.
    void resolve(const std::string &id, File &file)
    {
        if (file.state != State::Unvisited)
            return;
        file.state = State::Visiting;

        const File *parent = nullptr;
        if (file.parent)
        {
            const auto found = files_.find(*file.parent);
            if (found == files_.end())
                report(file, std::format("extends: unknown prefab '{}'", *file.parent));
            else if (found->second.state == State::Visiting)
                report(file, "extends: cycle: " + describeCycle(id));
            else
            {
                resolve(found->first, found->second);
                if (found->second.state == State::Resolved)
                    parent = &found->second;
            }
            if (!parent)
            {
                file.state = State::Broken;
                return;
            }
        }

        nlohmann::json merged = parent ? parent->components : nlohmann::json::object();
        mergeComponents(merged, file.components, library_.components_, kComponents, file.errors);
        file.components = std::move(merged);
        compile(id, file);
        file.state = State::Resolved;

        for (const std::string &error : file.errors)
            if (!parent || std::find(parent->errors.begin(), parent->errors.end(), error) == parent->errors.end())
                report(file, error);
    }

    void compile(const std::string &id, File &file)
    {
        Prefab prefab{file.isTemplate, file.components, {}};
        if (file.isTemplate)
        {
            const std::vector<std::string> errors = 
                library_.components_.templateErrors(file.components, kComponents, library_.assets_);
            file.errors.insert(file.errors.end(), errors.begin(), errors.end());
        }
        else if (auto defs = library_.components_.parse(file.components, kComponents, library_.assets_);
                 defs.ok())
            prefab.defs = std::move(defs).value();
        else
            file.errors.insert(file.errors.end(), defs.error().begin(), defs.error().end());
        library_.prefabs_.emplace(id, std::move(prefab));
    }

    // "a -> b -> a", starting at a prefab that is part of the cycle.
    std::string describeCycle(const std::string &start) const
    {
        std::string text = start;
        std::string current = start;
        do
        {
            current = *files_.at(current).parent; // every prefab in a cycle has a parent
            text += " -> " + current;
        } while (current != start);
        return text;
    }

    PrefabLibrary &library_; // the loader lives inside load(), which owns the library
    std::map<std::string, File> files_;
    std::vector<std::string> errors_;
};

Result<PrefabLibrary, std::vector<std::string>> PrefabLibrary::load(const std::filesystem::path &folder,
                                                                    const IMetadataSource &source,
                                                                    const ComponentRegistry &components,
                                                                    const AssetDatabase &assets)
{
    using LoadResult = Result<PrefabLibrary, std::vector<std::string>>;

    PrefabLibrary library(components, assets);
    std::vector<std::string> errors = Loader(library).run(folder, source);
    if (!errors.empty())
        return LoadResult::Err(std::move(errors));
    return LoadResult::Ok(std::move(library));
}

Result<EntityID, AssetError> PrefabLibrary::spawn(Registry &registry, std::string_view id, Vec2f position) const
{
    using SpawnResult = Result<EntityID, AssetError>;

    const auto found = prefabs_.find(id);
    if (found == prefabs_.end())
        return SpawnResult::Err({AssetErrorCode::UnknownId, std::string(id), "unknown prefab"});
    if (found->second.isTemplate)
        return SpawnResult::Err({AssetErrorCode::SchemaMismatch, std::string(id), "a template can't be spawned alone"});
    return SpawnResult::Ok(spawn(registry, found->second.defs, position));
}

EntityID PrefabLibrary::spawn(Registry &registry, const ComponentDefs &defs, Vec2f position) const
{
    const EntityID entity = registry.create();
    registry.add<PositionComponent>(entity, position.x, position.y);
    components_.spawn(defs, registry, entity, assets_);
    return entity;
}

void PrefabLibrary::apply(Registry &registry, EntityID entity, const ComponentDefs &defs) const
{
    components_.spawn(defs, registry, entity, assets_);
}

Result<ComponentDefs, std::vector<std::string>> PrefabLibrary::compile(std::string_view id,
                                                                       const nlohmann::json &overrides,
                                                                       const std::string &path) const
{
    using CompileResult = Result<ComponentDefs, std::vector<std::string>>;

    const std::string prefix = path.empty() ? "" : path + ".";
    const std::string componentsPath = prefix + kComponents;

    std::vector<std::string> errors;
    const auto found = prefabs_.find(id);
    if (found == prefabs_.end())
        errors.push_back(std::format("{}prefab: unknown prefab '{}'", prefix, id));
    const JsonReader shape(overrides, componentsPath, errors); // reports anything but an object
    if (!errors.empty())
        return CompileResult::Err(std::move(errors));

    nlohmann::json merged = found->second.components;
    mergeComponents(merged, overrides, components_, componentsPath, errors);
    auto defs = components_.parse(merged, componentsPath, assets_);
    if (!defs.ok())
        errors.insert(errors.end(), defs.error().begin(), defs.error().end());
    if (!errors.empty())
        return CompileResult::Err(std::move(errors));
    return defs;
}

} // namespace engine
