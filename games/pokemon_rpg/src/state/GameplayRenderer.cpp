#include "pokemon_rpg/state/GameplayRenderer.h"

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/input/InputManager.h"
#include "engine/render/Culling.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/AimMarkerRenderer.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"
#include "pokemon_rpg/state/MapRenderer.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"

#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/CameraComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AssetDatabase;
using engine::CameraComponent;
using engine::CameraView;
using engine::CollisionComponent;
using engine::EntityID;
using engine::FontHandle;
using engine::InputManager;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderAnchor;
using engine::RenderSystem;
using engine::ResolvedSprite;
using engine::ResourceCache;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::windowToWorld;
namespace Culling = engine::Culling;

GameplayRenderer::GameplayRenderer(ResourceCache &resources, const AssetDatabase &assets, const InputManager &input,
                                   const GameConfig &config)
    : resources_(resources), assets_(assets), input_(input), config_(config)
{
}

CameraView GameplayRenderer::render(RenderSystem &renderSystem, const GameSession &session, FontHandle font,
                                    std::optional<PlayerHudRenderer::Notice> levelUp) const
{
    const Registry &registry = session.world().registry(); // render only reads

    CameraView view; // no camera: every tile is submitted
    if (const auto *cam = registry.get<CameraComponent>(session.camera()))
    {
        view = CameraView{cam->centerX, cam->centerY, cam->viewWidth, cam->viewHeight};
        renderSystem.setCameraView(view);
    }

    const Map &map = session.activeMap();

    // Only the tiles in the camera view, plus one tile around it (D36).
    const Culling::TileRange tiles =
        Culling::visibleTiles(view, config_.tileSize, map.getWidth(), map.getHeight());
    MapRenderer::submitTiles(renderSystem, resources_, map, tiles);

    registry.each<SpriteAssetComponent, SpriteFrameComponent, PositionComponent>(
        [&]([[maybe_unused]] EntityID id, const SpriteAssetComponent &assetRef, const SpriteFrameComponent &frameRef,
            const PositionComponent &posRef)
    {
        const auto *asset = &assetRef;
        const auto *frame = &frameRef;
        const auto *pos = &posRef;

#ifdef ENGINE_DEBUG
        if (const auto *collision = registry.get<CollisionComponent>(id))
        {
            const AABB box = collision->resolve(pos->x, pos->y);
            renderSystem.submitDebugRect(box.x, box.y, box.width, box.height);
        }
#endif
        const float z = spriteDepth(*asset, *pos);
        // The frame's offset (the clip's pivot, image px) moves the drawing, not the depth.
        ResolvedSprite sprite{frame->texturePath, frame->textureRect, frame->sourceTileSize, asset->renderScale,
                              pos->x + frame->offset.x * asset->renderScale,
                              pos->y + frame->offset.y * asset->renderScale};
        if (const auto *flash = registry.get<SpriteFlashComponent>(id)) // E07: white during an evolution
            sprite.flash = flash->white;
        renderSystem.submit(asset->layer, z, sprite, RenderAnchor::CenterBottom);
    });

    // After the sprites, on a layer above them (B07).
    HealthBarRenderer::submit(renderSystem, registry, config_.battle.healthBar);
    // The aim marker, during a battle only. Through this frame's view, so it
    // sits under the mouse even while the camera moves; update's aim lags by
    // that frame (D59).
    const InputManager &input = input_;
    AimMarkerRenderer::submit(renderSystem, registry, session.player(),
                              windowToWorld(input.mousePosition(), input.windowSize(), view),
                              config_.battle.aimMarker);

    if (font.valid())
        registry.each<TextRenderComponent, PositionComponent>(
            [&](EntityID, const TextRenderComponent &text, const PositionComponent &pos)
        {
            renderSystem.submitText(text.layer, pos.y, font, text.text, pos.x, pos.y, text.characterSize, text.color, false);
        });

    // The player HUD (E06): screen space, bottom left; the bar without a font.
    PlayerHudRenderer::submit(renderSystem, registry, assets_, session.player(), font,
                              config_.playerHud, levelUp);

    return view;
}

} // namespace pokemon_rpg
