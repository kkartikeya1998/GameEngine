#pragma once

#include <concepts>
#include <cstddef>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

#include "engine/assets/JsonReader.h"
#include "engine/assets/ValidationContext.h"

namespace pokemon_rpg
{
// How a TypeRegistry names things: {"step", "steps"} reads the list "steps" and
// says "steps[2].type: unknown step type 'dance'".
struct TypeRegistryNames
{
    std::string label; // one entry
    std::string list;  // the JSON key of the list
};

// Where a validator reports problems with one entry of a typed list, at the
// path "<list>[<index>].<field>".
class TypeCheck
{
public:
    TypeCheck(engine::ValidationContext &ctx, std::string path) : ctx_(ctx), path_(std::move(path)) {}

    // Reports `message` at `field` unless ok.
    void expect(bool ok, std::string_view field, std::string_view message)
    {
        if (!ok)
            ctx_.errorAt(pathOf(field), message);
    }

    // Reports an `id` that names no T.
    template <typename T>
    void require(const std::string &id, std::string_view field)
    {
        (void)ctx_.require<T>(id, pathOf(field)); // the handle isn't stored
    }

    // A check of the entry's value at `field`, e.g. the entries of a nested
    // list ("then[0]").
    TypeCheck at(std::string_view field) const { return TypeCheck(ctx_, pathOf(field)); }

    engine::ValidationContext &context() const { return ctx_; }
    const std::string &path() const { return path_; }

private:
    std::string pathOf(std::string_view field) const { return std::format("{}.{}", path_, field); }

    engine::ValidationContext &ctx_; // the caller's, which outlives this check
    std::string path_;
};

// ---------------------------------------------------------------------------
// TypeRegistry<TBase> — the types of one kind of typed entry (interaction
// steps, item effects, move motions) by their "type" string: how each is read from JSON
// and checked at load (S18 validation, S19 links). TBase is the entries' base
// struct: polymorphic, with a `std::string type` member the registry sets.
// Entries are immutable after parsing; behaviour lives in the domain layer,
// keyed by the C++ type (D31, D32).
// ---------------------------------------------------------------------------
template <typename TBase>
class TypeRegistry
{
public:
    using List = std::vector<std::shared_ptr<const TBase>>;

    // Reads the keys of one entry other than "type" and reports problems to the
    // reader. The registry calls finish(), so an unread key is an error.
    template <typename T>
    using Parser = std::function<T(engine::JsonReader &in)>;
    // Checks values and references of an entry that was read without a problem.
    template <typename T>
    using Validator = std::function<void(const T &entry, TypeCheck &check)>;

    // For an entry that holds lists of entries of the same registry (D46): its
    // parser reads them with parseList(in, key) and its validator checks them
    // with validateList(list, check.at(key)), both on the registry it is given.
    // That is the registry that parses the entry, so a copy with more types
    // reads them in nested lists too.
    template <typename T>
    using NestedParser = std::function<T(engine::JsonReader &in, const TypeRegistry &registry)>;
    template <typename T>
    using NestedValidator = std::function<void(const T &entry, TypeCheck &check, const TypeRegistry &registry)>;

    explicit TypeRegistry(TypeRegistryNames names) : names_(std::move(names)) {}

    // Registers `type`. Adding a type twice throws std::logic_error.
    template <typename T>
        requires std::derived_from<T, TBase>
    void add(std::string type, Parser<T> parse, Validator<T> validate = {})
    {
        NestedValidator<T> nested;
        if (validate)
            nested = [validate = std::move(validate)](const T &entry, TypeCheck &check, const TypeRegistry &)
            { validate(entry, check); };
        addNested<T>(std::move(type),
                     [parse = std::move(parse)](engine::JsonReader &in, const TypeRegistry &) { return parse(in); },
                     std::move(nested));
    }

    // Registers `type`, whose entries hold lists of entries (see NestedParser).
    template <typename T>
        requires std::derived_from<T, TBase>
    void addNested(std::string type, NestedParser<T> parse, NestedValidator<T> validate = {})
    {
        if (contains(type))
            throw std::logic_error(std::format("TypeRegistry: {} type '{}' added twice", names_.label, type));
        Entry entry;
        entry.cppType = std::type_index(typeid(T));
        entry.parse = [type, parse = std::move(parse)](engine::JsonReader &in, const TypeRegistry &registry)
        {
            auto parsed = std::make_shared<T>(parse(in, registry));
            parsed->type = type;
            return std::shared_ptr<const TBase>(std::move(parsed));
        };
        if (validate)
            entry.validate = [validate = std::move(validate)](const TBase &base, TypeCheck &check,
                                                              const TypeRegistry &registry)
            { validate(static_cast<const T &>(base), check, registry); }; // only this entry's parser made it
        entries_.emplace(std::move(type), std::move(entry));
    }

