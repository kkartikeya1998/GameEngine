#pragma once

#include <string>

#include "pokemon_rpg/content/metadata/TypeRegistry.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// Item effects — what using an item does, as parsed data (an item's
// "effects" list). Plain, immutable after load. ItemEffectRegistry (content)
// creates them from JSON, keyed by the "type" string; ItemEffectHandlers
// (domain) apply them, keyed by the C++ type. A new effect is a struct
// derived from ItemEffect, a parser (and validator) added to an
// ItemEffectRegistry and a handler added to ItemEffectHandlers;
// InventoryService doesn't change (D32).
// ---------------------------------------------------------------------------
struct ItemEffect
{
    virtual ~ItemEffect() = default;
    std::string type; // the "type" string it was parsed from (set by the registry)
};

// "heal": restores `amount` HP to the user (>= 1).
struct HealEffect : ItemEffect
{
    int amount = 0;
};

// "interaction": starts the Interaction `interactionId` (JSON key
// "interaction"), with the user as the actor.
struct InteractionEffect : ItemEffect
{
    std::string interactionId;
};

// An effect validator's TypeCheck: "effects[<index>].<field>: <message>".
using EffectCheck = TypeCheck;

// Item effect types by their "type" string.
class ItemEffectRegistry : public TypeRegistry<ItemEffect>
{
public:
    ItemEffectRegistry() : TypeRegistry({"effect", "effects"}) {}

    // heal and interaction.
    static ItemEffectRegistry withBuiltinEffects();
};

} // namespace pokemon_rpg
