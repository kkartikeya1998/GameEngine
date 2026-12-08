#pragma once

#include "game/content/metadata/InteractionSteps.h"
#include "game/content/metadata/TypeRegistry.h"

// A step validator's TypeCheck: "step <index> (<type>): <message>", links in
// field "steps[<index>].<field>".
using StepCheck = TypeCheck;

// ---------------------------------------------------------------------------
// StepRegistry — interaction step types by their "type" string (D31).
// InteractionAssetMetadata parses every step through one; GameAssets
// registers the game's built-in steps (withBuiltinSteps), and a test can add
// its own types to a copy. An unknown type reads
// "InteractionAssetMetadata: unknown step type: <type>".
// ---------------------------------------------------------------------------
class StepRegistry : public TypeRegistry<InteractionStep>
{
public:
    StepRegistry() : TypeRegistry({"InteractionAssetMetadata", "step", "steps"}) {}

    // dialogue, animation, battle, wait and grant_item.
    static StepRegistry withBuiltinSteps();
};
