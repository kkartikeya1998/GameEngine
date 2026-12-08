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

#include "engine/assets/ValidationContext.h"
#include "external/json.hpp"

// How a TypeRegistry names things in messages, e.g. {"InteractionAssetMetadata",
// "step", "steps"}: "InteractionAssetMetadata: unknown step type: dance",
// "step 2 (wait): ...", "steps[2].itemId".
struct TypeRegistryNames
{
    std::string owner; // the metadata type whose parser throws
    std::string label; // one entry
    std::string list;  // the JSON key of the list
};

// Where a validator reports problems with one entry of a typed list: error()
// reads "<label> <index> (<type>): <message>"; require<T>() links an id like
// ValidationContext::require, naming the field "<list>[<index>].<field>".
class TypeCheck
{
public:
    TypeCheck(ValidationContext &ctx, const TypeRegistryNames &names, std::size_t index, std::string_view type)
        : ctx_(ctx), names_(names), index_(index), type_(type)
    {
    }

    void error(std::string_view message)
    {
        ctx_.error(std::format("{} {} ({}): {}", names_.label, index_, type_, message));
    }

    // error(message) unless ok.
    void expect(bool ok, std::string_view message)
    {
        if (!ok)
            error(message);
    }

    template <typename T>
    void require(const std::string &id, std::string_view field)
    {
        (void)ctx_.require<T>(id, std::format("{}[{}].{}", names_.list, index_, field)); // the handle isn't stored
    }

private:
    ValidationContext &ctx_;        // the caller's, which outlives this check
    const TypeRegistryNames &names_; // the registry's, which outlives this check
    std::size_t index_;
    std::string_view type_;
};

// ---------------------------------------------------------------------------
// TypeRegistry<TBase> — the types of one kind of typed list entry (interaction
// steps, item effects) by their "type" string: how each is parsed from JSON
// and checked at load (S18 validation, S19 links). TBase is the entries' base
// struct: polymorphic, with a `std::string type` member the registry sets.
// Entries are immutable after parsing; behaviour lives in the domain layer,
// keyed by the C++ type (D31, D32).
// ---------------------------------------------------------------------------
template <typename TBase>
class TypeRegistry
{
public:
    template <typename T>
    using Parser = std::function<T(const nlohmann::json &entry)>;
    template <typename T>
    using Validator = std::function<void(const T &entry, TypeCheck &check)>;

    explicit TypeRegistry(TypeRegistryNames names) : names_(std::move(names)) {}

    // Registers `type`. A parser reports bad content by throwing (a parse
    // error of the whole metadata entry). Adding a type twice throws
    // std::logic_error.
    template <typename T>
        requires std::derived_from<T, TBase>
    void add(std::string type, Parser<T> parse, Validator<T> validate = {})
    {
        if (contains(type))
            throw std::logic_error(std::format("{} registry: {} type '{}' added twice", names_.owner, names_.label,
                                               type));
        Entry entry;
        entry.parse = [type, parse = std::move(parse)](const nlohmann::json &json)
        {
            auto parsed = std::make_shared<T>(parse(json));
            parsed->type = type;
            return std::shared_ptr<const TBase>(std::move(parsed));
        };
        if (validate)
            entry.validate = [validate = std::move(validate)](const TBase &base, TypeCheck &check)
            { validate(static_cast<const T &>(base), check); }; // only this entry's parser made it
        entries_.emplace(std::move(type), std::move(entry));
    }

    // The entry for json["type"]. Throws std::runtime_error for an unknown type
    // ("<owner>: unknown <label> type: <type>") and whatever the type's parser
    // throws.
    std::shared_ptr<const TBase> parse(const nlohmann::json &json) const
    {
        const std::string type = json.at("type").get<std::string>();
        const auto it = entries_.find(type);
        if (it == entries_.end())
            throw std::runtime_error(std::format("{}: unknown {} type: {}", names_.owner, names_.label, type));
        return it->second.parse(json);
    }

    // Runs the validator of entry.type, if it has one; `index` is the entry's
    // position in its list.
    void validate(const TBase &entry, std::size_t index, ValidationContext &ctx) const
    {
        const auto it = entries_.find(entry.type);
        if (it == entries_.end() || !it->second.validate)
            return; // parse() made every entry, so the type is known
        TypeCheck check(ctx, names_, index, entry.type);
        it->second.validate(entry, check);
    }

    bool contains(std::string_view type) const { return entries_.find(type) != entries_.end(); }

private:
    struct Entry
    {
        std::function<std::shared_ptr<const TBase>(const nlohmann::json &)> parse;
        std::function<void(const TBase &, TypeCheck &)> validate; // empty = nothing to check
    };

    TypeRegistryNames names_;
    std::map<std::string, Entry, std::less<>> entries_;
};
