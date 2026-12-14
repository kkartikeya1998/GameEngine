#pragma once

#include <string>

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

// "battle": starts a battle against `trainerId` (JSON key "trainer") and waits
// until it ends.
struct BattleStep : InteractionStep
{
    std::string trainerId;
};

// "wait": waits `seconds` of gameplay time.
struct WaitStep : InteractionStep
{
    float seconds = 0.f;
};

// "grant_item": gives the actor `quantity` of `itemId` (JSON key "item").
struct GrantItemStep : InteractionStep
{
    std::string itemId;
    int quantity = 1;
};
