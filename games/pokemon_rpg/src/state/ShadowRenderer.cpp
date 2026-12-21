#include "pokemon_rpg/state/ShadowRenderer.h"

#include <algorithm>
#include <limits>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/Sheet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/capture/ThrownBallComponent.h"
#include "pokemon_rpg/ecs/graphics/CatchEffect.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"
#include "pokemon_rpg/ecs/interaction/DropBounce.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AssetDatabase;
using engine::CollisionComponent;
using engine::EntityID;
using engine::IntRect;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderAnchor;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::ResolvedSprite;
using engine::Sheet;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::Vec2f;

float ShadowRenderer::shrink(float height, float jumpHeight)
{
    return 1.f - 0.5f * std::clamp(height / jumpHeight, 0.f, 1.f);
}

ShadowRenderer::Placement ShadowRenderer::place(const AABB &footprint, const ElevationComponent &elevation,
                                                float naturalWidth, float jumpHeight)
{
    const float width = footprint.width > 0.f ? footprint.width : naturalWidth;
    Placement placement;
    placement.centre = Vec2f{footprint.x + footprint.width / 2.f,
                             footprint.y + footprint.height / 2.f - elevation.floor.z};
    placement.width = width * shrink(elevation.z - elevation.floor.z, jumpHeight);
    if (elevation.floor.depth == -std::numeric_limits<float>::infinity())
    {
        placement.layer = RenderLayer::GroundDecoration;
        placement.depth = footprint.y + footprint.height / 2.f;
    }
    else
    {
        placement.layer = RenderLayer::Characters;
        placement.depth = elevation.floor.depth + kFloorDepthStep / 2.f;
    }
    return placement;
}

void ShadowRenderer::submit(RenderSystem &renderSystem, const Registry &registry, const AssetDatabase &assets,
                            const ShadowConfig &config, float jumpHeight)
{
    if (!config.enabled())
        return;
    const Sheet *sheet = assets.find<Sheet>(config.sheet);
    if (!sheet)
        return; // SessionContent::load reports it; a test may draw without one
    const auto frame = sheet->frames.find(config.frame);
    if (frame == sheet->frames.end())
        return;
    const IntRect rect = frame->second;
    const Vec2f size{static_cast<float>(rect.size.x), static_cast<float>(rect.size.y)}; // image px
    const auto draw = [&](const AABB &footprint, const ElevationComponent &elevation)
    {
        const Placement shadow = place(footprint, elevation, size.x * sheet->scale, jumpHeight);
        const float scale = shadow.width / size.x;
        // Bottom-centred, so the frame's centre is on the footprint's.
        const ResolvedSprite sprite{sheet->imagePath, rect, sheet->pixelsPerTile, scale, shadow.centre.x,
                                    shadow.centre.y + size.y * scale / 2.f};
        renderSystem.submit(shadow.layer, shadow.depth, sprite, RenderAnchor::CenterBottom);
    };

    registry.each<ElevationComponent, PositionComponent>(
        [&](EntityID id, const ElevationComponent &elevation, const PositionComponent &pos)
    {
        if (FaintEffect::isHidden(registry, id))
            return;
        const auto *collision = registry.get<CollisionComponent>(id);
        // A picture has no collider, but the footprint of who it shows.
        const auto *faint = registry.get<FaintComponent>(id);
        const auto *caught = registry.get<CaughtComponent>(id);
        AABB footprint = collision ? collision->resolve(pos.x, pos.y)
                         : faint   ? faint->footprint
                         : caught  ? caught->footprint
                                   : AABB{pos.x, pos.y, 0.f, 0.f};
        if (const auto pose = CatchEffect::poseOf(registry, id)) // it shrinks where it was
        {
            footprint.x += footprint.width * (1.f - pose->scale) / 2.f;
            footprint.y += footprint.height * (1.f - pose->scale) / 2.f;
            footprint.width *= pose->scale;
            footprint.height *= pose->scale;
        }
        draw(footprint, elevation);
    });

    // An item in the air: as wide as its picture, which is narrower than its collider,
    // and at the picture's foot, so that the item covers most of it when it lands.
    const auto drawItem = [&](float z, const SpriteAssetComponent &asset, const SpriteFrameComponent &picture,
                              const PositionComponent &pos)
    {
        const float width = static_cast<float>(picture.textureRect.size.x) * asset.renderScale;
        const float height = size.y * width / size.x;
        ElevationComponent raised; // over the map's ground
        raised.z = z;
        draw(AABB{pos.x - width / 2.f, pos.y - height, width, height}, raised);
    };
    registry.each<DropBounceComponent, SpriteAssetComponent, SpriteFrameComponent, PositionComponent>(
        [&](EntityID, const DropBounceComponent &bounce, const SpriteAssetComponent &asset,
            const SpriteFrameComponent &picture, const PositionComponent &pos)
    { drawItem(bounce.z, asset, picture, pos); });
    registry.each<ThrownBallComponent, SpriteAssetComponent, SpriteFrameComponent, PositionComponent>(
        [&](EntityID, const ThrownBallComponent &ball, const SpriteAssetComponent &asset,
            const SpriteFrameComponent &picture, const PositionComponent &pos)
    { drawItem(ball.z, asset, picture, pos); });
}

} // namespace pokemon_rpg
