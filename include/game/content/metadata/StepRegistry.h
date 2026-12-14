#pragma once

#include "game/content/metadata/InteractionSteps.h"
#include "game/content/metadata/TypeRegistry.h"

// A step validator's TypeCheck: "steps[<index>].<field>: <message>".
using StepCheck = TypeCheck;

// ---------------------------------------------------------------------------
// StepRegistry — interaction step types by their "type" string (D31).
// InteractionAssetMetadata parses every step through one; GameAssets
// registers the game's built-in steps (withBuiltinSteps), and a test can add
// its own types to a copy.
// ---------------------------------------------------------------------------
class StepRegistry : public TypeRegistry<InteractionStep>
{
public:
    StepRegistry() : TypeRegistry({"step", "steps"}) {}

    // dialogue, animation, battle, wait and grant_item.
    static StepRegistry withBuiltinSteps();
};
