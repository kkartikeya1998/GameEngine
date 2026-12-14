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
#include <utility>
#include <vector>

#include "engine/assets/JsonReader.h"
#include "engine/assets/ValidationContext.h"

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
    TypeCheck(ValidationContext &ctx, std::string path) : ctx_(ctx), path_(std::move(path)) {}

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

private:
    std::string pathOf(std::string_view field) const { return std::format("{}.{}", path_, field); }

    ValidationContext &ctx_; // the caller's, which outlives this check
    std::string path_;
};

// ---------------------------------------------------------------------------
// TypeRegistry<TBase> — the types of one kind of typed list entry (interaction
// steps, item effects) by their "type" string: how each is read from JSON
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
    using Parser = std::function<T(JsonReader &in)>;
    // Checks values and references of an entry that was read without a problem.
    template <typename T>
    using Validator = std::function<void(const T &entry, TypeCheck &check)>;

    explicit TypeRegistry(TypeRegistryNames names) : names_(std::move(names)) {}

    // Registers `type`. Adding a type twice throws std::logic_error.
    template <typename T>
        requires std::derived_from<T, TBase>
    void add(std::string type, Parser<T> parse, Validator<T> validate = {})
    {
        if (contains(type))
            throw std::logic_error(std::format("TypeRegistry: {} type '{}' added twice", names_.label, type));
        Entry entry;
        entry.parse = [type, parse = std::move(parse)](JsonReader &in)
        {
            auto parsed = std::make_shared<T>(parse(in));
            parsed->type = type;
            return std::shared_ptr<const TBase>(std::move(parsed));
        };
        if (validate)
            entry.validate = [validate = std::move(validate)](const TBase &base, TypeCheck &check)
            { validate(static_cast<const T &>(base), check); }; // only this entry's parser made it
        entries_.emplace(std::move(type), std::move(entry));
    }

    // Reads the required list of the object `in` reads. An entry with a problem
    // (an unknown type, a missing, unknown or wrong key) is reported and left out.
    List parseList(JsonReader &in) const
    {
        List list;
        in.forEachObject(names_.list,
                         [&](JsonReader &entry)
                         {
                             if (std::shared_ptr<const TBase> parsed = parse(entry))
                                 list.push_back(std::move(parsed));
                         });
        return list;
    }

    // Runs the validator of each entry's type, if it has one.
    void validateList(const List &list, ValidationContext &ctx) const
    {
        for (std::size_t i = 0; i < list.size(); ++i)
        {
            const auto it = entries_.find(list[i]->type);
            if (it == entries_.end() || !it->second.validate)
                continue; // parseList() made every entry, so the type is known
            TypeCheck check(ctx, std::format("{}[{}]", names_.list, i));
            it->second.validate(*list[i], check);
        }
    }

    bool contains(std::string_view type) const { return entries_.find(type) != entries_.end(); }

private:
    struct Entry
    {
        std::function<std::shared_ptr<const TBase>(JsonReader &)> parse;
        std::function<void(const TBase &, TypeCheck &)> validate; // empty = nothing to check
    };

    // Null after reporting a problem.
    std::shared_ptr<const TBase> parse(JsonReader &in) const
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
        std::shared_ptr<const TBase> parsed = it->second.parse(in);
        in.finish();
        return in.ok() ? parsed : nullptr;
    }

    TypeRegistryNames names_;
    std::map<std::string, Entry, std::less<>> entries_;
};
