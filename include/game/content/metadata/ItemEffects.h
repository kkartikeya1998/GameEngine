#pragma once

#include <string>

#include "game/content/metadata/TypeRegistry.h"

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

// "interaction": starts the Interaction `interactionId` (JSON key "id"), with
// the user as the actor.
struct InteractionEffect : ItemEffect
{
    std::string interactionId;
};

// An effect validator's TypeCheck: "effect <index> (<type>): <message>",
// links in field "effects[<index>].<field>".
using EffectCheck = TypeCheck;

// Item effect types by their "type" string. An unknown type reads
// "ItemMetadata: unknown effect type: <type>".
class ItemEffectRegistry : public TypeRegistry<ItemEffect>
{
public:
    ItemEffectRegistry() : TypeRegistry({"ItemMetadata", "effect", "effects"}) {}

    // heal and interaction.
    static ItemEffectRegistry withBuiltinEffects();
};
