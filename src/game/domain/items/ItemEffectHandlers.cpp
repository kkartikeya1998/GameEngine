#include "game/domain/items/ItemEffectHandlers.h"

#include <format>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/events/EventBus.h"
#include "engine/logging/Logger.h"
#include "game/ecs/animation/FloatingTextComponent.h"
#include "game/ecs/graphics/TextRenderComponent.h"
#include "game/ecs/tbd/HealthComponent.h"
#include "game/ecs/tbd/LifetimeComponent.h"
#include "game/events/GameEvents.h"

namespace
{
    // Short-lived "+N HP" popup above the user. FloatingTextSystem tracks the
    // user's position, drifts it upward and fades it out each frame;
    // LifetimeSystem destroys it once its time runs out.
    void spawnHealPopup(ItemUseContext &ctx, int amount)
    {
        const auto *userPos = ctx.registry.get<PositionComponent>(ctx.user);
        if (!userPos)
            return;

        constexpr float kPopupDuration = 1.2f;
        constexpr float kPopupRiseSpeed = 30.f;
        const sf::Vector2f baseOffset{0.f, -ctx.tileSize * 0.5f}; // starts close to the user, not a full tile up
        const float x = userPos->x + baseOffset.x;
        const float y = userPos->y + baseOffset.y;

        EntityID popup = ctx.registry.create(); // may grow the Position pool: userPos is not used after this
        ctx.registry.add<PositionComponent>(popup, x, y);
        ctx.registry.add<TextRenderComponent>(popup, "+" + std::to_string(amount) + " HP", sf::Color::Green, 16u,
                                              RenderLayer::ForegroundEffects);
        ctx.registry.add<LifetimeComponent>(popup, kPopupDuration);
        ctx.registry.add<FloatingTextComponent>(popup, ctx.user, baseOffset, kPopupRiseSpeed, kPopupDuration);
    }
}

ItemEffectHandlers ItemEffectHandlers::withBuiltinEffects()
{
    ItemEffectHandlers handlers;
    handlers.add<HealEffect>(
        [](const HealEffect &effect, ItemUseContext &ctx)
        {
            auto *health = ctx.registry.get<HealthComponent>(ctx.user);
            if (!health)
            {
                LOG_WARNING(std::format("InventoryService: '{}' used by entity {} with no HealthComponent — heal dropped",
                                        ctx.itemId, ctx.user.index));
                return;
            }
            const int before = health->currentHP;
            health->Heal(effect.amount);
            ctx.healed += health->currentHP - before;
            spawnHealPopup(ctx, effect.amount);
        });
    handlers.add<InteractionEffect>(
        [](const InteractionEffect &effect, ItemUseContext &ctx)
        {
            // A request, delivered in OnFrameEnd like the interaction system's.
            // No target key: the item is spent on every use, so its script runs every time.
            ctx.events.publish(InteractionRequested{ctx.user, ctx.user, effect.interactionId, ""});
        });
    return handlers;
}
