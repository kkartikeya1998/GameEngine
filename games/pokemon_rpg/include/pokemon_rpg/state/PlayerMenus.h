#pragma once

#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/state/UiContext.h"

namespace engine { class AssetDatabase; }

namespace pokemon_rpg
{
class InventoryService;
struct GameplayIntent;

// ---------------------------------------------------------------------------
// PlayerMenus — the menus the player opens by a key, in a battle and outside one:
// ExplorationState and BattleState both ask here.
// ---------------------------------------------------------------------------
namespace PlayerMenus
{
    // Pushes the menu `intent` asks for: the pause menu, or else the inventory of
    // `player`. Only one. Returns whether it pushed one; the caller then skips the
    // rest of its update, as the world stands still from this frame on.
    [[nodiscard]] bool open(const GameplayIntent &intent, UiContext ui, const engine::AssetDatabase &assets,
                            InventoryService &inventory, engine::EntityID player);
}

} // namespace pokemon_rpg
