#pragma once

#include <string>
#include <unordered_set>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"
#include "engine/utility/Result.h"
#include "pokemon_rpg/domain/items/ItemEffectHandlers.h"
#include "pokemon_rpg/ecs/inventory/InventoryComponent.h"

class AssetDatabase;
class HealthService;
class Registry;

enum class InventoryErrorCode
{
    NoInventory,     // the owner has no InventoryComponent
    NotInInventory,  // use(): the owner holds none of the item
    InvalidQuantity, // grant(), take(): quantity <= 0
    NotEnough,       // take(): the owner holds fewer than asked for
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
    int healed = 0; // HP actually restored by heal effects (0 for none, or no HealthComponent)
};

// ---------------------------------------------------------------------------
// InventoryService — the only code that mutates InventoryComponent (D1).
// Commands are method calls that take effect immediately; ItemGranted and
// ItemUsed are published afterwards as facts, and no handler changes the
// inventory in response to them. InventorySystem holds the stacking rules
// this service applies.
//
// Owned by GameSession. Registry is the World's, which the same session
// owns (declared before this service), so the references can't
// outlive their targets. The AssetDatabase is immutable after finalize() and
// outlives every state; the EventBus is PokemonGame's.
// ---------------------------------------------------------------------------
class InventoryService
{
public:
    // tileSize (GameConfig::tileSize) places the heal popup above the owner.
    // `effects` applies item effects (tests add their own types).
    InventoryService(Registry &registry, HealthService &health, const AssetDatabase &assets, EventBus &events,
                     float tileSize,
                     ItemEffectHandlers effects = ItemEffectHandlers::withBuiltinEffects());

    // Adds `quantity` of itemId to owner's inventory, then publishes ItemGranted.
    // Ok(quantity added). Fails without side effects if the owner has no
    // inventory or quantity <= 0. Unknown item ids are accepted (they stack
    // to 99): content item ids (scripts, listed maps) are checked at load,
    // so only ids built in code can be unknown.
    [[nodiscard]] Result<int, InventoryError> grant(EntityID owner, const std::string &itemId, int quantity);

    // Removes one itemId first and fails if there was none. Then applies the
    // item's effects in order (ItemMetadata::effects, through
    // ItemEffectHandlers: a heal restores HP and shows a "+N HP" popup, an
    // interaction requests its script), and publishes ItemUsed. An unknown
    // item id has no effects.
    [[nodiscard]] Result<UseOutcome, InventoryError> use(EntityID owner, const std::string &itemId);

    // Removes `quantity` of itemId from owner's inventory, all or nothing.
    // Ok(quantity removed). Fails without side effects if the owner has no
    // inventory, quantity <= 0, or the owner holds fewer. Publishes nothing:
    // no one needs the fact yet.
    [[nodiscard]] Result<int, InventoryError> take(EntityID owner, const std::string &itemId, int quantity);

    // Read-only view for menus: a copy of the owner's stacks (empty if none).
    std::vector<ItemStack> stacks(EntityID owner) const;
    int count(EntityID owner, const std::string &itemId) const;

private:
    Registry &registry_;
    HealthService &health_; // the session's, declared before this service: item heals (D66)
    const AssetDatabase &assets_;
    EventBus &events_;
    float tileSize_;
    ItemEffectHandlers effects_;
    std::unordered_set<std::string> warnedTypes_; // effect types without a handler, warned once
};
