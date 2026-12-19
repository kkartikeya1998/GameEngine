#pragma once
#include "engine/ecs/EntityID.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarAnchorComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
// How far above its position (world px) the head of an entity on the ground is
// drawn, where its health bar goes: the anchor's offset times the sprite's scale
// if it has a "healthBar" anchor, else the top of the current frame: its height
// less its offset's y, times the scale (sprites are drawn bottom-centred at the
// position plus the offset), else 0. Any pointer may be null.
inline float headHeight(const engine::SpriteFrameComponent *frame, const engine::SpriteAssetComponent *asset,
                        const HealthBarAnchorComponent *anchor)
{
    if (!asset)
        return 0.f;
    if (anchor)
        return anchor->offset * asset->renderScale;
    if (frame)
        return (static_cast<float>(frame->textureRect.size.y) - frame->offset.y) * asset->renderScale;
    return 0.f;
}

// The same for `id` where it is drawn now: raised by its elevation's z.
inline float drawnHeadHeight(const engine::Registry &registry, engine::EntityID id)
{
    const auto *elevation = registry.get<ElevationComponent>(id);
    return headHeight(registry.get<engine::SpriteFrameComponent>(id), registry.get<engine::SpriteAssetComponent>(id),
                      registry.get<HealthBarAnchorComponent>(id)) +
           (elevation ? elevation->z : 0.f);
}

} // namespace pokemon_rpg
