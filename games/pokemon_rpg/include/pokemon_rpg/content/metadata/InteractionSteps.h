#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// Interaction steps — the parsed data of one step of an interaction script.
// Plain, immutable after load. StepRegistry (content) creates them from JSON,
// keyed by the "type" string; StepHandlers (domain) runs them, keyed by the
// C++ type. A new step type is a struct derived from InteractionStep, a parser
// (and validator) added to a StepRegistry and a handler added to StepHandlers;
// InteractionDirector doesn't change (D31).
// ---------------------------------------------------------------------------
struct InteractionStep
{
    virtual ~InteractionStep() = default;
    std::string type; // the "type" string it was parsed from (set by StepRegistry)
};

// A list of steps, run in order: a script's "steps", or a branch of "choice"
// and "if" (D46). Shared because entries are copied while loading; a step is
// immutable.
using StepList = std::vector<std::shared_ptr<const InteractionStep>>;

// What "{caught}" stands for in a dialogue's text: the name of the Pokemon caught last in the
// battle before it (BattleDirector::caughtName). Without one the text stays as it is.
inline constexpr std::string_view kCaughtPlaceholder = "{caught}";

// "dialogue": shows `text` and waits until the player closes it.
struct DialogueStep : InteractionStep
{
    std::string text;
};

// "animation": plays `animationId` (JSON key "animation") on `targetEntity`
// ("target": "self" or an entity tag).
// Not implemented yet: the handler logs and moves on.
struct AnimationStep : InteractionStep
{
    std::string animationId;
    std::string targetEntity;
};

// "battle": starts a battle between the actor and the interaction's target
// and waits until it ends (BattleDirector). Then it runs the steps of the
// outcome: `won`, `lost`, `fled` or `caught` (each optional, may be empty), and the
// script goes on after the battle. A battle that can't start (the target is
// not a creature, or has no HP) is skipped, and so is a battle that ends
// because a side stopped existing.
struct BattleStep : InteractionStep
{
    StepList won;
    StepList lost;
    StepList fled;
    StepList caught; // the last opponent went into a ball
};

// "wait": waits `seconds` of gameplay time.
struct WaitStep : InteractionStep
{
    float seconds = 0.f;
};

// "alert": shows an alert ("!") above the interaction's target for
// `seconds` (optional, 1 by default) and waits that long. Gameplay goes on
// meanwhile: nothing is pushed over it.
struct AlertStep : InteractionStep
{
    float seconds = 1.f;
};

// "grant_item": gives the actor `quantity` of `itemId` (JSON key "item").
struct GrantItemStep : InteractionStep
{
    std::string itemId;
    int quantity = 1;
};

// "take_item": removes `quantity` of `itemId` (JSON key "item") from the actor,
// all or nothing. If the actor has too few, nothing is taken and the script
// goes on: an "if" with "hasItem" guards a trade.
struct TakeItemStep : InteractionStep
{
    std::string itemId;
    int quantity = 1;
};

// "choice": shows `text` with `options` (2 to 4) and runs the steps of the one
// the player picks; cancelling picks the last. Then the script goes on after
// the choice.
struct ChoiceStep : InteractionStep
{
    struct Option
    {
        std::string label;
        StepList steps; // may be empty
    };

    std::string text;
    std::vector<Option> options;
};

// A condition of an "if", "hasItem": the actor holds at least `quantity` of `itemId`.
struct HasItemCondition
{
    std::string itemId;
    int quantity = 1;
};

// A condition of an "if", "beaten": the player has won a battle against the
// interaction's target, which leads a team, in this session. With `beaten`
// false ("beaten": false) it holds until then.
struct BeatenCondition
{
    bool beaten = true;
};

// "if": runs `thenSteps` (JSON key "then", at least one step) when the
// condition holds, else `elseSteps` ("else", optional). Then the script goes
// on after the "if". An "if" has exactly one condition.
struct IfStep : InteractionStep
{
    std::variant<HasItemCondition, BeatenCondition> condition;
    StepList thenSteps;
    StepList elseSteps;
};

} // namespace pokemon_rpg
