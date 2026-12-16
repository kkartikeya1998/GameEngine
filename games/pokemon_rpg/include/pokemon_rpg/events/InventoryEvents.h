#pragma once

#include <string>

#include "engine/ecs/EntityID.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// Inventory events: changes to an inventory (InventoryService). Published on PokemonGame's EventBus and
// delivered in PokemonGame::onFrameEnd, every frame, whichever state is on
// top (D5). Facts (past tense) report a change that already happened;
// handlers never repeat it (D1). Every event has a producer.
// ---------------------------------------------------------------------------

// InventoryService::grant: `quantity` of itemId was added to owner's inventory.
struct ItemGranted { engine::EntityID owner; std::string itemId; int quantity; };

// InventoryService::use: one itemId was removed from owner's inventory and applied.
struct ItemUsed { engine::EntityID owner; std::string itemId; };

} // namespace pokemon_rpg
