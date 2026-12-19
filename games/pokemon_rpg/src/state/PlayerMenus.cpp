#include "pokemon_rpg/state/PlayerMenus.h"

#include "engine/state/StateMachine.h"
#include "pokemon_rpg/state/GameplayIntent.h"
#include "pokemon_rpg/state/StateFactory.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EntityID;

namespace PlayerMenus
{
    bool open(const GameplayIntent &intent, UiContext ui, const AssetDatabase &assets, InventoryService &inventory,
              EntityID player)
    {
        if (intent.openPause)
        {
            ui.states.push(StateFactory::makePause(ui));
            return true;
        }
        if (intent.openInventory)
        {
            ui.states.push(StateFactory::makeInventory(ui, assets, inventory, player));
            return true;
        }
        return false;
    }
}

} // namespace pokemon_rpg
