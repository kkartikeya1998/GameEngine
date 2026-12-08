#include "game/domain/inventory/InventoryService.h"

#include "game/events/GameEvents.h"

#include <format>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/logging/Logger.h"
#include "game/content/metadata/ItemMetadata.h"
#include "game/ecs/animation/FloatingTextComponent.h"
#include "game/ecs/graphics/TextRenderComponent.h"
#include "game/ecs/inventory/InventorySystem.h"
#include "game/ecs/tbd/HealthComponent.h"
#include "game/ecs/tbd/LifetimeComponent.h"

std::string InventoryError::toString() const
{
    static constexpr const char *names[] = {"NoInventory", "NotInInventory", "InvalidQuantity"};
    return std::format("inventoryError[{}] owner={} item='{}'", names[static_cast<int>(code)], owner.index, itemId);
}

InventoryService::InventoryService(Registry &registry, const AssetDatabase &assets, EventBus &events,
                                   float tileSize)
    : registry_(registry), assets_(assets), events_(events), tileSize_(tileSize)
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

Result<UseOutcome, InventoryError> InventoryService::use(EntityID owner, const std::string &itemId)
{
    using R = Result<UseOutcome, InventoryError>;
    auto *inv = registry_.get<InventoryComponent>(owner);
    if (!inv)
        return R::Err({InventoryErrorCode::NoInventory, owner, itemId});

    // Remove first: nothing below runs unless an item was actually spent.
    if (InventorySystem::removeItem(*inv, itemId, 1) == 0)
        return R::Err({InventoryErrorCode::NotInInventory, owner, itemId});

    UseOutcome outcome{itemId, 0};

    const auto *meta = assets_.find<ItemMetadata>(itemId);
    if (meta && meta->healAmount > 0)
    {
        if (auto *health = registry_.get<HealthComponent>(owner))
        {
            const int before = health->currentHP;
            health->Heal(meta->healAmount);
            outcome.healed = health->currentHP - before;
            spawnHealPopup(owner, meta->healAmount);
        }
        else
        {
            LOG_WARNING(std::format("InventoryService: '{}' used by entity {} with no HealthComponent — heal dropped",
                                    itemId, owner.index));
        }
    }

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

void InventoryService::spawnHealPopup(EntityID owner, int amount)
{
    // Short-lived "+N HP" popup above the owner. FloatingTextSystem tracks
    // the owner's position, drifts it upward and fades it out each frame;
    // LifetimeSystem destroys it once its time runs out.
    const auto *ownerPos = registry_.get<PositionComponent>(owner);
    if (!ownerPos)
        return;

    constexpr float kPopupDuration = 1.2f;
    constexpr float kPopupRiseSpeed = 30.f;
    const sf::Vector2f baseOffset{0.f, -tileSize_ * 0.5f}; // starts close to the owner, not a full tile up
    const float x = ownerPos->x + baseOffset.x;
    const float y = ownerPos->y + baseOffset.y;

    EntityID popup = registry_.create(); // may grow the Position pool: ownerPos is not used after this
    registry_.add<PositionComponent>(popup, x, y);
    registry_.add<TextRenderComponent>(popup, "+" + std::to_string(amount) + " HP", sf::Color::Green, 16u,
                                       RenderLayer::ForegroundEffects);
    registry_.add<LifetimeComponent>(popup, kPopupDuration);
    registry_.add<FloatingTextComponent>(popup, owner, baseOffset, kPopupRiseSpeed, kPopupDuration);
}
