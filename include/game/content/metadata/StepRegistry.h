#pragma once

#include <concepts>
#include <cstddef>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "engine/assets/ValidationContext.h"
#include "external/json.hpp"
#include "game/content/metadata/InteractionSteps.h"

// Where a step validator reports problems with one step: error() reads
// "step <index> (<type>): <message>"; require<T>() links an id like
// ValidationContext::require, naming the field "steps[<index>].<field>".
class StepCheck
{
public:
    StepCheck(ValidationContext &ctx, std::size_t index, std::string_view type)
        : ctx_(ctx), index_(index), type_(type)
    {
    }

    void error(std::string_view message) { ctx_.error(std::format("step {} ({}): {}", index_, type_, message)); }

    // error(message) unless ok.
    void expect(bool ok, std::string_view message)
    {
        if (!ok)
            error(message);
    }

    template <typename T>
    void require(const std::string &id, std::string_view field)
    {
        (void)ctx_.require<T>(id, std::format("steps[{}].{}", index_, field)); // the handle isn't stored
    }

private:
    ValidationContext &ctx_; // the caller's, which outlives this check
    std::size_t index_;
    std::string_view type_;
};

// ---------------------------------------------------------------------------
// StepRegistry — interaction step types by their "type" string: how each is
// parsed from JSON and checked at load (S18 validation, S19 links).
// InteractionAssetMetadata parses every step through one; GameAssets
// registers the game's built-in steps (withBuiltinSteps), and a test can add
// its own types to a copy.
// ---------------------------------------------------------------------------
class StepRegistry
{
public:
    template <typename TStep>
    using Parser = std::function<TStep(const nlohmann::json &step)>;
    template <typename TStep>
    using Validator = std::function<void(const TStep &step, StepCheck &check)>;

    // Registers `type`. A parser reports bad content by throwing (a parse
    // error of the whole entry). Adding a type twice throws std::logic_error.
    template <typename TStep>
        requires std::derived_from<TStep, InteractionStep>
    void add(std::string type, Parser<TStep> parse, Validator<TStep> validate = {})
    {
        Entry entry;
        entry.parse = [type, parse = std::move(parse)](const nlohmann::json &json)
        {
            auto step = std::make_shared<TStep>(parse(json));
            step->type = type;
            return std::shared_ptr<const InteractionStep>(std::move(step));
        };
        if (validate)
            entry.validate = [validate = std::move(validate)](const InteractionStep &step, StepCheck &check)
            { validate(static_cast<const TStep &>(step), check); }; // only this entry's parser made it
        insert(std::move(type), std::move(entry));
    }

    // The step for json["type"]. Throws std::runtime_error for an unknown type
    // ("InteractionAssetMetadata: unknown step type: <type>") and whatever the
    // type's parser throws.
    std::shared_ptr<const InteractionStep> parse(const nlohmann::json &step) const;

    // Runs the validator of step.type, if it has one; `index` is the step's
    // position in its script.
    void validate(const InteractionStep &step, std::size_t index, ValidationContext &ctx) const;

    bool contains(std::string_view type) const { return entries_.find(type) != entries_.end(); }

    // dialogue, animation, battle, wait and grant_item.
    static StepRegistry withBuiltinSteps();

private:
    struct Entry
    {
        std::function<std::shared_ptr<const InteractionStep>(const nlohmann::json &)> parse;
        std::function<void(const InteractionStep &, StepCheck &)> validate; // empty = nothing to check
    };

    void insert(std::string type, Entry entry);

    std::map<std::string, Entry, std::less<>> entries_;
};
