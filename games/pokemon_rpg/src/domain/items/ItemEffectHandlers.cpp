#include "pokemon_rpg/domain/items/ItemEffectHandlers.h"

#include <format>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/events/EventBus.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/events/InteractionEvents.h"

namespace pokemon_rpg
{
using engine::Color;
using engine::PositionComponent;
using engine::Vec2f;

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
        const Vec2f offset{0.f, -ctx.tileSize * 0.5f}; // starts close to the user, not a full tile up
        FloatingTextSystem::spawn(ctx.registry, ctx.user, {userPos->x, userPos->y}, offset,
                                  "+" + std::to_string(amount) + " HP", Color::Green);
    }
}

ItemEffectHandlers ItemEffectHandlers::withBuiltinEffects()
{
    ItemEffectHandlers handlers;
    handlers.add<HealEffect>(
        [](const HealEffect &effect, ItemUseContext &ctx)
        {
            if (!ctx.registry.has<HealthComponent>(ctx.user))
            {
                LOG_WARNING(std::format("InventoryService: '{}' used by entity {} with no HealthComponent — heal dropped",
                                        ctx.itemId, ctx.user.index));
                return;
            }
            ctx.healed += ctx.health.heal(ctx.user, effect.amount);
            spawnHealPopup(ctx, effect.amount);
        });
    handlers.add<InteractionEffect>(
        [](const InteractionEffect &effect, ItemUseContext &ctx)
        {
            // A request, delivered in onFrameEnd like the interaction system's.
            // No target key: the item is spent on every use, so its script runs every time.
            ctx.events.publish(InteractionRequested::one(ctx.user, ctx.user, effect.interactionId));
        });
    return handlers;
}

} // namespace pokemon_rpg
