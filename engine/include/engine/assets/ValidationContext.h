#pragma once
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>
#include "engine/assets/AssetHandle.h"
#include "engine/utility/Assert.h"

// ---------------------------------------------------------------------------
// AssetLookup — what a validator may ask about other sections while
// AssetDatabase::finalize() runs: which ids exist, before any repository is
// built. Implemented by AssetDatabase.
// ---------------------------------------------------------------------------
class AssetLookup
{
public:
    virtual ~AssetLookup() = default;

    // The section registered for a metadata type, nullptr if there is none.
    virtual const std::string *sectionName(std::type_index type) const = 0;
    // The index the entry will have in its repository, nullopt if no entry
    // has that id. Entries that failed to parse still count as present
    // (their own error is reported already).
    virtual std::optional<std::uint32_t> indexOf(std::type_index type, const std::string &id) const = 0;
    // Whether any entry's id starts with `prefix`.
    virtual bool anyIdStartsWith(std::type_index type, std::string_view prefix) const = 0;
};

// ---------------------------------------------------------------------------
// ValidationContext — where a section validator reports content errors.
//
// AssetDatabase::finalize() parses every entry of every section, then makes
// one context per parsed entry and passes it to the section's validator
// (void(const T&, ValidationContext&)). error() records the problem as
// "<file>:<id>: <Section>: <message>"; finalize() collects the errors of every
// entry of every section and throws one AssetLoadException listing them all.
// For a kind with one file per asset (AssetDatabase::registerFiles) the
// problems read "<file>: <path>: <message>" instead, as JsonReader's do.
//
// Validators check their own entry, and may check references to other
// sections with require<T>(id, field) (the link phase): an unknown id is
// reported as "unknown <Section> '<id>' in field '<field>'".
// ---------------------------------------------------------------------------
class ValidationContext
{
public:
    // `lookup` is null only for contexts made outside finalize() (tests of a
    // single validator); require() then asserts.
    ValidationContext(std::string file, std::string section, std::string id, const AssetLookup *lookup = nullptr)
        : file_(std::move(file)), section_(std::move(section)), id_(std::move(id)), lookup_(lookup)
    {
    }

    // A context for an entry that is a whole file.
    static ValidationContext forFile(std::string file, std::string section, std::string id,
                                     const AssetLookup *lookup = nullptr)
    {
        ValidationContext ctx(std::move(file), std::move(section), std::move(id), lookup);
        ctx.wholeFile_ = true;
        return ctx;
    }

    // Records one problem with the entry. Validators keep going after an
    // error, so one run reports everything wrong with the entry.
    void error(const std::string &message)
    {
        errors_.push_back(wholeFile_ ? file_ + ": " + message : format(file_, section_, id_, message));
    }

    // Records a problem with the value at `path` in the entry ("maxStack",
    // "steps[1].text").
    void errorAt(std::string_view path, std::string_view message) { error(std::format("{}: {}", path, message)); }

    // Records "unknown <type> '<id>' in field '<field>'", the one wording for
    // a reference that doesn't resolve ("<field>: unknown <type> '<id>'" for a
    // whole file).
    void unknownReference(std::string_view type, std::string_view id, std::string_view field)
    {
        if (wholeFile_)
            errorAt(field, std::format("unknown {} '{}'", type, id));
        else
            error(std::format("unknown {} '{}' in field '{}'", type, id, field));
    }

    // Checks that `id` names an entry of T's section. Returns its handle, or
    // an invalid handle after recording an unknownReference. The handle is
    // valid for the database once finalize() succeeds.
    template <typename T>
    AssetHandle<T> require(const std::string &id, std::string_view field)
    {
        const std::string &section = sectionOf<T>();
        if (std::optional<std::uint32_t> index = lookup_->indexOf(std::type_index(typeid(T)), id))
            return AssetHandle<T>{*index};
        unknownReference(section, id, field);
        return {};
    }

    // Whether any entry of T's section has an id starting with `prefix`.
    template <typename T>
    bool anyIdStartsWith(std::string_view prefix) const
    {
        (void)sectionOf<T>(); // asserts the section exists
        return lookup_->anyIdStartsWith(std::type_index(typeid(T)), prefix);
    }

    const std::string &file() const { return file_; }
    const std::string &section() const { return section_; }
    const std::string &id() const { return id_; }
    const std::vector<std::string> &errors() const { return errors_; }

    // The one error format, also used for entries that fail to parse.
    static std::string format(const std::string &file, const std::string &section, const std::string &id,
                              const std::string &message)
    {
        return file + ":" + id + ": " + section + ": " + message;
    }

private:
    template <typename T>
    const std::string &sectionOf() const
    {
        ENGINE_ASSERT_MSG(lookup_ != nullptr, "ValidationContext: references can only be checked inside finalize()");
        const std::string *section = lookup_->sectionName(std::type_index(typeid(T)));
        ENGINE_ASSERT_MSG(section != nullptr,
                          std::string("ValidationContext: no section registered for ") + typeid(T).name());
        return *section;
    }

    std::string file_;
    std::string section_;
    std::string id_;
    const AssetLookup *lookup_;
    bool wholeFile_ = false;
    std::vector<std::string> errors_;
};
