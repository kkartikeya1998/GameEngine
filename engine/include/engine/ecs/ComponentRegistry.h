#pragma once
#include <any>
#include <concepts>
#include <functional>
#include <string>
#include <string_view>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/JsonReader.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/SpawnContext.h"
#include "engine/utility/Result.h"
#include "external/json.hpp"

namespace engine
{
// ---------------------------------------------------------------------------
// ComponentCheck — where a component's check function reports bad values, as
// "<path of the component>: <message>", and looks up what they refer to.
// ---------------------------------------------------------------------------
class ComponentCheck
{
public:
    // `siblings` is the "components" object the component stands in, and
    // `defs` what of it parsed.
    ComponentCheck(std::string path, const nlohmann::json &siblings, const AssetDatabase &assets,
                   JsonReader::MissingKeys missingKeys, const ComponentDefs &defs, std::vector<std::string> &errors)
        : path_(std::move(path)), siblings_(siblings), assets_(assets), missingKeys_(missingKeys), defs_(defs),
          errors_(errors)
    {
    }

    void error(std::string_view message) { errors_.push_back(path_ + ": " + std::string(message)); }

    // A problem with one key of the component.
    void errorAt(std::string_view key, std::string_view message)
    {
        errors_.push_back(path_ + "." + std::string(key) + ": " + std::string(message));
    }

    // Reports `message` unless `condition` holds.
    void expect(bool condition, std::string_view message)
    {
        if (!condition)
            error(message);
    }

    // The asset that `key` refers to, or null after reporting an unknown id.
    template <typename TMetadata>
    const TMetadata *require(std::string_view key, const std::string &id)
    {
        const TMetadata *found = assets_.find<TMetadata>(id);
        if (!found)
            errorAt(key, "unknown " + assets_.sectionName<TMetadata>() + " '" + id + "'");
        return found;
    }

    // Reports `message` unless the entity also has the component `name`. Not
    // in a template, which may get it from whatever extends it.
    void requireComponent(std::string_view name, std::string_view message)
    {
        if (missingKeys_ == JsonReader::MissingKeys::Report && !siblings_.contains(name))
            error(message);
    }

    // The definition of another component of the same entity, null if it has
    // none or it didn't parse. Every component is parsed before the first
    // check, whatever the registration order. In a template it may also be
    // missing because whatever extends the template supplies it.
    template <typename TDef>
    const TDef *def() const
    {
        return defs_.find<TDef>();
    }

private:
    std::string path_;
    // References: the check lives for one check call inside ComponentRegistry::parse.
    const nlohmann::json &siblings_;
    const AssetDatabase &assets_;
    JsonReader::MissingKeys missingKeys_;
    const ComponentDefs &defs_;
    std::vector<std::string> &errors_;
};

// ---------------------------------------------------------------------------
// ComponentRegistry — the components content may use, by name (D45).
//
// One add() says everything about a component:
//   parse(JsonReader &) -> TDef             what the file says
//   check(const TDef &, ComponentCheck &)   whether the values make sense
//   spawn(const TDef &, SpawnContext &)     adds the ECS component(s)
//
// TDef is the authored data, not the ECS component: runtime state can't be
// written in a file. Each component has its own TDef (copyable), because
// SpawnContext::def finds a component by it.
//
// Components are added during setup only; the registry is const afterwards.
// ---------------------------------------------------------------------------
class ComponentRegistry
{
public:
    // Asserts if the name or TDef is already registered. Spawn functions run
    // in the order their components were added.
    template <typename TDef, typename Parse, typename Check, typename Spawn>
        requires std::convertible_to<std::invoke_result_t<Parse &, JsonReader &>, TDef> &&
                 std::invocable<Check &, const TDef &, ComponentCheck &> &&
                 std::invocable<Spawn &, const TDef &, SpawnContext &>
    void add(std::string name, Parse parse, Check check, Spawn spawn)
    {
        addEntry(Entry{
            std::move(name), std::type_index(typeid(TDef)),
            [parse = std::move(parse)](JsonReader &in) { return std::any(std::in_place_type<TDef>, parse(in)); },
            [check = std::move(check)](const std::any &def, ComponentCheck &out)
            { check(*std::any_cast<TDef>(&def), out); },
            [spawn = std::move(spawn)](const std::any &def, SpawnContext &ctx)
            { spawn(*std::any_cast<TDef>(&def), ctx); }});
    }

    // Parses and checks a "components" object ({"<name>": {...}}) that stands at
    // `path` in its file. On failure the error lists every problem of every
    // component as "<path>: <message>", unknown names and keys included. A
    // component that doesn't parse isn't checked. References are checked
    // against `assets`, which must be finalized.
    Result<ComponentDefs, std::vector<std::string>> parse(const nlohmann::json &components, const std::string &path,
                                                          const AssetDatabase &assets) const;

    // The errors of an incomplete "components" object (a template prefab): as
    // parse(), except that missing required keys are allowed. A component with
    // a missing key isn't checked.
    std::vector<std::string> templateErrors(const nlohmann::json &components, const std::string &path,
                                            const AssetDatabase &assets) const;

    // Adds the components to `entity`, which must be alive. Reads no JSON.
    // `defs` must come from this registry's parse().
    void spawn(const ComponentDefs &defs, Registry &registry, EntityID entity, const AssetDatabase &assets) const;

    bool contains(std::string_view name) const;

private:
    struct Entry
    {
        std::string name;
        std::type_index def;
        std::function<std::any(JsonReader &)> parse;
        std::function<void(const std::any &, ComponentCheck &)> check;
        std::function<void(const std::any &, SpawnContext &)> spawn;
    };

    void addEntry(Entry entry);
    // The components that parse and pass their check; everything else is in `errors`.
    ComponentDefs read(const nlohmann::json &components, const std::string &path, const AssetDatabase &assets,
                       JsonReader::MissingKeys missingKeys, std::vector<std::string> &errors) const;

    std::vector<Entry> entries_;
};

} // namespace engine