    // Reads the required list of the object `in` reads. An entry with a problem
    // (an unknown type, a missing, unknown or wrong key) is reported and left out.
    List parseList(engine::JsonReader &in) const { return parseList(in, names_.list); }

    // The same for the list at `key`, e.g. a branch of an entry.
    List parseList(engine::JsonReader &in, std::string_view key) const
    {
        List list;
        in.forEachObject(key,
                         [&](engine::JsonReader &entry)
                         {
                             if (std::shared_ptr<const TBase> parsed = parse(entry))
                                 list.push_back(std::move(parsed));
                         });
        return list;
    }

    // Reads the one required entry at `key` (e.g. a move's "motion"). Null
    // after reporting a problem, as for an entry of a list.
    std::shared_ptr<const TBase> parseEntry(engine::JsonReader &in, std::string_view key) const
    {
        engine::JsonReader entry = in.child(key);
        if (!entry.ok())
            return nullptr; // reported: missing or not an object
        return parse(entry);
    }

    // Runs the validator of the entry's type, if it has one, reporting at
    // "<path>.<field>" (e.g. "motion.range").
    void validateEntry(const TBase &entry, engine::ValidationContext &ctx, std::string_view path) const
    {
        const auto it = entries_.find(entry.type);
        if (it == entries_.end() || !it->second.validate)
            return; // parseEntry() made it, so the type is known
        TypeCheck check(ctx, std::string(path));
        it->second.validate(entry, check, *this);
    }

    // Runs the validator of each entry's type, if it has one.
    void validateList(const List &list, engine::ValidationContext &ctx) const
    {
        validateList(list, ctx, names_.list);
    }

    // The same for a nested list, at the path `check` stands for, e.g.
    // "steps[0].then": its entries report at "steps[0].then[1].item".
    void validateList(const List &list, const TypeCheck &check) const
    {
        validateList(list, check.context(), check.path());
    }

    bool contains(std::string_view type) const { return entries_.find(type) != entries_.end(); }

    // Each type's name and C++ type, in name order: what a TypeDispatcher in
    // the domain needs a handler for (its missing()).
    std::vector<std::pair<std::string, std::type_index>> types() const
    {
        std::vector<std::pair<std::string, std::type_index>> out;
        for (const auto &[name, entry] : entries_)
            out.emplace_back(name, entry.cppType);
        return out;
    }

private:
    struct Entry
    {
        std::type_index cppType = typeid(void); // the T it was added with
        std::function<std::shared_ptr<const TBase>(engine::JsonReader &, const TypeRegistry &)> parse;
        std::function<void(const TBase &, TypeCheck &, const TypeRegistry &)> validate; // empty = nothing to check
    };

    void validateList(const List &list, engine::ValidationContext &ctx, std::string_view path) const
    {
        for (std::size_t i = 0; i < list.size(); ++i)
        {
            const auto it = entries_.find(list[i]->type);
            if (it == entries_.end() || !it->second.validate)
                continue; // parseList() made every entry, so the type is known
            TypeCheck check(ctx, std::format("{}[{}]", path, i));
            it->second.validate(*list[i], check, *this);
        }
    }

    // Null after reporting a problem.
    std::shared_ptr<const TBase> parse(engine::JsonReader &in) const
    {
        const std::string type = in.required<std::string>("type");
        if (!in.ok())
            return nullptr;
        const auto it = entries_.find(type);
        if (it == entries_.end())
        {
            in.error("type", std::format("unknown {} type '{}'", names_.label, type));
            return nullptr; // finish() would call every other key unknown
        }
        std::shared_ptr<const TBase> parsed = it->second.parse(in, *this);
        in.finish();
        return in.ok() ? parsed : nullptr;
    }

    TypeRegistryNames names_;
    std::map<std::string, Entry, std::less<>> entries_;
};

} // namespace pokemon_rpg
