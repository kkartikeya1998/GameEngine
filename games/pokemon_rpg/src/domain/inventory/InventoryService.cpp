#include "pokemon_rpg/domain/inventory/InventoryService.h"

#include "pokemon_rpg/events/GameEvents.h"

#include <format>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include "pokemon_rpg/ecs/inventory/InventorySystem.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EntityID;
using engine::EventBus;
using engine::Registry;
using engine::Result;

std::string InventoryError::toString() const
{
    static constexpr const char *names[] = {"NoInventory", "NotInInventory", "InvalidQuantity", "NotEnough"};
    return std::format("inventoryError[{}] owner={} item='{}'", names[static_cast<int>(code)], owner.index, itemId);
}

InventoryService::InventoryService(Registry &registry, HealthService &health, const AssetDatabase &assets,
                                   EventBus &events, float tileSize, ItemEffectHandlers effects)
    : registry_(registry), health_(health), assets_(assets), events_(events), tileSize_(tileSize), effects_(std::move(effects))
{
}

Result<int, InventoryError> InventoryService::grant(EntityID owner, const std::string &itemId, int quantity)
{
    using R = Result<int, InventoryError>;
    if (quantity <= 0)
        return R::Err({InventoryErrorCode::InvalidQuantity, owner, itemId});

    auto *inv = registry_.get<InventoryComponent>(owner);
    if (!inv)
        return R::Err({InventoryErrorCode::NoInventory, owner, itemId});

    // addItem has no capacity limit today, so the overflow is always 0.
    const int overflow = InventorySystem::addItem(*inv, assets_, itemId, quantity);
    const int added = quantity - overflow;

    events_.publish(ItemGranted{owner, itemId, added});
    return R::Ok(added);
}

Result<int, InventoryError> InventoryService::take(EntityID owner, const std::string &itemId, int quantity)
{
    using R = Result<int, InventoryError>;
    if (quantity <= 0)
        return R::Err({InventoryErrorCode::InvalidQuantity, owner, itemId});

    auto *inv = registry_.get<InventoryComponent>(owner);
    if (!inv)
        return R::Err({InventoryErrorCode::NoInventory, owner, itemId});
    if (InventorySystem::countItem(*inv, itemId) < quantity)
        return R::Err({InventoryErrorCode::NotEnough, owner, itemId});

    return R::Ok(InventorySystem::removeItem(*inv, itemId, quantity));
}

Result<UseOutcome, InventoryError> InventoryService::use(EntityID owner, const std::string &itemId)
{
    using R = Result<UseOutcome, InventoryError>;
    auto *inv = registry_.get<InventoryComponent>(owner);
    if (!inv)
        return R::Err({InventoryErrorCode::NoInventory, owner, itemId});

    // Remove first: nothing below runs unless an item was actually spent.
    if (InventorySystem::removeItem(*inv, itemId, 1) == 0)
        return R::Err({InventoryErrorCode::NotInInventory, owner, itemId});

    ItemUseContext ctx{owner, itemId, registry_, health_, events_, tileSize_, 0};
    if (const auto *meta = assets_.find<ItemMetadata>(itemId))
    {
        for (const auto &effect : meta->effects)
        {
            if (const ItemEffectHandlers::AnyHandler *apply = effects_.find(*effect))
                (*apply)(*effect, ctx);
            else if (warnedTypes_.insert(effect->type).second)
                LOG_WARNING("InventoryService: no handler for item effect type '" + effect->type + "', skipping it");
        }
    }
    UseOutcome outcome{itemId, ctx.healed};

    events_.publish(ItemUsed{owner, itemId});
    return R::Ok(std::move(outcome));
}

std::vector<ItemStack> InventoryService::stacks(EntityID owner) const
{
    const auto *inv = registry_.get<InventoryComponent>(owner);
    return inv ? inv->items : std::vector<ItemStack>{};
}

int InventoryService::count(EntityID owner, const std::string &itemId) const
{
    const auto *inv = registry_.get<InventoryComponent>(owner);
    return inv ? InventorySystem::countItem(*inv, itemId) : 0;
}

} // namespace pokemon_rpg
