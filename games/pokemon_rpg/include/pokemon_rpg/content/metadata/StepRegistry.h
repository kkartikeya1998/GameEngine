#pragma once

#include "pokemon_rpg/content/metadata/InteractionSteps.h"
#include "pokemon_rpg/content/metadata/TypeRegistry.h"

#include <cstddef>

namespace pokemon_rpg
{
// A step validator's TypeCheck: "steps[<index>].<field>: <message>".
using StepCheck = TypeCheck;

// How many options a "choice" may have: the choice box shows up to four.
inline constexpr std::size_t kMinChoiceOptions = 2;
inline constexpr std::size_t kMaxChoiceOptions = 4;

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

    // dialogue, animation, battle, wait, grant_item, take_item, and the
    // branches choice and if (D46), whose step lists are read and checked with
    // the registry that reads them.
    static StepRegistry withBuiltinSteps();
};

} // namespace pokemon_rpg
