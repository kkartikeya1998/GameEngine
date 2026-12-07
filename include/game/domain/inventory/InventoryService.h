#pragma once

#include <string>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/events/EventQueue.h"
#include "engine/utility/Result.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/events/GameEvents.h"

class AssetDatabase;
class Registry;

enum class InventoryErrorCode
{
    NoInventory,     // the owner has no InventoryComponent
    NotInInventory,  // use(): the owner holds none of the item
    InvalidQuantity, // grant(): quantity <= 0
};

struct InventoryError
{
    InventoryErrorCode code;
    EntityID owner;
    std::string itemId;

    std::string toString() const;
};

// What a successful use() did.
struct UseOutcome
{
    std::string itemId;
    int healed = 0; // HP actually restored (0 for non-healing items or no HealthComponent)
};

// ---------------------------------------------------------------------------
// InventoryService — the only code that mutates InventoryComponent (D1).
// Commands are method calls that take effect immediately; ItemPickedUp and
// ItemConsumed are pushed afterwards as facts, and no handler changes the
// inventory in response to them. InventorySystem holds the stacking rules
// this service applies.
//
// Owned by GameController (moves to GameSession in S10). Registry is the
// World's, which the same GameController owns, so the references can't
// outlive their targets. The AssetDatabase is immutable after finalize() and
// outlives every state; the EventQueue is PokemonGame's.
// ---------------------------------------------------------------------------
class InventoryService
{
public:
    // tileSize (GameConfig::tileSize) places the heal popup above the owner.
    InventoryService(Registry &registry, const AssetDatabase &assets, EventQueue<GameEvent> &events, float tileSize);

    // Adds `quantity` of itemId to owner's inventory, then pushes ItemPickedUp.
    // Ok(quantity added). Fails without side effects if the owner has no
    // inventory or quantity <= 0. Unknown item ids are accepted (they stack
    // to 99); load-time reference checks arrive in S19.
    [[nodiscard]] Result<int, InventoryError> grant(EntityID owner, const std::string &itemId, int quantity);

    // Removes one itemId first and fails if there was none. Then applies the
    // item's heal (if any) and spawns a "+N HP" popup above the owner, and
    // pushes ItemConsumed.
    [[nodiscard]] Result<UseOutcome, InventoryError> use(EntityID owner, const std::string &itemId);

    // Read-only view for menus: a copy of the owner's stacks (empty if none).
    std::vector<ItemStack> stacks(EntityID owner) const;
    int count(EntityID owner, const std::string &itemId) const;

private:
    void spawnHealPopup(EntityID owner, int amount);

    Registry &registry_;
    const AssetDatabase &assets_;
    EventQueue<GameEvent> &events_;
    float tileSize_;
};
