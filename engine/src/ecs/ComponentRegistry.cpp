#include "engine/ecs/ComponentRegistry.h"
#include <algorithm>
#include "engine/utility/Assert.h"

namespace engine
{
void ComponentRegistry::addEntry(Entry entry)
{
    ENGINE_ASSERT_MSG(!entry.name.empty(), "ComponentRegistry::add: empty component name");
    ENGINE_ASSERT_MSG(!contains(entry.name), "ComponentRegistry::add: duplicate component '" + entry.name + "'");
    ENGINE_ASSERT_MSG(std::none_of(entries_.begin(), entries_.end(), [&](const Entry &e) { return e.def == entry.def; }),
                      "ComponentRegistry::add: '" + entry.name + "' reuses another component's definition type");
    entries_.push_back(std::move(entry));
}

bool ComponentRegistry::contains(std::string_view name) const
{
    return std::any_of(entries_.begin(), entries_.end(), [&](const Entry &e) { return e.name == name; });
}

Result<ComponentDefs, std::vector<std::string>> ComponentRegistry::parse(const nlohmann::json &components,
                                                                         const std::string &path,
                                                                         const AssetDatabase &assets) const
{
    using ParseResult = Result<ComponentDefs, std::vector<std::string>>;

    std::vector<std::string> errors;
    ComponentDefs defs = read(components, path, assets, JsonReader::MissingKeys::Report, errors);
    if (!errors.empty())
        return ParseResult::Err(std::move(errors));
    return ParseResult::Ok(std::move(defs));
}

std::vector<std::string> ComponentRegistry::templateErrors(const nlohmann::json &components,
                                                           const std::string &path, const AssetDatabase &assets) const
{
    std::vector<std::string> errors;
    // A template has no definitions of its own.
    (void)read(components, path, assets, JsonReader::MissingKeys::Allow, errors);
    return errors;
}

ComponentDefs ComponentRegistry::read(const nlohmann::json &components, const std::string &path,
                                      const AssetDatabase &assets, JsonReader::MissingKeys missingKeys, std::vector<std::string> &errors) const
{
    ComponentDefs defs;
    JsonReader names(components, path, errors);
    if (!names.ok())
        return defs;

    // Every component is parsed before the first check, so a check can look at
    // the others (ComponentCheck::def). Errors still come out component by
    // component, in registration order.
    struct Parsed
    {
        std::size_t entry;
        std::string path;
        std::any def;
        bool ok;
        std::vector<std::string> errors;
    };
    std::vector<Parsed> parsed;
    for (std::size_t i = 0; i < entries_.size(); ++i)
    {
        const Entry &entry = entries_[i];
        const auto value = components.find(entry.name);
        if (value == components.end())
            continue;

        Parsed &p = parsed.emplace_back();
        p.entry = i;
        p.path = path.empty() ? entry.name : path + "." + entry.name;
        JsonReader in(*value, p.path, p.errors, missingKeys);
        p.def = entry.parse(in);
        in.finish();
        p.ok = in.ok();
        if (p.ok)
            defs.slots_.push_back({i, p.def});
    }

    for (const Parsed &p : parsed)
    {
        errors.insert(errors.end(), p.errors.begin(), p.errors.end());
        if (!p.ok)
            continue; // the definition holds placeholder values; checking them would report nonsense
        ComponentCheck check(p.path, components, assets, missingKeys, defs, errors);
        entries_.at(p.entry).check(p.def, check);
    }

    for (auto it = components.begin(); it != components.end(); ++it)
        if (!contains(it.key()))
            names.error(it.key(), "unknown component");
    return defs;
}

void ComponentRegistry::spawn(const ComponentDefs &defs, Registry &registry, EntityID entity,
                              const AssetDatabase &assets) const
{
    SpawnContext ctx(registry, entity, assets, defs);
    for (const ComponentDefs::Slot &slot : defs.slots_)
        entries_.at(slot.entry).spawn(slot.def, ctx);
}

} // namespace engine
